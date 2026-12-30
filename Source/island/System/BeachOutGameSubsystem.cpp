#include "System/BeachOutGameSubsystem.h"
#include "BeachCampaign.h"
#include "Config/BeachConfigIds.h"
#include "Resource/BeachResourceKeys.h"
#include "Storage/BeachSaveGameBackend.h"

namespace
{
    const FGuid ResourceGuid(0x10000001, 0xA1000001, 0xB1000001, 0xC1000001);
    const FGuid VanityGuid(0x10000002, 0xA1000002, 0xB1000002, 0xC1000002);
    const FGuid ShopGuid(0x10000003, 0xA1000003, 0xB1000003, 0xC1000003);
    const FGuid BestiaryGuid(0x10000004, 0xA1000004, 0xB1000004, 0xC1000004);
}

void UBeachOutGameSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    Collection.InitializeDependency<UBeachDataSubsystem>();
    ConfigSubsystem = GetGameInstance() ? GetGameInstance()->GetSubsystem<UBeachDataSubsystem>() : nullptr;
    if (!ConfigSubsystem || !ConfigSubsystem->IsReady()
        || !ConfigSubsystem->GetResourceConfig() || !ConfigSubsystem->GetVanityConfig()
        || !ConfigSubsystem->GetShopConfig() || !ConfigSubsystem->GetBestiaryConfig()
        || !ConfigSubsystem->GetProfileDefaultsConfig())
    {
        return;
    }
    ResourceHandler = MakeUnique<TBeachResourceDataHandler>();
    VanityHandler = MakeUnique<TBeachVanityDataHandler>();
    ShopHandler = MakeUnique<TBeachShopDataHandler>();
    BestiaryHandler = MakeUnique<TBeachBestiaryDataHandler>();
    if (!ResourceHandler->Initialize({ConfigSubsystem->GetResourceConfig()})
        || !VanityHandler->Initialize({ConfigSubsystem->GetVanityConfig()})
        || !ShopHandler->Initialize({ConfigSubsystem->GetShopConfig()})
        || !BestiaryHandler->Initialize({ConfigSubsystem->GetBestiaryConfig()}))
    {
        ResetRuntime();
        return;
    }
    ResourceData = ResourceHandler->CreateData(BeachConfigIds::ResourcePlayer, ResourceGuid);
    VanityData = VanityHandler->CreateData(BeachConfigIds::VanityPlayer, VanityGuid);
    ShopData = ShopHandler->CreateData(BeachConfigIds::ShopDefault, ShopGuid);
    BestiaryData = BestiaryHandler->CreateData(BeachConfigIds::BestiaryDefault, BestiaryGuid);
    if (!ResourceData.IsValid() || !VanityData.IsValid() || !ShopData.IsValid() || !BestiaryData.IsValid())
    {
        ResetRuntime();
        return;
    }
    ResourceData->InitializeFromDefaults(*ConfigSubsystem->GetProfileDefaultsConfig());
    VanityData->InitializeFromDefaults(*ConfigSubsystem->GetProfileDefaultsConfig());
    RewardService.Bind(ResourceData.Pin().Get(), VanityData.Pin().Get());
    BestiaryLogic.Bind(BestiaryData.Pin().Get(), &Statistics);
    ShopLogic.Bind(ShopData.Pin().Get(), ResourceData.Pin().Get(), VanityData.Pin().Get(), &RewardService);
    ResourceChangedHandle=ResourceData->OnChangedEvent.AddUObject(this,&UBeachOutGameSubsystem::HandleResourceChanged);
    VanityChangedHandle=VanityData->OnChangedEvent.AddUObject(this,&UBeachOutGameSubsystem::HandleVanityChanged);
    bReady = true;
}

bool UBeachOutGameSubsystem::LoadProfile(const FString& Username)
{
    if (!bReady || Username.IsEmpty() || !ResourceData.IsValid() || !VanityData.IsValid() || !ShopData.IsValid() || !BestiaryData.IsValid()) return false;
    const FString Slot=MakeProfileSlot(Username);
    if (CurrentSlot==Slot && StorageManager.IsValid() && StorageManager->IsInitialized()) return true;
    if (StorageManager.IsValid() && StorageManager->IsInitialized())
    {
        if (StorageManager->IsDirtyForDisk()) StorageManager->FlushToDisk();
        StorageManager->Shutdown();
    }
    StorageManager.Reset();
    delete Backend;
    Backend=new FBeachSaveGameBackend(Slot);
    StorageManager=MakeUnique<FBeachStorageManager>();
    if (!StorageManager->Initialize(Backend))
    {
        StorageManager.Reset(); delete Backend; Backend=nullptr; return false;
    }
    FBeachCacheData Cache;
    bool bNewSave=false;
    if (StorageManager->TryGetCache(ResourceGuid,Cache)) ResourceData->ReloadData(Cache);
    else { ResourceData->InitializeFromDefaults(*ConfigSubsystem->GetProfileDefaultsConfig()); bNewSave=true; }
    if (StorageManager->TryGetCache(VanityGuid,Cache)) VanityData->ReloadData(Cache);
    else { VanityData->InitializeFromDefaults(*ConfigSubsystem->GetProfileDefaultsConfig()); bNewSave=true; }
    if (StorageManager->TryGetCache(ShopGuid,Cache)) ShopData->ReloadData(Cache); else bNewSave=true;
    if (StorageManager->TryGetCache(BestiaryGuid,Cache)) BestiaryData->ReloadData(Cache); else bNewSave=true;
    CurrentProfileName=Username;
    CurrentSlot=Slot;
    ShopLogic.Refresh();
    if (bNewSave) SaveAll();
    return true;
}

