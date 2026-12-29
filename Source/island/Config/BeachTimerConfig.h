#pragma once

#include "CoreMinimal.h"
#include "Config/BeachConfig.h"

/** Runtime timers have no persisted tuning; duration is supplied by each owning rule. */
class FBeachTimerConfig final : public FBeachConfig
{
public:
    explicit FBeachTimerConfig(FName InConfigId)
        : FBeachConfig(InConfigId)
    {
    }

    static TUniquePtr<FBeachTimerConfig> CreateDefaultConfig();
};
