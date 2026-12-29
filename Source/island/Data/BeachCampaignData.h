#pragma once

#include "CoreMinimal.h"
#include "Config/BeachCampaignConfig.h"
#include "Data/BeachData.h"
#include "Data/BeachTimerData.h"

DECLARE_MULTICAST_DELEGATE(FBeachCampaignChangedEvent);

/**
 * Non-persistent runtime state for the current stage, waves, kills and hull.
 * Only LogicCluster mutates it through the command methods below.
 * No field is exported to cache because the whole run is recreated on reload.
 */
class TBeachCampaignData final : public TBeachData<FBeachCampaignConfig>
{
    using Base = TBeachData<FBeachCampaignConfig>;

public:
    float GetHealth() const { return health; }
    float GetMaxHealth() const { return config ? config->MaxBaseHealth : 100.f; }
    bool HasWaveTimer() const { return nextWaveTimer.IsValid(); }
    TBeachDataHandle<const TBeachTimerData> GetWaveTimer() const { return nextWaveTimer; }
    void SetWaveTimer(const TBeachDataHandle<const TBeachTimerData>& InTimer)
    {
        nextWaveTimer = InTimer;
        NotifyChanged();
    }
    int32 GetKills() const { return kills; }
    int32 GetWave() const { return wave; }
    int32 GetTotalWaves() const { return totalWaves; }
    int32 GetActiveEnemies() const { return activeEnemies; }
    int32 GetRemaining() const { return remaining; }
    int32 GetStage() const { return stage; }
    bool IsAirCombat() const { return bAirCombat; }
    bool IsCombatActive() const { return bCombatActive; }
    bool IsFinished() const { return bFinished; }
    bool IsVictory() const { return bVictory; }

    const FBeachStageConfig* GetStageConfig() const
    {
        return config ? config->GetStage(stage) : nullptr;
    }

    const FBeachWaveConfig* GetWaveConfig() const
    {
        const FBeachStageConfig* StageConfig = GetStageConfig();
        if (!StageConfig)
        {
            return nullptr;
        }
        const TArray<FBeachWaveConfig>& Waves = bAirCombat ? StageConfig->AirWaves : StageConfig->GroundWaves;
        return Waves.IsValidIndex(wave - 1) ? &Waves[wave - 1] : nullptr;
    }

    void StartCombat()
    {
        bCombatActive = true;
        NotifyChanged();
    }

    void BeginAirPhase()
    {
        bAirCombat = true;
        wave = 0;
        activeEnemies = 0;
        remaining = 0;
        const FBeachStageConfig* StageConfig = config->GetStage(stage);
        totalWaves = StageConfig ? StageConfig->AirWaves.Num() : 0;
        StartCombat();
    }

    void EndCombat()
    {
        bCombatActive = false;
        NotifyChanged();
    }

    /**
     * Advances from a cleared air phase into the landing stage. It does not
     * start the next ground phase; GameMode calls BeginCombat after landing.
     */
    void AdvanceAfterAirPhase()
    {
        if (!bAirCombat || stage >= config->Stages.Num())
        {
            return;
        }
        bAirCombat = false;
        ++stage;
        wave = 0;
        activeEnemies = 0;
        remaining = 0;
        const FBeachStageConfig* StageConfig = config->GetStage(stage);
        totalWaves = StageConfig ? StageConfig->GroundWaves.Num() : 0;
        health = FMath::Min(config->MaxBaseHealth, health + config->AirPhaseRepair);
        bCombatActive = false;
        nextWaveTimer.Reset();
        NotifyChanged();
    }

    void StartNextWave(int32 EnemyCount)
    {
        ++wave;
        remaining = FMath::Max(0, EnemyCount);
        NotifyChanged();
    }

    void SetEnemyCounts(int32 InActiveEnemies, int32 InRemaining)
    {
        activeEnemies = FMath::Max(0, InActiveEnemies);
        remaining = FMath::Max(0, InRemaining);
        NotifyChanged();
    }

    void RegisterSpawnedEnemy()
    {
        activeEnemies = FMath::Max(0, activeEnemies + 1);
        remaining = FMath::Max(0, remaining - 1);
        NotifyChanged();
    }

    void RegisterLostEnemy()
    {
        activeEnemies = FMath::Max(0, activeEnemies - 1);
        ++remaining;
        NotifyChanged();
    }

    void Heal(float Amount)
    {
        health = FMath::Clamp(health + FMath::Max(0.f, Amount), 0.f, config->MaxBaseHealth);
        NotifyChanged();
    }

    void RecordResolvedEnemy(bool bKilled, float IncomingDamage)
    {
        if (bKilled)
        {
            ++kills;
        }
        else
        {
            health = FMath::Max(0.f, health - FMath::Max(0.f, IncomingDamage));
        }
        NotifyChanged();
    }

    void ScheduleNextWave()
    {
        NotifyChanged();
    }

    void MarkFinished(bool bWon)
    {
        bFinished = true;
        bVictory = bWon;
        bCombatActive = false;
        nextWaveTimer.Reset();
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
        bCombatActive = false;
        nextWaveTimer.Reset();
        Base::OnDestroy();
    }

protected:
    void ReloadDataByConfig() override
    {
        Base::ReloadDataByConfig();
        check(config != nullptr);

        health = config->MaxBaseHealth;
        nextWaveTimer.Reset();
        kills = 0;
        wave = 0;
        const FBeachStageConfig* StageConfig = config->GetStage(1);
        totalWaves = StageConfig ? StageConfig->GroundWaves.Num() : 0;
        activeEnemies = 0;
        remaining = 0;
        stage = 1;
        bAirCombat = false;
        bCombatActive = false;
        bFinished = false;
        bVictory = false;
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

    float health = 0.f;
    TBeachDataHandle<const TBeachTimerData> nextWaveTimer;
    int32 kills = 0;
    int32 wave = 0;
    int32 totalWaves = 0;
    int32 activeEnemies = 0;
    int32 remaining = 0;
    int32 stage = 1;
    bool bAirCombat = false;
    bool bCombatActive = false;
    bool bFinished = false;
    bool bVictory = false;

public:
    /** Generic notification for this Data object; listeners pull the current campaign state. */
    mutable FBeachCampaignChangedEvent OnChangedEvent;
};
