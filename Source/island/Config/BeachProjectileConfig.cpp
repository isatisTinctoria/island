#include "Config/BeachProjectileConfig.h"

#include "Config/BeachConfigIds.h"

FBeachProjectileConfig::FBeachProjectileConfig(
    FName InConfigId,
    float InBaseDamage,
    float InFlightSpeed,
    float InAirFlightSpeed,
    float InGravityScale,
    float InLifeSpan)
    : FBeachConfig(InConfigId)
    , BaseDamage(InBaseDamage)
    , FlightSpeed(InFlightSpeed)
    , AirFlightSpeed(InAirFlightSpeed)
    , GravityScale(InGravityScale)
    , LifeSpan(InLifeSpan)
{
}

TUniquePtr<FBeachProjectileConfig> FBeachProjectileConfig::CreateDefaultConfig()
{
    return MakeUnique<FBeachProjectileConfig>(
        BeachConfigIds::ProjectilePlayerCannon,
        34.f,
        8500.f,
        18000.f,
        0.f,
        4.f);
}
