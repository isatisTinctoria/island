#include "Config/BeachVanityConfig.h"
#include "Config/BeachConfigIds.h"

TUniquePtr<FBeachVanityConfig> FBeachVanityConfig::CreateDefaultConfig()
{
    return MakeUnique<FBeachVanityConfig>(BeachConfigIds::VanityPlayer);
}
