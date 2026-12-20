#include "stdafx.h"

#include <Modules/AgeDeathsRawChatDiag.h>
#include <Modules/AgeDeathsRawChatDiagLogic.h>
#include <Modules/Resources.h>

#include <GWCA/Managers/ChatMgr.h>
#include <GWCA/Managers/StoCMgr.h>
#include <GWCA/Managers/UIMgr.h>
#include <GWCA/Packets/StoC.h>

#include <ImGuiAddons.h>
#include <Utils/SettingsRegistry.h>
#include <Utils/ToolboxUtils.h>

#include <chrono>
#include <fstream>
#include <mutex>
#include <string>
#include <vector>

namespace {

AgeDeathsRawChatDiag::Settings settings;
AgeDeathsRawChatDiagLogic::CaptureWindow capture;
GW::HookEntry send_chat_entry;
GW::HookEntry message_server_entry;
std::mutex pending_mutex;
std::vector<std::string> pending_lines;
bool hooks_registered = false;

int64_t SteadyNowMs()
{
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

int64_t WallNowMs()
{
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::system_clock::now().time_since_epoch())
        .count();
}

void QueueLine(std::string line)
{
    std::lock_guard lock(pending_mutex);
    pending_lines.push_back(std::move(line));
}

void FlushPendingLines()
{
    std::vector<std::string> lines;
    {
        std::lock_guard lock(pending_mutex);
        lines.swap(pending_lines);
    }
    if (lines.empty()) {
        return;
    }
    const auto folder = Resources::GetPath(L"QuestProgress") / L"diag";
    Resources::EnsureFolderExists(Resources::GetPath(L"QuestProgress"));
    Resources::EnsureFolderExists(folder);
    std::ofstream out(folder / L"b1-age-deaths-raw-chat.log", std::ios::app);
    if (!out) {
        return;
    }
    for (const auto& line : lines) {
        out << line << '\n';
    }
}

void OnSendChat(GW::HookStatus*, GW::UI::UIMessage, void* wparam, void*)
{
    if (!settings.enabled) {
        return;
    }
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
    capture.SetEnabled(true);
    capture.ObserveCommand(command, SteadyNowMs());
    QueueLine(
        AgeDeathsRawChatDiagLogic::FormatUtcTimestampMs(WallNowMs())
        + " COMMAND " + name);
}

void OnMessageServer(GW::HookStatus*, GW::Packet::StoC::MessageServer* pak)
{
    if (!(settings.enabled && pak)) {
        return;
    }
    capture.SetEnabled(true);
    if (!capture.ShouldLogGlobal(SteadyNowMs())) {
        return;
    }
    if (static_cast<GW::Chat::Channel>(pak->channel) != GW::Chat::Channel::CHANNEL_GLOBAL) {
        return;
    }
    const auto* encoded = ToolboxUtils::GetMessageCore();
    const auto hex = AgeDeathsRawChatDiagLogic::FormatRawWcharHex(encoded);
    if (hex.empty()) {
        return;
    }
    QueueLine(
        AgeDeathsRawChatDiagLogic::FormatUtcTimestampMs(WallNowMs())
        + " CHANNEL_GLOBAL " + hex);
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

}

void AgeDeathsRawChatDiag::Initialize()
{
    ToolboxModule::Initialize();
    SettingsRegistry::Register(this, settings);
    capture.SetEnabled(settings.enabled);
    RegisterHooks();
}

void AgeDeathsRawChatDiag::Update(float)
{
    capture.SetEnabled(settings.enabled);
    FlushPendingLines();
}

void AgeDeathsRawChatDiag::SignalTerminate()
{
    ToolboxModule::SignalTerminate();
    UnregisterHooks();
    FlushPendingLines();
}

void AgeDeathsRawChatDiag::Terminate()
{
    UnregisterHooks();
    FlushPendingLines();
    ToolboxModule::Terminate();
}

void AgeDeathsRawChatDiag::LoadSettings(SettingsDoc& doc, ToolboxIni* legacy)
{
    ToolboxModule::LoadSettings(doc, legacy);
    doc.GetStruct(Name(), settings);
    capture.SetEnabled(settings.enabled);
}

void AgeDeathsRawChatDiag::SaveSettings(SettingsDoc& doc)
{
    ToolboxModule::SaveSettings(doc);
    doc.SetStruct(Name(), settings);
}

void AgeDeathsRawChatDiag::DrawSettingsInternal()
{
    ToolboxModule::DrawSettingsInternal();
    if (ImGui::CheckboxWithHelp(
            "Log raw /age and /deaths CHANNEL_GLOBAL replies", &settings.enabled,
            "Off by default. When enabled, after you type /age or /deaths, CHANNEL_GLOBAL messages "
            "are appended as raw wchar hex with a UTC timestamp to "
            "QuestProgress/diag/b1-age-deaths-raw-chat.log for 5 seconds. "
            "Does not send commands, parse values, or write the character archive.")) {
        capture.SetEnabled(settings.enabled);
    }
}
