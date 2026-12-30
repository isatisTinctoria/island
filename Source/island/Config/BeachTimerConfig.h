#pragma once

#include "CoreMinimal.h"
#include "Config/BeachConfig.h"

/** 运行时计时器没有持久化配置；时长由各自的业务规则提供。 */
class FBeachTimerConfig final : public FBeachConfig
{
public:
    explicit FBeachTimerConfig(FName InConfigId)
        : FBeachConfig(InConfigId)
    {
    }

    static TUniquePtr<FBeachTimerConfig> CreateDefaultConfig();
};
