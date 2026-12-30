#include "BeachIntro.h"
#include "BeachDefense.h"
#include "System/BeachDataSubsystem.h"
#include "System/BeachOutGameSubsystem.h"
#include "Resource/BeachResourceKeys.h"

#include "Animation/AnimationAsset.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/Button.h"
#include "Components/EditableTextBox.h"
#include "Components/Image.h"
#include "Components/Slider.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Input/Reply.h"
#include "InputCoreTypes.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "Animation/SkeletalMeshActor.h"
#include "Components/BillboardComponent.h"
#include "Materials/MaterialInterface.h"
#include "Misc/Crc.h"
#include "Engine/Texture2DDynamic.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkeletalMesh.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Rendering/DrawElements.h"
#include "UnrealClient.h"

namespace
{
    const FVector BalloonSourceOrigin(7261.687, 104.793, 564.254);
    constexpr float BalloonScale = .48f;
    const FRotator BalloonOrientation(0,0,180);
    const FVector BalloonOffset(0,0,-70);
    constexpr float ShotDuration = 6.4f;
    constexpr float FadeDuration = 1.35f;
    constexpr float LandingDuration = 6.0f;

    struct FScenicShot
    {
        const TCHAR* Name;
        FVector Start;
        FVector End;
        FVector LookStart;
        FVector LookEnd;
        float FOV;
    };

    const FScenicShot ScenicShots[] =
    {
        {TEXT("洗然亭"), FVector(-2110,-1000,2290), FVector(-1580,-910,2130), FVector(-60,-20,1740), FVector(-55,-20,1790), 61},
        {TEXT("盘石洑"), FVector(-5000,1050,2430), FVector(-4490,1440,2210), FVector(-3100,2250,1330), FVector(-3020,2260,1340), 67},
        {TEXT("龟岩"), FVector(-2500,-8110,2750), FVector(-4100,-7650,2290), FVector(-4890,-5970,1490), FVector(-4780,-5900,1630), 58},
    };

    float Smooth(float T)
    {
        return FMath::SmoothStep(0.f,1.f,FMath::Clamp(T,0.f,1.f));
    }

    template<class T> T* LoadAsset(const FString& Path)
    {
        return LoadObject<T>(nullptr,*Path);
    }

    void ApplyImportedTransform(USceneComponent* Component,USceneComponent* InRoot)
    {
        Component->SetupAttachment(InRoot);
        Component->SetRelativeLocation(BalloonOrientation.RotateVector(-BalloonSourceOrigin*BalloonScale));
        Component->SetRelativeRotation(BalloonOrientation);
        Component->SetRelativeScale3D(FVector(BalloonScale));
    }

    FString PhaseName(EBeachIntroPhase Phase)
    {
        return StaticEnum<EBeachIntroPhase>()->GetNameStringByValue(static_cast<int64>(Phase));
    }
}

ABeachBalloon::ABeachBalloon()
{
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("BasketOrigin"));
    const TCHAR* Parts[] = {
        TEXT("Box003_Material__104_0"),TEXT("Box003_Material__2_0"),
        TEXT("Box003_Material__42_0"),TEXT("Box003_Material__54_0"),
        TEXT("Box003_Material__67_0"),TEXT("Box003_Material__91_0"),
        TEXT("Cylinder005_Material__41_0"),TEXT("Cylinder006_Material__18_0"),
        TEXT("Cylinder006_Material__5_0"),TEXT("Shape007_Material__5_0")
    };
    for (const TCHAR* Part : Parts)
    {
        auto* Mesh = CreateDefaultSubobject<UStaticMeshComponent>(FName(Part));
        ApplyImportedTransform(Mesh,RootComponent);
        Mesh->SetStaticMesh(LoadAsset<UStaticMesh>(FString::Printf(TEXT("/Game/balloon/StaticMeshes/%s.%s"),Part,Part)));
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetCastShadow(true);
    }

    Propeller = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("AnimatedPropeller"));
    ApplyImportedTransform(Propeller,RootComponent);
    Propeller->SetSkeletalMeshAsset(LoadAsset<USkeletalMesh>(TEXT("/Game/balloon/SkeletalMeshes/Plane007_Material__4_0.Plane007_Material__4_0")));
    Propeller->SetCollisionEnabled(ECollisionEnabled::NoCollision);

    Rider = CreateDefaultSubobject<UPoseableMeshComponent>(TEXT("SeatedTraveller"));
    Rider->SetupAttachment(RootComponent);
    Rider->SetSkinnedAssetAndUpdate(LoadAsset<USkeletalMesh>(TEXT("/Game/QuantumCharacter/Mesh/SKM_QuantumCharacter.SKM_QuantumCharacter")));
    // The seat is in the rear of the basket and the gun is mounted ahead of the traveller.
    Rider->SetRelativeLocation(FVector(-115,0,70));
    Rider->SetRelativeRotation(FRotator(0,-90,0));
    Rider->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ABeachBalloon::BeginPlay()
{
    Super::BeginPlay();
    if (auto* Animation=LoadAsset<UAnimationAsset>(TEXT("/Game/balloon/SkeletalMeshes/scene_Anim.scene_Anim")))
        Propeller->PlayAnimation(Animation,true);
    Rider->RefreshBoneTransforms();
    auto AlignLimb=[&](FName Bone,FName Child,FVector TargetDirection)
    {
        if (Rider->GetBoneIndex(Bone)==INDEX_NONE || Rider->GetBoneIndex(Child)==INDEX_NONE) return;
        FTransform BoneTransform=Rider->GetBoneTransformByName(Bone,EBoneSpaces::ComponentSpace);
        const FVector Start=BoneTransform.GetLocation();
        const FVector End=Rider->GetBoneLocationByName(Child,EBoneSpaces::ComponentSpace);
        const FQuat Adjustment=FQuat::FindBetweenNormals((End-Start).GetSafeNormal(),TargetDirection.GetSafeNormal());
        BoneTransform.SetRotation(Adjustment*BoneTransform.GetRotation());
        Rider->SetBoneTransformByName(Bone,BoneTransform,EBoneSpaces::ComponentSpace);
        Rider->RefreshBoneTransforms();
    };
    // Bend both legs toward the nose, lower the upper arms and rest the forearms over the lap.
    AlignLimb(TEXT("thigh_l"),TEXT("calf_l"),FVector(-.10,1,-.12));
    AlignLimb(TEXT("thigh_r"),TEXT("calf_r"),FVector(.10,1,-.12));
    AlignLimb(TEXT("calf_l"),TEXT("foot_l"),FVector(0,0,-1));
    AlignLimb(TEXT("calf_r"),TEXT("foot_r"),FVector(0,0,-1));
    AlignLimb(TEXT("upperarm_l"),TEXT("lowerarm_l"),FVector(-.18,.08,-1));
    AlignLimb(TEXT("upperarm_r"),TEXT("lowerarm_r"),FVector(.18,.08,-1));
    AlignLimb(TEXT("lowerarm_l"),TEXT("hand_l"),FVector(.20,1,-.45));
    AlignLimb(TEXT("lowerarm_r"),TEXT("hand_r"),FVector(-.20,1,-.45));
}

void ABeachBalloon::SetFirstPerson(bool bFirstPerson)
{
    Rider->SetVisibility(!bFirstPerson,true);
    // Keep the flight envelope, but fade away the front basket and rigging from the interior firing view.
    TArray<UStaticMeshComponent*> Meshes;
    GetComponents(Meshes);
    for (UStaticMeshComponent* Part:Meshes)
    {
        const FString Name=Part->GetName();
        const bool bBasket=Name==TEXT("Box003_Material__2_0") || Name.StartsWith(TEXT("Cylinder006")) || Name.StartsWith(TEXT("Shape007"));
        Part->SetVisibility(!bFirstPerson || !bBasket,true);
    }
}

ABeachIntroDirector::ABeachIntroDirector()
{
    PrimaryActorTick.bCanEverTick = true;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("DirectorRoot"));
    Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("CinematicCamera"));
    Camera->SetupAttachment(RootComponent);
    Camera->FieldOfView = 56;
    BalloonClass = ABeachBalloon::StaticClass();
}

void ABeachBalloon::ApplySkin(bool bEquipped)
{
    UMaterialInterface* Shirt=LoadAsset<UMaterialInterface>(bEquipped?TEXT("/Game/BeachDefense/Materials/M_TravellerSkin.M_TravellerSkin"):TEXT("/Game/QuantumCharacter/Materials/M_Shirt_RolledUp_Blue.M_Shirt_RolledUp_Blue"));
    if (!Shirt || !Rider) return;
    for (int32 I=0;I<Rider->GetNumMaterials();++I)
    {
        const FString Name=GetNameSafe(Rider->GetMaterial(I));
        if (Name.Contains(TEXT("Shirt")) || Name.Contains(TEXT("TravellerSkin"))) Rider->SetMaterial(I,Shirt);
    }
}

