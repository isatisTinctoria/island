#pragma once

#include "CoreMinimal.h"
#include "Config/BeachConfig.h"
#include "Config/BeachProjectileConfig.h"
#include "Time/BeachDateTime.h"

/** 玩家炮台的不可变参数；其中唯一指针也只指向其他配置。 */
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
