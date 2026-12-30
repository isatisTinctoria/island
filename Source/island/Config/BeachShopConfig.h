#pragma once

#include "Config/BeachConfig.h"
#include "Reward/BeachRewardList.h"

#include <vector>

struct FBeachShopCost
{
    int32 CurrencyType = 0;
    double Count = 0.0;
};

struct FBeachShopProductConfig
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
};

class FBeachShopConfig final : public FBeachConfig
{
public:
    explicit FBeachShopConfig(FName InConfigId, std::vector<FBeachShopProductConfig> InProducts);
    const std::vector<FBeachShopProductConfig>& GetProducts() const { return Products; }
    const FBeachShopProductConfig* Find(FName ProductId) const;
    static TUniquePtr<FBeachShopConfig> CreateDefaultConfig();

private:
    const std::vector<FBeachShopProductConfig> Products;
};