void ABeachIntroDirector::Initialize(ABeachGameMode* InMode, ABeachTurret* InTurret, bool bDirectCombat)
{
    Mode=InMode;
    Turret=InTurret;
    PC=Cast<APlayerController>(Turret->GetController());
    if (!PC) PC=UGameplayStatics::GetPlayerController(this,0);
    if (!PC || !Mode || !Turret) return;
    GroundLocation=Turret->GetActorLocation();
    GroundRotation=Turret->GetActorRotation();
    for (TActorIterator<APlayerStart> It(GetWorld());It;++It) if (It->ActorHasTag(TEXT("BeachCombatStart"))) { GroundLocation=It->GetActorLocation(); GroundRotation=It->GetActorRotation(); break; }
    UE_LOG(LogTemp,Display,TEXT("INTRO_GROUND start=%s rotation=%s"),*GroundLocation.ToString(),*GroundRotation.ToString());
    AirStart=GroundLocation-GroundRotation.Vector()*400+FVector(0,0,1900);

    if (auto* Session=Cast<UBeachTravelSession>(GetGameInstance()))
    {
        Username=Session->Username;
        Turret->SetSensitivity(Session->AimSensitivity);
    }
    if (auto* Session=Cast<UBeachTravelSession>(GetGameInstance()); Session && Session->bReturnToMenu && !Session->Username.IsEmpty())
    {
        Session->bReturnToMenu=false; SpawnBalloon(); MoveAirship(AirStart); PC->SetViewTarget(this); CreateIntroWidget(); EnterMainMenu(); return;
    }
#if !UE_BUILD_SHIPPING
    if (FParse::Param(FCommandLine::Get(),TEXT("BeachCampaignUITest")))
    {
        bCampaignUITest=true;
        bTestFlow=true;
        if (auto* Session=Cast<UBeachTravelSession>(GetGameInstance()))
        {
            Session->Username=TEXT("_CampaignUiRegression_");
            Username=Session->Username;
        if (auto* OutGame=GetGameInstance()->GetSubsystem<UBeachOutGameSubsystem>())
            if (auto* Resource=OutGame->GetResourceData())
            {
                Resource->SetValue(BeachResourceKey::Gold,300.0);
                Resource->SetValue(BeachResourceKey::NoodleToken,1.0);
                for (int32 I=0;I<4;++I) Resource->SetValue(BeachResourceKey::SupplyRiceWine+I,1.0);
            }
        }
        SpawnBalloon(); MoveAirship(AirStart); PC->SetViewTarget(this); CreateIntroWidget(); EnterMainMenu();
        return;
    }
#endif
    if (bDirectCombat || !IntroWidgetClass)
    {
        SpawnBalloon();
        CompleteLanding();
        return;
    }

#if !UE_BUILD_SHIPPING
    bTestFlow=FParse::Param(FCommandLine::Get(),TEXT("BeachIntroTest"));
#endif
    StoryPages = {
        TEXT("你刚刚获得了一笔珍贵的旅行经费，买了一张机票，兴冲冲地来到韩国。\n山间古亭、湖水和松林，是你此行最想看的风景。"),
        TEXT("然而，一个平静的午后，你回到旅馆，发现桌上那碗香喷喷的炸酱面竟然不翼而飞。"),
        TEXT("旅馆师傅告诉你：是附近荒岛上的邪恶组织偷走了它！组织的头目最喜欢吃炸酱面，甚至把旅人的午餐当作战利品。"),
        TEXT("为了帮你夺回心爱的午餐，师傅借给你一艘飞艇和一门炮。\n飞往荒岛，守住阵地，打败敌人——把炸酱面夺回来！")
    };

    Turret->SetActorHiddenInGame(true);
    PC->SetViewTarget(this);
    SetMenuInput(false);
    SetFade(1);
    ChangePhase(EBeachIntroPhase::Scenic);
    UpdateScenery();

    IntroWidget=CreateWidget<UBeachIntroWidget>(PC,IntroWidgetClass);
    if (IntroWidget)
    {
        IntroWidget->Reload(this);
        IntroWidget->AddToViewport(20);
        FInputModeGameAndUI IntroInput; IntroInput.SetWidgetToFocus(IntroWidget->TakeWidget()); PC->SetInputMode(IntroInput);
        PC->bShowMouseCursor=false; IntroWidget->SetKeyboardFocus();
    }
    else CompleteLanding();
}

void ABeachIntroDirector::CreateIntroWidget()
{
    if (IntroWidget || !IntroWidgetClass || !PC) return;
    IntroWidget=CreateWidget<UBeachIntroWidget>(PC,IntroWidgetClass);
    if (IntroWidget) { IntroWidget->Reload(this); IntroWidget->AddToViewport(20); }
}
void ABeachIntroDirector::RefreshSkin()
{
    const UBeachOutGameSubsystem* OutGame=GetGameInstance()?GetGameInstance()->GetSubsystem<UBeachOutGameSubsystem>():nullptr;
    const TBeachVanityData* Vanity=OutGame?OutGame->GetVanityData():nullptr;
    if (Balloon && Vanity) Balloon->ApplySkin(Vanity->GetStatus(BeachResourceKey::Vanity201)==FBeachVanityStatus::DressOn);
}
void ABeachIntroDirector::EnterMainMenu()
{
    if (Balloon) { Balloon->SetActorHiddenInGame(false); Balloon->SetFirstPerson(false); }
    if (Turret) Turret->SetActorHiddenInGame(false);
    MoveAirship(AirStart);
    PC->SetViewTarget(this);
    SetMenuCamera(AirStart,0);
    SetFade(0);
    SetMenuInput(true);
    ChangePhase(EBeachIntroPhase::Menu);
}
void ABeachIntroDirector::ReturnToMenu() { if (Mode) Mode->ReturnToMenu(); }
void ABeachIntroDirector::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (Phase!=EBeachIntroPhase::Combat && IsValid(Mode))
        CinematicTick(DeltaSeconds);
}

void ABeachIntroDirector::ChangePhase(EBeachIntroPhase NewPhase)
{
    Phase=NewPhase;
    PhaseTime=0;
    UE_LOG(LogTemp,Display,TEXT("INTRO_PHASE %s"),*PhaseName(NewPhase));
}

void ABeachIntroDirector::SetFade(float Amount)
{
    SceneFade=FMath::Clamp(Amount,0.f,1.f);
    if (PC && PC->PlayerCameraManager)
        PC->PlayerCameraManager->SetManualCameraFade(SceneFade,FLinearColor::Black,false);
}

void ABeachIntroDirector::SetMenuInput(bool bInteractive)
{
    if (!PC) return;
    PC->bShowMouseCursor=bInteractive;
    if (bInteractive)
    {
        FInputModeGameAndUI Input;
        Input.SetHideCursorDuringCapture(false);
        PC->SetInputMode(Input);
    }
    else PC->SetInputMode(FInputModeGameOnly());
}

void ABeachIntroDirector::UpdateScenery()
{
    const int32 ShotIndex=FMath::Clamp(FMath::FloorToInt(PhaseTime/ShotDuration),0,UE_ARRAY_COUNT(ScenicShots)-1);
    const float Local=FMath::Fmod(PhaseTime,ShotDuration);
    const FScenicShot& Shot=ScenicShots[ShotIndex];
    const float Motion=Smooth(Local/ShotDuration);
    const FVector Position=FMath::Lerp(Shot.Start,Shot.End,Motion);
    const FVector Target=FMath::Lerp(Shot.LookStart,Shot.LookEnd,Motion);
    SetActorLocationAndRotation(Position,(Target-Position).Rotation());
    Camera->SetFieldOfView(Shot.FOV);
    const float FadeIn=1-Smooth(Local/FadeDuration);
    const float FadeOut=Smooth((Local-(ShotDuration-FadeDuration))/FadeDuration);
    SetFade(FMath::Max(FadeIn,FadeOut));
    InterfaceOpacity=1-SceneFade;
    if (ShotIndex!=LastScenicIndex)
    {
        LastScenicIndex=ShotIndex;
        ScenicTitle=Shot.Name;
        UE_LOG(LogTemp,Display,TEXT("INTRO_SHOT %d %s"),ShotIndex+1,Shot.Name);
    }
}

void ABeachIntroDirector::MoveAirship(const FVector& PawnPosition)
{
    if (Turret)
        Turret->SetActorLocationAndRotation(PawnPosition,GroundRotation,false,nullptr,ETeleportType::TeleportPhysics);
    if (Balloon)
        Balloon->SetActorLocationAndRotation(PawnPosition+BalloonOffset,GroundRotation,false,nullptr,ETeleportType::TeleportPhysics);
}

void ABeachIntroDirector::SetMenuCamera(FVector AirLocation,float Time)
{
    const FRotator OrbitRotation(0,GroundRotation.Yaw+FMath::Sin(Time*.23f)*8,0);
    const FVector Relative(-1140,-1100,520);
    const FVector Position=AirLocation+OrbitRotation.RotateVector(Relative);
    const FVector Focus=AirLocation+FVector(0,0,325);
    const FRotator CentreRotation=(Focus-Position).Rotation();
    const FVector ScreenRight=FRotationMatrix(CentreRotation).GetScaledAxis(EAxis::Y);
    SetActorLocationAndRotation(Position,(Focus-ScreenRight*280-Position).Rotation());
    Camera->SetFieldOfView(53.f);
}

void ABeachIntroDirector::SpawnBalloon()
{
    if (Balloon || !BalloonClass) return;
    FActorSpawnParameters Params;
    Params.Owner=Turret;
    Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    Balloon=GetWorld()->SpawnActor<ABeachBalloon>(BalloonClass,GroundLocation+BalloonOffset,GroundRotation,Params);
    RefreshSkin();
}
void ABeachIntroDirector::EnterBalloonView()
{
    SetFade(1);
    SpawnBalloon();
    if (Balloon) Balloon->SetActorHiddenInGame(false);
    if (Turret) Turret->SetActorHiddenInGame(false);
    MoveAirship(AirStart);
    OrbitTime=0;
    SetMenuCamera(AirStart,OrbitTime);
    ChangePhase(EBeachIntroPhase::Username);
    SetMenuInput(true);
}

void ABeachIntroDirector::SkipScenery()
{
    if (Phase==EBeachIntroPhase::Scenic) EnterBalloonView();
}

