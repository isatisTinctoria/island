#include "Presentation/BeachEnemyAbilityPresenter.h"
#include "BeachDefense.h"
#include "Logic/BeachLogicCluster.h"
#include "Kismet/GameplayStatics.h"
#include "EngineUtils.h"

void FBeachEnemyAbilityPresenter::HandleWebCastRequested(FGuid EnemyGuid)
{
    ABeachGameMode* GM=Owner.Get();
    if (!GM) return;
    UBeachLogicCluster* LogicCluster=GM->GetLogicCluster();
    if (!LogicCluster) return;
    ABeachEnemy* Caster=nullptr;
    for (TActorIterator<ABeachEnemy> It(GM->GetWorld());It;++It)
    {
        if (It->GetDataGuid()==EnemyGuid && It->data.IsValid() && It->data->GetHp()>0)
        {
            Caster=*It;
            break;
        }
    }
    APawn* Target=UGameplayStatics::GetPlayerPawn(GM,0);
    if (!Caster || !Target)
    {
        LogicCluster->DeferEnemyWebCast(EnemyGuid);
        return;
    }
    if (FVector::DistSquared(Target->GetActorLocation(),Caster->GetActorLocation())>=FMath::Square(GM->EnemyPresentationConfig.WebRange))
    {
        LogicCluster->DeferEnemyWebCast(EnemyGuid);
        return;
    }
    FActorSpawnParameters Params;
    Params.Owner=Caster;
    Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Shot=GM->GetWorld()->SpawnActor<ABeachWebShot>(Caster->GetActorLocation()+FVector(0,0,40),Caster->GetActorRotation(),Params);
    if (Shot)
    {
        Shot->Initialize(Target,GM->EnemyPresentationConfig.WebProjectileSpeed,GM->EnemyPresentationConfig.WebImpactMargin,GM->EnemyPresentationConfig.WebProjectileLifetime);
        UE_LOG(LogTemp,Display,TEXT("WEB_SHOT_FIRED enemy=%s"),*EnemyGuid.ToString());
        LogicCluster->ConfirmEnemyWebCast(EnemyGuid);
    }
    else
    {
        LogicCluster->DeferEnemyWebCast(EnemyGuid);
    }
}
