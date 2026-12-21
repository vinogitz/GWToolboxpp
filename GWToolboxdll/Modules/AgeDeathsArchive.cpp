#include "stdafx.h"

#include <Modules/AgeDeathsArchive.h>
#include <Modules/AgeDeathsArchiveLogic.h>
#include <Modules/AgeDeathsChatParser.h>
#include <Modules/AgeDeathsRawChatDiagLogic.h>
#include <Modules/QuestProgressExportModule.h>
#include <Modules/QuestProgressService.h>
#include <Modules/QuestSessionIdentity.h>

#include <GWCA/Constants/Constants.h>
#include <GWCA/Managers/ChatMgr.h>
#include <GWCA/Managers/MapMgr.h>
#include <GWCA/Managers/StoCMgr.h>
#include <GWCA/Managers/UIMgr.h>
#include <GWCA/Packets/StoC.h>

#include <ImGuiAddons.h>
#include <Utils/SettingsRegistry.h>
#include <Utils/ToolboxUtils.h>

#include <chrono>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace {

AgeDeathsArchive::Settings settings;
AgeDeathsArchiveLogic::SendState send_state;
AgeDeathsRawChatDiagLogic::CaptureWindow capture;
GW::HookEntry send_chat_entry;
GW::HookEntry message_server_entry;
std::mutex pending_mutex;
std::vector<std::wstring> pending_encoded;
bool hooks_registered = false;
std::optional<int64_t> last_age_command_ms;
std::string last_ingested_character_key;
bool force_baseline = true;

int64_t SteadyNowMs()
{
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

void QueueEncoded(const wchar_t* encoded)
{
    if (!encoded || !*encoded) {
        return;
    }
    std::lock_guard lock(pending_mutex);
    pending_encoded.emplace_back(encoded);
}

void OnSendChat(GW::HookStatus*, GW::UI::UIMessage, void* wparam, void*)
{
    const auto packet = static_cast<GW::UI::UIPacket::kSendChatMessage*>(wparam);
    if (!(packet && packet->message && *packet->message)) {
        return;
    }
    if (GW::Chat::GetChannel(*packet->message) != GW::Chat::Channel::CHANNEL_COMMAND) {
        return;
    }
    const std::wstring_view command(packet->message + 1);
    const auto* name = AgeDeathsRawChatDiagLogic::AgeOrDeathsCommandName(command);
    if (!name) {
        return;
    }
    const auto now = SteadyNowMs();
    capture.SetEnabled(true);
    capture.ObserveCommand(command, now);
    if (std::string_view(name) == "age") {
        last_age_command_ms = now;
    }
}

void OnMessageServer(GW::HookStatus*, GW::Packet::StoC::MessageServer* pak)
{
    if (!pak || !capture.ShouldLogGlobal(SteadyNowMs())) {
        return;
    }
    if (static_cast<GW::Chat::Channel>(pak->channel) != GW::Chat::Channel::CHANNEL_GLOBAL) {
        return;
    }
    QueueEncoded(ToolboxUtils::GetMessageCore());
}

void RegisterHooks()
{
    if (hooks_registered) {
        return;
    }
    GW::UI::RegisterUIMessageCallback(
        &send_chat_entry, GW::UI::UIMessage::kSendChatMessage, OnSendChat);
    GW::StoC::RegisterPacketCallback<GW::Packet::StoC::MessageServer>(
        &message_server_entry, OnMessageServer);
    hooks_registered = true;
}

void UnregisterHooks()
{
    if (!hooks_registered) {
        return;
    }
    GW::UI::RemoveUIMessageCallback(&send_chat_entry);
    GW::StoC::RemoveCallback<GW::Packet::StoC::MessageServer>(&message_server_entry);
    hooks_registered = false;
}

bool SplitIdentity(
    const QuestProgress::SessionIdentity& identity,
    std::string& account_uuid,
    std::string& character_uuid)
{
    if (identity.kind != QuestProgress::IdentityKind::Persistent) {
        return false;
    }
    const auto slash = identity.character_key.find('/');
    if (slash == std::string::npos) {
        return false;
    }
    account_uuid = identity.account_key;
    character_uuid = identity.character_key.substr(slash + 1);
    return !account_uuid.empty() && !character_uuid.empty();
}

bool CharacterLoaded(QuestProgressExportModule& export_module)
{
    if (!export_module.archive().Health().collecting) {
        return false;
    }
    const auto snap = export_module.AcquireSnapshot();
    if (!snap || snap->loading || !snap->world_ready) {
        return false;
    }
    if (export_module.observation().MapLoadLatched()) {
        return false;
    }
    if (!GW::Map::GetIsMapLoaded()) {
        return false;
    }
    if (GW::Map::GetInstanceType() == GW::Constants::InstanceType::Loading) {
        return false;
    }
    std::string account_uuid;
    std::string character_uuid;
    return SplitIdentity(export_module.progress().identity(), account_uuid, character_uuid);
}

void IngestPending(QuestProgressExportModule& export_module)
{
    std::vector<std::wstring> lines;
    {
        std::lock_guard lock(pending_mutex);
        lines.swap(pending_encoded);
    }
    if (lines.empty()) {
        return;
    }
    std::string account_uuid;
    std::string character_uuid;
    if (!export_module.archive().Health().collecting
        || !SplitIdentity(export_module.progress().identity(), account_uuid, character_uuid)) {
        return;
    }
    if (last_ingested_character_key != export_module.progress().identity().character_key) {
        last_ingested_character_key = export_module.progress().identity().character_key;
        force_baseline = true;
    }
    const auto observed_at = QuestProgress::FormatCanonicalUtc(std::chrono::system_clock::now());
    const auto map_id_value = static_cast<uint32_t>(GW::Map::GetMapID());
    const std::optional<uint32_t> map_id =
        map_id_value != 0 ? std::optional<uint32_t>(map_id_value) : std::nullopt;
    for (const auto& encoded : lines) {
        const auto parsed = AgeDeathsChatParser::Parse(encoded.c_str());
        const auto hex = AgeDeathsRawChatDiagLogic::FormatRawWcharHex(encoded.c_str());
        const auto result = AgeDeathsArchiveLogic::IngestAgeDeathsObservation(
            export_module.archive(),
            account_uuid,
            character_uuid,
            observed_at,
            map_id,
            parsed,
            hex,
            force_baseline);
        if (result.accepted) {
            force_baseline = false;
        }
    }
}

}