bool ABeachIntroDirector::AcceptUsername(const FString& Name)
{
    if (Phase!=EBeachIntroPhase::Username) return false;
    FString Valid=Name.TrimStartAndEnd();
    if (Valid.IsEmpty()) return false;
    Valid=Valid.Left(20);
    Username=Valid;
    bNameAccepted=true;
    if (auto* Session=Cast<UBeachTravelSession>(GetGameInstance()))
    {
        Session->Username=Username;
        if (auto* OutGame=GetGameInstance()->GetSubsystem<UBeachOutGameSubsystem>()) OutGame->LoadProfile(Username);
    }
    StoryPage=0;
    StoryPageTime=0;
    StoryHoldTime=0;
    StoryClock=0;
    StoryVisibleText.Empty();
    ChangePhase(EBeachIntroPhase::Story);
    return true;
}

void ABeachIntroDirector::ContinueStory()
{
    if (Phase!=EBeachIntroPhase::Story || !StoryPages.IsValidIndex(StoryPage)) return;
    if (StoryVisibleText.Len()<StoryPages[StoryPage].Len())
    {
        StoryPageTime=StoryPages[StoryPage].Len()/22.f;
        StoryVisibleText=StoryPages[StoryPage];
        StoryHoldTime=0;
        return;
    }
    if (StoryPage+1<StoryPages.Num())
    {
        ++StoryPage;
        StoryPageTime=0;
        StoryHoldTime=0;
        StoryVisibleText.Empty();
    }
    else
        ChangePhase(EBeachIntroPhase::Menu);
}

void ABeachIntroDirector::UpdateStory()
{
    if (!StoryPages.IsValidIndex(StoryPage)) return;
    const FString& Page=StoryPages[StoryPage];
    const int32 Count=FMath::Clamp(FMath::FloorToInt(StoryPageTime*22),0,Page.Len());
    StoryVisibleText=Page.Left(Count);
    if (Count==Page.Len() && StoryHoldTime>=1.8f) ContinueStory();
}

void ABeachIntroDirector::UpdateBalloonView(float DeltaSeconds)
{
    OrbitTime+=DeltaSeconds;
    const FVector AirLocation=AirStart+FVector(0,0,FMath::Sin(OrbitTime*1.1f)*22);
    MoveAirship(AirLocation);
    SetMenuCamera(AirLocation,OrbitTime);
    if (Phase==EBeachIntroPhase::Username)
    {
        const float Alpha=Smooth(PhaseTime/1.45f);
        SetFade(1-Alpha);
        InterfaceOpacity=Smooth((PhaseTime-.6f)/.8f);
    }
    else
    {
        SetFade(0);
        InterfaceOpacity=Smooth(PhaseTime/.45f);
    }
    if (Phase==EBeachIntroPhase::Story)
    {
        StoryPageTime+=DeltaSeconds;
        StoryClock+=DeltaSeconds;
        if (StoryPages.IsValidIndex(StoryPage) && StoryPageTime*22>=StoryPages[StoryPage].Len())
            StoryHoldTime+=DeltaSeconds;
        UpdateStory();
    }
}

void ABeachIntroDirector::BeginLanding()
{
    if (Phase!=EBeachIntroPhase::Menu || !Turret) return;
    LandingCameraStart=GetActorLocation();
    LandingRotationStart=GetActorQuat();
    LandingFOVStart=Camera->FieldOfView;
    AirStart=Turret->GetActorLocation();
    ChangePhase(EBeachIntroPhase::Landing);
    SetMenuInput(false);
}

void ABeachIntroDirector::CompleteLanding()
{
    if (!Turret || !Mode || !PC) return;
    MoveAirship(GroundLocation);
    Turret->SetActorScale3D(FVector::OneVector);
    UE_LOG(LogTemp,Display,TEXT("INTRO_LANDED pawn=%s expected=%s camera=%s"),*Turret->GetActorLocation().ToString(),*GroundLocation.ToString(),*Turret->Camera->GetComponentLocation().ToString());
    Turret->SetActorHiddenInGame(false);
    if (Balloon)
    {
        Balloon->SetActorHiddenInGame(false);
        Balloon->SetFirstPerson(true);
    }
    SetFade(0);
    if (PC->PlayerCameraManager) PC->PlayerCameraManager->StopCameraFade();
    PC->SetViewTarget(Turret);
    SetMenuInput(false);
    if (IsValid(IntroWidget))
    {
        IntroWidget->RemoveFromParent();
        IntroWidget=nullptr;
    }
    ChangePhase(EBeachIntroPhase::Combat);
    Mode->BeginCombat();
#if !UE_BUILD_SHIPPING
    if (bCampaignUITest)
    {
        Mode->TogglePauseMenu();
        const bool bPaused=UGameplayStatics::IsGamePaused(this);
        Mode->TogglePauseMenu();
        UE_LOG(LogTemp,Display,TEXT("CAMPAIGN_PAUSE_TEST paused=%d resumed=%d"),bPaused,!UGameplayStatics::IsGamePaused(this));
        Mode->ApplyWebDebuff();
        Mode->UseSupply(EBeachSupply::RiceWine);
        Mode->UseSupply(EBeachSupply::SpicyNoodles);
        Mode->UseSupply(EBeachSupply::Firestorm);
    }
#endif
}

void ABeachIntroDirector::BeginStageFlight(const FTransform& Destination)
{
    FlightOrigin=Turret->GetActorLocation();
    DestinationGround=Destination.GetLocation();
    DestinationRotation=Destination.Rotator();
    FlightDestination=DestinationGround+FVector(0,0,1900);
    FlightRotation=(DestinationGround-FlightOrigin).Rotation();
    FlightRotation.Pitch=0;
    FlightRotation.Roll=0;
    LandingCameraStart=Turret->Camera->GetComponentLocation();
    LandingRotationStart=Turret->Camera->GetComponentQuat();
    LandingFOVStart=Turret->Camera->FieldOfView;
    SetActorLocationAndRotation(LandingCameraStart,LandingRotationStart);
    Camera->SetFieldOfView(LandingFOVStart);
    PC->SetViewTarget(this);
    if (Balloon) Balloon->SetFirstPerson(false);
    CreateIntroWidget();
    SetMenuInput(false);
    ChangePhase(EBeachIntroPhase::Takeoff);
}
void ABeachIntroDirector::BeginStageLanding()
{
    FlightLandingStart=Turret->GetActorLocation();
    LandingCameraStart=Turret->Camera->GetComponentLocation();
    LandingRotationStart=Turret->Camera->GetComponentQuat();
    LandingFOVStart=Turret->Camera->FieldOfView;
    SetActorLocationAndRotation(LandingCameraStart,LandingRotationStart);
    PC->SetViewTarget(this);
    if (Balloon) Balloon->SetFirstPerson(false);
    CreateIntroWidget();
    ChangePhase(EBeachIntroPhase::StageLanding);
}
void ABeachIntroDirector::UpdateFlight(float DeltaSeconds)
{
    if (Phase==EBeachIntroPhase::Takeoff)
    {
        const float T=FMath::Clamp(PhaseTime/4.f,0.f,1.f);
        const float Ease=Smooth(T);
        GroundRotation=FQuat::Slerp(Turret->GetActorQuat(),FlightRotation.Quaternion(),Ease).Rotator();
        const FVector Position=FlightOrigin+FVector(0,0,Ease*1750)+FlightRotation.Vector()*Ease*280;
        MoveAirship(Position);
        SetMenuCamera(Position,PhaseTime);
        const FVector Outside=GetActorLocation();
        const FQuat OutsideRot=GetActorQuat();
        const float Blend=Smooth(T*1.8f);
        SetActorLocationAndRotation(FMath::Lerp(LandingCameraStart+Position-FlightOrigin,Outside,Blend),FQuat::Slerp(LandingRotationStart,OutsideRot,Blend));
        LandingProgress=T;
        if (T>=1)
        {
            FlightOrigin=Position;
            AirTravelProgress=0;
            GroundRotation=FlightRotation;
            if (Balloon) Balloon->SetFirstPerson(true);
            PC->SetViewTarget(Turret);
            if (IntroWidget) { IntroWidget->RemoveFromParent(); IntroWidget=nullptr; }
            ChangePhase(EBeachIntroPhase::AirCombat);
            Mode->BeginAirCombat();
        }
        return;
    }
    if (Phase==EBeachIntroPhase::AirCombat)
    {
        AirTravelProgress=FMath::Min(.9f,AirTravelProgress+DeltaSeconds/40.f);
        GroundRotation=FlightRotation;
        const FVector Position=FMath::Lerp(FlightOrigin,FlightDestination,AirTravelProgress)+FVector(0,0,FMath::Sin(PhaseTime)*18);
        MoveAirship(Position);
        return;
    }
    if (Phase==EBeachIntroPhase::StageLanding)
    {
        const float T=FMath::Clamp(PhaseTime/6.f,0.f,1.f);
        const float Ease=Smooth(T);
        LandingProgress=T;
        GroundRotation=FQuat::Slerp(FlightRotation.Quaternion(),DestinationRotation.Quaternion(),Ease).Rotator();
        const FVector Position=FMath::Lerp(FlightLandingStart,DestinationGround,Ease);
        MoveAirship(Position);
        SetMenuCamera(Position,PhaseTime);
        const FVector Outside=GetActorLocation();
        const FQuat OutsideRot=GetActorQuat();
        const float PullOut=Smooth(T*4);
        const float In=Smooth((T-.52f)/.48f);
        const FVector Exterior=FMath::Lerp(LandingCameraStart+Position-FlightLandingStart,Outside,PullOut);
        const FQuat ExteriorRot=FQuat::Slerp(LandingRotationStart,OutsideRot,PullOut);
        SetActorLocationAndRotation(FMath::Lerp(Exterior,Turret->Camera->GetComponentLocation(),In),FQuat::Slerp(ExteriorRot,Turret->Camera->GetComponentQuat(),In));
        Camera->SetFieldOfView(FMath::Lerp(55.f,Turret->Camera->FieldOfView,In));
        if (Balloon && T>.88f) Balloon->SetFirstPerson(true);
        if (T>=1)
        {
            GroundLocation=DestinationGround;
            GroundRotation=DestinationRotation;
            CompleteLanding();
        }
    }
}

