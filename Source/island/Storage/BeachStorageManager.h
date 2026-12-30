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

/** 持久化边界。实现可使用 USaveGame 或其他格式；运行时 Data 和 StorageManager 不依赖具体后端。 */
class IBeachStorageBackend
{
public:
    virtual ~IBeachStorageBackend() = default;

    virtual bool Load(TArray<FBeachStorageRecord>& OutRecords) = 0;
    virtual bool Save(const TArray<FBeachStorageRecord>& Records) = 0;
};

/** 逻辑层拥有的存储管理器。帧内变更先入队，在 EndFrame 合并到内存影子，只有调用 FlushToDisk 才通过后端写盘。同一帧对同一 GUID 入队两次保留最后一次操作。 */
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

    // 将本帧待处理操作合并到内存影子。
    void EndFrame();

    // 先提交待处理操作，若有改动再把整个影子发送到后端。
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
