#include <Modules/AgeDeathsRawChatDiagLogic.h>

#include "test_assert.h"

#include <string>

void RunAgeDeathsRawChatDiagTests()
{
    using namespace AgeDeathsRawChatDiagLogic;

    Expect(IsAgeOrDeathsCommand(L"age"), "age_command");
    Expect(IsAgeOrDeathsCommand(L"AGE"), "age_command_case");
    Expect(IsAgeOrDeathsCommand(L"/deaths"), "deaths_command_slash");
    Expect(IsAgeOrDeathsCommand(L" Deaths "), "deaths_command_trim");
    Expect(!IsAgeOrDeathsCommand(L"age2"), "age2_not_matched");
    Expect(!IsAgeOrDeathsCommand(L"deathsfoo"), "deaths_prefix_not_matched");
    Expect(!IsAgeOrDeathsCommand(L""), "empty_command_not_matched");
    Expect(AgeOrDeathsCommandName(L"/age") != nullptr && std::string(AgeOrDeathsCommandName(L"/age")) == "age",
        "age_command_name");
    Expect(AgeOrDeathsCommandName(L"deaths") != nullptr && std::string(AgeOrDeathsCommandName(L"deaths")) == "deaths",
        "deaths_command_name");

    const wchar_t encoded[] = {0x8101, 0x641F, 0x86C3, 0xE149, 0x53E8, 0x101, 0x107, 0};
    Expect(
        FormatRawWcharHex(encoded) == "0x8101 0x641F 0x86C3 0xE149 0x53E8 0x101 0x107",
        "raw_hex_keeps_sequence");
    Expect(FormatRawWcharHex(nullptr).empty(), "raw_hex_null_empty");
    Expect(FormatRawWcharHex(L"").empty(), "raw_hex_empty");

    Expect(FormatUtcTimestampMs(0) == "1970-01-01T00:00:00.000Z", "utc_epoch");
    Expect(FormatUtcTimestampMs(1500) == "1970-01-01T00:00:01.500Z", "utc_millis");

    CaptureWindow window;
    Expect(!window.ShouldLogGlobal(0), "disabled_window_silent");
    window.SetEnabled(true);
    Expect(!window.ShouldLogGlobal(0), "enabled_without_command_silent");
    window.ObserveCommand(L"age2", 1000);
    Expect(!window.ShouldLogGlobal(1000), "unrelated_command_does_not_arm");
    window.ObserveCommand(L"age", 1000);
    Expect(window.ShouldLogGlobal(1000), "age_arms_window");
    Expect(window.ShouldLogGlobal(1000 + kCaptureWindowMs), "window_includes_end");
    Expect(!window.ShouldLogGlobal(1000 + kCaptureWindowMs + 1), "window_expires");
    window.SetEnabled(false);
    Expect(!window.ShouldLogGlobal(1000), "disable_closes_window");
}
