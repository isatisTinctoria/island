#pragma once

#include "CoreMinimal.h"
#include "Config/BeachConfig.h"

/**
 * Immutable gameplay values for the player's straight-flying cannon round.
 */
class FBeachProjectileConfig : public FBeachConfig
{
public:
    FBeachProjectileConfig(
        FName InConfigId,
        float InBaseDamage,
        float InFlightSpeed,
        float InAirFlightSpeed,
        float InGravityScale,
        float InLifeSpan);

    const float BaseDamage;
    const float FlightSpeed;
    const float AirFlightSpeed;
    const float GravityScale;
    const float LifeSpan;

    static TUniquePtr<FBeachProjectileConfig> CreateDefaultConfig();
};
