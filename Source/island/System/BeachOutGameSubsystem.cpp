#include "System/BeachOutGameSubsystem.h"
#include "BeachCampaign.h"
#include "Config/BeachConfigIds.h"
#include "Resource/BeachResourceKeys.h"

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
    ResourceData = ResourceHandler->CreateData(BeachConfigIds::ResourcePlayer);
    VanityData = VanityHandler->CreateData(BeachConfigIds::VanityPlayer);
    ShopData = ShopHandler->CreateData(BeachConfigIds::ShopDefault);
    BestiaryData = BestiaryHandler->CreateData(BeachConfigIds::BestiaryDefault);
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
    bReady = true;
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
    return ResourceData->TrySpend(Key, 1.0);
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
}

bool UBeachOutGameSubsystem::ReportVictoryReward()
{
    if (!bReady || !ResourceData.IsValid()) return false;
    FBeachRewardList Rewards;
    Rewards.Add(FBeachReward::Fixed(BeachResourceKey::NoodleToken, 1.0));
    return RewardService.ClaimRewards(Rewards).bSuccess;
}
