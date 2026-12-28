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
#include "Data/BeachTurretData.h"
#include "Data/BeachTurretDataHandler.h"
#include "Storage/BeachStorageManager.h"
#include "BeachLogicCluster.generated.h"

class ABeachEnemy;
class ABeachGameMode;
class FBeachEventHub;
class UBeachDataSubsystem;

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
    bool NotifyTurretShot(const TBeachDataHandle<const TBeachTurretData>& TurretData, float Now, float IntervalScale);

    /** Creates one projectile Data object for a presentation shot. */
    TBeachDataHandle<const TBeachProjectileData> CreatePlayerProjectileData(float DamageScale);
    bool TryResolveProjectile(const TBeachDataHandle<const TBeachProjectileData>& ProjectileData);
    bool ReleaseProjectileData(const TBeachDataHandle<const TBeachProjectileData>& ProjectileData);

    /** Creates and scales one enemy Data object; presentation receives only the weak handle. */
    TBeachDataHandle<const TBeachEnemyData> CreateEnemyData(EBeachEnemyKind Kind, float HealthScale, float SpeedScale, float DamageScale);

    /**
     * Removes a terminal enemy from the roster, applies rewards or base damage,
     * updates the wave gate, and finishes the match when hull reaches zero.
     */
    void ResolveWaveEnemy(const TBeachDataHandle<const TBeachEnemyData>& EnemyData, bool bKilled);
    void ReportLostEnemy(const TBeachDataHandle<const TBeachEnemyData>& EnemyData);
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
    TSharedPtr<TBeachEnemyData> FindMutableEnemy(const TBeachDataHandle<const TBeachEnemyData>& EnemyData) const;
    TSharedPtr<TBeachProjectileData> FindMutableProjectile(const TBeachDataHandle<const TBeachProjectileData>& ProjectileData) const;
    TSharedPtr<TBeachTurretData> FindMutableTurret(const TBeachDataHandle<const TBeachTurretData>& InTurretData) const;

    TWeakObjectPtr<ABeachGameMode> OwnerGameMode;
    TWeakObjectPtr<UBeachDataSubsystem> DataSubsystem;
    FBeachEventHub* EventHub = nullptr;
    TUniquePtr<FBeachStorageManager> StorageManager;
    TUniquePtr<TBeachEnemyDataHandler> EnemyHandler;
    TUniquePtr<TBeachTurretDataHandler> TurretHandler;
    TUniquePtr<TBeachProjectileDataHandler> ProjectileHandler;
    TUniquePtr<TBeachCampaignDataHandler> CampaignHandler;
    TUniquePtr<TBeachSupplyDataHandler> SupplyHandler;
    TBeachDataHandle<TBeachCampaignData> CampaignData;
    TBeachDataHandle<TBeachSupplyData> SupplyData;
    TBeachDataHandle<TBeachTurretData> TurretData;
    TMap<FGuid, EBeachEnemyKind> LiveEnemies;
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
