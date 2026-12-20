#include <Modules/AgeDeathsChatParser.h>

#include "test_assert.h"

namespace {

bool UnknownOnlyRaw(const AgeDeathsChatParser::ParseResult& parsed, const wchar_t* encoded)
{
    return parsed.kind == AgeDeathsChatParser::MessageKind::Unknown
        && parsed.raw == encoded
        && !parsed.hours
        && !parsed.minutes
        && !parsed.days
        && !parsed.months
        && !parsed.deaths
        && !parsed.experience_since_death;
}

}

void RunAgeDeathsChatParserTests()
{
    using namespace AgeDeathsChatParser;

    const wchar_t character_1h_3m_3d[] = {
        0x7C3, 0xEA8C, 0xCE81, 0x773A, 0x101, 0x101, 0x102, 0x103, 0x103, 0x103, 0};
    const auto character = Parse(character_1h_3m_3d);
    Expect(character.kind == MessageKind::CharacterPlaytimeDays, "character_days_kind");
    Expect(character.raw == character_1h_3m_3d, "character_days_raw");
    Expect(character.hours == 1 && character.minutes == 3 && character.days == 3, "character_days_values");

    const wchar_t character_1h_7m_3d[] = {
        0x7C3, 0xEA8C, 0xCE81, 0x773A, 0x101, 0x101, 0x102, 0x107, 0x103, 0x103, 0};
    const auto character_later = Parse(character_1h_7m_3d);
    Expect(character_later.kind == MessageKind::CharacterPlaytimeDays, "character_days_later_kind");
    Expect(character_later.hours == 1 && character_later.minutes == 7 && character_later.days == 3,
        "character_days_later_values");

    const wchar_t outside[] = {
        0x8102, 0x3E4E, 0xE26A, 0xCE9A, 0x7899, 0x101, 0x100, 0x102, 0x12E, 0};
    const auto outside_parsed = Parse(outside);
    Expect(outside_parsed.kind == MessageKind::PlayedOutsideOutposts, "outside_kind");
    Expect(outside_parsed.hours == 0 && outside_parsed.minutes == 46, "outside_values");

    const wchar_t reforged[] = {
        0x8102, 0x3E4F, 0xB81B, 0xD554, 0x5601, 0x101, 0x100, 0x102, 0x12E, 0};
    const auto reforged_parsed = Parse(reforged);
    Expect(reforged_parsed.kind == MessageKind::PlayedInReforgedMode, "reforged_kind");
    Expect(reforged_parsed.hours == 0 && reforged_parsed.minutes == 46, "reforged_values");

    const wchar_t account_8m[] = {
        0x7C6, 0xC821, 0xAD2C, 0x6FCA, 0x101, 0x3CC, 0x102, 0x108, 0x103, 0x120, 0};
    const auto account = Parse(account_8m);
    Expect(account.kind == MessageKind::AccountPlaytimeMonths, "account_months_kind");
    Expect(account.hours == 716 && account.minutes == 8 && account.months == 32, "account_months_values");

    const wchar_t account_12m[] = {
        0x7C6, 0xC821, 0xAD2C, 0x6FCA, 0x101, 0x3CC, 0x102, 0x10C, 0x103, 0x120, 0};
    const auto account_later = Parse(account_12m);
    Expect(account_later.minutes == 12 && account_later.months == 32, "account_months_later_values");

    const wchar_t map_0m[] = {0x8101, 0x641F, 0x86C3, 0xE149, 0x53E8, 0x101, 0x100, 0};
    const auto map_zero = Parse(map_0m);
    Expect(map_zero.kind == MessageKind::MapPlaytimeMinutes, "map_minutes_kind");
    Expect(map_zero.minutes == 0, "map_minutes_zero");

    const wchar_t map_5m[] = {0x8101, 0x641F, 0x86C3, 0xE149, 0x53E8, 0x101, 0x105, 0};
    const auto map_five = Parse(map_5m);
    Expect(map_five.minutes == 5, "map_minutes_five");

    const wchar_t deaths[] = {0x7D2, 0xBDE7, 0xD6C0, 0x1EAF, 0x101, 0x100, 0x102, 0x4A0, 0};
    const auto deaths_parsed = Parse(deaths);
    Expect(deaths_parsed.kind == MessageKind::DeathsAndExperience, "deaths_kind");
    Expect(deaths_parsed.deaths == 0 && deaths_parsed.experience_since_death == 928, "deaths_values");

    const wchar_t map_hours[] = {
        0x8101, 0x641E, 0xE7AD, 0xEF64, 0x1676, 0x101, 0x107, 0x102, 0x107, 0};
    Expect(UnknownOnlyRaw(Parse(map_hours), map_hours), "unknown_map_hours");

    const wchar_t character_months[] = {
        0x7C3, 0xEA8C, 0xCE81, 0x773A, 0x101, 0x101, 0x102, 0x103, 0x103, 0x103, 0x104, 0x101, 0};
    Expect(UnknownOnlyRaw(Parse(character_months), character_months), "unknown_character_extra_slot");

    const wchar_t deaths_nonzero_truncated[] = {0x7D2, 0xBDE7, 0xD6C0, 0x1EAF, 0x101, 0x101, 0};
    Expect(UnknownOnlyRaw(Parse(deaths_nonzero_truncated), deaths_nonzero_truncated),
        "unknown_deaths_truncated");

    const wchar_t wrong_slot[] = {
        0x7C3, 0xEA8C, 0xCE81, 0x773A, 0x102, 0x101, 0x102, 0x103, 0x103, 0x103, 0};
    Expect(UnknownOnlyRaw(Parse(wrong_slot), wrong_slot), "unknown_wrong_slot_marker");

    const wchar_t low_value[] = {
        0x8101, 0x641F, 0x86C3, 0xE149, 0x53E8, 0x101, 0x99, 0};
    Expect(UnknownOnlyRaw(Parse(low_value), low_value), "unknown_value_below_base");

    const wchar_t unrelated[] = {0x8101, 0x7B91, 0xC686, 0xE490, 0x6922, 0x101, 0x100, 0};
    Expect(UnknownOnlyRaw(Parse(unrelated), unrelated), "unknown_unrelated_template");

    Expect(UnknownOnlyRaw(Parse(nullptr), L""), "unknown_null");
    Expect(UnknownOnlyRaw(Parse(L""), L""), "unknown_empty");
}
