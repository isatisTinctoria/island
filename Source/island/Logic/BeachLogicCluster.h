#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "BeachCampaign.h"
#include "Data/BeachCampaignData.h"
#include "Data/BeachCampaignDataHandler.h"
#include "Data/BeachEnemyData.h"
#include "Data/BeachEnemyDataHandler.h"
#include "Data/BeachProjectileData.h"
#include "Data/BeachProjectileDataHandler.h"
#include "Data/BeachSupplyData.h"
#include "Data/BeachSupplyDataHandler.h"
#include "Data/BeachTimerDataHandler.h"
#include "Data/BeachTurretData.h"
#include "Data/BeachTurretDataHandler.h"
#include "Storage/BeachStorageManager.h"
#include "BeachLogicCluster.generated.h"

class ABeachEnemy;
class ABeachGameMode;
class UBeachDataSubsystem;

DECLARE_MULTICAST_DELEGATE_TwoParams(FBeachEnemySpawnRequestedEvent, FGuid RequestId, EBeachEnemyKind Kind);
DECLARE_MULTICAST_DELEGATE_OneParam(FBeachEnemyWebCastRequestedEvent, FGuid EnemyGuid);
DECLARE_MULTICAST_DELEGATE_OneParam(FBeachAreaSkillRequestedEvent, EBeachSupply Supply);
DECLARE_MULTICAST_DELEGATE(FBeachStageLandingRequestedEvent);
DECLARE_MULTICAST_DELEGATE_OneParam(FBeachStageFlightRequestedEvent, int32 NextStation);
DECLARE_MULTICAST_DELEGATE_OneParam(FBeachMatchEndedEvent, bool bVictory);

struct FBeachPendingEnemySpawn
{
    EBeachEnemyKind Kind = EBeachEnemyKind::Soldier;
    float HealthScale = 1.f;
    float SpeedScale = 1.f;
    float DamageScale = 1.f;
    FBeachDateTime SpawnInterval = FBeachDateTime::FromMilliseconds(1000);
    bool bReplacement = false;
};

/**
 * Single orchestration entry for cross-module gameplay logic.
 *
 * It is the sole strong owner of each module's DataHandler. Presentation holds
 * weak data handles and mutates through commands on this object.
 */
UCLASS()
class ISLAND_API UBeachLogicCluster : public UObject
{
    GENERATED_BODY()

public:
    void Initialize(UBeachDataSubsystem* InDataSubsystem);
    void Shutdown();

    bool IsInitialized() const
    {
        return bInitialized;
    }

    UBeachDataSubsystem* GetDataSubsystem() const;

    const TBeachCampaignData* GetCampaignData() const;

    const TBeachSupplyData* GetSupplyData() const;

    FBeachStorageManager* GetStorageManager() const
    {
        return StorageManager.Get();
    }

    void BeginCombatPhase();
    void BeginAirCombatPhase();
    void EndCombatPhase();

    /**
     * Central combat entry for enemy health changes. Cross-module consequences
     * such as rewards and wave progression use the resolve methods below.
     */
    bool ApplyEnemyDamage(const TBeachDataHandle<const TBeachEnemyData>& EnemyData, float Damage);

    /**
     * Resolves damage from one player projectile against one enemy data.
     * Returns true only when damage actually changed the target.
     */
    bool ApplyProjectileDamage(
        const TBeachDataHandle<const TBeachProjectileData>& ProjectileData,
        const TBeachDataHandle<const TBeachEnemyData>& EnemyData);

    /** Creates the player's turret Data through its handler; the actor holds only a weak handle. */
    TBeachDataHandle<const TBeachTurretData> RequestPlayerTurretData();
    bool SetTurretSensitivity(const TBeachDataHandle<const TBeachTurretData>& TurretData, float InSensitivity);
    bool SetTurretZoom(const TBeachDataHandle<const TBeachTurretData>& TurretData, bool bZoom);
    bool NotifyTurretShot(const TBeachDataHandle<const TBeachTurretData>& TurretData, float IntervalScale);

    /** Creates one projectile Data object for a presentation shot. */
    TBeachDataHandle<const TBeachProjectileData> CreatePlayerProjectileData(float DamageScale);
    bool TryResolveProjectile(const TBeachDataHandle<const TBeachProjectileData>& ProjectileData);
    bool ReleaseProjectileData(const TBeachDataHandle<const TBeachProjectileData>& ProjectileData);

