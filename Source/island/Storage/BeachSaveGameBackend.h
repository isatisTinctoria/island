#pragma once

#include "CoreMinimal.h"
#include "Storage/BeachStorageManager.h"
#include "Storage/BeachProfileSaveGame.h"
#include "UObject/StrongObjectPtr.h"

/** Concrete USaveGame backend. CacheData is encoded as stable record lines. */
class FBeachSaveGameBackend final : public IBeachStorageBackend
{
public:
    explicit FBeachSaveGameBackend(const FString& InSlotName) : SlotName(InSlotName) {}
    virtual bool Load(TArray<FBeachStorageRecord>& OutRecords) override;
    virtual bool Save(const TArray<FBeachStorageRecord>& Records) override;
    const FString& GetSlotName() const { return SlotName; }

private:
    FString SlotName;
    TStrongObjectPtr<UBeachProfileSaveGame> SaveObject;
};
