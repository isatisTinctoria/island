#pragma once

#include "CoreMinimal.h"
#include "Config/BeachTurretConfig.h"
#include "Data/BeachData.h"
#include "Data/BeachTimerData.h"

DECLARE_MULTICAST_DELEGATE(FBeachTurretChangedEvent);

/** 每个炮台的运行时状态，无常驻字段。瞄准变换、摄像机和组件保留在表现对象上。 */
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

    bool IsShotReady() const
    {
        return !FireCooldownTimer.IsValid();
    }

    TBeachDataHandle<const TBeachTimerData> GetFireCooldownTimer() const
    {
        return FireCooldownTimer;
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

    void SetFireCooldownTimer(const TBeachDataHandle<const TBeachTimerData>& InTimer)
    {
        FireCooldownTimer = InTimer;
        NotifyChanged();
    }

    /** 根据当前视角计算新的绝对偏航/俯仰；将结果应用到场景组件仍属于表现层工作。 */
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
        FireCooldownTimer.Reset();
        Base::OnDestroy();
    }

protected:
    void ReloadDataByConfig() override
    {
        Base::ReloadDataByConfig();
        check(config != nullptr);

        sensitivity = config->DefaultSensitivity;
        FireCooldownTimer.Reset();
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
    TBeachDataHandle<const TBeachTimerData> FireCooldownTimer;
    bool bZoom = false;

public:
    mutable FBeachTurretChangedEvent OnChangedEvent;
};