void ABeachIntroDirector::BeginEpilogue()
{
    if (!PC || !Turret) return;
    if (Balloon)
    {
        Balloon->SetFirstPerson(false);
        Balloon->Rider->SetVisibility(false,true);
    }
    const FVector Start=GroundLocation-GroundRotation.Vector()*80+FVector(0,0,100);
    const FVector End=GroundLocation+Turret->GetActorRightVector()*450-FVector(0,0,5);
    EndingTraveller=GetWorld()->SpawnActor<ASkeletalMeshActor>(Start,(End-Start).Rotation()+FRotator(0,-90,0));
    if (EndingTraveller)
    {
        auto* Mesh=EndingTraveller->GetSkeletalMeshComponent();
        Mesh->SetSkeletalMeshAsset(LoadAsset<USkeletalMesh>(TEXT("/Game/QuantumCharacter/Mesh/SKM_QuantumCharacter.SKM_QuantumCharacter")));
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        if (auto* Anim=LoadAsset<UAnimationAsset>(TEXT("/Game/QuantumCharacter/Demo/Animations/A_MM_Walk_InPlace.A_MM_Walk_InPlace"))) Mesh->PlayAnimation(Anim,true);
        if (const UBeachOutGameSubsystem* OutGame=GetGameInstance()?GetGameInstance()->GetSubsystem<UBeachOutGameSubsystem>():nullptr;
            OutGame && OutGame->GetVanityData() && OutGame->GetVanityData()->GetStatus(BeachResourceKey::Vanity201)==FBeachVanityStatus::DressOn)
            for (int32 I=0;I<Mesh->GetNumMaterials();++I)
                if (GetNameSafe(Mesh->GetMaterial(I)).Contains(TEXT("Shirt")))
                    Mesh->SetMaterial(I,LoadAsset<UMaterialInterface>(TEXT("/Game/BeachDefense/Materials/M_TravellerSkin.M_TravellerSkin")));
    }
    EndingBowl=GetWorld()->SpawnActor<AActor>();
    if (EndingBowl)
    {
        EndingBowlIcon=NewObject<UBillboardComponent>(EndingBowl,TEXT("NoodleBowl"));
        EndingBowl->SetRootComponent(EndingBowlIcon);
        EndingBowlIcon->SetSprite(BeachIcon(TEXT("T_Jajangmyeon")));
        EndingBowlIcon->SetRelativeScale3D(FVector(.047));
        EndingBowlIcon->bIsScreenSizeScaled=false;
        EndingBowlIcon->RegisterComponent();
        EndingBowl->SetActorLocation(End+GroundRotation.Vector()*75+FVector(0,0,42));
    }
    FlightOrigin=Start; FlightDestination=End;
    PC->SetViewTarget(this);
    CreateIntroWidget();
    ChangePhase(EBeachIntroPhase::Epilogue);
    SetMenuInput(false);
    bEpilogueComplete=false;
    UE_LOG(LogTemp,Display,TEXT("CAMPAIGN_EPILOGUE_STARTED"));
}
void ABeachIntroDirector::UpdateEpilogue()
{
    const float Walk=Smooth(PhaseTime/3.7f);
    const FVector Position=FMath::Lerp(FlightOrigin,FlightDestination,Walk);
    if (EndingTraveller)
    {
        EndingTraveller->SetActorLocation(Position);
        if (PhaseTime>3.7f && !bEpilogueComplete)
        {
            auto* Mesh=EndingTraveller->GetSkeletalMeshComponent();
            if (auto* Anim=LoadAsset<UAnimationAsset>(TEXT("/Game/QuantumCharacter/Demo/Animations/A_MM_Idle.A_MM_Idle"))) Mesh->PlayAnimation(Anim,true);
            EndingTraveller->SetActorRotation(GroundRotation+FRotator(0,-90,0));
            bEpilogueComplete=true;
            if (EndingBowl && EndingBowlIcon)
            {
                EndingBowl->AttachToComponent(Mesh,FAttachmentTransformRules::SnapToTargetNotIncludingScale,TEXT("hand_r"));
                EndingBowlIcon->SetRelativeLocation(FVector(6,0,10));
                EndingBowlIcon->SetRelativeScale3D(FVector(.047));
            }
            SetMenuInput(true);
            UE_LOG(LogTemp,Display,TEXT("CAMPAIGN_NOODLES_RECOVERED"));
        }
    }
    const FVector Look=Position+FVector(0,0,100);
    const FVector CameraPosition=Look+GroundRotation.RotateVector(FVector(425,-475,160+40*FMath::Sin(PhaseTime*.5f)));
    SetActorLocationAndRotation(CameraPosition,(Look-CameraPosition).Rotation());
    Camera->SetFieldOfView(52);
}

void ABeachIntroDirector::SetSensitivity(float Value)
{
    const float S=FMath::Clamp(Value,.18f,1.2f);
    if (Turret) Turret->SetSensitivity(S);
    if (auto* Session=Cast<UBeachTravelSession>(GetGameInstance())) Session->AimSensitivity=S;
}

float ABeachIntroDirector::GetSensitivity() const
{
    return Turret?Turret->GetSensitivity():.55f;
}

void ABeachIntroDirector::CaptureTestFrame(const TCHAR* FileName)
{
#if !UE_BUILD_SHIPPING
    if (bTestFlow)
        FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("BeachIntroVerification")/FileName),true,false);
#endif
}

void ABeachIntroDirector::AdvanceSequence(float DeltaSeconds)
{
    PhaseTime+=DeltaSeconds;
    switch (Phase)
    {
        case EBeachIntroPhase::Scenic:
        {
            if (PhaseTime>=ShotDuration*UE_ARRAY_COUNT(ScenicShots)) { EnterBalloonView(); break; }
            UpdateScenery();
            if (bTestFlow && LastScenicIndex==TestCaptured && FMath::Fmod(PhaseTime,ShotDuration)>3.f)
            {
                const FString File=FString::Printf(TEXT("Scenic_%d.png"),TestCaptured+1);
                CaptureTestFrame(*File);
                ++TestCaptured;
            }
            break;
        }
        case EBeachIntroPhase::Username:
        case EBeachIntroPhase::Story:
        case EBeachIntroPhase::Menu:
        {
            UpdateBalloonView(DeltaSeconds);
            if (bCampaignUITest && Phase==EBeachIntroPhase::Menu && IntroWidget)
            {
                auto Click=[this](const TCHAR* Name)
                {
                    if (auto* Button=Cast<UButton>(IntroWidget->GetWidgetFromName(Name))) Button->OnClicked.Broadcast();
                    else UE_LOG(LogTemp,Error,TEXT("CAMPAIGN_UI_MISSING %s"),Name);
                };
                if (PhaseTime>1.f && TestCaptured==0) { CaptureTestFrame(TEXT("CampaignMenu.png")); ++TestCaptured; }
                if (PhaseTime>2.f && TestCaptured==1) { Click(TEXT("BestiaryButton")); ++TestCaptured; }
                if (PhaseTime>3.f && TestCaptured==2) { CaptureTestFrame(TEXT("CampaignBestiary.png")); ++TestCaptured; }
                if (PhaseTime>4.f && TestCaptured==3) { Click(TEXT("BestiaryClose")); Click(TEXT("ShopButton")); ++TestCaptured; }
                if (PhaseTime>5.f && TestCaptured==4) { CaptureTestFrame(TEXT("CampaignShop.png")); ++TestCaptured; }
                if (PhaseTime>6.f && TestCaptured==5)
                {
                    Click(TEXT("BuyWine")); Click(TEXT("BuySpicy")); Click(TEXT("BuyFire")); Click(TEXT("BuyBirds")); Click(TEXT("BuySkin"));
                    const auto* OutGame=GetGameInstance()->GetSubsystem<UBeachOutGameSubsystem>();
                    const auto* Resource=OutGame?OutGame->GetResourceData():nullptr;
                    const auto* Vanity=OutGame?OutGame->GetVanityData():nullptr;
                    UE_LOG(LogTemp,Display,TEXT("CAMPAIGN_SHOP_TEST gold=%d noodles=%d equipped=%d items=%d,%d,%d,%d"),
                        Resource?static_cast<int32>(Resource->Get(BeachResourceKey::Gold)):0,
                        Resource?static_cast<int32>(Resource->Get(BeachResourceKey::NoodleToken)):0,
                        Vanity&&Vanity->GetStatus(BeachResourceKey::Vanity201)==FBeachVanityStatus::DressOn?1:0,
                        Resource?static_cast<int32>(Resource->Get(BeachResourceKey::SupplyRiceWine)):0,
                        Resource?static_cast<int32>(Resource->Get(BeachResourceKey::SupplySpicyNoodles)):0,
                        Resource?static_cast<int32>(Resource->Get(BeachResourceKey::SupplyFirestorm)):0,
                        Resource?static_cast<int32>(Resource->Get(BeachResourceKey::SupplyBirds)):0);
                    ++TestCaptured;
                }
                if (PhaseTime>7.f && TestCaptured==6) { CaptureTestFrame(TEXT("CampaignShopPurchased.png")); ++TestCaptured; }
                if (PhaseTime>8.f && TestCaptured==7) { Click(TEXT("ShopClose")); BeginLanding(); }
                break;
            }
            if (bTestFlow)
            {
                if (Phase==EBeachIntroPhase::Username && PhaseTime>2.f && TestCaptured==3)
                {
                    CaptureTestFrame(TEXT("Username.png"));
                    ++TestCaptured;
                }
                if (Phase==EBeachIntroPhase::Username && PhaseTime>3.4f) AcceptUsername(TEXT("旅客001"));
                if (Phase==EBeachIntroPhase::Story && StoryPage==0 && PhaseTime>2.4f && TestCaptured==4)
                {
                    CaptureTestFrame(TEXT("Story.png"));
                    ++TestCaptured;
                }
                if (Phase==EBeachIntroPhase::Menu && PhaseTime>1.5f && TestCaptured==5)
                {
                    CaptureTestFrame(TEXT("MainMenu.png"));
                    ++TestCaptured;
                }
                if (Phase==EBeachIntroPhase::Menu && PhaseTime>3.2f) BeginLanding();
            }
            break;
        }
        case EBeachIntroPhase::Landing:
        {
            const float T=FMath::Clamp(PhaseTime/LandingDuration,0.f,1.f);
            const float Eased=Smooth(T);
            LandingProgress=T;
            InterfaceOpacity=1-Smooth(PhaseTime/.85f);
            const FVector Position=FMath::Lerp(AirStart,GroundLocation,Eased);
            MoveAirship(Position);
            const FVector ExteriorCamera=LandingCameraStart+(Position-AirStart);
            const FVector AimCamera=Turret->Camera->GetComponentLocation();
            const float Approach=Smooth((T-.28f)/.72f);
            const FVector CameraPosition=FMath::Lerp(ExteriorCamera,AimCamera,Approach);
            const FQuat CameraRotation=FQuat::Slerp(LandingRotationStart,Turret->Camera->GetComponentQuat(),Approach);
            SetActorLocationAndRotation(CameraPosition,CameraRotation);
            Camera->SetFieldOfView(FMath::Lerp(LandingFOVStart,Turret->Camera->FieldOfView,Approach));
            if (Balloon && T>.86f) Balloon->SetFirstPerson(true);
            if (bTestFlow && T>.45f && TestCaptured==6)
            {
                CaptureTestFrame(TEXT("Landing.png"));
                ++TestCaptured;
            }
            if (T>=1.f) CompleteLanding();
            break;
        }
        case EBeachIntroPhase::Takeoff:
        case EBeachIntroPhase::AirCombat:
        case EBeachIntroPhase::StageLanding: UpdateFlight(DeltaSeconds); break;
        case EBeachIntroPhase::Epilogue: UpdateEpilogue(); break;
        case EBeachIntroPhase::Combat: break;
    }
}

