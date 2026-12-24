#pragma once

#include <Modules/CharacterArchiveService.h>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace MapDiscoveryArchiveLogic {

inline constexpr int64_t kSampleIntervalMs = 60 * 1000;
inline constexpr size_t kMaxDwordCount = 65536;
inline constexpr char kFamilyMapDiscovery[] = "map_discovery";

struct SampleState {
    std::string character_key;
    std::optional<uint32_t> map_id;
    bool character_was_loaded = false;
    std::optional<int64_t> last_sample_ms;
};

struct SampleInput {
    bool character_loaded = false;
    bool loading = false;
    std::string character_key;
    uint32_t map_id = 0;
    int64_t now_ms = 0;
};

struct OwnedMapDiscoverySample {
    uint32_t map_id = 0;
    uint32_t width = 0;
    uint32_t height = 0;
    uint32_t dword_count = 0;
    uint32_t capacity = 0;
    bool buffer_present = false;
    bool truncated = false;
    bool unexpected_layout = false;
    std::vector<uint32_t> bits;
};

[[nodiscard]] bool ShouldSample(SampleState& state, const SampleInput& input);

[[nodiscard]] uint32_t ExpectedDwordCount(uint32_t width, uint32_t height);

[[nodiscard]] OwnedMapDiscoverySample CopyOwnedSample(
    uint32_t map_id,
    uint32_t width,
    uint32_t height,
    const uint32_t* bits,
    size_t dword_count,
    size_t capacity);

[[nodiscard]] std::string ContentHashHex(const OwnedMapDiscoverySample& sample);

[[nodiscard]] std::string BitsBase64(const OwnedMapDiscoverySample& sample);

[[nodiscard]] std::string BuildMapDiscoveryPayloadJson(const OwnedMapDiscoverySample& sample);

QuestProgress::Archive::ArchiveEnqueueResult IngestMapDiscoveryObservation(
    QuestProgress::Archive::CharacterArchiveService& archive,
    std::string_view account_uuid,
    std::string_view character_uuid,
    std::string_view observed_at,
    const OwnedMapDiscoverySample& sample,
    bool force_baseline);

}
