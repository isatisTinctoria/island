#pragma once

#include "Config/BeachShopConfig.h"
#include "Data/BeachData.h"

#include <unordered_map>

enum class EBeachShopItemAction : uint8
{
    Disabled,
    Buy,
    Equip,
    Unequip
};

enum class EBeachPurchaseFailure : uint8
{
    None,
    UnknownProduct,
    LimitReached,
    InsufficientCurrency,
    AlreadyOwned,
    DeliveryRejected
};

struct FBeachShopItemData
{
    FName ProductId;
    FString Name;
    FString Description;
    FString IconName;
    int32 SortOrder = 0;
    std::vector<FBeachShopCost> Costs;
    FBeachRewardList Rewards;
    bool bAutoEquipOnAcquire = false;
    int32 MaxOwned = -1;
    int32 MaxPurchaseCount = -1;
    int32 PurchaseCount = 0;
    int32 OwnedCount = 0;
    bool bCanExecute = false;
    EBeachShopItemAction Action = EBeachShopItemAction::Disabled;
    EBeachPurchaseFailure FailureReason = EBeachPurchaseFailure::None;
};

DECLARE_MULTICAST_DELEGATE(FBeachShopChangedEvent);

/** Session-lived read model: Config materialized here, UI never reads Config or other Data. */
class TBeachShopData final : public TBeachData<FBeachShopConfig>
{
    using Base = TBeachData<FBeachShopConfig>;

public:
    const std::vector<FBeachShopItemData>& GetItems() const { return items; }
    /** Mutation is restricted to the owning ShopLogic refresh path. */
    std::vector<FBeachShopItemData>& GetMutableItems() { return items; }
    FBeachShopItemData* FindMutable(FName ProductId);
    const FBeachShopItemData* Find(FName ProductId) const;
    bool IncrementPurchaseCount(FName ProductId);
    void NotifyChanged() const { OnChangedEvent.Broadcast(); }

    void Initialize() override { Base::Initialize(); }
    FBeachCacheData ToCacheData() override
    {
        cacheData.clear();
        FBeachCacheMap Map;
        for (const FBeachShopItemData& Item : items)
        {
            if (Item.PurchaseCount > 0)
            {
                Map.emplace(TCHAR_TO_UTF8(*Item.ProductId.ToString()), FBeachCacheValue(static_cast<int32>(Item.PurchaseCount)));
            }
        }
        cacheData.setMap("purchase_counts", MoveTemp(Map));
        return Base::ToCacheData();
    }
    void OnDestroy() override { items.clear(); Base::OnDestroy(); }

protected:
    void ReloadDataByConfig() override
    {
        Base::ReloadDataByConfig();
        items.clear();
        if (!config) return;
        for (const FBeachShopProductConfig& Source : config->GetProducts())
        {
            FBeachShopItemData Item;
            Item.ProductId = Source.ProductId;
            Item.Name = Source.Name;
            Item.Description = Source.Description;
            Item.IconName = Source.IconName;
            Item.SortOrder = Source.SortOrder;
            Item.Costs = Source.Costs;
            Item.Rewards = Source.Rewards;
            Item.bAutoEquipOnAcquire = Source.bAutoEquipOnAcquire;
            Item.MaxOwned = Source.MaxOwned;
            Item.MaxPurchaseCount = Source.MaxPurchaseCount;
            items.push_back(MoveTemp(Item));
        }
    }
    void ReloadDataByData(const FBeachCacheData& InData) override
    {
        Base::ReloadDataByData(InData);
        FBeachCacheMap Map;
        if (!InData.tryGetMap("purchase_counts", Map)) return;
        for (const auto& Pair : Map)
        {
            const int32* Count = std::get_if<int32>(&Pair.second.Value);
            if (!Count || *Count < 0) continue;
            for (FBeachShopItemData& Item : items)
            {
                if (std::string(TCHAR_TO_UTF8(*Item.ProductId.ToString())) == Pair.first)
                {
                    Item.PurchaseCount = *Count;
                    break;
                }
            }
        }
    }
    void UpdateValue() override {}

private:
    std::vector<FBeachShopItemData> items;

public:
    mutable FBeachShopChangedEvent OnChangedEvent;
};