bool UBeachIntroWidget::Initialize()
{
    return Super::Initialize();
}

void UBeachIntroWidget::Reload(ABeachIntroDirector* InDirector)
{
    UnbindDataEvents();
    Director=InDirector;
    if (UGameInstance* GameInstance=GetGameInstance())
        IntroOutGame=GameInstance->GetSubsystem<UBeachOutGameSubsystem>();
    IntroOutGame=GetGameInstance()?GetGameInstance()->GetSubsystem<UBeachOutGameSubsystem>():nullptr;
}
void UBeachIntroWidget::UnbindDataEvents()
{
    if (IntroOutGame.IsValid())
    {
        if (auto* Resource=IntroOutGame->GetResourceData(); Resource && IntroResourceHandle.IsValid()) Resource->OnChangedEvent.Remove(IntroResourceHandle);
        if (auto* Shop=IntroOutGame->GetShopData(); Shop && IntroShopHandle.IsValid()) Shop->OnChangedEvent.Remove(IntroShopHandle);
        if (auto* Vanity=IntroOutGame->GetVanityData(); Vanity && IntroVanityHandle.IsValid()) Vanity->OnChangedEvent.Remove(IntroVanityHandle);
        if (auto* Bestiary=IntroOutGame->GetBestiaryData(); Bestiary && IntroBestiaryHandle.IsValid()) Bestiary->OnChangedEvent.Remove(IntroBestiaryHandle);
    }
    IntroResourceHandle.Reset(); IntroShopHandle.Reset(); IntroVanityHandle.Reset(); IntroBestiaryHandle.Reset();
    IntroOutGame.Reset();
}
void UBeachIntroWidget::HandleIntroDataChanged()
{
    if (bShop || bBestiary) UpdateShopAndBestiary();
}
void UBeachIntroWidget::HandleIntroResourceChanged(int32 Key,double Count) { HandleIntroDataChanged(); }
void UBeachIntroWidget::HandleIntroVanityChanged(int32 Key,int32 OldStatus,int32 NewStatus) { HandleIntroDataChanged(); }
void UBeachIntroWidget::OnDestroy()
{
    UnbindDataEvents();
    if (ShopWidget) { ShopWidget->OnDestroy(); ShopWidget=nullptr; }
    if (BestiaryWidget) { BestiaryWidget->OnDestroy(); BestiaryWidget=nullptr; }
    Director=nullptr;
    NameField=nullptr;
    AimSlider=nullptr;
}

void UBeachIntroWidget::NativeConstruct()
{
    Super::NativeConstruct();
    SetIsFocusable(true);
    NameField=Cast<UEditableTextBox>(GetWidgetFromName(TEXT("UsernameInput")));
    AimSlider=Cast<USlider>(GetWidgetFromName(TEXT("SensitivitySlider")));
    if (NameField) NameField->OnTextCommitted.AddDynamic(this,&UBeachIntroWidget::NameCommitted);
    if (AimSlider) AimSlider->OnValueChanged.AddDynamic(this,&UBeachIntroWidget::ChangeSensitivity);
    if (auto* Button=Cast<UButton>(GetWidgetFromName(TEXT("SubmitNameButton")))) Button->OnClicked.AddDynamic(this,&UBeachIntroWidget::SubmitName);
    if (auto* Button=Cast<UButton>(GetWidgetFromName(TEXT("SkipSceneryButton")))) Button->OnClicked.AddDynamic(this,&UBeachIntroWidget::SkipScenery);
    if (auto* Button=Cast<UButton>(GetWidgetFromName(TEXT("StoryButton")))) Button->OnClicked.AddDynamic(this,&UBeachIntroWidget::ContinueStory);
    if (auto* Button=Cast<UButton>(GetWidgetFromName(TEXT("PlayButton")))) Button->OnClicked.AddDynamic(this,&UBeachIntroWidget::PlayGame);
    if (auto* Button=Cast<UButton>(GetWidgetFromName(TEXT("SettingsButton")))) Button->OnClicked.AddDynamic(this,&UBeachIntroWidget::OpenSettings);
    if (auto* Button=Cast<UButton>(GetWidgetFromName(TEXT("ShopButton")))) Button->OnClicked.AddDynamic(this,&UBeachIntroWidget::ShowShop);
    if (auto* Button=Cast<UButton>(GetWidgetFromName(TEXT("SettingsClose")))) Button->OnClicked.AddDynamic(this,&UBeachIntroWidget::CloseOptions);
    if (auto* Button=Cast<UButton>(GetWidgetFromName(TEXT("ShopClose")))) Button->OnClicked.AddDynamic(this,&UBeachIntroWidget::CloseOptions);
    if (auto* Button=Cast<UButton>(GetWidgetFromName(TEXT("BestiaryButton")))) Button->OnClicked.AddDynamic(this,&UBeachIntroWidget::ShowBestiary);
    if (auto* Button=Cast<UButton>(GetWidgetFromName(TEXT("BestiaryClose")))) Button->OnClicked.AddDynamic(this,&UBeachIntroWidget::CloseOptions);
    if (auto* Button=Cast<UButton>(GetWidgetFromName(TEXT("EndingReturn")))) Button->OnClicked.AddDynamic(this,&UBeachIntroWidget::BackToMenu);
}

void UBeachIntroWidget::NativeTick(const FGeometry& Geometry,float DeltaSeconds)
{
    Super::NativeTick(Geometry,DeltaSeconds);
    if (Director) RefreshIntro();
}

void UBeachIntroWidget::NativeDestruct()
{
    OnDestroy();
    Super::NativeDestruct();
}

void UBeachIntroWidget::DisplayPanel(const TCHAR* Name,bool bVisible)
{
    if (auto* Widget=GetWidgetFromName(Name))
        Widget->SetVisibility(bVisible?ESlateVisibility::SelfHitTestInvisible:ESlateVisibility::Collapsed);
}

void UBeachIntroWidget::SetText(const TCHAR* Name,const FString& Text)
{
    if (auto* Widget=Cast<UTextBlock>(GetWidgetFromName(Name))) Widget->SetText(FText::FromString(Text));
}

void UBeachIntroWidget::SetPanelOpacity(const TCHAR* Name,float Opacity)
{
    if (auto* Widget=GetWidgetFromName(Name)) Widget->SetRenderOpacity(Opacity);
}

