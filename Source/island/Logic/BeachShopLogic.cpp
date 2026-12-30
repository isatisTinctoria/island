#include "Logic/BeachShopLogic.h"

#include <cmath>

void TBeachShopLogic::Bind(TBeachShopData* InData, TBeachResourceData* InResource, TBeachVanityData* InVanity, TBeachRewardService* InRewards)
{
    Data = InData; Resource = InResource; Vanity = InVanity; Rewards = InRewards;
    Refresh();
}

int32 TBeachShopLogic::OwnedCount(const FBeachShopItemData& Item) const
{
    if (!Resource || !Vanity) return 0;
    const std::vector<FBeachReward>& List = Item.Rewards.GetRewards();
    if (List.empty()) return 0;
    const FBeachReward& Reward = List.front();
    if (BeachResourceKey::IsVanity(Reward.Type))
        return Vanity->GetStatus(Reward.Type) == FBeachVanityStatus::Lock ? 0 : 1;
    return static_cast<int32>(Resource->Get(Reward.Type));
}

void TBeachShopLogic::RefreshItem(FBeachShopItemData& Item) const
{
    Item.OwnedCount = OwnedCount(Item);
    Item.FailureReason = EBeachPurchaseFailure::None;
    Item.bCanExecute = false;
    Item.Action = EBeachShopItemAction::Disabled;
    if (Item.MaxPurchaseCount >= 0 && Item.PurchaseCount >= Item.MaxPurchaseCount)
    {
        Item.FailureReason = EBeachPurchaseFailure::LimitReached;
        return;
    }
    if (Item.MaxOwned >= 0 && Item.OwnedCount >= Item.MaxOwned)
    {
        Item.FailureReason = EBeachPurchaseFailure::LimitReached;
        return;
    }
    bool bVanity = false;
    int32 VanityKey = 0;
    for (const FBeachReward& Reward : Item.Rewards.GetRewards())
    {
        if (BeachResourceKey::IsVanity(Reward.Type)) { bVanity = true; VanityKey = Reward.Type; break; }
    }
    if (bVanity && Vanity)
    {
        const int32 Status = Vanity->GetStatus(VanityKey);
        if (Status == FBeachVanityStatus::DressOn)
        {
            Item.Action = EBeachShopItemAction::Unequip; Item.bCanExecute = true; return;
        }
        if (Status == FBeachVanityStatus::Unlock)
        {
            Item.Action = EBeachShopItemAction::Equip; Item.bCanExecute = true; return;
        }
    }
    if (!Resource || !Rewards) return;
    for (const FBeachShopCost& Cost : Item.Costs)
    {
        if (!std::isfinite(Cost.Count) || Cost.Count < 0.0 || Resource->Get(Cost.CurrencyType) < Cost.Count)
        {
            Item.FailureReason = EBeachPurchaseFailure::InsufficientCurrency; return;
        }
    }
    if (!Rewards->ValidateClaim(Item.Rewards))
    {
        Item.FailureReason = EBeachPurchaseFailure::DeliveryRejected; return;
    }
    Item.Action = EBeachShopItemAction::Buy;
    Item.bCanExecute = true;
}

void TBeachShopLogic::Refresh()
{
    if (!Data) return;
    for (FBeachShopItemData& Item : const_cast<std::vector<FBeachShopItemData>&>(Data->GetItems()))
    {
        RefreshItem(Item);
    }
    Data->NotifyChanged();
}

bool TBeachShopLogic::CanPerform(const FBeachShopItemData& Item) const
{
    return Item.bCanExecute && Item.Action != EBeachShopItemAction::Disabled;
}

FBeachPurchaseResult TBeachShopLogic::Purchase(FName ProductId)
{
    FBeachPurchaseResult Result;
    if (!Data || !Resource || !Vanity || !Rewards) { Result.Failure = EBeachPurchaseFailure::DeliveryRejected; return Result; }
    FBeachShopItemData* Item = Data->FindMutable(ProductId);
    if (!Item) { Result.Failure = EBeachPurchaseFailure::UnknownProduct; return Result; }
    RefreshItem(*Item);
    if (Item->Action != EBeachShopItemAction::Buy)
    {
        Result.Failure = Item->FailureReason != EBeachPurchaseFailure::None ? Item->FailureReason : EBeachPurchaseFailure::DeliveryRejected;
        return Result;
    }
    if (!Rewards->ValidateClaim(Item->Rewards, nullptr))
    {
        Result.Failure = EBeachPurchaseFailure::DeliveryRejected; return Result;
    }
    std::vector<std::pair<int32, double>> Snapshot;
    for (const FBeachShopCost& Cost : Item->Costs)
    {
        Snapshot.push_back({Cost.CurrencyType, Resource->Get(Cost.CurrencyType)});
        if (!Resource->TrySpend(Cost.CurrencyType, Cost.Count))
        {
            for (const auto& Previous : Snapshot) Resource->SetValue(Previous.first, Previous.second);
            Result.Failure = EBeachPurchaseFailure::InsufficientCurrency;
            Refresh(); return Result;
        }
    }
    const FBeachRewardClaimResult Claim = Rewards->ClaimRewards(Item->Rewards);
    if (!Claim.bSuccess)
    {
        for (const auto& Previous : Snapshot) Resource->SetValue(Previous.first, Previous.second);
        Result.Failure = EBeachPurchaseFailure::DeliveryRejected;
        Refresh(); return Result;
    }
    if (Item->bAutoEquipOnAcquire)
    {
        for (const FBeachReward& Reward : Item->Rewards.GetRewards())
        {
            if (BeachResourceKey::IsVanity(Reward.Type)) { Vanity->Equip(Reward.Type); break; }
        }
    }
    Data->IncrementPurchaseCount(ProductId);
    Result.bSuccess = true;
    Refresh();
    return Result;
}

bool TBeachShopLogic::ExecuteAction(FName ProductId)
{
    if (!Data) return false;
    FBeachShopItemData* Item = Data->FindMutable(ProductId);
    if (!Item) return false;
    RefreshItem(*Item);
    if (Item->Action == EBeachShopItemAction::Buy) return Purchase(ProductId).bSuccess;
    if (Item->Action == EBeachShopItemAction::Equip || Item->Action == EBeachShopItemAction::Unequip)
    {
        for (const FBeachReward& Reward : Item->Rewards.GetRewards())
        {
            if (BeachResourceKey::IsVanity(Reward.Type))
            {
                const bool bChanged = Vanity && Vanity->Toggle(Reward.Type);
                Refresh();
                return bChanged;
            }
        }
    }
    return false;
}
