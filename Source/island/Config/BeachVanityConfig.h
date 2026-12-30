#pragma once

#include "Config/BeachConfig.h"

/** 占位配置：VanityData 只保存拥有和穿戴状态。 */
class FBeachVanityConfig final : public FBeachConfig
{
public:
    explicit FBeachVanityConfig(FName InConfigId) : FBeachConfig(InConfigId) {}
    static TUniquePtr<FBeachVanityConfig> CreateDefaultConfig();
};