void UBeachIntroWidget::UpdatePresentation()
{
    if (!Director) return;
    const auto Phase=Director->Phase;
    DisplayPanel(TEXT("ScenicPanel"),Phase==EBeachIntroPhase::Scenic);
    DisplayPanel(TEXT("NamePanel"),Phase==EBeachIntroPhase::Username);
    DisplayPanel(TEXT("StoryPanel"),Phase==EBeachIntroPhase::Story);
    const bool MenuVisible=(Phase==EBeachIntroPhase::Menu || Phase==EBeachIntroPhase::Landing);
    DisplayPanel(TEXT("MenuPanel"),MenuVisible && !bSettings && !bShop && !bBestiary);
    DisplayPanel(TEXT("SettingsPanel"),Phase==EBeachIntroPhase::Menu && bSettings);
    DisplayPanel(TEXT("ShopPanel"),Phase==EBeachIntroPhase::Menu && bShop);
    DisplayPanel(TEXT("BestiaryPanel"),Phase==EBeachIntroPhase::Menu && bBestiary);
    DisplayPanel(TEXT("LandingPanel"),(Phase==EBeachIntroPhase::Landing || Phase==EBeachIntroPhase::Takeoff || Phase==EBeachIntroPhase::StageLanding) && Director->LandingProgress>.18f);
    DisplayPanel(TEXT("EndingPanel"),Phase==EBeachIntroPhase::Epilogue && Director->bEpilogueComplete);
    SetPanelOpacity(TEXT("ScenicPanel"),Director->InterfaceOpacity);
    SetPanelOpacity(TEXT("NamePanel"),Director->InterfaceOpacity);
    SetPanelOpacity(TEXT("StoryPanel"),Director->InterfaceOpacity);
    SetPanelOpacity(TEXT("MenuPanel"),Director->InterfaceOpacity);
    if (Phase==EBeachIntroPhase::Scenic) SetText(TEXT("ScenicCaption"),Director->ScenicTitle);
    if (Phase==EBeachIntroPhase::Story)
    {
        SetText(TEXT("StoryText"),Director->StoryVisibleText);
        SetText(TEXT("StoryPage"),FString::Printf(TEXT("前情提要　%02d / 04"),Director->StoryPage+1));
    }
    if (Phase==EBeachIntroPhase::Menu || Phase==EBeachIntroPhase::Landing)
        SetText(TEXT("MenuTitle"),Director->Username+TEXT("\n获得炸酱面的尝试！"));
    if (Phase==EBeachIntroPhase::Landing)
        SetText(TEXT("LandingText"),FString::Printf(TEXT("正在降落至防守阵地　%02d%%"),FMath::RoundToInt(Director->LandingProgress*100)));
    if (Phase==EBeachIntroPhase::Takeoff) SetText(TEXT("LandingText"),TEXT("飞艇起飞，准备空战"));
    if (Phase==EBeachIntroPhase::StageLanding) SetText(TEXT("LandingText"),TEXT("正在降落"));
    if (PreviousPhase!=Phase)
    {
        PreviousPhase=Phase;
        if (Phase==EBeachIntroPhase::Username && NameField)
        {
            NameField->SetText(FText::FromString(Director->Username));
            NameField->SetKeyboardFocus();
        }
    }
}

FReply UBeachIntroWidget::NativeOnKeyDown(const FGeometry& Geometry,const FKeyEvent& KeyEvent)
{
    if (Director && Director->Phase==EBeachIntroPhase::Scenic &&
        (KeyEvent.GetKey()==EKeys::SpaceBar || KeyEvent.GetKey()==EKeys::Escape))
    {
        Director->SkipScenery();
        return FReply::Handled();
    }
    return Super::NativeOnKeyDown(Geometry,KeyEvent);
}
void UBeachIntroWidget::SubmitName()
{
    if (Director && NameField && !Director->AcceptUsername(NameField->GetText().ToString()))
        SetText(TEXT("NameHint"),TEXT("请先输入一个名字。"));
}
void UBeachIntroWidget::NameCommitted(const FText&,ETextCommit::Type Method)
{
    if (Method==ETextCommit::OnEnter) SubmitName();
}
void UBeachIntroWidget::SkipScenery() { if (Director) Director->SkipScenery(); }
void UBeachIntroWidget::ContinueStory() { if (Director) Director->ContinueStory(); }
void UBeachIntroWidget::PlayGame() { if (Director) Director->BeginLanding(); }
void UBeachIntroWidget::OpenSettings()
{
    bSettings=true;
    bShop=false;
    if (Director && AimSlider)
        AimSlider->SetValue((Director->GetSensitivity()-.18f)/1.02f);
    UpdatePresentation();
}
void UBeachIntroWidget::ShowShop()
{
    bShop=true; bSettings=false; bBestiary=false;
    if (BestiaryWidget) { BestiaryWidget->OnDestroy(); BestiaryWidget=nullptr; }
    if (ShopWidget) { ShopWidget->OnDestroy(); ShopWidget=nullptr; }
    ShopWidget=CreateWidget<UBeachShopWidget>(GetOwningPlayer(),UBeachShopWidget::StaticClass());
    if (ShopWidget) ShopWidget->Reload(this);
    SetText(TEXT("ShopMessage"),TEXT(""));
    UpdateShopAndBestiary();
    UpdatePresentation();
}
void UBeachIntroWidget::ShowBestiary()
{
    bBestiary=true; bShop=false; bSettings=false;
    if (ShopWidget) { ShopWidget->OnDestroy(); ShopWidget=nullptr; }
    if (BestiaryWidget) { BestiaryWidget->OnDestroy(); BestiaryWidget=nullptr; }
    BestiaryWidget=CreateWidget<UBeachBestiaryWidget>(GetOwningPlayer(),UBeachBestiaryWidget::StaticClass());
    if (BestiaryWidget) BestiaryWidget->Reload(this);
    UpdateShopAndBestiary();
    UpdatePresentation();
}
void UBeachIntroWidget::BuyWine() { BuySupply(EBeachSupply::RiceWine); }
void UBeachIntroWidget::BuySpicy() { BuySupply(EBeachSupply::SpicyNoodles); }
void UBeachIntroWidget::BuyFire() { BuySupply(EBeachSupply::Firestorm); }
void UBeachIntroWidget::BuyBirds() { BuySupply(EBeachSupply::Birds); }
void UBeachIntroWidget::BackToMenu() { if (Director) Director->ReturnToMenu(); }
void UBeachIntroWidget::BuySupply(EBeachSupply Supply)
{
    UBeachOutGameSubsystem* OutGame=GetGameInstance()?GetGameInstance()->GetSubsystem<UBeachOutGameSubsystem>():nullptr;
    if (!OutGame) return;
    static const TCHAR* Ids[]={TEXT("Shop.Supply.RiceWine"),TEXT("Shop.Supply.SpicyNoodles"),TEXT("Shop.Supply.Firestorm"),TEXT("Shop.Supply.Birds")};
    const int32 Index=static_cast<int32>(Supply);
    const FBeachPurchaseResult Result=OutGame->PurchaseProduct(FName(Ids[FMath::Clamp(Index,0,3)]));
    SetText(TEXT("ShopMessage"),Result.bSuccess?TEXT("购买成功"):
        Result.Failure==EBeachPurchaseFailure::InsufficientCurrency?TEXT("金币不足"):TEXT("暂时无法购买"));
    UpdateShopAndBestiary();
}
void UBeachIntroWidget::BuySkin()
{
    UBeachOutGameSubsystem* OutGame=GetGameInstance()?GetGameInstance()->GetSubsystem<UBeachOutGameSubsystem>():nullptr;
    if (!OutGame || !OutGame->GetVanityData() || !OutGame->GetShopData()) return;
    const FName ProductId(TEXT("Shop.Vanity.201"));
    const bool bOwned=OutGame->GetVanityData()->GetStatus(BeachResourceKey::Vanity201)!=FBeachVanityStatus::Lock;
    const bool bChanged=bOwned?OutGame->ExecuteShopAction(ProductId):OutGame->PurchaseProduct(ProductId).bSuccess;
    const bool bDressed=OutGame->GetVanityData()->GetStatus(BeachResourceKey::Vanity201)==FBeachVanityStatus::DressOn;
    SetText(TEXT("ShopMessage"),bChanged?(bDressed?TEXT("已装备皮肤"):TEXT("已恢复默认服装")):TEXT("需要一份通关奖励炸酱面"));
    if (Director) Director->RefreshSkin();
    UpdateShopAndBestiary();
}
void UBeachIntroWidget::UpdateShopAndBestiary()
{
    UBeachOutGameSubsystem* OutGame=GetGameInstance()?GetGameInstance()->GetSubsystem<UBeachOutGameSubsystem>():nullptr;
    if (!OutGame || !OutGame->GetResourceData() || !OutGame->GetShopData() || !OutGame->GetVanityData() || !OutGame->GetBestiaryData()) return;
    const TBeachResourceData* Resource=OutGame->GetResourceData();
    const TBeachShopData* Shop=OutGame->GetShopData();
    const TBeachVanityData* Vanity=OutGame->GetVanityData();
    const TBeachBestiaryData* Bestiary=OutGame->GetBestiaryData();
    SetText(TEXT("ShopBalance"),FString::Printf(TEXT("金币  %d     炸酱面  %d"),
        static_cast<int32>(Resource->Get(BeachResourceKey::Gold)),static_cast<int32>(Resource->Get(BeachResourceKey::NoodleToken))));
    for (int32 I=0;I<static_cast<int32>(EBeachSupply::Count);++I)
    {
        const FBeachShopItemData* Product=I<static_cast<int32>(Shop->GetItems().size())?&Shop->GetItems()[I]:nullptr;
        const int32 Price=Product && !Product->Costs.empty()?static_cast<int32>(Product->Costs[0].Count):0;
        SetText(*FString::Printf(TEXT("ItemOwned%d"),I),FString::Printf(TEXT("%d 金币　持有 %d"),Price,static_cast<int32>(Resource->Get(BeachResourceKey::SupplyRiceWine+I))));
    }
    const int32 SkinStatus=Vanity->GetStatus(BeachResourceKey::Vanity201);
    SetText(TEXT("SkinOwned"),SkinStatus==FBeachVanityStatus::Lock?TEXT("兑换需要 1 份炸酱面"):SkinStatus==FBeachVanityStatus::DressOn?TEXT("已拥有 · 正在装备"):TEXT("已拥有"));
    SetText(TEXT("BuySkin_Label"),SkinStatus==FBeachVanityStatus::Lock?TEXT("兑换"):SkinStatus==FBeachVanityStatus::DressOn?TEXT("卸下"):TEXT("装备"));
    int32 Discovered=0;
    for (int32 I=0;I<static_cast<int32>(EBeachEnemyKind::Count);++I)
    {
        const FBeachBestiaryEntryData* Entry=Bestiary->FindByKind(I);
        const FBeachEnemyConfig* EnemyConfig=Entry?Entry->EnemyConfig:nullptr;
        const bool bKnown=Entry && Entry->bUnlocked && EnemyConfig;
        if (bKnown) ++Discovered;
        SetText(*FString::Printf(TEXT("EnemyName%d"),I),bKnown?EnemyConfig->DisplayName:TEXT("？？？"));
        SetText(*FString::Printf(TEXT("EnemyStats%d"),I),bKnown?FString::Printf(TEXT("生命 %.0f　速度 %.0f　金币 %d　击败 %lld"),EnemyConfig->MaxHealth,EnemyConfig->MoveSpeed,EnemyConfig->GoldReward,Entry->KillCount):TEXT("生命 ？？　速度 ？？　金币 ？？"));
        SetText(*FString::Printf(TEXT("EnemyDesc%d"),I),bKnown?EnemyConfig->Description:TEXT("首次击败后解锁"));
        if (auto* Image=Cast<UImage>(GetWidgetFromName(*FString::Printf(TEXT("EnemyIcon%d"),I))))
            Image->SetColorAndOpacity(bKnown?FLinearColor::White:FLinearColor(.13f,.13f,.13f,.65f));
    }
    SetText(TEXT("BestiaryCount"),FString::Printf(TEXT("%d / %d"),Discovered,static_cast<int32>(EBeachEnemyKind::Count)));
}
void UBeachIntroWidget::CloseOptions()
{
    if (ShopWidget) { ShopWidget->OnDestroy(); ShopWidget=nullptr; }
    if (BestiaryWidget) { BestiaryWidget->OnDestroy(); BestiaryWidget=nullptr; }
    bShop=false; bSettings=false; bBestiary=false; UpdatePresentation();
}
void UBeachIntroWidget::ExecuteShopSupply(EBeachSupply Supply) { BuySupply(Supply); }
void UBeachIntroWidget::ExecuteShopSkin() { BuySkin(); }
void UBeachIntroWidget::RefreshShopPanel() { if (bShop) UpdateShopAndBestiary(); }
void UBeachIntroWidget::RefreshBestiaryPanel() { if (bBestiary) UpdateShopAndBestiary(); }
void UBeachIntroWidget::ChangeSensitivity(float Value)
{
    if (!Director) return;
    Director->SetSensitivity(.18f+Value*1.02f);
    SetText(TEXT("SensitivityValue"),FString::Printf(TEXT("%.2f"),Director->GetSensitivity()));
}

