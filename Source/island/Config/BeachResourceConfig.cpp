#include "Config/BeachResourceConfig.h"
#include "Config/BeachConfigIds.h"

TUniquePtr<FBeachResourceConfig> FBeachResourceConfig::CreateDefaultConfig()
{
    return MakeUnique<FBeachResourceConfig>(BeachConfigIds::ResourcePlayer);
}
