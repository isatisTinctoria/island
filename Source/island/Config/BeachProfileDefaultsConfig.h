#pragma once

#include "Config/BeachConfig.h"
#include "Resource/BeachResourceKeys.h"

#include <vector>

struct FBeachInitialResource
{
    int32 Key = 0;
    double Count = 0.0;
};

struct FBeachInitialVanity
{
    int32 Key = 0;
    int32 Status = 0;
};

/** 仅在没有兼容的新格式存档时使用的不可变默认值。 */
class FBeachProfileDefaultsConfig final : public FBeachConfig
{
public:
    explicit FBeachProfileDefaultsConfig(FName InConfigId);
    const std::vector<FBeachInitialResource>& GetInitialResources() const { return InitialResources; }
    const std::vector<FBeachInitialVanity>& GetInitialVanityStatuses() const { return InitialVanityStatuses; }
    static TUniquePtr<FBeachProfileDefaultsConfig> CreateDefaultConfig();

private:
    const std::vector<FBeachInitialResource> InitialResources;
    const std::vector<FBeachInitialVanity> InitialVanityStatuses;
};
