#include <Modules/AgeDeathsArchiveLogic.h>

#include <Modules/CharacterArchiveCodec.h>
#include <Modules/CharacterArchiveStore.h>

#include <sstream>

namespace AgeDeathsArchiveLogic {
namespace {

void AppendOptionalUint(std::ostringstream& out, const char* key, const std::optional<uint32_t>& value, bool& first)
{
    if (!value) {
        return;
    }
    if (!first) {
        out << ',';
    }
    first = false;
    out << '"' << key << "\":" << *value;
}

}

SendDecision EvaluateSend(SendState& state, const SendInput& input)
{
    SendDecision decision;
    if (!input.character_loaded || input.character_key.empty() || input.map_id == 0) {
        state.character_was_loaded = false;
        return decision;
    }

    const bool character_changed = state.character_key != input.character_key;
    if (character_changed) {
        state.character_key = input.character_key;
        state.map_id.reset();
        state.last_auto_send_ms.reset();
        state.character_was_loaded = false;
    }

    const bool entered = !state.character_was_loaded;
    const bool map_changed = state.map_id.has_value() && *state.map_id != input.map_id;
    const bool setting_armed = input.setting_enabled && !state.setting_was_enabled;
    state.character_was_loaded = true;
    state.setting_was_enabled = input.setting_enabled;
    state.map_id = input.map_id;

    if (!input.setting_enabled || !(entered || map_changed || setting_armed)) {
        return decision;
    }

    if (state.last_auto_send_ms && input.now_ms - *state.last_auto_send_ms < kMinSendIntervalMs) {
        return decision;
    }

    decision.send_age = !input.age_command_recent;
    decision.send_deaths = true;
    if (decision.send_age || decision.send_deaths) {
        state.last_auto_send_ms = input.now_ms;
    }
    return decision;
}

const char* MessageKindName(AgeDeathsChatParser::MessageKind kind)
{
    switch (kind) {
        case AgeDeathsChatParser::MessageKind::Unknown:
            return "unknown";
        case AgeDeathsChatParser::MessageKind::CharacterPlaytimeDays:
            return "character_playtime_days";
        case AgeDeathsChatParser::MessageKind::PlayedOutsideOutposts:
            return "played_outside_outposts";
        case AgeDeathsChatParser::MessageKind::PlayedInReforgedMode:
            return "played_in_reforged_mode";
        case AgeDeathsChatParser::MessageKind::AccountPlaytimeMonths:
            return "account_playtime_months";
        case AgeDeathsChatParser::MessageKind::MapPlaytimeMinutes:
            return "map_playtime_minutes";
        case AgeDeathsChatParser::MessageKind::DeathsAndExperience:
            return "deaths_and_experience";
    }
    return "unknown";
}

std::string BuildAgeDeathsPayloadJson(
    const AgeDeathsChatParser::ParseResult& parsed,
    std::string_view raw_encoded_hex)
{
    std::ostringstream out;
    out << "{\"payloadVersion\":1,\"kind\":\""
        << QuestProgress::Archive::EscapeJsonString(MessageKindName(parsed.kind))
        << "\",\"rawEncodedHex\":\""
        << QuestProgress::Archive::EscapeJsonString(raw_encoded_hex) << '"';
    bool first = false;
    AppendOptionalUint(out, "hours", parsed.hours, first);
    AppendOptionalUint(out, "minutes", parsed.minutes, first);
    AppendOptionalUint(out, "days", parsed.days, first);
    AppendOptionalUint(out, "months", parsed.months, first);
    AppendOptionalUint(out, "deaths", parsed.deaths, first);
    AppendOptionalUint(out, "experienceSinceDeath", parsed.experience_since_death, first);
    out << '}';
    return out.str();
}

std::string DedupStateContext(
    const AgeDeathsChatParser::ParseResult& parsed,
    std::string_view raw_encoded_hex)
{
    if (parsed.kind == AgeDeathsChatParser::MessageKind::Unknown) {
        return std::string("unknown|") + std::string(raw_encoded_hex);
    }
    return MessageKindName(parsed.kind);
}

QuestProgress::Archive::ArchiveEnqueueResult IngestAgeDeathsObservation(
    QuestProgress::Archive::CharacterArchiveService& archive,
    std::string_view account_uuid,
    std::string_view character_uuid,
    std::string_view observed_at,
    std::optional<uint32_t> map_id,
    const AgeDeathsChatParser::ParseResult& parsed,
    std::string_view raw_encoded_hex,
    bool force_baseline)
{
    QuestProgress::Archive::ArchiveEnqueueResult result;
    if (!QuestProgress::Archive::IsSafeArchiveUuid(account_uuid)
        || !QuestProgress::Archive::IsSafeArchiveUuid(character_uuid)) {
        result.message = "invalid identity";
        return result;
    }
    if (raw_encoded_hex.empty()) {
        result.message = "empty raw line";
        return result;
    }
    const auto payload = BuildAgeDeathsPayloadJson(parsed, raw_encoded_hex);
    const auto* confidence =
        parsed.kind == AgeDeathsChatParser::MessageKind::Unknown ? "uncertain" : "confirmed";
    return archive.EnqueueStateSnapshot(
        kFamilyAgeDeaths,
        account_uuid,
        character_uuid,
        observed_at,
        "game_event",
        confidence,
        "available",
        payload,
        map_id,
        "unknown",
        force_baseline,
        DedupStateContext(parsed, raw_encoded_hex));
}

}
