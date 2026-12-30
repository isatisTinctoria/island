#include "Presentation/BeachHUD.h"
#include "BeachDefense.h"
#include "Logic/BeachLogicCluster.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"

void ABeachHUD::BeginPlay()
{
    Super::BeginPlay();
    auto* GM=Cast<ABeachGameMode>(GetWorld()?GetWorld()->GetAuthGameMode():nullptr);
    if (!GM) return;
    if (!GM->StatusWidgetClass)
    {
        UE_LOG(LogTemp,Error,TEXT("BEACH_HUD_MISSING_STATUS_WIDGET_CLASS"));
        return;
    }
    Status=CreateWidget<UBeachStatusWidget>(GetOwningPlayerController(),GM->StatusWidgetClass);
    if (!Status)
    {
        UE_LOG(LogTemp,Error,TEXT("BEACH_HUD_STATUS_WIDGET_CREATE_FAILED"));
        return;
    }
    UBeachLogicCluster* Logic=GM->GetLogicCluster();
    Status->Reload(Logic,GM->GetCampaignData(),Logic?Logic->GetSupplyData():nullptr);
    Status->SetVisibility(GM->IsCombatActive()?ESlateVisibility::SelfHitTestInvisible:ESlateVisibility::Collapsed);
    Status->AddToViewport();
}

void ABeachHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (Status) Status->OnDestroy();
    Status=nullptr;
    Super::EndPlay(EndPlayReason);
}

void ABeachHUD::NotifyEnemyDamaged(float Health,float MaxHealth,bool bDead)
{
    if (!GetWorld()) return;
    HitFeedbackUntil=GetWorld()->GetTimeSeconds()+.36f;
    HitTargetHealth=FMath::Clamp(Health/FMath::Max(1.f,MaxHealth),0.f,1.f);
    bLastHitKilled=bDead;
}

void ABeachHUD::SetBattleHUDVisible(bool bVisible)
{
    if (Status) Status->SetVisibility(bVisible?ESlateVisibility::SelfHitTestInvisible:ESlateVisibility::Collapsed);
}

void ABeachHUD::DrawHUD()
{
    Super::DrawHUD();
    if (!Canvas || GetWorld()->GetTimeSeconds()>=HitFeedbackUntil) return;
    const float X=Canvas->ClipX*.5f,Y=Canvas->ClipY*.5f;
    const FLinearColor Color=bLastHitKilled?FLinearColor(1,.62f,.22f):FLinearColor(1,.95f,.87f);
    DrawLine(X-18,Y-18,X-9,Y-9,Color,2.5f);
    DrawLine(X+18,Y-18,X+9,Y-9,Color,2.5f);
    DrawLine(X-18,Y+18,X-9,Y+9,Color,2.5f);
    DrawLine(X+18,Y+18,X+9,Y+9,Color,2.5f);
    DrawRect(FLinearColor(.02f,.025f,.03f,.85f),X-39,Y+31,78,6);
    DrawRect(Color,X-37,Y+32,74*HitTargetHealth,4);
}