bool UBeachShopWidget::Initialize() { return Super::Initialize(); }
void UBeachShopWidget::Reload(UBeachIntroWidget* InHost)
{
    OnDestroy();
    Host=InHost;
    if (!Host) return;
    BuyWineButton=Cast<UButton>(Host->GetWidgetFromName(TEXT("BuyWine")));
    if (BuyWineButton) BuyWineButton->OnClicked.AddDynamic(this,&UBeachShopWidget::BuyWine);
    BuySpicyButton=Cast<UButton>(Host->GetWidgetFromName(TEXT("BuySpicy")));
    if (BuySpicyButton) BuySpicyButton->OnClicked.AddDynamic(this,&UBeachShopWidget::BuySpicy);
    BuyFireButton=Cast<UButton>(Host->GetWidgetFromName(TEXT("BuyFire")));
    if (BuyFireButton) BuyFireButton->OnClicked.AddDynamic(this,&UBeachShopWidget::BuyFire);
    BuyBirdsButton=Cast<UButton>(Host->GetWidgetFromName(TEXT("BuyBirds")));
    if (BuyBirdsButton) BuyBirdsButton->OnClicked.AddDynamic(this,&UBeachShopWidget::BuyBirds);
    BuySkinButton=Cast<UButton>(Host->GetWidgetFromName(TEXT("BuySkin")));
    if (BuySkinButton) BuySkinButton->OnClicked.AddDynamic(this,&UBeachShopWidget::BuySkin);
    if (UGameInstance* GI=Host->GetGameInstance())
        if (UBeachOutGameSubsystem* Out=GI->GetSubsystem<UBeachOutGameSubsystem>())
        {
            if (auto* Resource=Out->GetResourceData()) ResourceHandle=Resource->OnChangedEvent.AddUObject(this,&UBeachShopWidget::HandleResourceChanged);
            if (auto* Shop=Out->GetShopData()) ShopHandle=Shop->OnChangedEvent.AddUObject(this,&UBeachShopWidget::HandleShopChanged);
            if (auto* Vanity=Out->GetVanityData()) VanityHandle=Vanity->OnChangedEvent.AddUObject(this,&UBeachShopWidget::HandleVanityChanged);
        }
    Refresh();
}
void UBeachShopWidget::OnDestroy()
{
    if (UGameInstance* GI=Host?Host->GetGameInstance():nullptr)
        if (UBeachOutGameSubsystem* Out=GI->GetSubsystem<UBeachOutGameSubsystem>())
        {
            if (auto* Resource=Out->GetResourceData(); Resource && ResourceHandle.IsValid()) Resource->OnChangedEvent.Remove(ResourceHandle);
            if (auto* Shop=Out->GetShopData(); Shop && ShopHandle.IsValid()) Shop->OnChangedEvent.Remove(ShopHandle);
            if (auto* Vanity=Out->GetVanityData(); Vanity && VanityHandle.IsValid()) Vanity->OnChangedEvent.Remove(VanityHandle);
        }
    ResourceHandle.Reset(); ShopHandle.Reset(); VanityHandle.Reset();
    if (BuyWineButton) BuyWineButton->OnClicked.RemoveDynamic(this,&UBeachShopWidget::BuyWine);
    if (BuySpicyButton) BuySpicyButton->OnClicked.RemoveDynamic(this,&UBeachShopWidget::BuySpicy);
    if (BuyFireButton) BuyFireButton->OnClicked.RemoveDynamic(this,&UBeachShopWidget::BuyFire);
    if (BuyBirdsButton) BuyBirdsButton->OnClicked.RemoveDynamic(this,&UBeachShopWidget::BuyBirds);
    if (BuySkinButton) BuySkinButton->OnClicked.RemoveDynamic(this,&UBeachShopWidget::BuySkin);
    BuyWineButton=nullptr; BuySpicyButton=nullptr; BuyFireButton=nullptr; BuyBirdsButton=nullptr; BuySkinButton=nullptr;
    Host=nullptr;
}
void UBeachShopWidget::Refresh() { if (Host) Host->RefreshShopPanel(); }
void UBeachShopWidget::HandleResourceChanged(int32 Key,double Count) { Refresh(); }
void UBeachShopWidget::HandleShopChanged() { Refresh(); }
void UBeachShopWidget::HandleVanityChanged(int32 Key,int32 OldStatus,int32 NewStatus) { Refresh(); }
void UBeachShopWidget::BuyWine() { if (Host) { Host->ExecuteShopSupply(EBeachSupply::RiceWine); Refresh(); } }
void UBeachShopWidget::BuySpicy() { if (Host) { Host->ExecuteShopSupply(EBeachSupply::SpicyNoodles); Refresh(); } }
void UBeachShopWidget::BuyFire() { if (Host) { Host->ExecuteShopSupply(EBeachSupply::Firestorm); Refresh(); } }
void UBeachShopWidget::BuyBirds() { if (Host) { Host->ExecuteShopSupply(EBeachSupply::Birds); Refresh(); } }
void UBeachShopWidget::BuySkin() { if (Host) { Host->ExecuteShopSkin(); Refresh(); } }

bool UBeachBestiaryWidget::Initialize() { return Super::Initialize(); }
void UBeachBestiaryWidget::Reload(UBeachIntroWidget* InHost)
{
    OnDestroy();
    Host=InHost;
    if (!Host) return;
    if (UGameInstance* GI=Host->GetGameInstance())
        if (UBeachOutGameSubsystem* Out=GI->GetSubsystem<UBeachOutGameSubsystem>())
            if (auto* Bestiary=Out->GetBestiaryData()) BestiaryHandle=Bestiary->OnChangedEvent.AddUObject(this,&UBeachBestiaryWidget::HandleBestiaryChanged);
    Refresh();
}
void UBeachBestiaryWidget::OnDestroy()
{
    if (UGameInstance* GI=Host?Host->GetGameInstance():nullptr)
        if (UBeachOutGameSubsystem* Out=GI->GetSubsystem<UBeachOutGameSubsystem>())
            if (auto* Bestiary=Out->GetBestiaryData(); Bestiary && BestiaryHandle.IsValid()) Bestiary->OnChangedEvent.Remove(BestiaryHandle);
    BestiaryHandle.Reset();
    Host=nullptr;
}
void UBeachBestiaryWidget::Refresh() { if (Host) Host->RefreshBestiaryPanel(); }
void UBeachBestiaryWidget::HandleBestiaryChanged() { Refresh(); }

