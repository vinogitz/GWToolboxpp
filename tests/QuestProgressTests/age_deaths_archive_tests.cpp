#include <Modules/AgeDeathsArchiveLogic.h>
#include <Modules/AgeDeathsChatParser.h>
#include <Modules/AgeDeathsRawChatDiagLogic.h>
#include <Modules/CharacterArchiveService.h>
#include <Modules/CharacterArchiveStore.h>

#include "test_assert.h"

#include <filesystem>
#include <string>

using namespace AgeDeathsArchiveLogic;
using namespace QuestProgress::Archive;

namespace {

const char* kAcct = "aaaaaaaa-bbbb-cccc-dddd-eeeeeeeeeeee";
const char* kChar = "11111111-2222-3333-4444-555555555555";

std::filesystem::path TempRoot(const char* name)
{
    const auto root = std::filesystem::temp_directory_path() / "gwtb_age_deaths_b1" / name;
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

SendInput LoadedInput(bool enabled, const char* character, uint32_t map_id, int64_t now_ms, bool age_recent)
{
    SendInput input;
    input.setting_enabled = enabled;
    input.character_loaded = true;
    input.character_key = character;
    input.map_id = map_id;
    input.now_ms = now_ms;
    input.age_command_recent = age_recent;
    return input;
}

}

void RunAgeDeathsArchiveTests()
{
    SendState state;
    auto off = EvaluateSend(state, LoadedInput(false, "acct/char", 148, 0, false));
    Expect(!off.send_age && !off.send_deaths, "send_setting_off");
    auto armed = EvaluateSend(state, LoadedInput(true, "acct/char", 148, 100, false));
    Expect(armed.send_age && armed.send_deaths, "send_when_setting_armed");

    SendState unloaded;
    SendInput loading;
    loading.setting_enabled = true;
    loading.character_loaded = false;
    loading.character_key = "acct/char";
    loading.map_id = 148;
    auto no_char = EvaluateSend(unloaded, loading);
    Expect(!no_char.send_age && !no_char.send_deaths, "send_character_not_loaded");

    SendState entry;
    auto first = EvaluateSend(entry, LoadedInput(true, "acct/char", 148, 1000, false));
    Expect(first.send_age && first.send_deaths, "send_on_entry");

    auto stay = EvaluateSend(entry, LoadedInput(true, "acct/char", 148, 2000, false));
    Expect(!stay.send_age && !stay.send_deaths, "send_same_map_idle");

    auto early_map = EvaluateSend(entry, LoadedInput(true, "acct/char", 149, 1000 + 60 * 1000, false));
    Expect(!early_map.send_age && !early_map.send_deaths, "send_map_change_before_interval");

    auto later_map = EvaluateSend(
        entry, LoadedInput(true, "acct/char", 150, 1000 + kMinSendIntervalMs, false));
    Expect(later_map.send_age && later_map.send_deaths, "send_map_change_after_interval");

    SendState vanquish;
    auto skip_age = EvaluateSend(vanquish, LoadedInput(true, "acct/char", 148, 5000, true));
    Expect(!skip_age.send_age && skip_age.send_deaths, "send_skip_age_when_recent");

    SendState switched;
    Expect(EvaluateSend(switched, LoadedInput(true, "acct/char-a", 148, 0, false)).send_age, "send_first_character");
    auto other = EvaluateSend(switched, LoadedInput(true, "acct/char-b", 148, 1000, false));
    Expect(other.send_age && other.send_deaths, "send_character_change_resets_interval");

    const wchar_t character_line[] = {
        0x7C3, 0xEA8C, 0xCE81, 0x773A, 0x101, 0x101, 0x102, 0x103, 0x103, 0x103, 0};
    const auto parsed = AgeDeathsChatParser::Parse(character_line);
    const auto hex = AgeDeathsRawChatDiagLogic::FormatRawWcharHex(character_line);
    const auto payload = BuildAgeDeathsPayloadJson(parsed, hex);
    Expect(payload.find("\"rawEncodedHex\":\"") != std::string::npos, "codec_raw_present");
    Expect(payload.find(hex) != std::string::npos, "codec_raw_value");
    Expect(payload.find("\"kind\":\"character_playtime_days\"") != std::string::npos, "codec_kind");
    Expect(payload.find("\"hours\":1") != std::string::npos, "codec_hours");
    Expect(payload.find("\"minutes\":3") != std::string::npos, "codec_minutes");
    Expect(payload.find("\"days\":3") != std::string::npos, "codec_days");
    Expect(payload.find("\"deaths\"") == std::string::npos, "codec_omits_absent_deaths");

    const wchar_t unknown_line[] = {0x8101, 0x641E, 0xE7AD, 0xEF64, 0x1676, 0x101, 0x107, 0x102, 0x107, 0};
    const auto unknown = AgeDeathsChatParser::Parse(unknown_line);
    const auto unknown_hex = AgeDeathsRawChatDiagLogic::FormatRawWcharHex(unknown_line);
    const auto unknown_payload = BuildAgeDeathsPayloadJson(unknown, unknown_hex);
    Expect(unknown.kind == AgeDeathsChatParser::MessageKind::Unknown, "codec_unknown_kind");
    Expect(unknown_payload.find("\"kind\":\"unknown\"") != std::string::npos, "codec_unknown_kind_json");
    Expect(unknown_payload.find(unknown_hex) != std::string::npos, "codec_unknown_raw");
    Expect(unknown_payload.find("\"hours\"") == std::string::npos, "codec_unknown_raw_only");
    Expect(unknown_payload.find("\"minutes\"") == std::string::npos, "codec_unknown_no_minutes");

    CharacterArchiveService svc;
    svc.Configure(TempRoot("ingest"), MakeRealCharacterArchiveIo(FakeSha), SyncOpts());
    svc.StartCaptureSession("s1");
    svc.SetCollecting(true);

    const auto first_write = IngestAgeDeathsObservation(
        svc, kAcct, kChar, "2026-12-20T00:00:00.000Z", 148, parsed, hex, true);
    Expect(first_write.accepted, "ingest_first");

    const auto same = IngestAgeDeathsObservation(
        svc, kAcct, kChar, "2026-12-20T00:00:01.000Z", 148, parsed, hex, false);
    Expect(same.duplicate_suppressed, "ingest_unchanged_suppressed");

    const wchar_t later_line[] = {
        0x7C3, 0xEA8C, 0xCE81, 0x773A, 0x101, 0x101, 0x102, 0x107, 0x103, 0x103, 0};
    const auto later = AgeDeathsChatParser::Parse(later_line);
    const auto later_hex = AgeDeathsRawChatDiagLogic::FormatRawWcharHex(later_line);
    const auto changed = IngestAgeDeathsObservation(
        svc, kAcct, kChar, "2026-12-20T00:00:02.000Z", 148, later, later_hex, false);
    Expect(changed.accepted, "ingest_changed_values");

    const auto unknown_write = IngestAgeDeathsObservation(
        svc, kAcct, kChar, "2026-12-20T00:00:03.000Z", 148, unknown, unknown_hex, false);
    Expect(unknown_write.accepted, "ingest_unknown_raw");

    const auto bad_account = IngestAgeDeathsObservation(
        svc, "", kChar, "2026-12-20T00:00:04.000Z", 148, parsed, hex, false);
    Expect(!bad_account.accepted, "ingest_rejects_empty_account");

    const auto bad_character = IngestAgeDeathsObservation(
        svc, kAcct, "", "2026-12-20T00:00:05.000Z", 148, parsed, hex, false);
    Expect(!bad_character.accepted, "ingest_rejects_empty_character");

    const auto bad_uuid = IngestAgeDeathsObservation(
        svc, kAcct, "not-a-uuid", "2026-12-20T00:00:06.000Z", 148, parsed, hex, false);
    Expect(!bad_uuid.accepted, "ingest_rejects_invalid_character");

    svc.DrainForTests();
    const auto stream = svc.ReadCharacterStreamForTests(kAcct, kChar);
    Expect(stream.records.size() == 3, "ingest_three_records");
    if (stream.records.size() == 3) {
        Expect(stream.records[0].family == kFamilyAgeDeaths, "ingest_family");
        Expect(stream.records[0].payload_json.find(hex) != std::string::npos, "ingest_stored_raw");
        Expect(stream.records[2].payload_json.find("\"kind\":\"unknown\"") != std::string::npos,
            "ingest_stored_unknown_raw_only");
        Expect(stream.records[2].confidence == "uncertain", "ingest_unknown_uncertain");
        Expect(stream.records[0].character_uuid == kChar, "ingest_character_bound");
        Expect(stream.records[0].account_uuid == kAcct, "ingest_account_bound");
    }
}
