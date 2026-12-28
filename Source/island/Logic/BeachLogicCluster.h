#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "BeachCampaign.h"
#include "Data/BeachCampaignData.h"
#include "Data/BeachEnemyData.h"
#include "Data/BeachProjectileData.h"
#include "Data/BeachSupplyData.h"
#include "Storage/BeachStorageManager.h"
#include "BeachLogicCluster.generated.h"

class ABeachEnemy;
class ABeachGameMode;
class FBeachEventHub;
class UBeachDataSubsystem;

/**
 * Single orchestration entry for cross-module gameplay logic.
 *
 * It owns the in-memory campaign run data and the live-enemy roster. GameMode
 * remains responsible for world/actor presentation and Blueprint entry points;
 * it forwards state-changing calls here.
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

    TBeachCampaignData* GetCampaignData() const
    {
        return CampaignData.Get();
    }

    TBeachSupplyData* GetSupplyData() const
    {
        return SupplyData.Get();
    }

    FBeachEventHub* GetEventHub() const
    {
        return EventHub;
    }

    FBeachStorageManager* GetStorageManager() const
    {
        return StorageManager.Get();
    }

    void BeginCombatPhase(float Now);
    void BeginAirCombatPhase(float Now);
    void EndCombatPhase();

    /**
     * Central combat entry for enemy health changes. Cross-module consequences
     * such as rewards and wave progression use the resolve methods below.
     */
    bool ApplyEnemyDamage(TBeachEnemyData& EnemyData, float Damage);

    /**
     * Resolves damage from one player projectile against one enemy data.
     * Returns true only when damage actually changed the target.
     */
    bool ApplyProjectileDamage(TBeachProjectileData& ProjectileData, TBeachEnemyData& EnemyData);

    /**
     * Removes a terminal enemy from the roster, applies rewards or base damage,
     * updates the wave gate, and finishes the match when hull reaches zero.
     */
    void ResolveWaveEnemy(ABeachEnemy* Enemy, bool bKilled);
    void ReportLostEnemy(ABeachEnemy* Enemy);
    bool RecoverGroundEnemy(ABeachEnemy* Enemy, int32 Attempt);
    bool IsEnemyLive(const ABeachEnemy* Enemy) const;
    void UpdateWaves();
    void EndMatchResult(bool bWon);
    void ApplyWebDebuff(float Now);
    void UseSupply(EBeachSupply Supply, float Now);
    void TickSupplyState(float Now);
    float GetFireIntervalScale(float Now) const;
    float GetRoundDamageScale(float Now) const;

#if !UE_BUILD_SHIPPING
    bool IsWaveRecoveryTest() const
    {
        return bWaveRecoveryTest;
    }

    TWeakObjectPtr<ABeachEnemy> GetRecoveryTestAnt() const
    {
        return RecoveryTestAnt;
    }
#endif

private:
    EBeachEnemyKind ChooseEnemyKind(const FBeachWaveConfig& WaveConfig, int32 SpawnOffset) const;
    bool FindGroundSpawn(
        const APawn* Pawn,
        float ForwardDistance,
        float Lateral,
        float Radius,
        float HalfHeight,
        const AActor* Ignore,
        FVector& Result) const;
    void RefreshLiveEnemies();
    void StartNextSegment();
    void SetSupplyMessage(const FString& Text, float Now);
    void PerformFirestorm();
    void PerformBirdStrike();

    TWeakObjectPtr<ABeachGameMode> OwnerGameMode;
    TWeakObjectPtr<UBeachDataSubsystem> DataSubsystem;
    FBeachEventHub* EventHub = nullptr;
    TUniquePtr<FBeachStorageManager> StorageManager;
    TUniquePtr<TBeachCampaignData> CampaignData;
    TUniquePtr<TBeachSupplyData> SupplyData;
    TMap<TWeakObjectPtr<ABeachEnemy>, EBeachEnemyKind> LiveEnemies;
    TArray<EBeachEnemyKind> RequeuedKinds;
    float NextSpawnTime = 0.f;
    int32 SpawnIndex = 0;
    int32 WaveSpawnCursor = 0;
    bool bInitialized = false;

#if !UE_BUILD_SHIPPING
    bool bWaveRecoveryTest = false;
    bool bDisplacedTestAnt = false;
    bool bLostTestAnt = false;
    TWeakObjectPtr<ABeachEnemy> RecoveryTestAnt;
#endif
};
