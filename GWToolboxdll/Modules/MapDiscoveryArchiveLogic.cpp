#include <Modules/MapDiscoveryArchiveLogic.h>

#include <Modules/CharacterArchiveCodec.h>
#include <Modules/CharacterArchiveStore.h>

#include <sstream>

namespace MapDiscoveryArchiveLogic {
namespace {

constexpr char kBase64Alphabet[] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

void Fnv1a64Byte(uint64_t& hash, uint8_t byte)
{
    hash ^= byte;
    hash *= 1099511628211ull;
}

void Fnv1a64U32(uint64_t& hash, uint32_t value)
{
    Fnv1a64Byte(hash, static_cast<uint8_t>(value));
    Fnv1a64Byte(hash, static_cast<uint8_t>(value >> 8));
    Fnv1a64Byte(hash, static_cast<uint8_t>(value >> 16));
    Fnv1a64Byte(hash, static_cast<uint8_t>(value >> 24));
}

std::string HexU64(uint64_t value)
{
    char buf[17];
    for (int i = 15; i >= 0; --i) {
        const auto nibble = static_cast<unsigned>(value & 0xFu);
        buf[i] = static_cast<char>(nibble < 10 ? '0' + nibble : 'a' + (nibble - 10));
        value >>= 4;
    }
    buf[16] = 0;
    return buf;
}

std::string EncodeBase64Bytes(const uint8_t* data, size_t size)
{
    std::string out;
    out.reserve(((size + 2) / 3) * 4);
    size_t i = 0;
    while (i + 3 <= size) {
        const uint32_t n = (static_cast<uint32_t>(data[i]) << 16)
            | (static_cast<uint32_t>(data[i + 1]) << 8)
            | static_cast<uint32_t>(data[i + 2]);
        out.push_back(kBase64Alphabet[(n >> 18) & 63]);
        out.push_back(kBase64Alphabet[(n >> 12) & 63]);
        out.push_back(kBase64Alphabet[(n >> 6) & 63]);
        out.push_back(kBase64Alphabet[n & 63]);
        i += 3;
    }
    if (i < size) {
        uint32_t n = static_cast<uint32_t>(data[i]) << 16;
        out.push_back(kBase64Alphabet[(n >> 18) & 63]);
        if (i + 1 < size) {
            n |= static_cast<uint32_t>(data[i + 1]) << 8;
            out.push_back(kBase64Alphabet[(n >> 12) & 63]);
            out.push_back(kBase64Alphabet[(n >> 6) & 63]);
            out.push_back('=');
        }
        else {
            out.push_back(kBase64Alphabet[(n >> 12) & 63]);
            out.push_back('=');
            out.push_back('=');
        }
    }
    return out;
}

}

bool ShouldSample(SampleState& state, const SampleInput& input)
{
    if (input.loading || !input.character_loaded || input.character_key.empty() || input.map_id == 0) {
        state.character_was_loaded = false;
        return false;
    }

    const bool character_changed = state.character_key != input.character_key;
    if (character_changed) {
        state.character_key = input.character_key;
        state.map_id.reset();
        state.last_sample_ms.reset();
        state.character_was_loaded = false;
    }

    const bool entered = !state.character_was_loaded;
    const bool map_changed = state.map_id.has_value() && *state.map_id != input.map_id;
    const bool due = !state.last_sample_ms || input.now_ms - *state.last_sample_ms >= kSampleIntervalMs;
    state.character_was_loaded = true;
    state.map_id = input.map_id;

    if (!(entered || map_changed || due)) {
        return false;
    }
    state.last_sample_ms = input.now_ms;
    return true;
}

uint32_t ExpectedDwordCount(uint32_t width, uint32_t height)
{
    if (width == 0 || height == 0 || (width & 31u) != 0) {
        return 0;
    }
    const auto words = (static_cast<uint64_t>(width) >> 5) * static_cast<uint64_t>(height);
    if (words > kMaxDwordCount) {
        return 0;
    }
    return static_cast<uint32_t>(words);
}

OwnedMapDiscoverySample CopyOwnedSample(
    uint32_t map_id,
    uint32_t width,
    uint32_t height,
    const uint32_t* bits,
    size_t dword_count,
    size_t capacity)
{
    OwnedMapDiscoverySample sample;
    sample.map_id = map_id;
    sample.width = width;
    sample.height = height;
    sample.capacity = capacity > 0xffffffffu ? 0xffffffffu : static_cast<uint32_t>(capacity);
    sample.buffer_present = bits != nullptr;
    sample.unexpected_layout = width == 0 || height == 0 || (width & 31u) != 0;
    const auto expected = ExpectedDwordCount(width, height);
    size_t copy_count = dword_count;
    if (copy_count > kMaxDwordCount) {
        copy_count = kMaxDwordCount;
        sample.truncated = true;
    }
    if (dword_count > capacity) {
        sample.truncated = true;
        if (copy_count > capacity) {
            copy_count = capacity;
        }
    }
    if (!bits) {
        sample.dword_count = 0;
        sample.truncated = sample.truncated || dword_count > 0;
        return sample;
    }
    sample.bits.assign(bits, bits + copy_count);
    sample.dword_count = static_cast<uint32_t>(sample.bits.size());
    if (expected != 0 && sample.dword_count < expected) {
        sample.truncated = true;
    }
    if (dword_count > sample.dword_count) {
        sample.truncated = true;
    }
    return sample;
}

std::string ContentHashHex(const OwnedMapDiscoverySample& sample)
{
    uint64_t hash = 14695981039346656037ull;
    Fnv1a64U32(hash, sample.width);
    Fnv1a64U32(hash, sample.height);
    Fnv1a64U32(hash, sample.dword_count);
    Fnv1a64U32(hash, sample.truncated ? 1u : 0u);
    Fnv1a64U32(hash, sample.unexpected_layout ? 1u : 0u);
    Fnv1a64U32(hash, sample.buffer_present ? 1u : 0u);
    for (const auto word : sample.bits) {
        Fnv1a64U32(hash, word);
    }
    return HexU64(hash);
}

std::string BitsBase64(const OwnedMapDiscoverySample& sample)
{
    if (sample.bits.empty()) {
        return {};
    }
    std::vector<uint8_t> bytes(sample.bits.size() * 4);
    for (size_t i = 0; i < sample.bits.size(); ++i) {
        const auto word = sample.bits[i];
        bytes[i * 4] = static_cast<uint8_t>(word);
        bytes[i * 4 + 1] = static_cast<uint8_t>(word >> 8);
        bytes[i * 4 + 2] = static_cast<uint8_t>(word >> 16);
        bytes[i * 4 + 3] = static_cast<uint8_t>(word >> 24);
    }
    return EncodeBase64Bytes(bytes.data(), bytes.size());
}

std::string BuildMapDiscoveryPayloadJson(const OwnedMapDiscoverySample& sample)
{
    std::ostringstream out;
    out << "{\"payloadVersion\":1"
        << ",\"mapId\":" << sample.map_id
        << ",\"width\":" << sample.width
        << ",\"height\":" << sample.height
        << ",\"dwordCount\":" << sample.dword_count
        << ",\"capacity\":" << sample.capacity
        << ",\"bufferPresent\":" << (sample.buffer_present ? "true" : "false")
        << ",\"truncated\":" << (sample.truncated ? "true" : "false")
        << ",\"unexpectedLayout\":" << (sample.unexpected_layout ? "true" : "false")
        << ",\"contentHash\":\"" << ContentHashHex(sample) << '"'
        << ",\"bitsBase64\":\""
        << QuestProgress::Archive::EscapeJsonString(BitsBase64(sample)) << "\"}";
    return out.str();
}

QuestProgress::Archive::ArchiveEnqueueResult IngestMapDiscoveryObservation(
    QuestProgress::Archive::CharacterArchiveService& archive,
    std::string_view account_uuid,
    std::string_view character_uuid,
    std::string_view observed_at,
    const OwnedMapDiscoverySample& sample,
    bool force_baseline)
{
    QuestProgress::Archive::ArchiveEnqueueResult result;
    if (!QuestProgress::Archive::IsSafeArchiveUuid(account_uuid)
        || !QuestProgress::Archive::IsSafeArchiveUuid(character_uuid)) {
        result.message = "invalid identity";
        return result;
    }
    const auto payload = BuildMapDiscoveryPayloadJson(sample);
    const auto* availability = sample.buffer_present && !sample.bits.empty() ? "available" : "unavailable";
    const auto* confidence = sample.truncated || sample.unexpected_layout || !sample.buffer_present
        ? "uncertain"
        : "confirmed";
    const std::optional<uint32_t> map_id =
        sample.map_id != 0 ? std::optional<uint32_t>(sample.map_id) : std::nullopt;
    return archive.EnqueueStateSnapshot(
        kFamilyMapDiscovery,
        account_uuid,
        character_uuid,
        observed_at,
        "game_snapshot",
        confidence,
        availability,
        payload,
        map_id,
        "unknown",
        force_baseline,
        ContentHashHex(sample));
}

}
