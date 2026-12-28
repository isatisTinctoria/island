#include "Logic/BeachLogicCluster.h"

#include "System/BeachDataSubsystem.h"

DEFINE_LOG_CATEGORY_STATIC(LogBeachLogicCluster, Log, All);

void UBeachLogicCluster::Initialize(UBeachDataSubsystem* InDataSubsystem)
{
    if (bInitialized)
    {
        return;
    }

    if (InDataSubsystem == nullptr || !InDataSubsystem->IsReady() || InDataSubsystem->GetEventHub() == nullptr)
    {
        UE_LOG(LogBeachLogicCluster, Warning, TEXT("BEACH_LOGIC_NOT_READY data subsystem unavailable"));
        return;
    }

    DataSubsystem = InDataSubsystem;
    EventHub = InDataSubsystem->GetEventHub();
    StorageManager = MakeUnique<FBeachStorageManager>();
    if (!StorageManager->Initialize())
    {
        StorageManager.Reset();
        EventHub = nullptr;
        DataSubsystem.Reset();
        UE_LOG(LogBeachLogicCluster, Error, TEXT("BEACH_LOGIC_STORAGE_INIT_FAILED"));
        return;
    }
    bInitialized = true;

    UE_LOG(LogBeachLogicCluster, Display, TEXT("BEACH_LOGIC_READY"));
}

void UBeachLogicCluster::Shutdown()
{
    if (!bInitialized)
    {
        return;
    }

    bInitialized = false;
    if (StorageManager.IsValid())
    {
        if (StorageManager->IsDirtyForDisk() && !StorageManager->FlushToDisk())
        {
            UE_LOG(LogBeachLogicCluster, Warning, TEXT("BEACH_LOGIC_FINAL_FLUSH_FAILED"));
        }
        StorageManager->Shutdown();
        StorageManager.Reset();
    }
    EventHub = nullptr;
    DataSubsystem.Reset();

    UE_LOG(LogBeachLogicCluster, Display, TEXT("BEACH_LOGIC_STOPPED"));
}

UBeachDataSubsystem* UBeachLogicCluster::GetDataSubsystem() const
{
    return DataSubsystem.Get();
}

bool UBeachLogicCluster::ApplyEnemyDamage(TBeachEnemyData& EnemyData, float Damage)
{
    if (!bInitialized)
    {
        return EnemyData.IsDead();
    }

    return EnemyData.ApplyDamage(Damage);
}

bool UBeachLogicCluster::ApplyProjectileDamage(TBeachProjectileData& ProjectileData, TBeachEnemyData& EnemyData)
{
    if (!bInitialized || ProjectileData.GetDamage() <= 0.f || EnemyData.IsDead() || EnemyData.IsResolved())
    {
        return false;
    }

    const float Before = EnemyData.GetHp();
    ApplyEnemyDamage(EnemyData, ProjectileData.GetDamage());
    return EnemyData.GetHp() < Before;
}
