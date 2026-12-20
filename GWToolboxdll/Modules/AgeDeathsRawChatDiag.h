#pragma once

#include <ToolboxModule.h>

class AgeDeathsRawChatDiag : public ToolboxModule {
    AgeDeathsRawChatDiag() = default;
    ~AgeDeathsRawChatDiag() override = default;

public:
    static AgeDeathsRawChatDiag& Instance()
    {
        static AgeDeathsRawChatDiag instance;
        return instance;
    }

    [[nodiscard]] const char* Name() const override { return "Age Deaths Raw Chat Diag"; }
    [[nodiscard]] const char* Description() const override
    {
        return "Optional diagnostic log of raw CHANNEL_GLOBAL wchar sequences after /age or /deaths";
    }

    struct Settings {
        bool enabled = false;
    };

    void Initialize() override;
    void Update(float delta) override;
    void SignalTerminate() override;
    void Terminate() override;
    void LoadSettings(SettingsDoc& doc, ToolboxIni* legacy) override;
    void SaveSettings(SettingsDoc& doc) override;
    void DrawSettingsInternal() override;
};
