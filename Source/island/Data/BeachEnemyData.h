#pragma once

#include "CoreMinimal.h"
#include "Config/BeachEnemyConfig.h"
#include "Data/BeachData.h"
#include "Events/BeachEventHub.h"

/**
 * Runtime state for one regular enemy. Data is pure C++; a presentation
 * Object owns the instance through TUniquePtr and reads it through getters.
 */
class TBeachEnemyData final : public TBeachData<FBeachEnemyConfig>
{
    using Base = TBeachData<FBeachEnemyConfig>;

public:
    float GetHp() const
    {
        return hp;
    }

    float GetMaxHp() const
    {
        return maxHp;
    }

    float GetRuntimeSpeed() const
    {
        return runtimeSpeed;
    }

    float GetContactDamage() const
    {
        return contactDamage;
    }

    bool IsDead() const
    {
        return bDead;
    }

    bool IsResolved() const
    {
        return bResolved;
    }

    void Initialize() override
    {
        Base::Initialize();
    }

    FBeachCacheData ToCacheData() override
    {
        cacheData.clear();
        // Regular enemies have no persisted fields.
        return Base::ToCacheData();
    }

    void OnDestroy() override
    {
        bResolved = true;
        bDead = true;
        hp = 0.f;
        Base::OnDestroy();
    }

    /**
     * Replaces the config-derived combat values with an encounter-specific
     * tuning snapshot. Used before BeginPlay for scaled air waves.
     */
    void ConfigureRuntimeStats(float InHealth, float InSpeed, float InDamage)
    {
        maxHp = FMath::Max(0.f, InHealth);
        hp = maxHp;
        runtimeSpeed = FMath::Max(0.f, InSpeed);
        contactDamage = FMath::Max(0.f, InDamage);
        bDead = false;
        bResolved = false;
    }

    /**
     * Marks the enemy as terminally handled by the combat flow.
     * Killed enemies are also forced to zero health.
     */
    void MarkResolved(bool bKilled)
    {
        bResolved = true;
        if (bKilled)
        {
            hp = 0.f;
            bDead = true;
        }
    }

    /**
     * Applies damage and publishes HealthChanged only after hp is committed.
     * Cross-module consequences such as rewards belong to the logic cluster.
     */
    bool ApplyDamage(float Damage)
    {
        if (bDead || bResolved || Damage <= 0.f)
        {
            return bDead;
        }

        const float OldHealth = hp;
        hp = FMath::Max(0.f, hp - Damage);
        bDead = hp <= 0.f;

        if (eventHub != nullptr && !FMath::IsNearlyEqual(OldHealth, hp))
        {
            FBeachHealthChangedEvent Event;
            Event.DataId = id;
            Event.DataGuid = guid;
            Event.ConfigId = config->GetConfigId();
            Event.OldHealth = OldHealth;
            Event.NewHealth = hp;
            Event.MaxHealth = maxHp;
            Event.bDead = bDead;
            eventHub->OnHealthChanged.Broadcast(Event);
        }

        return bDead;
    }

protected:
    void ReloadDataByConfig() override
    {
        Base::ReloadDataByConfig();
        check(config != nullptr);

        maxHp = FMath::Max(0.f, config->MaxHealth);
        hp = maxHp;
        runtimeSpeed = FMath::Max(0.f, config->MoveSpeed);
        contactDamage = FMath::Max(0.f, config->ContactDamage);
        bDead = false;
        bResolved = false;
    }

    void ReloadDataByData(const FBeachCacheData& InData) override
    {
        // Base applies config defaults, then copies InData into cacheData.
        Base::ReloadDataByData(InData);
        // Regular enemies have no persisted fields to overlay.
    }

    void UpdateValue() override
    {
        // No linked lists, indexes, or sorted views are built for enemy data.
    }

private:
    float hp = 0.f;
    float maxHp = 0.f;
    float runtimeSpeed = 0.f;
    float contactDamage = 0.f;
    bool bDead = false;
    bool bResolved = false;
};
