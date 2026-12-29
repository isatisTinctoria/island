#pragma once

#include "CoreMinimal.h"
#include "Config/BeachConfig.h"
#include "Config/BeachProjectileConfig.h"
#include "Time/BeachDateTime.h"

/**
 * Immutable player-turret tuning. Its only pointer refers to another config.
 */
class FBeachTurretConfig : public FBeachConfig
{
public:
    FBeachTurretConfig(
        FName InConfigId,
        const FBeachProjectileConfig* InProjectileConfig,
        float InDefaultSensitivity,
        FBeachDateTime InFireInterval,
        float InAimFOV,
        float InZoomFOV,
        float InZoomSensitivityScale,
        float InGroundYawLimit,
        float InGroundPitchMin,
        float InGroundPitchMax,
        float InAirPitchMin,
        float InAirPitchMax,
        float InAirAimAssistRadius);

    const FBeachProjectileConfig* const ProjectileConfig;
    const float DefaultSensitivity;
    const FBeachDateTime FireInterval;
    const float AimFOV;
    const float ZoomFOV;
    const float ZoomSensitivityScale;
    const float GroundYawLimit;
    const float GroundPitchMin;
    const float GroundPitchMax;
    const float AirPitchMin;
    const float AirPitchMax;
    const float AirAimAssistRadius;

    static TUniquePtr<FBeachTurretConfig> CreateDefaultConfig(const FBeachProjectileConfig* InProjectileConfig);
};
