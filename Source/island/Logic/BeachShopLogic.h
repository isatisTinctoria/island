#pragma once

#include "Data/BeachResourceData.h"
#include "Data/BeachShopData.h"
#include "Data/BeachVanityData.h"
#include "Reward/BeachRewardService.h"

struct FBeachPurchaseResult
{
    bool bSuccess = false;
    bool bPersistPending = false;
    EBeachPurchaseFailure Failure = EBeachPurchaseFailure::None;
};

/** Long-lived shop coordinator; only ShopLogic mutates ShopData derived view state. */
class TBeachShopLogic final
{
public:
    void Bind(TBeachShopData* InData, TBeachResourceData* InResource, TBeachVanityData* InVanity, TBeachRewardService* InRewards);
    void Refresh();
    FBeachPurchaseResult Purchase(FName ProductId);
    bool ExecuteAction(FName ProductId);
    bool CanPerform(const FBeachShopItemData& Item) const;

private:
    int32 OwnedCount(const FBeachShopItemData& Item) const;
    void RefreshItem(FBeachShopItemData& Item) const;

    TBeachShopData* Data = nullptr;
    TBeachResourceData* Resource = nullptr;
    TBeachVanityData* Vanity = nullptr;
    TBeachRewardService* Rewards = nullptr;
};
