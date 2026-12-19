#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace AgeDeathsRawChatDiagLogic {

inline constexpr int64_t kCaptureWindowMs = 5000;

bool IsAgeOrDeathsCommand(std::wstring_view command_text);

const char* AgeOrDeathsCommandName(std::wstring_view command_text);

std::string FormatRawWcharHex(const wchar_t* encoded);

std::string FormatUtcTimestampMs(int64_t unix_ms);

struct CaptureWindow {
    bool enabled = false;
    int64_t until_ms = 0;

    void SetEnabled(bool value);
    void ObserveCommand(std::wstring_view command_text, int64_t now_ms);
    [[nodiscard]] bool ShouldLogGlobal(int64_t now_ms) const;
};

}
