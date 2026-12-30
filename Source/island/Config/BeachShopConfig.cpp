#include "Config/BeachShopConfig.h"
#include "Config/BeachConfigIds.h"
#include "Resource/BeachResourceKeys.h"

#include <algorithm>

FBeachShopConfig::FBeachShopConfig(FName InConfigId, std::vector<FBeachShopProductConfig> InProducts)
    : FBeachConfig(InConfigId)
    , Products(MoveTemp(InProducts))
{
}

const FBeachShopProductConfig* FBeachShopConfig::Find(FName ProductId) const
{
    for (const FBeachShopProductConfig& Product : Products)
    {
        if (Product.ProductId == ProductId)
        {
            return &Product;
        }
    }
    return nullptr;
}

TUniquePtr<FBeachShopConfig> FBeachShopConfig::CreateDefaultConfig()
{
    std::vector<FBeachShopProductConfig> Products;
    auto AddSupply = [&Products](int32 Index, const TCHAR* Id, int32 Price, const TCHAR* Name, const TCHAR* Description, const TCHAR* Icon)
    {
        const int32 Key = BeachResourceKey::SupplyRiceWine + Index;
        FBeachShopProductConfig Product;
        Product.ProductId = FName(Id);
        Product.SortOrder = Index;
        Product.Name = Name;
        Product.Description = Description;
        Product.IconName = Icon;
        Product.Costs.push_back({BeachResourceKey::Gold, static_cast<double>(Price)});
        Product.Rewards.Add(FBeachReward::Fixed(Key, 1.0));
        Products.push_back(MoveTemp(Product));
    };
    AddSupply(0, TEXT("Shop.Supply.RiceWine"), 25, TEXT("米酒"), TEXT("恢复 35 点生命，清除蛛网等负面状态。"), TEXT("T_ItemWine"));
    AddSupply(1, TEXT("Shop.Supply.SpicyNoodles"), 35, TEXT("火鸡面"), TEXT("10 秒狂暴：伤害提升 50%，射速大幅提高。"), TEXT("T_ItemNoodles"));
    AddSupply(2, TEXT("Shop.Supply.Firestorm"), 50, TEXT("喷火"), TEXT("向地面瞄准位置释放火焰，重创附近地面敌人。"), TEXT("T_ItemFire"));
    AddSupply(3, TEXT("Shop.Supply.Birds"), 50, TEXT("飞鸟"), TEXT("召唤鸟群，攻击附近空中的蜻蜓骑兵。"), TEXT("T_ItemBird"));

    FBeachShopProductConfig Vanity;
    Vanity.ProductId = FName(TEXT("Shop.Vanity.201"));
    Vanity.Name = TEXT("旅行者皮肤");
    Vanity.Description = TEXT("使用 1 个面条代币兑换旅行者装扮。");
    Vanity.IconName = TEXT("T_SkinTraveller");
    Vanity.SortOrder = 100;
    Vanity.Costs.push_back({BeachResourceKey::NoodleToken, 1.0});
    Vanity.Rewards.Add(FBeachReward::Fixed(BeachResourceKey::Vanity201, 1.0));
    Vanity.bAutoEquipOnAcquire = true;
    Products.push_back(MoveTemp(Vanity));

    std::stable_sort(Products.begin(), Products.end(), [](const FBeachShopProductConfig& A, const FBeachShopProductConfig& B)
    {
        return A.SortOrder < B.SortOrder;
    });
    return MakeUnique<FBeachShopConfig>(BeachConfigIds::ShopDefault, MoveTemp(Products));
}
