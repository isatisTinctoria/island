#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Data/BeachEnemyData.h"
#include "Data/BeachProjectileData.h"
#include "Storage/BeachStorageManager.h"
#include "BeachLogicCluster.generated.h"

class FBeachEventHub;
class UBeachDataSubsystem;

/**
 * Single orchestration entry for cross-module gameplay logic.
 *
 * Foundation skeleton only: it owns no gameplay rules yet. Combat, campaign,
 * economy, and flow rules will be moved here in later vertical slices while
 * Object and UI classes communicate only through its facade and the event hub.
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

    FBeachEventHub* GetEventHub() const
    {
        return EventHub;
    }

    FBeachStorageManager* GetStorageManager() const
    {
        return StorageManager.Get();
    }

    /**
     * Central combat entry for enemy health changes. Cross-module reactions
     * such as rewards and wave progression will be attached here.
     */
    bool ApplyEnemyDamage(TBeachEnemyData& EnemyData, float Damage);

    /**
     * Resolves damage from one player projectile against one enemy data.
     * Returns true only when damage actually changed the target.
     */
    bool ApplyProjectileDamage(TBeachProjectileData& ProjectileData, TBeachEnemyData& EnemyData);

private:
    TWeakObjectPtr<UBeachDataSubsystem> DataSubsystem;
    FBeachEventHub* EventHub = nullptr;
    TUniquePtr<FBeachStorageManager> StorageManager;
    bool bInitialized = false;
};
