#pragma once

#include <ToolboxModule.h>

class MapDiscoveryArchive : public ToolboxModule {
    MapDiscoveryArchive() = default;
    ~MapDiscoveryArchive() override = default;

public:
    static MapDiscoveryArchive& Instance()
    {
        static MapDiscoveryArchive instance;
        return instance;
    }

    [[nodiscard]] const char* Name() const override { return "Map Discovery Archive"; }
    [[nodiscard]] const char* Description() const override
    {
        return "Archive full cartographed_areas bits on map load and at most once per minute";
    }

    void Initialize() override;
    void Update(float delta) override;
    void SignalTerminate() override;
    void Terminate() override;
};