UBeachRadarWidget::UBeachRadarWidget(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    TerrainBrush.DrawAs=ESlateBrushDrawType::Image;
}

bool UBeachRadarWidget::Initialize()
{
    return Super::Initialize();
}

void UBeachRadarWidget::Reload(ABeachGameMode* InMode)
{
    OnDestroy();
    BoundMode=InMode;
}

void UBeachRadarWidget::OnDestroy()
{
    BoundMode.Reset();
    Contacts.Reset();
    TerrainTexture=nullptr;
    TerrainBrush.SetResourceObject(nullptr);
    RefreshTime=0.f;
}

void UBeachRadarWidget::NativeConstruct()
{
    Super::NativeConstruct();
    SetVisibility(ESlateVisibility::HitTestInvisible);
    Reload(Cast<ABeachGameMode>(UGameplayStatics::GetGameMode(this)));
}

void UBeachRadarWidget::NativeDestruct()
{
    OnDestroy();
    Super::NativeDestruct();
}

void UBeachRadarWidget::BuildTerrain()
{
    APawn* Pawn=UGameplayStatics::GetPlayerPawn(this,0);
    if (!Pawn) return;
    Origin=Pawn->GetActorLocation();
    Forward=Pawn->GetActorForwardVector();
    Right=Pawn->GetActorRightVector();
    constexpr int32 Size=96;
    TerrainTexture=UTexture2D::CreateTransient(Size,Size,PF_B8G8R8A8);
    if (!TerrainTexture) return;
    TerrainTexture->SRGB=true;
    TerrainTexture->Filter=TF_Bilinear;
    FTexture2DMipMap& Mip=TerrainTexture->GetPlatformData()->Mips[0];
    auto* Pixels=static_cast<FColor*>(Mip.BulkData.Lock(LOCK_READ_WRITE));
    FCollisionQueryParams Params(SCENE_QUERY_STAT(RadarTerrain),true,Pawn);
    for (int32 Y=0;Y<Size;++Y)
    for (int32 X=0;X<Size;++X)
    {
        const float U=(X+.5f)/Size*2-1, V=(Y+.5f)/Size*2-1;
        if (U*U+V*V>1)
        {
            Pixels[Y*Size+X]=FColor(0,0,0,0);
            continue;
        }
        const FVector Point=Origin+Right*(U*Range)-Forward*(V*Range);
        FHitResult Hit;
        FColor Color(20,54,65);
        if (GetWorld()->LineTraceSingleByChannel(Hit,Point+FVector(0,0,3200),Point-FVector(0,0,2000),ECC_Visibility,Params))
        {
            const double H=Hit.ImpactPoint.Z-Origin.Z;
            if (Hit.ImpactPoint.Z<1235)
                Color=FColor(28,66,80);
            else if (H>230)
                Color=FColor(43,68,48);
            else
            {
                const float Shade=FMath::Clamp(.72f+static_cast<float>(H)/850.f+static_cast<float>(Hit.ImpactNormal.Z)*.22f,.52f,1.28f);
                Color=FLinearColor(.23f*Shade,.31f*Shade,.19f*Shade,1).ToFColorSRGB();
            }
        }
        const float R=FMath::Sqrt(U*U+V*V);
        if (R>.97f) Color.A=FMath::RoundToInt(255*FMath::Clamp((1-R)/.03f,0.f,1.f));
        Pixels[Y*Size+X]=Color;
    }
    Mip.BulkData.Unlock();
    TerrainTexture->UpdateResource();
    TerrainBrush.SetResourceObject(TerrainTexture);
    TerrainBrush.ImageSize=FVector2D(Size,Size);
}

void UBeachRadarWidget::NativeTick(const FGeometry& Geometry,float DeltaSeconds)
{
    Super::NativeTick(Geometry,DeltaSeconds);
    const ABeachGameMode* GM=BoundMode.Get();
    if (!GM)
    {
        GM=Cast<ABeachGameMode>(UGameplayStatics::GetGameMode(this));
    }
    if (!GM || !GM->IsCombatActive()) return;
    auto* RadarPawn=UGameplayStatics::GetPlayerPawn(this,0);
    if (!TerrainTexture || (RadarPawn && FVector::Dist2D(RadarPawn->GetActorLocation(),Origin)>900)) BuildTerrain();
    auto* Pawn=Cast<ABeachTurret>(UGameplayStatics::GetPlayerPawn(this,0));
    if (!Pawn) return;
    RefreshTime+=DeltaSeconds;
    if (RefreshTime<.08f) return;
    RefreshTime=0;
    Heading=Pawn->YawPivot->GetRelativeRotation().Yaw;
    const FVector ContactOrigin=Pawn->GetActorLocation();
    Contacts.Reset();
    for (TActorIterator<ABeachEnemy> It(GetWorld());It;++It)
    {
        if (!It->data.IsValid() || It->data->GetHp()<=0) continue;
        const FVector Offset=It->GetActorLocation()-ContactOrigin;
        const FVector2D P(FVector::DotProduct(Offset,Right)/Range,-FVector::DotProduct(Offset,Forward)/Range);
        if (P.SizeSquared()<.96f) Contacts.Add(P);
    }
}

int32 UBeachRadarWidget::NativePaint(const FPaintArgs& Args,const FGeometry& Geometry,const FSlateRect& CullingRect,
    FSlateWindowElementList& DrawElements,int32 Layer,const FWidgetStyle& Style,bool bParentEnabled) const
{
    Layer=Super::NativePaint(Args,Geometry,CullingRect,DrawElements,Layer,Style,bParentEnabled);
    const FVector2D Size=Geometry.GetLocalSize();
    const float Diameter=static_cast<float>(FMath::Min(Size.X,Size.Y));
    const float Radius=Diameter*.5f;
    const FVector2D Center=Size*.5;
    const auto DrawBox=[&](FVector2D At,FVector2D Extent,const FSlateBrush* Brush,FLinearColor Color,int32 Depth)
    {
        FSlateDrawElement::MakeBox(DrawElements,Depth,Geometry.ToPaintGeometry(Extent,FSlateLayoutTransform(At)),Brush,ESlateDrawEffect::None,Color);
    };
    static const FSlateRoundedBoxBrush Dark(FLinearColor(.015f,.024f,.027f,.91f),FVector2D(2,2));
    static const FSlateRoundedBoxBrush Dot(FLinearColor::White,FVector2D(2,2));
    DrawBox(Center-FVector2D(Radius,Radius),FVector2D(Diameter),&Dark,FLinearColor::White,Layer+1);
    if (TerrainTexture)
        DrawBox(Center-FVector2D(Radius-3),FVector2D(Diameter-6),&TerrainBrush,FLinearColor(.9f,.95f,.87f,.92f),Layer+2);
    auto Circle=[&](float R,FLinearColor Color,float Thickness,int32 Depth)
    {
        TArray<FVector2D> Line;
        for (int32 I=0;I<=72;++I)
        {
            const float A=2*PI*I/72;
            Line.Add(Center+FVector2D(FMath::Cos(A),FMath::Sin(A))*R);
        }
        FSlateDrawElement::MakeLines(DrawElements,Depth,Geometry.ToPaintGeometry(),Line,ESlateDrawEffect::None,Color,true,Thickness);
    };
    Circle(Radius-2,FLinearColor(.68f,.82f,.72f,1),2,Layer+3);
    Circle(Radius*.60f,FLinearColor(.75f,.85f,.72f,.40f),1,Layer+3);
    Circle(Radius*.30f,FLinearColor(.75f,.85f,.72f,.30f),1,Layer+3);
    const FLinearColor Grid(.74f,.85f,.75f,.28f);
    FSlateDrawElement::MakeLines(DrawElements,Layer+3,Geometry.ToPaintGeometry(),TArray<FVector2D>{Center+FVector2D(-Radius+5,0),Center+FVector2D(Radius-5,0)},ESlateDrawEffect::None,Grid,true,1);
    FSlateDrawElement::MakeLines(DrawElements,Layer+3,Geometry.ToPaintGeometry(),TArray<FVector2D>{Center+FVector2D(0,-Radius+5),Center+FVector2D(0,Radius-5)},ESlateDrawEffect::None,Grid,true,1);
    for (const FVector2D& Contact:Contacts)
    {
        const FVector2D P=Center+Contact*(Radius-7);
        DrawBox(P-FVector2D(5),FVector2D(10),&Dot,FLinearColor(.06f,.018f,.015f,1),Layer+4);
        DrawBox(P-FVector2D(3.4),FVector2D(6.8),&Dot,FLinearColor(1,.15f,.09f,1),Layer+5);
    }
    DrawBox(Center-FVector2D(6),FVector2D(12),&Dot,FLinearColor(.03f,.12f,.08f,1),Layer+6);
    DrawBox(Center-FVector2D(4),FVector2D(8),&Dot,FLinearColor(.3f,1,.55f,1),Layer+7);
    const float A=FMath::DegreesToRadians(Heading);
    const FVector2D Aim(FMath::Sin(A),-FMath::Cos(A));
    FSlateDrawElement::MakeLines(DrawElements,Layer+7,Geometry.ToPaintGeometry(),TArray<FVector2D>{Center+Aim*6,Center+Aim*16},ESlateDrawEffect::None,FLinearColor(.4f,1,.6f,1),true,2);
    return Layer+7;
}
