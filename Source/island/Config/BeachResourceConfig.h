#pragma once

#include "Config/BeachConfig.h"

/** Placeholder config: ResourceData is the generic player resource table. */
class FBeachResourceConfig final : public FBeachConfig
{
public:
    explicit FBeachResourceConfig(FName InConfigId) : FBeachConfig(InConfigId) {}
    static TUniquePtr<FBeachResourceConfig> CreateDefaultConfig();
};
