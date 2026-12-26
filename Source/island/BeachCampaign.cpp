#include "BeachCampaign.h"
#include "BeachDefense.h"
#include "Components/Button.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/Texture2D.h"
#include "InputCoreTypes.h"

const FBeachEnemySpec& BeachEnemySpec(EBeachEnemyKind Kind)
{
    static const FBeachEnemySpec Specs[] = {
        {TEXT("普通士兵"),TEXT("基础步兵，沿地面接近防线。"),TEXT("T_EnemySoldier"),68,215,8,10},
        {TEXT("疾跑士兵"),TEXT("机动步兵，移动速度更快，须优先击杀。"),TEXT("T_EnemyRunner"),75,420,12,12},
        {TEXT("蚂蚁骑兵"),TEXT("骑乘巨蚁，生命值较高，冲撞伤害较大。"),TEXT("T_EnemyAnt"),125,300,18,16},
        {TEXT("蜘蛛骑兵"),TEXT("每隔约 3.5 秒发射蛛网，命中后使炮台射速降低 4 秒。"),TEXT("T_EnemySpider"),145,250,25,17},
        {TEXT("蜻蜓骑兵"),TEXT("从空中接近飞艇，后段空战生命、速度和冲撞伤害提高，可用飞鸟击落。"),TEXT("T_EnemyDragonfly"),100,300,22,15}
    };
    return Specs[FMath::Clamp(static_cast<int32>(Kind),0,UE_ARRAY_COUNT(Specs)-1)];
}

const FBeachSupplySpec& BeachSupplySpec(EBeachSupply Supply)
{
    static const FBeachSupplySpec Specs[] = {
        {TEXT("米酒"),TEXT("恢复 35 点生命，清除蛛网等负面状态。"),TEXT("T_ItemWine"),25},
        {TEXT("火鸡面"),TEXT("10 秒狂暴：伤害提升 50%，射速大幅提高。"),TEXT("T_ItemNoodles"),35},
        {TEXT("喷火"),TEXT("向地面瞄准位置释放火焰，重创附近地面敌人。"),TEXT("T_ItemFire"),50},
        {TEXT("飞鸟"),TEXT("召唤鸟群，攻击附近空中的蜻蜓骑兵。"),TEXT("T_ItemBird"),50}
    };
    return Specs[FMath::Clamp(static_cast<int32>(Supply),0,UE_ARRAY_COUNT(Specs)-1)];
}

UTexture2D* BeachIcon(const FString& Name)
{
    return LoadObject<UTexture2D>(nullptr,*FString::Printf(TEXT("/Game/BeachDefense/UI/%s.%s"),*Name,*Name));
}

void BeachSeatedPose(UPoseableMeshComponent* Rider)
{
    if (!Rider || !Rider->GetSkinnedAsset()) return;
    Rider->RefreshBoneTransforms();
    auto Align=[&](FName Bone,FName Child,FVector Direction)
    {
        if(Rider->GetBoneIndex(Bone)==INDEX_NONE || Rider->GetBoneIndex(Child)==INDEX_NONE) return;
        FTransform Transform=Rider->GetBoneTransformByName(Bone,EBoneSpaces::ComponentSpace);
        const FVector Start=Transform.GetLocation(), End=Rider->GetBoneLocationByName(Child,EBoneSpaces::ComponentSpace);
        Transform.SetRotation(FQuat::FindBetweenNormals((End-Start).GetSafeNormal(),Direction.GetSafeNormal())*Transform.GetRotation());
        Rider->SetBoneTransformByName(Bone,Transform,EBoneSpaces::ComponentSpace);
        Rider->RefreshBoneTransforms();
    };
    // The QuantumCharacter mesh faces +Y; its left side is +X in mesh space.
    Align(TEXT("thigh_l"),TEXT("calf_l"),FVector(.65,.58,-.49));
    Align(TEXT("thigh_r"),TEXT("calf_r"),FVector(-.65,.58,-.49));
    Align(TEXT("calf_l"),TEXT("foot_l"),FVector(.12,-.28,-1));
    Align(TEXT("calf_r"),TEXT("foot_r"),FVector(-.12,-.28,-1));
    Align(TEXT("foot_l"),TEXT("ball_l"),FVector(.12,1,-.12));
    Align(TEXT("foot_r"),TEXT("ball_r"),FVector(-.12,1,-.12));
    Align(TEXT("spine_01"),TEXT("spine_02"),FVector(0,.17,1));
    Align(TEXT("upperarm_l"),TEXT("lowerarm_l"),FVector(.12,.48,-.87));
    Align(TEXT("upperarm_r"),TEXT("lowerarm_r"),FVector(-.12,.48,-.87));
    Align(TEXT("lowerarm_l"),TEXT("hand_l"),FVector(.12,.82,-.55));
    Align(TEXT("lowerarm_r"),TEXT("hand_r"),FVector(-.12,.82,-.55));
}

UBeachProfileSave::UBeachProfileSave()
{
    Normalize();
}

void UBeachProfileSave::Normalize()
{
    EnemyKills.SetNum(static_cast<int32>(EBeachEnemyKind::Count));
    Supplies.SetNum(static_cast<int32>(EBeachSupply::Count));
    Gold=FMath::Max(0,Gold);
    NoodleTokens=FMath::Max(0,NoodleTokens);
}

void UBeachPauseWidget::InitializeMode(ABeachGameMode* InMode) { Mode=InMode; }

void UBeachPauseWidget::NativeConstruct()
{
    Super::NativeConstruct();
    SetIsFocusable(true);
    if (auto* Button=Cast<UButton>(GetWidgetFromName(TEXT("ResumeButton"))))
        Button->OnClicked.AddDynamic(this,&UBeachPauseWidget::Resume);
    if (auto* Button=Cast<UButton>(GetWidgetFromName(TEXT("ExitButton"))))
        Button->OnClicked.AddDynamic(this,&UBeachPauseWidget::Exit);
}

FReply UBeachPauseWidget::NativeOnKeyDown(const FGeometry& Geometry,const FKeyEvent& Event)
{
    if (Event.GetKey()==EKeys::Q || Event.GetKey()==EKeys::Escape)
    {
        Resume();
        return FReply::Handled();
    }
    return Super::NativeOnKeyDown(Geometry,Event);
}
void UBeachPauseWidget::Resume() { if (Mode) Mode->TogglePauseMenu(); }
void UBeachPauseWidget::Exit() { if (Mode) Mode->ReturnToMenu(); }

