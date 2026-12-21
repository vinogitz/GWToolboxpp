#pragma once

#include <Modules/AgeDeathsChatParser.h>
#include <Modules/CharacterArchiveService.h>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace AgeDeathsArchiveLogic {

inline constexpr int64_t kMinSendIntervalMs = 10 * 60 * 1000;
inline constexpr int64_t kAgeCommandRecentMs = 5000;
inline constexpr char kFamilyAgeDeaths[] = "age_deaths";

struct SendState {
    std::string character_key;
    std::optional<uint32_t> map_id;
    bool character_was_loaded = false;
    bool setting_was_enabled = false;
    std::optional<int64_t> last_auto_send_ms;
};

struct SendInput {
    bool setting_enabled = false;
    bool character_loaded = false;
    std::string character_key;
    uint32_t map_id = 0;
    int64_t now_ms = 0;
    bool age_command_recent = false;
};

struct SendDecision {
    bool send_age = false;
    bool send_deaths = false;
};

SendDecision EvaluateSend(SendState& state, const SendInput& input);

[[nodiscard]] const char* MessageKindName(AgeDeathsChatParser::MessageKind kind);

[[nodiscard]] std::string BuildAgeDeathsPayloadJson(
    const AgeDeathsChatParser::ParseResult& parsed,
    std::string_view raw_encoded_hex);

[[nodiscard]] std::string DedupStateContext(
    const AgeDeathsChatParser::ParseResult& parsed,
    std::string_view raw_encoded_hex);

QuestProgress::Archive::ArchiveEnqueueResult IngestAgeDeathsObservation(
    QuestProgress::Archive::CharacterArchiveService& archive,
    std::string_view account_uuid,
    std::string_view character_uuid,
    std::string_view observed_at,
    std::optional<uint32_t> map_id,
    const AgeDeathsChatParser::ParseResult& parsed,
    std::string_view raw_encoded_hex,
    bool force_baseline);

}
