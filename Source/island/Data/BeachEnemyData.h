#pragma once

#include "CoreMinimal.h"
#include "Config/BeachEnemyConfig.h"
#include "Data/BeachData.h"
#include "Events/BeachEventHub.h"

#include <type_traits>

/**
 * Runtime enemy state. There is one instance for each live enemy.
 */
template <class TConfig>
class TBeachEnemyData final : public TBeachData<TConfig>
{
    static_assert(std::is_base_of_v<FBeachEnemyConfig, TConfig>, "TConfig must derive from FBeachEnemyConfig");

public:
    using ConfigType = TConfig;

    float hp = 0.f;
    float maxHp = 0.f;
    float runtimeSpeed = 0.f;
    float contactDamage = 0.f;
    bool bDead = false;
    bool bResolved = false;

    void Initialize() override
    {
        // No owned sub-objects yet. Kept explicit so future status collections
        // can be created here exactly once.
    }

    void ReloadDataByConfig() override
    {
        check(this->config != nullptr);

        maxHp = this->config->MaxHealth;
        hp = maxHp;
        runtimeSpeed = this->config->MoveSpeed;
        contactDamage = this->config->ContactDamage;
        bDead = false;
        bResolved = false;
    }

    void ReloadDataByData() override
    {
        // Enemy instances have no persisted fields.
    }

    void UpdateValue() override
    {
        check(this->config != nullptr);

        maxHp = FMath::Max(0.f, this->config->MaxHealth);
        hp = FMath::Clamp(hp, 0.f, maxHp);
        runtimeSpeed = FMath::Max(0.f, runtimeSpeed);
        contactDamage = FMath::Max(0.f, contactDamage);
        bDead = hp <= 0.f;
    }

    void OnDestroy() override
    {
        bResolved = true;
        bDead = true;
        hp = 0.f;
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
        bDead = bResolved = false;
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

        if (this->eventHub != nullptr && !FMath::IsNearlyEqual(OldHealth, hp))
        {
            FBeachHealthChangedEvent Event;
            Event.RuntimeId = this->RuntimeId;
            Event.ConfigId = this->config->GetConfigId();
            Event.OldHealth = OldHealth;
            Event.NewHealth = hp;
            Event.MaxHealth = maxHp;
            Event.bDead = bDead;
            this->eventHub->OnHealthChanged.Broadcast(Event);
        }

        return bDead;
    }
};

using FBeachEnemyData = TBeachEnemyData<FBeachEnemyConfig>;
