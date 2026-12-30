#pragma once

#include "Config/BeachConfig.h"

/** Placeholder config: VanityData stores only ownership/dressed states. */
class FBeachVanityConfig final : public FBeachConfig
{
public:
    explicit FBeachVanityConfig(FName InConfigId) : FBeachConfig(InConfigId) {}
    static TUniquePtr<FBeachVanityConfig> CreateDefaultConfig();
};
