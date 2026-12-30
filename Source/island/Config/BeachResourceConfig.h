#pragma once

#include "Config/BeachConfig.h"

/** 占位配置：ResourceData 是通用玩家资源表。 */
class FBeachResourceConfig final : public FBeachConfig
{
public:
    explicit FBeachResourceConfig(FName InConfigId) : FBeachConfig(InConfigId) {}
    static TUniquePtr<FBeachResourceConfig> CreateDefaultConfig();
};