FString UBeachOutGameSubsystem::MakeProfileSlot(const FString& Username)
{
    return FString::Printf(TEXT("BeachOutGameV1_%08x"),FCrc::StrCrc32(*Username));
}

void UBeachOutGameSubsystem::Deinitialize()
{
    ResetRuntime();
    ConfigSubsystem = nullptr;
    Super::Deinitialize();
}

void UBeachOutGameSubsystem::ResetRuntime()
{
    bReady = false;
    if (ResourceData.IsValid() && ResourceChangedHandle.IsValid()) ResourceData->OnChangedEvent.Remove(ResourceChangedHandle);
    if (VanityData.IsValid() && VanityChangedHandle.IsValid()) VanityData->OnChangedEvent.Remove(VanityChangedHandle);
    ResourceChangedHandle.Reset(); VanityChangedHandle.Reset();
    CurrentProfileName.Empty(); CurrentSlot.Empty();
    if (StorageManager.IsValid() && StorageManager->IsInitialized())
    {
        if (StorageManager->IsDirtyForDisk()) StorageManager->FlushToDisk();
        StorageManager->Shutdown();
    }
    StorageManager.Reset();
    delete Backend;
    Backend = nullptr;
    BestiaryLogic.Unbind();
    RewardService.Bind(nullptr, nullptr);
    ShopLogic.Bind(nullptr, nullptr, nullptr, nullptr);
    if (BestiaryHandler.IsValid()) BestiaryHandler->DestroyAllData();
    if (ShopHandler.IsValid()) ShopHandler->DestroyAllData();
    if (VanityHandler.IsValid()) VanityHandler->DestroyAllData();
    if (ResourceHandler.IsValid()) ResourceHandler->DestroyAllData();
    if (BestiaryHandler.IsValid()) BestiaryHandler->Deinitialize();
    if (ShopHandler.IsValid()) ShopHandler->Deinitialize();
    if (VanityHandler.IsValid()) VanityHandler->Deinitialize();
    if (ResourceHandler.IsValid()) ResourceHandler->Deinitialize();
    BestiaryHandler.Reset();
    ShopHandler.Reset();
    VanityHandler.Reset();
    ResourceHandler.Reset();
    ResourceData.Reset();
    VanityData.Reset();
    ShopData.Reset();
    BestiaryData.Reset();
}

const FBeachEnemyConfig* UBeachOutGameSubsystem::FindEnemyConfig(EBeachEnemyKind Kind) const
{
    if (!ConfigSubsystem) return nullptr;
    const FName Id = BeachEnemyConfigId(Kind);
    for (const FBeachEnemyConfig* Enemy : ConfigSubsystem->GetEnemyConfigs())
    {
        if (Enemy && Enemy->GetConfigId() == Id) return Enemy;
    }
    return nullptr;
}

bool UBeachOutGameSubsystem::TryConsumeSupply(EBeachSupply Supply)
{
    if (!bReady || !ResourceData.IsValid()) return false;
    const int32 Key = static_cast<int32>(BeachResourceKey::SupplyRiceWine) + static_cast<int32>(Supply);
    const bool bSpent = ResourceData->TrySpend(Key, 1.0);
    if (bSpent) SaveAll();
    return bSpent;
}

void UBeachOutGameSubsystem::ReportEnemyKilled(EBeachEnemyKind Kind, double Count)
{
    if (!bReady || !ResourceData.IsValid()) return;
    if (const FBeachEnemyConfig* Enemy = FindEnemyConfig(Kind))
    {
        FBeachRewardList Rewards;
        Rewards.Add(FBeachReward::Fixed(BeachResourceKey::Gold, static_cast<double>(Enemy->GoldReward) * Count));
        RewardService.ClaimRewards(Rewards);
    }
    Statistics.ReportEnemyKilled(Kind, Count);
    SaveAll();
}

bool UBeachOutGameSubsystem::ReportVictoryReward()
{
    if (!bReady || !ResourceData.IsValid()) return false;
    FBeachRewardList Rewards;
    Rewards.Add(FBeachReward::Fixed(BeachResourceKey::NoodleToken, 1.0));
    const bool bGranted = RewardService.ClaimRewards(Rewards).bSuccess;
    if (bGranted) SaveAll();
    return bGranted;
}

bool UBeachOutGameSubsystem::SaveAll()
{
    if (!bReady || !StorageManager.IsValid() || !ResourceData.IsValid() || !VanityData.IsValid() || !ShopData.IsValid() || !BestiaryData.IsValid())
        return false;
    StorageManager->QueueData(FName(TEXT("OutGame.Resource")), *ResourceData.Pin());
    StorageManager->QueueData(FName(TEXT("OutGame.Vanity")), *VanityData.Pin());
    StorageManager->QueueData(FName(TEXT("OutGame.Shop")), *ShopData.Pin());
    StorageManager->QueueData(FName(TEXT("OutGame.Bestiary")), *BestiaryData.Pin());
    StorageManager->EndFrame();
    return StorageManager->FlushToDisk();
}

FBeachPurchaseResult UBeachOutGameSubsystem::PurchaseProduct(FName ProductId)
{
    const FBeachPurchaseResult Result = ShopLogic.Purchase(ProductId);
    if (Result.bSuccess) SaveAll();
    return Result;
}

bool UBeachOutGameSubsystem::ExecuteShopAction(FName ProductId)
{
    const bool bChanged = ShopLogic.ExecuteAction(ProductId);
    if (bChanged) SaveAll();
    return bChanged;
}

void UBeachOutGameSubsystem::HandleResourceChanged(int32 Key,double Count)
{
    if (bReady) ShopLogic.Refresh();
}

void UBeachOutGameSubsystem::HandleVanityChanged(int32 Key,int32 OldStatus,int32 NewStatus)
{
    if (bReady) ShopLogic.Refresh();
}
