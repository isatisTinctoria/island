#include "Config/BeachProfileDefaultsConfig.h"
#include "Config/BeachConfigIds.h"

FBeachProfileDefaultsConfig::FBeachProfileDefaultsConfig(FName InConfigId)
    : FBeachConfig(InConfigId)
    , InitialResources{
        {BeachResourceKey::Gold, 0.0},
        {BeachResourceKey::NoodleToken, 0.0},
        {BeachResourceKey::SupplyRiceWine, 1.0},
        {BeachResourceKey::SupplySpicyNoodles, 1.0},
        {BeachResourceKey::SupplyFirestorm, 0.0},
        {BeachResourceKey::SupplyBirds, 0.0},
        {BeachResourceKey::Iron, 0.0}}
    , InitialVanityStatuses{{BeachResourceKey::Vanity201, 0}}
{
}

TUniquePtr<FBeachProfileDefaultsConfig> FBeachProfileDefaultsConfig::CreateDefaultConfig()
{
    return MakeUnique<FBeachProfileDefaultsConfig>(BeachConfigIds::ProfileDefaults);
}
