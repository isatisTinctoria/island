#pragma once

#include "CoreMinimal.h"
#include "Config/BeachEnemyConfig.h"
#include "Data/BeachData.h"

DECLARE_MULTICAST_DELEGATE_TwoParams(FBeachEnemyHealthChangedEvent, float OldHealth, float NewHealth);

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

    /** Logic-owned decision state for the spider's web-cast cooldown. */
    float GetNextWebTime() const { return nextWebTime; }
    bool IsWebRequestPending() const { return bWebRequestPending; }

    void InitializeWebCooldown(float Now, float InitialDelay)
    {
        nextWebTime = Now + FMath::Max(0.f, InitialDelay);
        bWebRequestPending = false;
    }

    bool TryBeginWebRequest(float Now)
    {
        if (bDead || bResolved || bWebRequestPending || Now < nextWebTime)
            return false;
        bWebRequestPending = true;
        return true;
    }

    void ConfirmWebCast(float Now, float Interval)
    {
        bWebRequestPending = false;
        nextWebTime = Now + FMath::Max(0.f, Interval);
    }

    void DeferWebCast(float Now, float RetryDelay)
    {
        bWebRequestPending = false;
        nextWebTime = Now + FMath::Max(0.f, RetryDelay);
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
        nextWebTime = 0.f;
        bWebRequestPending = false;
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

        if (!FMath::IsNearlyEqual(OldHealth, hp))
        {
            OnHealthChangedEvent.Broadcast(OldHealth, hp);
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
        nextWebTime = 0.f;
        bWebRequestPending = false;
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
    float nextWebTime = 0.f;
    bool bWebRequestPending = false;

public:
    /** State-change notifications: listeners may then read current health/death state from this Data. */
    mutable FBeachEnemyHealthChangedEvent OnHealthChangedEvent;
};
