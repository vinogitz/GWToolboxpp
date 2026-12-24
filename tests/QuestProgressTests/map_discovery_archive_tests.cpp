#include <Modules/CharacterArchiveService.h>
#include <Modules/CharacterArchiveStore.h>
#include <Modules/MapDiscoveryArchiveLogic.h>

#include "test_assert.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

using namespace MapDiscoveryArchiveLogic;
using namespace QuestProgress::Archive;

namespace {

const char* kAcct = "aaaaaaaa-bbbb-cccc-dddd-eeeeeeeeeeee";
const char* kChar = "11111111-2222-3333-4444-555555555555";

std::filesystem::path TempRoot(const char* name)
{
    const auto root = std::filesystem::temp_directory_path() / "gwtb_map_discovery_b2" / name;
    std::error_code ec;
    std::filesystem::remove_all(root, ec);
    std::filesystem::create_directories(root, ec);
    return root;
}

std::string FakeSha(std::string_view bytes)
{
    return "h" + std::to_string(bytes.size());
}

CharacterArchiveServiceOptions SyncOpts()
{
    CharacterArchiveServiceOptions options;
    options.sync_writer = true;
    return options;
}

SampleInput Loaded(const char* character, uint32_t map_id, int64_t now_ms)
{
    SampleInput input;
    input.character_loaded = true;
    input.loading = false;
    input.character_key = character;
    input.map_id = map_id;
    input.now_ms = now_ms;
    return input;
}

}

