#pragma once

#include "CoreMinimal.h"
#include "Config/BeachEnemyConfig.h"
#include "Data/BeachData.h"
#include "Data/BeachTimerData.h"

DECLARE_MULTICAST_DELEGATE_TwoParams(FBeachEnemyHealthChangedEvent, float OldHealth, float NewHealth);

/** 一个普通敌人的运行时状态。Data 为纯 C++，表现对象通过 TUniquePtr 拥有实例并经由读取函数访问。 */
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

    /** 由逻辑层持有的蜘蛛施网冷却决策状态。 */
    bool HasActiveWebCooldown() const { return WebCooldownTimer.IsValid(); }
    TBeachDataHandle<const TBeachTimerData> GetWebCooldownTimer() const { return WebCooldownTimer; }
    bool IsWebRequestPending() const { return bWebRequestPending; }

    void SetWebCooldownTimer(const TBeachDataHandle<const TBeachTimerData>& InTimer)
    {
        WebCooldownTimer = InTimer;
        bWebRequestPending = false;
    }

    bool TryBeginWebRequest()
    {
        if (bDead || bResolved || bWebRequestPending || WebCooldownTimer.IsValid())
            return false;
        bWebRequestPending = true;
        return true;
    }

    void ClearPendingWebRequest()
    {
        bWebRequestPending = false;
    }

    void Initialize() override
    {
        Base::Initialize();
    }

    FBeachCacheData ToCacheData() override
    {
        cacheData.clear();
        // 普通敌人没有持久化字段。
        return Base::ToCacheData();
    }

    void OnDestroy() override
    {
        bResolved = true;
        bDead = true;
        hp = 0.f;
        Base::OnDestroy();
    }

    /** 用遭遇专属参数快照替换配置派生的战斗数值；用于缩放后的空中波次在 BeginPlay 前应用。 */
    void ConfigureRuntimeStats(float InHealth, float InSpeed, float InDamage)
    {
        maxHp = FMath::Max(0.f, InHealth);
        hp = maxHp;
        runtimeSpeed = FMath::Max(0.f, InSpeed);
        contactDamage = FMath::Max(0.f, InDamage);
        bDead = false;
        bResolved = false;
        WebCooldownTimer.Reset();
        bWebRequestPending = false;
    }

    /** 将敌人标记为已由战斗流程最终处理；被击杀敌人同时强制生命归零。 */
    void MarkResolved(bool bKilled)
    {
        bResolved = true;
        if (bKilled)
        {
            hp = 0.f;
            bDead = true;
        }
    }

    /** 应用伤害，仅在生命值提交后发布 HealthChanged；奖励等跨模块后果由 LogicCluster 负责。 */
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
        WebCooldownTimer.Reset();
        bWebRequestPending = false;
    }

    void ReloadDataByData(const FBeachCacheData& InData) override
    {
        // 基类先应用配置默认值，再把 InData 复制到 cacheData。
        Base::ReloadDataByData(InData);
        // 普通敌人没有需要覆盖的持久化字段。
    }

    void UpdateValue() override
    {
        // 敌人数据不构建链接表、索引或排序视图。
    }

private:
    float hp = 0.f;
    float maxHp = 0.f;
    float runtimeSpeed = 0.f;
    float contactDamage = 0.f;
    bool bDead = false;
    bool bResolved = false;
    TBeachDataHandle<const TBeachTimerData> WebCooldownTimer;
    bool bWebRequestPending = false;

public:
    /** 状态变化通知：监听者随后可从该 Data 读取当前生命/死亡状态。 */
    mutable FBeachEnemyHealthChangedEvent OnHealthChangedEvent;
};
