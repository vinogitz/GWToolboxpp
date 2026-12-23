#include "stdafx.h"

#include <Modules/MapDiscoveryArchive.h>
#include <Modules/MapDiscoveryArchiveLogic.h>
#include <Modules/QuestProgressExportModule.h>
#include <Modules/QuestProgressService.h>
#include <Modules/QuestSessionIdentity.h>

#include <GWCA/Constants/Constants.h>
#include <GWCA/Context/GameContext.h>
#include <GWCA/Context/WorldContext.h>
#include <GWCA/Managers/MapMgr.h>

#include <chrono>
#include <string>

namespace {

MapDiscoveryArchiveLogic::SampleState sample_state;
std::string last_ingested_character_key;
bool force_baseline = true;

int64_t SteadyNowMs()
{
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::steady_clock::now().time_since_epoch())
        .count();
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

bool LoadingNow(QuestProgressExportModule& export_module)
{
    if (export_module.observation().MapLoadLatched()) {
        return true;
    }
    const auto snap = export_module.AcquireSnapshot();
    if (!snap || snap->loading || !snap->world_ready) {
        return true;
    }
    if (!GW::Map::GetIsMapLoaded()) {
        return true;
    }
    return GW::Map::GetInstanceType() == GW::Constants::InstanceType::Loading;
}

}

void MapDiscoveryArchive::Initialize()
{
    ToolboxModule::Initialize();
}

void MapDiscoveryArchive::Update(float)
{
    auto& export_module = QuestProgressExportModule::Instance();
    MapDiscoveryArchiveLogic::SampleInput input;
    input.loading = LoadingNow(export_module);
    input.character_loaded = export_module.archive().Health().collecting && !input.loading;
    std::string account_uuid;
    std::string character_uuid;
    if (!SplitIdentity(export_module.progress().identity(), account_uuid, character_uuid)) {
        input.character_loaded = false;
    }
    input.character_key = export_module.progress().identity().character_key;
    input.map_id = static_cast<uint32_t>(GW::Map::GetMapID());
    input.now_ms = SteadyNowMs();
    if (!MapDiscoveryArchiveLogic::ShouldSample(sample_state, input)) {
        return;
    }

    const auto* world = GW::GetWorldContext();
    const uint32_t* bits = nullptr;
    size_t dword_count = 0;
    size_t capacity = 0;
    uint32_t width = 0;
    uint32_t height = 0;
    if (world) {
        const auto& cartographed = world->cartographed_areas;
        bits = reinterpret_cast<const uint32_t*>(cartographed.m_buffer);
        dword_count = cartographed.size();
        capacity = cartographed.capacity();
        width = world->h05B4[0];
        height = world->h05B4[1];
        if (!cartographed.valid()) {
            bits = nullptr;
        }
    }
    const auto sample = MapDiscoveryArchiveLogic::CopyOwnedSample(
        input.map_id, width, height, bits, dword_count, capacity);
    if (last_ingested_character_key != input.character_key) {
        last_ingested_character_key = input.character_key;
        force_baseline = true;
    }
    const auto observed_at = QuestProgress::FormatCanonicalUtc(std::chrono::system_clock::now());
    const auto result = MapDiscoveryArchiveLogic::IngestMapDiscoveryObservation(
        export_module.archive(),
        account_uuid,
        character_uuid,
        observed_at,
        sample,
        force_baseline);
    if (result.accepted) {
        force_baseline = false;
    }
}

void MapDiscoveryArchive::SignalTerminate()
{
    ToolboxModule::SignalTerminate();
}

void MapDiscoveryArchive::Terminate()
{
    ToolboxModule::Terminate();
}
