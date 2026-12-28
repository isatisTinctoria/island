#pragma once

#include "CoreMinimal.h"
#include "Data/BeachCacheData.h"

struct FBeachStorageRecord
{
    FGuid Guid;
    FName Domain;
    FName ConfigId;
    int32 SchemaVersion = 1;
    FBeachCacheData CacheData;
};

/**
 * Persistence boundary. Implementations may use USaveGame or another format;
 * runtime Data and the storage manager never depend on the concrete backend.
 */
class IBeachStorageBackend
{
public:
    virtual ~IBeachStorageBackend() = default;

    virtual bool Load(TArray<FBeachStorageRecord>& OutRecords) = 0;
    virtual bool Save(const TArray<FBeachStorageRecord>& Records) = 0;
};

/**
 * Logic-owned storage manager.
 *
 * Changes are queued during a frame, merged into the in-memory shadow at
 * EndFrame, and only written through the backend when FlushToDisk is called.
 * Queueing the same GUID twice in one frame keeps the last operation.
 */
class FBeachStorageManager
{
public:
    bool Initialize(IBeachStorageBackend* InBackend = nullptr);
    void Shutdown();

    bool QueueSave(FBeachStorageRecord Record);
    bool QueueDelete(const FGuid& Guid);

    template <class TData>
    bool QueueData(FName Domain, TData& Data)
    {
        if (Data.config == nullptr || !Data.GetGuid().IsValid())
        {
            return false;
        }

        FBeachStorageRecord Record;
        Record.Guid = Data.GetGuid();
        Record.Domain = Domain;
        Record.ConfigId = Data.config->GetConfigId();
        Record.CacheData = Data.ToCacheData();
        return QueueSave(MoveTemp(Record));
    }

    // Merge this frame's pending operations into the in-memory shadow.
    void EndFrame();

    // Commit pending first, then send the whole shadow to the backend if dirty.
    bool FlushToDisk();

    bool IsInitialized() const;
    bool IsDirtyForDisk() const;
    const FBeachStorageRecord* FindSaved(const FGuid& Guid) const;
    bool TryGetCache(const FGuid& Guid, FBeachCacheData& OutCacheData) const;
    int32 NumSavedRecords() const;
    int32 NumPendingChanges() const;
    int32 GetCommitCount() const;

private:
    struct FPendingChange
    {
        bool bDelete = false;
        FBeachStorageRecord Record;
    };

    IBeachStorageBackend* Backend = nullptr;
    TMap<FGuid, FBeachStorageRecord> SavedRecords;
    TMap<FGuid, FPendingChange> PendingChanges;
    bool bInitialized = false;
    bool bDirtyForDisk = false;
    int32 CommitCount = 0;
};
