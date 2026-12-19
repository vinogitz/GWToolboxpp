#include <Modules/AgeDeathsRawChatDiagLogic.h>

#include <cstdint>
#include <cstdio>
#include <ctime>

namespace AgeDeathsRawChatDiagLogic {
namespace {

wchar_t AsciiLower(wchar_t ch)
{
    if (ch >= L'A' && ch <= L'Z') {
        return static_cast<wchar_t>(ch - L'A' + L'a');
    }
    return ch;
}

std::wstring_view TrimAsciiSpace(std::wstring_view text)
{
    while (!text.empty() && (text.front() == L' ' || text.front() == L'\t')) {
        text.remove_prefix(1);
    }
    while (!text.empty() && (text.back() == L' ' || text.back() == L'\t')) {
        text.remove_suffix(1);
    }
    return text;
}

bool EqualsAsciiIgnoreCase(std::wstring_view text, std::wstring_view expected)
{
    if (text.size() != expected.size()) {
        return false;
    }
    for (size_t i = 0; i < text.size(); ++i) {
        if (AsciiLower(text[i]) != expected[i]) {
            return false;
        }
    }
    return true;
}

}

std::wstring_view NormalizedCommand(std::wstring_view command_text)
{
    auto text = TrimAsciiSpace(command_text);
    if (!text.empty() && text.front() == L'/') {
        text.remove_prefix(1);
        text = TrimAsciiSpace(text);
    }
    return text;
}

bool IsAgeOrDeathsCommand(std::wstring_view command_text)
{
    return AgeOrDeathsCommandName(command_text) != nullptr;
}

const char* AgeOrDeathsCommandName(std::wstring_view command_text)
{
    const auto text = NormalizedCommand(command_text);
    if (EqualsAsciiIgnoreCase(text, L"age")) {
        return "age";
    }
    if (EqualsAsciiIgnoreCase(text, L"deaths")) {
        return "deaths";
    }
    return nullptr;
}

std::string FormatRawWcharHex(const wchar_t* encoded)
{
    if (!encoded || !*encoded) {
        return {};
    }
    std::string out;
    for (const wchar_t* cursor = encoded; *cursor; ++cursor) {
        char buf[16];
        const auto n = std::snprintf(
            buf, sizeof(buf), "%s0x%X", out.empty() ? "" : " ",
            static_cast<unsigned>(static_cast<uint16_t>(*cursor)));
        if (n > 0) {
            out.append(buf, static_cast<size_t>(n));
        }
    }
    return out;
}

std::string FormatUtcTimestampMs(int64_t unix_ms)
{
    if (unix_ms < 0) {
        return {};
    }
    const auto sec = static_cast<std::time_t>(unix_ms / 1000);
    const auto millis = static_cast<int>(unix_ms % 1000);
    std::tm tm{};
#if defined(_WIN32)
    if (gmtime_s(&tm, &sec) != 0) {
        return {};
    }
#else
    if (!gmtime_r(&sec, &tm)) {
        return {};
    }
#endif
    char buf[32];
    std::snprintf(
        buf, sizeof(buf),
        "%04d-%02d-%02dT%02d:%02d:%02d.%03dZ",
        tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday,
        tm.tm_hour, tm.tm_min, tm.tm_sec, millis);
    return buf;
}

void CaptureWindow::SetEnabled(bool value)
{
    enabled = value;
    if (!enabled) {
        until_ms = 0;
    }
}

void CaptureWindow::ObserveCommand(std::wstring_view command_text, int64_t now_ms)
{
    if (!enabled || !IsAgeOrDeathsCommand(command_text)) {
        return;
    }
    until_ms = now_ms + kCaptureWindowMs;
}

bool CaptureWindow::ShouldLogGlobal(int64_t now_ms) const
{
    return enabled && until_ms > 0 && now_ms <= until_ms;
}

}