void RunMapDiscoveryArchiveTests()
{
    SampleState idle;
    SampleInput loading = Loaded("acct/char", 148, 0);
    loading.loading = true;
    Expect(!ShouldSample(idle, loading), "sample_skip_loading");

    SampleState unloaded;
    SampleInput not_loaded = Loaded("acct/char", 148, 0);
    not_loaded.character_loaded = false;
    Expect(!ShouldSample(unloaded, not_loaded), "sample_skip_unloaded");

    SampleState cadence;
    Expect(ShouldSample(cadence, Loaded("acct/char", 148, 1000)), "sample_on_entry");
    Expect(!ShouldSample(cadence, Loaded("acct/char", 148, 2000)), "sample_idle_under_minute");
    Expect(ShouldSample(cadence, Loaded("acct/char", 149, 3000)), "sample_on_map_change");
    Expect(!ShouldSample(cadence, Loaded("acct/char", 149, 4000)), "sample_same_map_idle");
    Expect(ShouldSample(cadence, Loaded("acct/char", 149, 3000 + kSampleIntervalMs)), "sample_after_minute");

    Expect(ExpectedDwordCount(64, 2) == 4, "layout_expected_dwords");
    Expect(ExpectedDwordCount(60, 2) == 0, "layout_width_not_multiple_of_32");

    const uint32_t bits[] = {0x1u, 0x2u, 0x3u, 0x4u};
    const auto full = CopyOwnedSample(148, 64, 2, bits, 4, 4);
    Expect(!full.truncated && !full.unexpected_layout && full.dword_count == 4, "copy_full");
    const auto payload = BuildMapDiscoveryPayloadJson(full);
    Expect(payload.find("\"payloadVersion\":1") != std::string::npos, "codec_version");
    Expect(payload.find("\"mapId\":148") != std::string::npos, "codec_map");
    Expect(payload.find("\"width\":64") != std::string::npos, "codec_width");
    Expect(payload.find("\"height\":2") != std::string::npos, "codec_height");
    Expect(payload.find("\"bitsBase64\":\"") != std::string::npos, "codec_base64_present");
    Expect(payload.find(BitsBase64(full)) != std::string::npos, "codec_base64_value");
    Expect(payload.find(ContentHashHex(full)) != std::string::npos, "codec_hash");
    Expect(!BitsBase64(full).empty(), "codec_base64_nonempty");

    const auto empty = CopyOwnedSample(148, 64, 2, nullptr, 0, 0);
    Expect(!empty.buffer_present && empty.bits.empty(), "copy_empty");
    const auto empty_payload = BuildMapDiscoveryPayloadJson(empty);
    Expect(empty_payload.find("\"bufferPresent\":false") != std::string::npos, "codec_empty_flag");
    Expect(empty_payload.find("\"bitsBase64\":\"\"") != std::string::npos, "codec_empty_raw");

    const auto truncated = CopyOwnedSample(148, 64, 2, bits, 2, 2);
    Expect(truncated.truncated && truncated.dword_count == 2, "copy_truncated");
    Expect(BuildMapDiscoveryPayloadJson(truncated).find("\"truncated\":true") != std::string::npos,
        "codec_truncated_flag");

    std::vector<uint32_t> large(ExpectedDwordCount(256, 384), 0xA5A5A5A5u);
    const auto large_sample = CopyOwnedSample(148, 256, 384, large.data(), large.size(), large.size());
    Expect(!large_sample.truncated && large_sample.dword_count == large.size(), "copy_large");
    Expect(BitsBase64(large_sample).size() > 1000, "codec_large_base64");

    CharacterArchiveService svc;
    svc.Configure(TempRoot("ingest"), MakeRealCharacterArchiveIo(FakeSha), SyncOpts());
    svc.StartCaptureSession("s1");
    svc.SetCollecting(true);

    const auto first = IngestMapDiscoveryObservation(
        svc, kAcct, kChar, "2026-12-23T00:00:00.000Z", full, true);
    Expect(first.accepted, "ingest_first");
    const auto same = IngestMapDiscoveryObservation(
        svc, kAcct, kChar, "2026-12-23T00:00:01.000Z", full, false);
    Expect(same.duplicate_suppressed, "ingest_same_bits_same_map_suppressed");
    Expect(svc.LastStateCacheSizeForTests() == 1, "cache_one_after_same_bits");

    uint32_t changed_bits[] = {0x1u, 0x2u, 0x3u, 0x5u};
    const auto changed = CopyOwnedSample(148, 64, 2, changed_bits, 4, 4);
    const auto changed_write = IngestMapDiscoveryObservation(
        svc, kAcct, kChar, "2026-12-23T00:00:02.000Z", changed, false);
    Expect(changed_write.accepted, "ingest_changed_bits");

    uint32_t third_bits[] = {0x1u, 0x2u, 0x3u, 0x6u};
    const auto third = CopyOwnedSample(148, 64, 2, third_bits, 4, 4);
    const auto third_write = IngestMapDiscoveryObservation(
        svc, kAcct, kChar, "2026-12-23T00:00:02.500Z", third, false);
    Expect(third_write.accepted, "ingest_third_bits");
    Expect(svc.LastStateCacheSizeForTests() == 1, "cache_one_after_distinct_bits");

    const auto other_map = CopyOwnedSample(149, 64, 2, third_bits, 4, 4);
    const auto map_write = IngestMapDiscoveryObservation(
        svc, kAcct, kChar, "2026-12-23T00:00:03.000Z", other_map, false);
    Expect(map_write.accepted, "ingest_same_bits_other_map_writes");
    Expect(svc.LastStateCacheSizeForTests() == 1, "cache_one_after_map_change");

    Expect(!IngestMapDiscoveryObservation(
                svc, "", kChar, "2026-12-23T00:00:04.000Z", full, false)
                .accepted,
        "ingest_rejects_empty_account");
    Expect(!IngestMapDiscoveryObservation(
                svc, kAcct, "", "2026-12-23T00:00:05.000Z", full, false)
                .accepted,
        "ingest_rejects_empty_character");
    Expect(!IngestMapDiscoveryObservation(
                svc, kAcct, "not-a-uuid", "2026-12-23T00:00:06.000Z", full, false)
                .accepted,
        "ingest_rejects_invalid_character");

    const auto empty_write = IngestMapDiscoveryObservation(
        svc, kAcct, kChar, "2026-12-23T00:00:07.000Z", empty, false);
    Expect(empty_write.accepted, "ingest_empty_raw");
    const auto truncated_write = IngestMapDiscoveryObservation(
        svc, kAcct, kChar, "2026-12-23T00:00:08.000Z", truncated, false);
    Expect(truncated_write.accepted, "ingest_truncated_raw");

    svc.DrainForTests();
    const auto stream = svc.ReadCharacterStreamForTests(kAcct, kChar);
    Expect(stream.records.size() == 6, "ingest_six_records");
    if (stream.records.size() == 6) {
        Expect(stream.records[0].family == kFamilyMapDiscovery, "ingest_family");
        Expect(stream.records[0].continent == "unknown", "ingest_continent_unknown");
        Expect(stream.records[0].payload_json.find("bitsBase64") != std::string::npos, "ingest_raw_kept");
        Expect(stream.records[0].payload_json.find("contentHash") != std::string::npos, "ingest_hash_kept");
        Expect(stream.records[4].availability == "unavailable", "ingest_empty_unavailable");
        Expect(stream.records[5].payload_json.find("\"truncated\":true") != std::string::npos,
            "ingest_truncated_kept");
        Expect(stream.records[0].account_uuid == kAcct && stream.records[0].character_uuid == kChar,
            "ingest_identity_bound");
    }
}
