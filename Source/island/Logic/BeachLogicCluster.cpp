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
    EventHub = nullptr;
    DataSubsystem.Reset();

    UE_LOG(LogBeachLogicCluster, Display, TEXT("BEACH_LOGIC_STOPPED"));
}

UBeachDataSubsystem* UBeachLogicCluster::GetDataSubsystem() const
{
    return DataSubsystem.Get();
}

bool UBeachLogicCluster::ApplyEnemyDamage(TBeachEnemyData<FBeachEnemyConfig>& EnemyData, float Damage)
{
    if (!bInitialized)
    {
        return EnemyData.bDead;
    }

    return EnemyData.ApplyDamage(Damage);
}
