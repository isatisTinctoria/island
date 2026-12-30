#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Data/BeachBestiaryDataHandler.h"
#include "Data/BeachResourceDataHandler.h"
#include "Data/BeachShopDataHandler.h"
#include "Data/BeachVanityDataHandler.h"
#include "Logic/BeachBestiaryLogic.h"
#include "Logic/BeachShopLogic.h"
#include "Reward/BeachRewardService.h"
#include "Resource/BeachTaskStatistics.h"
#include "System/BeachDataSubsystem.h"
#include "Storage/BeachStorageManager.h"
#include "BeachOutGameSubsystem.generated.h"

/** 全部局外运行时 Data 与服务的 GameInstance 级拥有者。Data 跨关卡/菜单/UI 变化存活，只在 GameInstance 关闭时销毁。 */
UCLASS()
class ISLAND_API UBeachOutGameSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    bool IsReady() const { return bReady; }
    bool LoadProfile(const FString& Username);
    static FString MakeProfileSlot(const FString& Username);
    const FString& GetCurrentProfileName() const { return CurrentProfileName; }
    TBeachResourceData* GetResourceData() const { return ResourceData.Pin().Get(); }
    TBeachVanityData* GetVanityData() const { return VanityData.Pin().Get(); }
    TBeachShopData* GetShopData() const { return ShopData.Pin().Get(); }
    TBeachBestiaryData* GetBestiaryData() const { return BestiaryData.Pin().Get(); }
    TBeachRewardService* GetRewardService() { return &RewardService; }
    TBeachTaskStatisticsService* GetStatistics() { return &Statistics; }
    TBeachShopLogic* GetShopLogic() { return &ShopLogic; }

    bool TryConsumeSupply(EBeachSupply Supply);
    void ReportEnemyKilled(EBeachEnemyKind Kind, double Count = 1.0);
    bool ReportVictoryReward();
    FBeachPurchaseResult PurchaseProduct(FName ProductId);
    bool ExecuteShopAction(FName ProductId);
    bool SaveAll();

private:
    void ResetRuntime();
    void HandleResourceChanged(int32 Key, double Count);
    void HandleVanityChanged(int32 Key, int32 OldStatus, int32 NewStatus);
    const FBeachEnemyConfig* FindEnemyConfig(EBeachEnemyKind Kind) const;

    UPROPERTY() TObjectPtr<UBeachDataSubsystem> ConfigSubsystem;
    class FBeachSaveGameBackend* Backend = nullptr;
    TUniquePtr<FBeachStorageManager> StorageManager;
    TUniquePtr<TBeachResourceDataHandler> ResourceHandler;
    TUniquePtr<TBeachVanityDataHandler> VanityHandler;
    TUniquePtr<TBeachShopDataHandler> ShopHandler;
    TUniquePtr<TBeachBestiaryDataHandler> BestiaryHandler;
    TBeachDataHandle<TBeachResourceData> ResourceData;
    TBeachDataHandle<TBeachVanityData> VanityData;
    TBeachDataHandle<TBeachShopData> ShopData;
    TBeachDataHandle<TBeachBestiaryData> BestiaryData;
    TBeachRewardService RewardService;
    TBeachTaskStatisticsService Statistics;
    TBeachBestiaryLogic BestiaryLogic;
    TBeachShopLogic ShopLogic;
    bool bReady = false;
    FString CurrentProfileName;
    FString CurrentSlot;
    FDelegateHandle ResourceChangedHandle;
    FDelegateHandle VanityChangedHandle;
};
