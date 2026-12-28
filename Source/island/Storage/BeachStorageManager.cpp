#include "Storage/BeachStorageManager.h"

bool FBeachStorageManager::Initialize(IBeachStorageBackend* InBackend)
{
    Backend = InBackend;
    SavedRecords.Reset();
    PendingChanges.Reset();
    bDirtyForDisk = false;
    CommitCount = 0;
    bInitialized = false;

    if (Backend != nullptr)
    {
        TArray<FBeachStorageRecord> LoadedRecords;
        if (!Backend->Load(LoadedRecords))
        {
            return false;
        }

        for (FBeachStorageRecord& Record : LoadedRecords)
        {
            if (!Record.Guid.IsValid() || SavedRecords.Contains(Record.Guid))
            {
                return false;
            }
            SavedRecords.Add(Record.Guid, MoveTemp(Record));
        }
    }

    bInitialized = true;
    return true;
}

void FBeachStorageManager::Shutdown()
{
    PendingChanges.Reset();
    SavedRecords.Reset();
    Backend = nullptr;
    bInitialized = false;
    bDirtyForDisk = false;
    CommitCount = 0;
}

bool FBeachStorageManager::QueueSave(FBeachStorageRecord Record)
{
    if (!bInitialized || !Record.Guid.IsValid())
    {
        return false;
    }

    FPendingChange Change;
    Change.bDelete = false;
    Change.Record = MoveTemp(Record);
    PendingChanges.Add(Change.Record.Guid, MoveTemp(Change));
    return true;
}

bool FBeachStorageManager::QueueDelete(const FGuid& Guid)
{
    if (!bInitialized || !Guid.IsValid())
    {
        return false;
    }

    FPendingChange Change;
    Change.bDelete = true;
    Change.Record.Guid = Guid;
    PendingChanges.Add(Guid, MoveTemp(Change));
    return true;
}

void FBeachStorageManager::EndFrame()
{
    if (!bInitialized || PendingChanges.IsEmpty())
    {
        return;
    }

    for (auto& Pair : PendingChanges)
    {
        if (Pair.Value.bDelete)
        {
            SavedRecords.Remove(Pair.Key);
        }
        else
        {
            SavedRecords.Add(Pair.Key, MoveTemp(Pair.Value.Record));
        }
    }

    PendingChanges.Reset();
    bDirtyForDisk = true;
    ++CommitCount;
}

bool FBeachStorageManager::FlushToDisk()
{
    if (!bInitialized)
    {
        return false;
    }

    EndFrame();
    if (!bDirtyForDisk)
    {
        return true;
    }
    if (Backend == nullptr)
    {
        return false;
    }

    TArray<FBeachStorageRecord> Records;
    Records.Reserve(SavedRecords.Num());
    for (const auto& Pair : SavedRecords)
    {
        Records.Add(Pair.Value);
    }

    if (!Backend->Save(Records))
    {
        return false;
    }

    bDirtyForDisk = false;
    return true;
}

bool FBeachStorageManager::IsInitialized() const
{
    return bInitialized;
}

bool FBeachStorageManager::IsDirtyForDisk() const
{
    return bDirtyForDisk;
}

const FBeachStorageRecord* FBeachStorageManager::FindSaved(const FGuid& Guid) const
{
    return SavedRecords.Find(Guid);
}

bool FBeachStorageManager::TryGetCache(const FGuid& Guid, FBeachCacheData& OutCacheData) const
{
    const FBeachStorageRecord* Record = FindSaved(Guid);
    if (Record == nullptr)
    {
        return false;
    }

    OutCacheData = Record->CacheData;
    return true;
}

int32 FBeachStorageManager::NumSavedRecords() const
{
    return SavedRecords.Num();
}

int32 FBeachStorageManager::NumPendingChanges() const
{
    return PendingChanges.Num();
}

int32 FBeachStorageManager::GetCommitCount() const
{
    return CommitCount;
}
