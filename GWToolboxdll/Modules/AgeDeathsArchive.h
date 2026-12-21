#pragma once

#include <ToolboxModule.h>

class AgeDeathsArchive : public ToolboxModule {
    AgeDeathsArchive() = default;
    ~AgeDeathsArchive() override = default;

public:
    static AgeDeathsArchive& Instance()
    {
        static AgeDeathsArchive instance;
        return instance;
    }

    [[nodiscard]] const char* Name() const override { return "Age Deaths Archive"; }
    [[nodiscard]] const char* Description() const override
    {
        return "Optional /age and /deaths sampling into the character archive";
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
