#pragma once

#include "CoreMinimal.h"
#include "Config/BeachTurretConfig.h"
#include "Data/BeachData.h"

DECLARE_MULTICAST_DELEGATE(FBeachTurretChangedEvent);

/**
 * Per-turret runtime state with no persisted fields.
 * Aim transforms, camera and components stay on the presentation Object.
 */
class TBeachTurretData final : public TBeachData<FBeachTurretConfig>
{
    using Base = TBeachData<FBeachTurretConfig>;

public:
    float GetSensitivity() const
    {
        return sensitivity;
    }

    bool IsZooming() const
    {
        return bZoom;
    }

    bool IsShotReady(float Now) const
    {
        return Now >= nextShotTime;
    }

    void SetSensitivity(float InSensitivity)
    {
        sensitivity = FMath::Clamp(InSensitivity, 0.18f, 1.2f);
        NotifyChanged();
    }

    void SetZoom(bool bInZoom)
    {
        bZoom = bInZoom;
        NotifyChanged();
    }

    void NotifyShot(float Now, float IntervalScale)
    {
        nextShotTime = Now + config->FireInterval * FMath::Max(0.f, IntervalScale);
        NotifyChanged();
    }

    /**
     * Computes new absolute yaw/pitch for the current view. Applying the
     * result to scene components remains presentation-side work.
     */
    FVector2D ApplyAimDelta(const FVector2D& MouseDelta, float CurrentYaw, float CurrentPitch, bool bAir) const
    {
        const float Scale = sensitivity * (bZoom ? config->ZoomSensitivityScale : 1.f);
        const float RawYaw = CurrentYaw + MouseDelta.X * Scale;
        const float Yaw = bAir
            ? FMath::UnwindDegrees(RawYaw)
            : FMath::Clamp(RawYaw, -config->GroundYawLimit, config->GroundYawLimit);
        const float PitchMin = bAir ? config->AirPitchMin : config->GroundPitchMin;
        const float PitchMax = bAir ? config->AirPitchMax : config->GroundPitchMax;
        const float Pitch = FMath::Clamp(CurrentPitch + MouseDelta.Y * Scale, PitchMin, PitchMax);
        return FVector2D(Yaw, Pitch);
    }

    void Initialize() override
    {
        Base::Initialize();
    }

    FBeachCacheData ToCacheData() override
    {
        cacheData.clear();
        return Base::ToCacheData();
    }

    void OnDestroy() override
    {
        bZoom = false;
        Base::OnDestroy();
    }

protected:
    void ReloadDataByConfig() override
    {
        Base::ReloadDataByConfig();
        check(config != nullptr);

        sensitivity = config->DefaultSensitivity;
        nextShotTime = 0.f;
        bZoom = false;
    }

    void ReloadDataByData(const FBeachCacheData& InData) override
    {
        Base::ReloadDataByData(InData);
    }

    void UpdateValue() override
    {
    }

private:
    void NotifyChanged() const
    {
        OnChangedEvent.Broadcast();
    }

    float sensitivity = 0.f;
    float nextShotTime = 0.f;
    bool bZoom = false;

public:
    mutable FBeachTurretChangedEvent OnChangedEvent;
};
