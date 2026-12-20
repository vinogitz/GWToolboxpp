#include <Modules/AgeDeathsChatParser.h>

#include <cwchar>
#include <iterator>

namespace AgeDeathsChatParser {
namespace {

constexpr wchar_t kSlot1 = 0x101;
constexpr wchar_t kSlot2 = 0x102;
constexpr wchar_t kSlot3 = 0x103;
constexpr wchar_t kValueBase = 0x100;

constexpr wchar_t kCharacterPlaytimeDays[] = {0x7C3, 0xEA8C, 0xCE81, 0x773A};
constexpr wchar_t kPlayedOutsideOutposts[] = {0x8102, 0x3E4E, 0xE26A, 0xCE9A, 0x7899};
constexpr wchar_t kPlayedInReforgedMode[] = {0x8102, 0x3E4F, 0xB81B, 0xD554, 0x5601};
constexpr wchar_t kAccountPlaytimeMonths[] = {0x7C6, 0xC821, 0xAD2C, 0x6FCA};
constexpr wchar_t kMapPlaytimeMinutes[] = {0x8101, 0x641F, 0x86C3, 0xE149, 0x53E8};
constexpr wchar_t kDeathsAndExperience[] = {0x7D2, 0xBDE7, 0xD6C0, 0x1EAF};

std::wstring CopyRaw(const wchar_t* encoded)
{
    return encoded ? std::wstring(encoded) : std::wstring();
}

ParseResult Unknown(const wchar_t* encoded)
{
    ParseResult result;
    result.raw = CopyRaw(encoded);
    return result;
}

bool MatchTemplate(const wchar_t* encoded, const wchar_t* words, size_t count)
{
    if (!encoded) {
        return false;
    }
    for (size_t i = 0; i < count; ++i) {
        if (encoded[i] != words[i]) {
            return false;
        }
    }
    return true;
}

bool ReadSlot(const wchar_t*& cursor, wchar_t marker, uint32_t& value)
{
    if (!cursor || *cursor != marker) {
        return false;
    }
    ++cursor;
    if (!*cursor || *cursor < kValueBase || (*cursor & 0x8000)) {
        return false;
    }
    value = static_cast<uint32_t>(*cursor - kValueBase);
    ++cursor;
    return true;
}

bool AtEnd(const wchar_t* cursor)
{
    return cursor && !*cursor;
}

}

ParseResult Parse(const wchar_t* encoded)
{
    if (!encoded || !*encoded) {
        return Unknown(encoded);
    }

    if (MatchTemplate(encoded, kCharacterPlaytimeDays, std::size(kCharacterPlaytimeDays))) {
        const wchar_t* cursor = encoded + std::size(kCharacterPlaytimeDays);
        uint32_t hours = 0;
        uint32_t minutes = 0;
        uint32_t days = 0;
        if (!ReadSlot(cursor, kSlot1, hours) || !ReadSlot(cursor, kSlot2, minutes)
            || !ReadSlot(cursor, kSlot3, days) || !AtEnd(cursor)) {
            return Unknown(encoded);
        }
        auto result = Unknown(encoded);
        result.kind = MessageKind::CharacterPlaytimeDays;
        result.hours = hours;
        result.minutes = minutes;
        result.days = days;
        return result;
    }

    if (MatchTemplate(encoded, kPlayedOutsideOutposts, std::size(kPlayedOutsideOutposts))) {
        const wchar_t* cursor = encoded + std::size(kPlayedOutsideOutposts);
        uint32_t hours = 0;
        uint32_t minutes = 0;
        if (!ReadSlot(cursor, kSlot1, hours) || !ReadSlot(cursor, kSlot2, minutes) || !AtEnd(cursor)) {
            return Unknown(encoded);
        }
        auto result = Unknown(encoded);
        result.kind = MessageKind::PlayedOutsideOutposts;
        result.hours = hours;
        result.minutes = minutes;
        return result;
    }

    if (MatchTemplate(encoded, kPlayedInReforgedMode, std::size(kPlayedInReforgedMode))) {
        const wchar_t* cursor = encoded + std::size(kPlayedInReforgedMode);
        uint32_t hours = 0;
        uint32_t minutes = 0;
        if (!ReadSlot(cursor, kSlot1, hours) || !ReadSlot(cursor, kSlot2, minutes) || !AtEnd(cursor)) {
            return Unknown(encoded);
        }
        auto result = Unknown(encoded);
        result.kind = MessageKind::PlayedInReforgedMode;
        result.hours = hours;
        result.minutes = minutes;
        return result;
    }

    if (MatchTemplate(encoded, kAccountPlaytimeMonths, std::size(kAccountPlaytimeMonths))) {
        const wchar_t* cursor = encoded + std::size(kAccountPlaytimeMonths);
        uint32_t hours = 0;
        uint32_t minutes = 0;
        uint32_t months = 0;
        if (!ReadSlot(cursor, kSlot1, hours) || !ReadSlot(cursor, kSlot2, minutes)
            || !ReadSlot(cursor, kSlot3, months) || !AtEnd(cursor)) {
            return Unknown(encoded);
        }
        auto result = Unknown(encoded);
        result.kind = MessageKind::AccountPlaytimeMonths;
        result.hours = hours;
        result.minutes = minutes;
        result.months = months;
        return result;
    }

    if (MatchTemplate(encoded, kMapPlaytimeMinutes, std::size(kMapPlaytimeMinutes))) {
        const wchar_t* cursor = encoded + std::size(kMapPlaytimeMinutes);
        uint32_t minutes = 0;
        if (!ReadSlot(cursor, kSlot1, minutes) || !AtEnd(cursor)) {
            return Unknown(encoded);
        }
        auto result = Unknown(encoded);
        result.kind = MessageKind::MapPlaytimeMinutes;
        result.minutes = minutes;
        return result;
    }

    if (MatchTemplate(encoded, kDeathsAndExperience, std::size(kDeathsAndExperience))) {
        const wchar_t* cursor = encoded + std::size(kDeathsAndExperience);
        uint32_t deaths = 0;
        uint32_t experience = 0;
        if (!ReadSlot(cursor, kSlot1, deaths) || !ReadSlot(cursor, kSlot2, experience) || !AtEnd(cursor)) {
            return Unknown(encoded);
        }
        auto result = Unknown(encoded);
        result.kind = MessageKind::DeathsAndExperience;
        result.deaths = deaths;
        result.experience_since_death = experience;
        return result;
    }

    return Unknown(encoded);
}

}
