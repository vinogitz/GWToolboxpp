#pragma once

#include <cstdint>
#include <optional>
#include <string>

namespace AgeDeathsChatParser {

enum class MessageKind : uint8_t {
    Unknown = 0,
    CharacterPlaytimeDays,
    PlayedOutsideOutposts,
    PlayedInReforgedMode,
    AccountPlaytimeMonths,
    MapPlaytimeMinutes,
    DeathsAndExperience,
};

struct ParseResult {
    MessageKind kind = MessageKind::Unknown;
    std::wstring raw;
    std::optional<uint32_t> hours;
    std::optional<uint32_t> minutes;
    std::optional<uint32_t> days;
    std::optional<uint32_t> months;
    std::optional<uint32_t> deaths;
    std::optional<uint32_t> experience_since_death;
};

ParseResult Parse(const wchar_t* encoded);

}
