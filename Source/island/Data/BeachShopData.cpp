#include "Data/BeachShopData.h"

FBeachShopItemData* TBeachShopData::FindMutable(FName ProductId)
{
    for (FBeachShopItemData& Item : items) if (Item.ProductId == ProductId) return &Item;
    return nullptr;
}

const FBeachShopItemData* TBeachShopData::Find(FName ProductId) const
{
    for (const FBeachShopItemData& Item : items) if (Item.ProductId == ProductId) return &Item;
    return nullptr;
}

bool TBeachShopData::IncrementPurchaseCount(FName ProductId)
{
    if (FBeachShopItemData* Item = FindMutable(ProductId))
    {
        ++Item->PurchaseCount;
        return true;
    }
    return false;
}
