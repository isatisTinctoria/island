#pragma once

#include "CoreMinimal.h"
#include "Config/BeachProjectileConfig.h"
#include "Data/BeachData.h"

DECLARE_MULTICAST_DELEGATE(FBeachProjectileChangedEvent);

/** 单发炮弹运行时状态。伤害可受临时倍率修改；resolved 标记命中归属，确保一次命中最多处理一次。 */
class TBeachProjectileData final : public TBeachData<FBeachProjectileConfig>
{
    using Base = TBeachData<FBeachProjectileConfig>;

public:
    float GetDamage() const
    {
        return damage;
    }

    bool IsResolved() const
    {
        return bResolved;
    }

    void ScaleDamage(float Scale)
    {
        damage = FMath::Max(0.f, damage * FMath::Max(0.f, Scale));
        NotifyChanged();
    }

    void MarkResolved()
    {
        bResolved = true;
        NotifyChanged();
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
        bResolved = true;
        Base::OnDestroy();
    }

protected:
    void ReloadDataByConfig() override
    {
        Base::ReloadDataByConfig();
        check(config != nullptr);

        damage = config->BaseDamage;
        bResolved = false;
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

    float damage = 0.f;
    bool bResolved = false;

public:
    mutable FBeachProjectileChangedEvent OnChangedEvent;
};