    /** Creates and scales one enemy Data object; presentation receives only the weak handle. */
    TBeachDataHandle<const TBeachEnemyData> CreateEnemyData(EBeachEnemyKind Kind, float HealthScale, float SpeedScale, float DamageScale);
    /** Presentation calls this after choosing a world transform for a SpawnRequested event. */
    TBeachDataHandle<const TBeachEnemyData> CreateEnemyDataForRequest(const FGuid& RequestId);
    void RejectEnemySpawnRequest(const FGuid& RequestId, float RetryDelay);
    /** Presentation performs spatial targeting/effects, then reports the selected enemy GUIDs here. */
    int32 ApplyAreaSkillTargets(EBeachSupply Supply, const TArray<FGuid>& TargetGuids);
    TBeachDataHandle<const TBeachTimerData> CreateTimer(const FBeachDateTime& TotalDuration, bool bContinueDuringPause = false);
    void TickTimers(float DeltaSeconds, bool bGamePaused);
#if !UE_BUILD_SHIPPING
    /** Runtime verification hook: force the next normal spawn request to be a Spider once. */
    void ForceNextSpawnSpiderForTest() { bForceNextSpawnSpiderForTest = true; }
#endif
    /** Presentation confirms the spider found a target and spawned its webshot, or declines this attempt. */
    bool ConfirmEnemyWebCast(const FGuid& EnemyGuid);
    bool DeferEnemyWebCast(const FGuid& EnemyGuid);

    /**
     * Removes a terminal enemy from the roster, applies rewards or base damage,
     * updates the wave gate, and finishes the match when hull reaches zero.
     */
    void ResolveWaveEnemy(const TBeachDataHandle<const TBeachEnemyData>& EnemyData, bool bKilled);
    void ReportLostEnemy(const TBeachDataHandle<const TBeachEnemyData>& EnemyData);
    bool IsEnemyLive(const ABeachEnemy* Enemy) const;
    void UpdateWaves();
    void EndMatchResult(bool bWon);
    void ApplyWebDebuff();
    void UseSupply(EBeachSupply Supply);
    float GetFireIntervalScale() const;
    float GetRoundDamageScale() const;

private:
    EBeachEnemyKind ChooseEnemyKind(const FBeachWaveConfig& WaveConfig, int32 SpawnOffset) const;
    void RefreshLiveEnemies();
    void StartNextSegment();
    void SetSupplyMessage(const FString& Text);
    TSharedPtr<TBeachEnemyData> FindMutableEnemy(const TBeachDataHandle<const TBeachEnemyData>& EnemyData) const;
    TSharedPtr<TBeachProjectileData> FindMutableProjectile(const TBeachDataHandle<const TBeachProjectileData>& ProjectileData) const;
    TSharedPtr<TBeachTurretData> FindMutableTurret(const TBeachDataHandle<const TBeachTurretData>& InTurretData) const;

    TWeakObjectPtr<ABeachGameMode> OwnerGameMode;
    TWeakObjectPtr<UBeachDataSubsystem> DataSubsystem;
    TWeakObjectPtr<class UBeachOutGameSubsystem> OutGameSubsystem;
    TUniquePtr<FBeachStorageManager> StorageManager;
    TUniquePtr<TBeachEnemyDataHandler> EnemyHandler;
    TUniquePtr<TBeachTurretDataHandler> TurretHandler;
    TUniquePtr<TBeachProjectileDataHandler> ProjectileHandler;
    TUniquePtr<TBeachCampaignDataHandler> CampaignHandler;
    TUniquePtr<TBeachSupplyDataHandler> SupplyHandler;
    TUniquePtr<TBeachTimerDataHandler> TimerHandler;
    TBeachDataHandle<TBeachCampaignData> CampaignData;
    TBeachDataHandle<TBeachSupplyData> SupplyData;
    TBeachDataHandle<TBeachTurretData> TurretData;
    TMap<FGuid, EBeachEnemyKind> LiveEnemies;
    TArray<EBeachEnemyKind> RequeuedKinds;
    TBeachDataHandle<const TBeachTimerData> NextSpawnTimer;
    int32 WaveSpawnCursor = 0;
    TMap<FGuid, FBeachPendingEnemySpawn> PendingSpawnRequests;
    void ClearSpawnTimer();
    void ScheduleSpawnTimer(const FBeachDateTime& Duration);
    void ScheduleSpawnTimer(float Seconds);
#if !UE_BUILD_SHIPPING
    bool bForceNextSpawnSpiderForTest = false;
#endif
    bool bInitialized = false;

public:
    /** Zero-ownership request fact. Presentation computes the world transform and then calls CreateEnemyDataForRequest. */
    mutable FBeachEnemySpawnRequestedEvent OnEnemySpawnRequestedEvent;
    mutable FBeachEnemyWebCastRequestedEvent OnEnemyWebCastRequestedEvent;
    mutable FBeachAreaSkillRequestedEvent OnAreaSkillRequestedEvent;
    mutable FBeachStageLandingRequestedEvent OnStageLandingRequestedEvent;
    mutable FBeachStageFlightRequestedEvent OnStageFlightRequestedEvent;
    mutable FBeachMatchEndedEvent OnMatchEndedEvent;
};
