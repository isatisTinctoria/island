#include "Config/BeachTurretConfig.h"

#include "Config/BeachConfigIds.h"

FBeachTurretConfig::FBeachTurretConfig(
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
    float InAirAimAssistRadius)
    : FBeachConfig(InConfigId)
    , ProjectileConfig(InProjectileConfig)
    , DefaultSensitivity(InDefaultSensitivity)
    , FireInterval(InFireInterval)
    , AimFOV(InAimFOV)
    , ZoomFOV(InZoomFOV)
    , ZoomSensitivityScale(InZoomSensitivityScale)
    , GroundYawLimit(InGroundYawLimit)
    , GroundPitchMin(InGroundPitchMin)
    , GroundPitchMax(InGroundPitchMax)
    , AirPitchMin(InAirPitchMin)
    , AirPitchMax(InAirPitchMax)
    , AirAimAssistRadius(InAirAimAssistRadius)
{
}

TUniquePtr<FBeachTurretConfig> FBeachTurretConfig::CreateDefaultConfig(const FBeachProjectileConfig* InProjectileConfig)
{
    return MakeUnique<FBeachTurretConfig>(
        BeachConfigIds::TurretPlayer,
        InProjectileConfig,
        0.55f,
        FBeachDateTime::FromSeconds(0.16f),
        85.f,
        42.f,
        0.55f,
        85.f,
        -32.f,
        30.f,
        -70.f,
        75.f,
        20.f);
}
