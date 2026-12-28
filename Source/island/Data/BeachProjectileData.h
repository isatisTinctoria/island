#pragma once

#include "CoreMinimal.h"
#include "Config/BeachProjectileConfig.h"
#include "Data/BeachData.h"

/**
 * Per-shot runtime state. Damage may be modified by temporary multipliers;
 * resolved marks collision ownership so a hit is handled at most once.
 */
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
    }

    void MarkResolved()
    {
        bResolved = true;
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
    float damage = 0.f;
    bool bResolved = false;
};