void AgeDeathsArchive::Initialize()
{
    ToolboxModule::Initialize();
    SettingsRegistry::Register(this, settings);
    capture.SetEnabled(true);
    RegisterHooks();
}

void AgeDeathsArchive::Update(float)
{
    auto& export_module = QuestProgressExportModule::Instance();
    const auto now = SteadyNowMs();
    AgeDeathsArchiveLogic::SendInput input;
    input.setting_enabled = settings.enabled;
    input.character_loaded = CharacterLoaded(export_module);
    input.character_key = export_module.progress().identity().character_key;
    input.map_id = static_cast<uint32_t>(GW::Map::GetMapID());
    input.now_ms = now;
    input.age_command_recent = last_age_command_ms
        && now - *last_age_command_ms < AgeDeathsArchiveLogic::kAgeCommandRecentMs;
    const auto decision = AgeDeathsArchiveLogic::EvaluateSend(send_state, input);
    if (decision.send_age) {
        GW::Chat::SendChat('/', L"age");
        last_age_command_ms = now;
        capture.ObserveCommand(L"age", now);
    }
    if (decision.send_deaths) {
        GW::Chat::SendChat('/', L"deaths");
        capture.ObserveCommand(L"deaths", now);
    }
    IngestPending(export_module);
}

void AgeDeathsArchive::SignalTerminate()
{
    ToolboxModule::SignalTerminate();
    UnregisterHooks();
}

void AgeDeathsArchive::Terminate()
{
    UnregisterHooks();
    ToolboxModule::Terminate();
}

void AgeDeathsArchive::LoadSettings(SettingsDoc& doc, ToolboxIni* legacy)
{
    ToolboxModule::LoadSettings(doc, legacy);
    doc.GetStruct(Name(), settings);
}

void AgeDeathsArchive::SaveSettings(SettingsDoc& doc)
{
    ToolboxModule::SaveSettings(doc);
    doc.SetStruct(Name(), settings);
}

void AgeDeathsArchive::DrawSettingsInternal()
{
    ToolboxModule::DrawSettingsInternal();
    ImGui::CheckboxWithHelp(
        "Send /age and /deaths after login and map load",
        &settings.enabled,
        "Off by default. When enabled and a character is loaded, sends /age and /deaths on login "
        "and map change, at least 10 minutes apart. Replies stay visible in chat. "
        "If /age was already sent, that reply is archived and /age is not sent again. "
        "Unknown replies are stored as the raw encoded line only.");
}
