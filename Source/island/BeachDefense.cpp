#include "BeachDefense.h"
#include "BeachIntro.h"
#include "Config/BeachConfigIds.h"
#include "Camera/CameraComponent.h"
#include "Camera/CameraActor.h"
#include "HAL/FileManager.h"
#include "Blueprint/WidgetTree.h"
#include "Logic/BeachLogicCluster.h"
#include "System/BeachDataSubsystem.h"
#include "Components/TextBlock.h"
#include "Components/ProgressBar.h"
#include "Components/Button.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Components/Image.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "TimerManager.h"
#include "InputCoreTypes.h"
#include "Engine/GameViewportClient.h"
#include "UnrealClient.h"
#include "Misc/Paths.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "GameFramework/PlayerStart.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    template<class T> T* Asset(const TCHAR* Path) { return LoadObject<T>(nullptr, Path); }
    ABeachGameMode* Mode(const UObject* Context) { return Cast<ABeachGameMode>(UGameplayStatics::GetGameMode(Context)); }
    struct FAirWaveDifficulty
    {
        int32 Count;
        float Health;
        float Speed;
        float Damage;
        float Interval;
        float Distance;
        float LaneScale;
        float HeightSpread;
    };
    const FAirWaveDifficulty& AirWaveDifficulty(int32 Stage,int32 Wave)
    {
        static const FAirWaveDifficulty Levels[]={
            {6,100,300,15,2.15f,3200,1.35f,130},
            {6,115,340,17,1.85f,3200,1.55f,175},
            {8,135,385,19,1.45f,3100,1.9f,220}
        };
        return Levels[Stage<=1?0:FMath::Clamp(Wave,1,2)];
    }
    UStaticMeshComponent* MeshPart(AActor* Actor, USceneComponent* Parent, const FName Name, const TCHAR* Path,
        FVector Location, FVector Scale, FRotator Rotation = FRotator::ZeroRotator)
    {
        auto* Part = Actor->CreateDefaultSubobject<UStaticMeshComponent>(Name);
        Part->SetupAttachment(Parent);
        Part->SetStaticMesh(Asset<UStaticMesh>(Path));
        Part->SetRelativeLocation(Location);
        Part->SetRelativeScale3D(Scale);
        Part->SetRelativeRotation(Rotation);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        return Part;
    }
}
ABeachTurret::ABeachTurret()
{
    PrimaryActorTick.bCanEverTick = true;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Base"));
    YawPivot = CreateDefaultSubobject<USceneComponent>(TEXT("YawPivot"));
    YawPivot->SetupAttachment(RootComponent);
    PitchPivot = CreateDefaultSubobject<USceneComponent>(TEXT("PitchPivot"));
    PitchPivot->SetupAttachment(YawPivot);
    PitchPivot->SetRelativeLocation(FVector(0,0,150));
    Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("AimingCamera"));
    Camera->SetupAttachment(PitchPivot);
    Camera->SetRelativeLocation(FVector(-220,0,85));
    Camera->FieldOfView = 85;
    Camera->PostProcessSettings.bOverride_MotionBlurAmount=true;
    Camera->PostProcessSettings.MotionBlurAmount=0.f;
    Muzzle = CreateDefaultSubobject<USceneComponent>(TEXT("Muzzle"));
    Muzzle->SetupAttachment(PitchPivot);
    Muzzle->SetRelativeLocation(FVector(280,0,0));
    auto* Base = MeshPart(this, RootComponent, TEXT("ArmoredBase"), TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), FVector(0,0,45), FVector(2.4,2.4,0.9));
    auto* Turret = MeshPart(this, YawPivot, TEXT("TurretHousing"), TEXT("/Engine/BasicShapes/Cube.Cube"), FVector(0,0,115), FVector(1.9,1.55,0.7));
    auto* Barrel = MeshPart(this, PitchPivot, TEXT("GunBarrel"), TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), FVector(160,0,0), FVector(.23,.23,2.4), FRotator(90,0,0));
    auto* Brake = MeshPart(this, PitchPivot, TEXT("MuzzleBrake"), TEXT("/Engine/BasicShapes/Cube.Cube"), FVector(270,0,0), FVector(.35,.36,.36));
    for (auto* Part : {Base,Turret,Barrel,Brake}) Part->SetMaterial(0, Asset<UMaterialInterface>(TEXT("/Game/BeachDefense/Materials/M_Armor.M_Armor")));
    FlashMesh = MeshPart(this, Muzzle, TEXT("MuzzleFlame"), TEXT("/Engine/BasicShapes/Sphere.Sphere"), FVector(12,0,0), FVector(.85,.28,.28));
    FlashMesh->SetMaterial(0,Asset<UMaterialInterface>(TEXT("/Game/BeachDefense/Materials/M_Flame.M_Flame")));
    FlashMesh->SetVisibility(false);
    Flash = CreateDefaultSubobject<UPointLightComponent>(TEXT("MuzzleLight"));
    Flash->SetupAttachment(Muzzle);
    Flash->SetLightColor(FLinearColor(1,.38,.05));
    Flash->SetIntensity(0);
    Flash->SetAttenuationRadius(600);
}
void ABeachTurret::BeginPlay()
{
    Super::BeginPlay();
    if (!data.IsValid())
    {
        if (UGameInstance* GameInstance=GetGameInstance())
        {
            if (UBeachDataSubsystem* DataSubsystem=GameInstance->GetSubsystem<UBeachDataSubsystem>(); DataSubsystem && DataSubsystem->GetTurretDataHandler())
                data=DataSubsystem->GetTurretDataHandler()->CreateData(BeachConfigIds::TurretPlayer);
        }
    }
    if (data.IsValid())
    {
        if (const UBeachTravelSession* Session=Cast<UBeachTravelSession>(GetGameInstance()))
            data->SetSensitivity(Session->AimSensitivity);
    }
    else
    {
        UE_LOG(LogTemp,Error,TEXT("BEACH_TURRET_DATA_MISSING"));
    }
    if (auto* PC = Cast<APlayerController>(GetController()))
        if (auto* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
            if (Mapping) Subsystem->AddMappingContext(Mapping,0);
    PitchPivot->SetRelativeRotation(FRotator(-3.5f,0,0));
}
void ABeachTurret::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (data.IsValid())
    {
        if (UGameInstance* GameInstance=GetGameInstance())
        {
            if (UBeachDataSubsystem* DataSubsystem=GameInstance->GetSubsystem<UBeachDataSubsystem>(); DataSubsystem && DataSubsystem->GetTurretDataHandler())
                DataSubsystem->GetTurretDataHandler()->DestroyData(data);
        }
        if (data.IsValid())
        {
            data->OnDestroy();
            data.Reset();
        }
    }
    Super::EndPlay(EndPlayReason);
}
void ABeachTurret::SetupPlayerInputComponent(UInputComponent* Input)
{
    Super::SetupPlayerInputComponent(Input);
    Input->BindKey(EKeys::Q,IE_Pressed,this,&ABeachTurret::PauseKey).bExecuteWhenPaused=true;
    Input->BindKey(EKeys::One,IE_Pressed,this,&ABeachTurret::UseWine);
    Input->BindKey(EKeys::Two,IE_Pressed,this,&ABeachTurret::UseSpicy);
    Input->BindKey(EKeys::Three,IE_Pressed,this,&ABeachTurret::UseFire);
    Input->BindKey(EKeys::Four,IE_Pressed,this,&ABeachTurret::UseBirds);
    if (auto* Enhanced = Cast<UEnhancedInputComponent>(Input))
    {
        if (!bUseBlueprintInput && LookAction) Enhanced->BindAction(LookAction,ETriggerEvent::Triggered,this,&ABeachTurret::Look);
        if (!bUseBlueprintInput && FireAction) Enhanced->BindAction(FireAction,ETriggerEvent::Triggered,this,&ABeachTurret::Fire);
        if (ZoomAction) {
            Enhanced->BindAction(ZoomAction,ETriggerEvent::Started,this,&ABeachTurret::Zoom);
            Enhanced->BindAction(ZoomAction,ETriggerEvent::Completed,this,&ABeachTurret::EndZoom);
        }
        if (RestartAction) Enhanced->BindAction(RestartAction,ETriggerEvent::Started,this,&ABeachTurret::RestartMatch);
    }
    if (auto* PC = Cast<APlayerController>(GetController()))
        if (auto* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
            if (Mapping) Subsystem->AddMappingContext(Mapping,0);
}
void ABeachTurret::Look(const FInputActionValue& Value) { AimInput(Value.Get<FVector2D>()); }
void ABeachTurret::Fire(const FInputActionValue&) { FireInput(); }
void ABeachTurret::Zoom(const FInputActionValue&) { if (data.IsValid() && Mode(this) && Mode(this)->bCombatActive && !Mode(this)->bFinished) data->SetZoom(true); }
void ABeachTurret::EndZoom(const FInputActionValue&) { if (data.IsValid()) data->SetZoom(false); }
void ABeachTurret::RestartMatch(const FInputActionValue&) { if (Mode(this) && Mode(this)->bFinished) Mode(this)->RestartDefence(); }
void ABeachTurret::PauseKey() { if (auto* GM=Mode(this)) GM->TogglePauseMenu(); }
void ABeachTurret::UseWine() { UseSupply(EBeachSupply::RiceWine); }
void ABeachTurret::UseSpicy() { UseSupply(EBeachSupply::SpicyNoodles); }
void ABeachTurret::UseFire() { UseSupply(EBeachSupply::Firestorm); }
void ABeachTurret::UseBirds() { UseSupply(EBeachSupply::Birds); }
void ABeachTurret::UseSupply(EBeachSupply Supply) { if (auto* GM=Mode(this)) GM->UseSupply(Supply); }
void ABeachTurret::SetSensitivity(float InSensitivity) { if (data.IsValid()) data->SetSensitivity(InSensitivity); }
float ABeachTurret::GetSensitivity() const { return data.IsValid() ? data->GetSensitivity() : .55f; }
void ABeachTurret::ApplyAim(FVector2D MouseDelta)
{
    if (!data.IsValid() || (Mode(this) && (!Mode(this)->bCombatActive || Mode(this)->bFinished))) return;
    const auto* GM=Mode(this);
    const bool bAir=GM && GM->bAirCombat;
    const FVector2D Aim=data->ApplyAimDelta(MouseDelta,YawPivot->GetRelativeRotation().Yaw,PitchPivot->GetRelativeRotation().Pitch,bAir);
    YawPivot->SetRelativeRotation(FRotator(0,Aim.X,0));
    PitchPivot->SetRelativeRotation(FRotator(Aim.Y,0,0));
}
bool ABeachTurret::CanFire() const { return ProjectileClass && data.IsValid() && data->IsShotReady(GetWorld()->GetTimeSeconds()) && (!Mode(this) || (Mode(this)->bCombatActive && !Mode(this)->bFinished)); }
bool ABeachTurret::TraceAim(FHitResult& Hit) const
{
    const FVector Start=Camera->GetComponentLocation();
    const FVector End=Start+Camera->GetForwardVector()*30000;
    FCollisionQueryParams Params(SCENE_QUERY_STAT(Aim),true,this);
    const bool bDirectHit=GetWorld()->LineTraceSingleByChannel(Hit,Start,End,ECC_Visibility,Params);
    const auto* GM=Mode(this);
    if (GM && GM->bAirCombat && !Cast<ABeachEnemy>(Hit.GetActor()))
    {
        // A small screen-space equivalent margin helps with fast, thin wings.
        // The sweep ends at the first directly hit obstacle, so it cannot shoot through it.
        FHitResult Assist;
        Params.bTraceComplex=false;
        const FVector Limit=bDirectHit?Hit.ImpactPoint:End;
        const float AssistRadius=data.IsValid()?data->config->AirAimAssistRadius:20.f;
        if (GetWorld()->SweepSingleByChannel(Assist,Start,Limit,FQuat::Identity,ECC_Visibility,FCollisionShape::MakeSphere(AssistRadius),Params))
        {
            if (const auto* Enemy=Cast<ABeachEnemy>(Assist.GetActor());Enemy && Enemy->IsAirborne() && Enemy->data.IsValid() && Enemy->data->GetHp()>0)
            {
                Hit=Assist;
                return true;
            }
        }
    }
    return bDirectHit;
}
FVector ABeachTurret::CalculateAimPoint() const
{
    FHitResult Hit;
    return TraceAim(Hit)?Hit.ImpactPoint:Camera->GetComponentLocation()+Camera->GetForwardVector()*30000;
}
void ABeachTurret::SpawnRound(FVector AimPoint)
{
    if (!data.IsValid() || data->config->ProjectileConfig==nullptr) return;
    auto* GM=Mode(this);
    data->NotifyShot(GetWorld()->GetTimeSeconds(),GM?GM->FireIntervalScale():1.f);
    FHitResult AirHit;
    // Aimed air shots use the exact camera ray. A fast airborne target can
    // otherwise leave the muzzle-to-target path before the physical tracer arrives.
    ABeachEnemy* AirTarget=nullptr;
    if (GM && GM->bAirCombat && TraceAim(AirHit))
    {
        if (auto* Enemy=Cast<ABeachEnemy>(AirHit.GetActor());Enemy && Enemy->IsAirborne() && Enemy->data.IsValid() && Enemy->data->GetHp()>0)
        {
            AirTarget=Enemy;
            AimPoint=AirHit.ImpactPoint;
        }
    }
    FActorSpawnParameters Params;
    Params.Owner=this;
    Params.Instigator=this;
    Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    if (auto* Round=GetWorld()->SpawnActor<ABeachProjectile>(ProjectileClass,Muzzle->GetComponentLocation(),(AimPoint-Muzzle->GetComponentLocation()).Rotation(),Params))
    {
        if (!Round->data.IsValid())
        {
            UE_LOG(LogTemp,Error,TEXT("BEACH_PROJECTILE_DATA_MISSING"));
            Round->Destroy();
            return;
        }
        Round->data->ScaleDamage(GM?GM->RoundDamageScale():1.f);
        if (AirTarget) Round->ResolveAirHit(AirTarget,AirHit);
        else if (GM && GM->bAirCombat) Round->EnableAirFlight();
    }
}
void ABeachTurret::ShowMuzzleFlash()
{
    FlashUntil = GetWorld()->GetTimeSeconds()+.065f;
    FlashMesh->SetVisibility(true);
    Flash->SetIntensity(8500);
    if (FireSound) UGameplayStatics::PlaySoundAtLocation(this,FireSound,Muzzle->GetComponentLocation(),.65f,FMath::FRandRange(.92f,1.08f));
}
void ABeachTurret::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (GetWorld()->GetTimeSeconds() >= FlashUntil) { FlashMesh->SetVisibility(false); Flash->SetIntensity(0); }
    const float TargetFOV=data.IsValid()?(data->IsZooming()?data->config->ZoomFOV:data->config->AimFOV):85.f;
    Camera->SetFieldOfView(FMath::FInterpTo(Camera->FieldOfView,TargetFOV,DeltaSeconds,18));
}

ABeachProjectile::ABeachProjectile()
{
    Collision = CreateDefaultSubobject<USphereComponent>(TEXT("HitSphere"));
    Collision->InitSphereRadius(5);
    Collision->SetCollisionProfileName(TEXT("BlockAllDynamic"));
    Collision->SetCollisionResponseToChannel(ECC_Visibility,ECR_Ignore);
    RootComponent = Collision;
    Tracer = MeshPart(this, Collision, TEXT("EmissiveTracer"), TEXT("/Engine/BasicShapes/Sphere.Sphere"), FVector(-48,0,0), FVector(1.25,.09,.09));
    Tracer->SetMaterial(0, Asset<UMaterialInterface>(TEXT("/Game/BeachDefense/Materials/M_Tracer.M_Tracer")));
    Movement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("StraightFlight"));
    Movement->InitialSpeed = 8500;
    Movement->MaxSpeed = 8500;
    Movement->ProjectileGravityScale = 0;
    Movement->bRotationFollowsVelocity = true;
    Movement->bShouldBounce = false;
    InitialLifeSpan = 4;
    ImpactMaterial = Asset<UMaterialInterface>(TEXT("/Game/BeachDefense/Materials/M_Impact.M_Impact"));
}
void ABeachProjectile::BeginPlay()
{
    Super::BeginPlay();
    if (!data.IsValid())
    {
        if (UGameInstance* GameInstance=GetGameInstance())
        {
            if (UBeachDataSubsystem* DataSubsystem=GameInstance->GetSubsystem<UBeachDataSubsystem>(); DataSubsystem && DataSubsystem->GetProjectileDataHandler())
                data=DataSubsystem->GetProjectileDataHandler()->CreateData(BeachConfigIds::ProjectilePlayerCannon);
        }
    }
    if (data.IsValid())
    {
        const FBeachProjectileConfig* ProjectileConfig=data->config;
        Movement->InitialSpeed=ProjectileConfig->FlightSpeed;
        Movement->MaxSpeed=ProjectileConfig->FlightSpeed;
        Movement->ProjectileGravityScale=ProjectileConfig->GravityScale;
        Movement->Velocity=GetActorForwardVector()*ProjectileConfig->FlightSpeed;
        SetLifeSpan(ProjectileConfig->LifeSpan);
    }
    else
    {
        UE_LOG(LogTemp,Error,TEXT("BEACH_PROJECTILE_DATA_MISSING"));
    }
    Collision->IgnoreActorWhenMoving(GetOwner(),true);
    Collision->OnComponentHit.AddDynamic(this,&ABeachProjectile::OnHit);
}
void ABeachProjectile::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (data.IsValid())
    {
        if (UGameInstance* GameInstance=GetGameInstance())
        {
            if (UBeachDataSubsystem* DataSubsystem=GameInstance->GetSubsystem<UBeachDataSubsystem>(); DataSubsystem && DataSubsystem->GetProjectileDataHandler())
                DataSubsystem->GetProjectileDataHandler()->DestroyData(data);
        }
        if (data.IsValid())
        {
            data->OnDestroy();
            data.Reset();
        }
    }
    Super::EndPlay(EndPlayReason);
}
void ABeachProjectile::OnHit(UPrimitiveComponent*, AActor* Other, UPrimitiveComponent*, FVector, const FHitResult& Hit)
{
    if (!data.IsValid() || data->IsResolved() || Other == GetOwner()) return;
    data->MarkResolved();
    if (HitSound) UGameplayStatics::PlaySoundAtLocation(this,HitSound,Hit.ImpactPoint,.35f,FMath::FRandRange(.85f,1.2f));
    ResolveHit(Other,Hit);
}
bool ABeachProjectile::DamageEnemy(AActor* Target)
{
    auto* Enemy=Cast<ABeachEnemy>(Target);
    if (!data.IsValid() || !IsValid(Enemy) || !Enemy->data.IsValid() || Enemy->data->GetHp()<=0) return false;
    ABeachGameMode* GameMode=Mode(this);
    UBeachLogicCluster* Logic=GameMode?GameMode->GetLogicCluster():nullptr;
    if (!Logic || !Logic->IsInitialized())
    {
        UE_LOG(LogTemp,Warning,TEXT("BEACH_LOGIC_MISSING projectile_damage_ignored"));
        return false;
    }
    const float Before=Enemy->data->GetHp();
    const bool bApplied=Logic->ApplyProjectileDamage(*data,*Enemy->data);
    if (bApplied)
    {
        if (Enemy->IsAirborne())
            UE_LOG(LogTemp,Display,TEXT("AIR_DAMAGE target=%s damage=%.0f health=%.0f->%.0f"),*Enemy->GetName(),data->GetDamage(),Before,Enemy->data->GetHp());
    }
    return bApplied;
}
void ABeachProjectile::ResolveAirHit(AActor* Target,const FHitResult& Hit)
{
    if (!data.IsValid() || data->IsResolved()) return;
    data->MarkResolved();
    // The shot is already resolved by the crosshair. Keep the flying tracer,
    // disable further collision, and end it at the impact distance.
    Collision->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    const float TracerSpeed=data->config->AirFlightSpeed;
    Movement->MaxSpeed=TracerSpeed;
    Movement->SetVelocityInLocalSpace(FVector(TracerSpeed,0,0));
    SetLifeSpan(FMath::Max(.035f,FVector::Dist(GetActorLocation(),Hit.ImpactPoint)/TracerSpeed));
    UE_LOG(LogTemp,Display,TEXT("AIR_AIM_HIT target=%s zone=%s"),*GetNameSafe(Target),*GetNameSafe(Hit.GetComponent()));
    DamageEnemy(Target);
    if (HitSound) UGameplayStatics::PlaySoundAtLocation(this,HitSound,Hit.ImpactPoint,.35f);
}
void ABeachProjectile::EnableAirFlight()
{
    if (!data.IsValid()) return;
    const float TracerSpeed=data->config->AirFlightSpeed;
    Movement->MaxSpeed=TracerSpeed;
    Movement->SetVelocityInLocalSpace(FVector(TracerSpeed,0,0));
}
void ABeachProjectile::PlaceImpact(const FHitResult& Hit)
{
    if (ImpactMaterial && Hit.bBlockingHit)
        UGameplayStatics::SpawnDecalAtLocation(this,ImpactMaterial,FVector(10,15,15),Hit.ImpactPoint,(-Hit.ImpactNormal).Rotation(),24);
}
void ABeachProjectile::FinishImpact() { Destroy(); }

ABeachEnemy::ABeachEnemy()
{
    PrimaryActorTick.bCanEverTick = true;
    GetCapsuleComponent()->InitCapsuleSize(35,88);
    GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
    GetMesh()->SetSkeletalMeshAsset(Asset<USkeletalMesh>(TEXT("/Game/QuantumCharacter/Mesh/SKM_QuantumCharacter.SKM_QuantumCharacter")));
    GetMesh()->SetRelativeLocation(FVector(0,0,-88));
    GetMesh()->SetRelativeRotation(FRotator(0,-90,0));
    GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    GetCharacterMovement()->bOrientRotationToMovement = true;
    GetCharacterMovement()->bEnablePhysicsInteraction=false;
    GetCharacterMovement()->RotationRate = FRotator(0,540,0);
    AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
    HostileMarker = CreateDefaultSubobject<UTextRenderComponent>(TEXT("HostileMarker"));
    HostileMarker->SetupAttachment(GetCapsuleComponent());
    HostileMarker->SetRelativeLocation(FVector(0,0,125));
    HostileMarker->SetText(FText::FromString(TEXT("V")));
    HostileMarker->SetTextRenderColor(FColor(255,76,44));
    HostileMarker->SetHorizontalAlignment(EHTA_Center);
    HostileMarker->SetVerticalAlignment(EVRTA_TextCenter);
    HostileMarker->SetWorldSize(32);
    HostileMarker->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    MountBody=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MountBody")); MountBody->SetupAttachment(GetCapsuleComponent()); MountBody->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    MountDetails=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MountDetails")); MountDetails->SetupAttachment(GetCapsuleComponent()); MountDetails->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    WingedMount=CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("WingedMount")); WingedMount->SetupAttachment(GetCapsuleComponent()); WingedMount->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    MountedRider=CreateDefaultSubobject<UPoseableMeshComponent>(TEXT("MountedRider")); MountedRider->SetupAttachment(GetCapsuleComponent()); MountedRider->SetCollisionEnabled(ECollisionEnabled::NoCollision); MountedRider->SetVisibility(false);
}
void ABeachEnemy::ConfigureKind(EBeachEnemyKind NewKind)
{
    Kind=NewKind;
    if (!data.IsValid())
    {
        UGameInstance* GameInstance=UGameplayStatics::GetGameInstance(this);
        UBeachDataSubsystem* DataSubsystem=GameInstance?GameInstance->GetSubsystem<UBeachDataSubsystem>():nullptr;
        TBeachEnemyDataHandler* Handler=DataSubsystem?DataSubsystem->GetEnemyDataHandler():nullptr;
        if (Handler)
            data=Handler->CreateData(BeachEnemyConfigId(Kind));
    }
    if (!data.IsValid())
    {
        UE_LOG(LogTemp,Error,TEXT("BEACH_ENEMY_DATA_MISSING kind=%d"),static_cast<int32>(Kind));
        return;
    }
    if (Kind==EBeachEnemyKind::Soldier || Kind==EBeachEnemyKind::Runner)
    {
        GetCapsuleComponent()->InitCapsuleSize(35,88);
        GetMesh()->SetRelativeLocation(FVector(0,0,-88));
        GetMesh()->SetRelativeScale3D(FVector::OneVector);
        if (Kind==EBeachEnemyKind::Runner) HostileMarker->SetTextRenderColor(FColor(255,188,40));
        return;
    }
    GetCapsuleComponent()->InitCapsuleSize(75,125);
    GetMesh()->SetRelativeScale3D(FVector(.78f));
    HostileMarker->SetRelativeLocation(FVector(0,0,165));
    HostileMarker->SetTextRenderColor(Kind==EBeachEnemyKind::Dragonfly?FColor(255,75,215):FColor(255,76,44));
    if (Kind==EBeachEnemyKind::Dragonfly)
    {
        auto* MountAsset=Asset<USkeletalMesh>(TEXT("/Game/Cinematic_Dragonfly/Meshes/SK_Dragonfly.SK_Dragonfly"));
        WingedMount->SetSkeletalMeshAsset(MountAsset);
        if (MountAsset)
        {
            const auto B=MountAsset->GetBounds();
            const double Scale=460./FMath::Max(1.0,2*B.BoxExtent.GetMax());
            WingedMount->SetRelativeScale3D(FVector(Scale));
            WingedMount->SetRelativeLocation(FVector(0,0,-38));
            WingedMount->SetRelativeRotation(FRotator::ZeroRotator);

        }
        return;
    }
    UStaticMesh* MountAsset=nullptr;
    if (Kind==EBeachEnemyKind::Ant)
        MountAsset=Asset<UStaticMesh>(TEXT("/Game/ant/StaticMeshes/scene.scene"));
    else
    {
        MountAsset=Asset<UStaticMesh>(TEXT("/Game/spider/StaticMeshes/Spider_body_0.Spider_body_0"));
        MountDetails->SetStaticMesh(Asset<UStaticMesh>(TEXT("/Game/spider/StaticMeshes/Spider_eye_0.Spider_eye_0")));
    }
    MountBody->SetStaticMesh(MountAsset);
    if (MountAsset)
    {
        const auto B=MountAsset->GetBounds();
        const double Scale=300./FMath::Max(1.,2*FMath::Max(B.BoxExtent.X,B.BoxExtent.Y));
        // Both models share a Z-up coordinate system. The ant faces -X;
        // the spider's head and eye geometry face +X.
        const FRotator MountRotation(0,Kind==EBeachEnemyKind::Ant?180.f:0.f,0);
        const FVector CenterOffset=MountRotation.RotateVector(FVector(-B.Origin.X*Scale,-B.Origin.Y*Scale,0));
        const FVector Offset=CenterOffset+FVector(0,0,-125-(B.Origin.Z-B.BoxExtent.Z)*Scale);
        MountBody->SetRelativeTransform(FTransform(MountRotation,Offset,FVector(Scale)));
        MountDetails->SetRelativeTransform(FTransform(MountRotation,Offset,FVector(Scale)));
    }
}
void ABeachEnemy::ConfigureAirDifficulty(float InHealth,float InSpeed,float InDamage)
{
    if (!IsAirborne()) return;
    if (data.IsValid())
        data->ConfigureRuntimeStats(InHealth,InSpeed,InDamage);
}
void ABeachEnemy::BeginPlay()
{
    Super::BeginPlay();
    if (!data.IsValid()) ConfigureKind(Kind);
    if (!data.IsValid()) return;
    const float MovementSpeed=data->GetRuntimeSpeed();
    LastGroundProgress=GetWorld()->GetTimeSeconds(); NextProgressCheck=LastGroundProgress+1.f; GetCharacterMovement()->MaxWalkSpeed=MovementSpeed; GetCharacterMovement()->MaxFlySpeed=MovementSpeed; NextWebTime=GetWorld()->GetTimeSeconds()+2.7f; if (IsAirborne()) { GetCharacterMovement()->SetMovementMode(MOVE_Flying); if (auto* Anim=Asset<UAnimationAsset>(TEXT("/Game/Cinematic_Dragonfly/Animations/ANIM_TestSample.ANIM_TestSample"))) WingedMount->PlayAnimation(Anim,true); }
    if (auto* Anim=Asset<UAnimationAsset>((Kind==EBeachEnemyKind::Soldier || Kind==EBeachEnemyKind::Runner)?TEXT("/Game/QuantumCharacter/Demo/Animations/A_MM_Walk_InPlace.A_MM_Walk_InPlace"):TEXT("/Game/QuantumCharacter/Demo/Animations/A_MM_Idle.A_MM_Idle"))) { GetMesh()->PlayAnimation(Anim,true); GetMesh()->SetPlayRate(Kind==EBeachEnemyKind::Runner?2.25f:1.22f); }
    if (Kind==EBeachEnemyKind::Ant || Kind==EBeachEnemyKind::Spider || Kind==EBeachEnemyKind::Dragonfly)
    {
        MountedRider->SetSkinnedAssetAndUpdate(GetMesh()->GetSkeletalMeshAsset());
        MountedRider->SetVisibility(true);
        GetMesh()->SetVisibility(false);
        BeachSeatedPose(MountedRider);

        // Align the actual posed pelvis to the seating surface rather than
        // estimating a rider origin from the full mount bounding box.
        constexpr float RiderScale=.78f;
        constexpr float PelvisClearance=9.f;
        const FRotator RiderRotation(0,-90,0);
        const FVector Pelvis=MountedRider->GetBoneLocationByName(TEXT("pelvis"),EBoneSpaces::ComponentSpace);
        if (Kind==EBeachEnemyKind::Dragonfly && WingedMount->GetSkeletalMeshAsset())
        {
            // The dragonfly origin lies in its thorax. Anchor the rider to the
            // body bone, ahead of the wing roots, so flight animation cannot
            // separate the rider from its mount.
            const auto& Skeleton=WingedMount->GetSkeletalMeshAsset()->GetRefSkeleton();
            const int32 BodyBone=Skeleton.FindBoneIndex(TEXT("b_Body"));
            if (BodyBone!=INDEX_NONE)
            {
                const auto& RefPose=Skeleton.GetRefBonePose();
                FTransform BodyReference=RefPose[BodyBone];
                for (int32 Parent=Skeleton.GetParentIndex(BodyBone);Parent!=INDEX_NONE;Parent=Skeleton.GetParentIndex(Parent))
                    BodyReference=BodyReference*RefPose[Parent];
                const float MountScale=WingedMount->GetRelativeScale3D().X;
                const float RelativeScale=RiderScale/MountScale;
                const FVector Seat(.52,0,1.13+PelvisClearance/MountScale);
                const FTransform RiderInModel(RiderRotation,Seat-RiderRotation.RotateVector(Pelvis*RelativeScale),FVector(RelativeScale));
                MountedRider->AttachToComponent(WingedMount,FAttachmentTransformRules::KeepRelativeTransform,TEXT("b_Body"));
                MountedRider->SetRelativeTransform(RiderInModel.GetRelativeTransform(BodyReference));
            }
        }
        else if (MountBody->GetStaticMesh())
        {
            // Seat coordinates measured on the top of the thorax in each
            // imported model's original mesh space.
            const FVector MeshSeat=Kind==EBeachEnemyKind::Ant?FVector(.02,0,.55):FVector(130,0,55);
            const FVector Seat=MountBody->GetRelativeTransform().TransformPosition(MeshSeat)+FVector(0,0,PelvisClearance);
            MountedRider->SetRelativeTransform(FTransform(RiderRotation,Seat-RiderRotation.RotateVector(Pelvis*RiderScale),FVector(RiderScale)));
        }
        HostileMarker->SetRelativeLocation(FVector(0,0,Kind==EBeachEnemyKind::Dragonfly?115.f:80.f));
        if (IsAirborne()) CreateAirHitVolumes();
    }

}
FVector ABeachEnemy::GetAimLocation() const
{
    return IsAirborne() && WingedMount->GetBoneIndex(TEXT("b_Body"))!=INDEX_NONE
        ?WingedMount->GetBoneLocation(TEXT("b_Body"),EBoneSpaces::WorldSpace):GetActorLocation()+FVector(0,0,25);
}
FVector ABeachEnemy::GetAirHitAimLocation(FName Zone) const
{
    for (const auto& Volume:AirHitVolumes)
        if (Volume && Volume->GetFName()==Zone) return Volume->GetComponentLocation();
    return GetAimLocation();
}
void ABeachEnemy::CreateAirHitVolumes()
{
    // Character movement still uses the capsule; shooting uses only the
    // collision shapes that move with the animated insect and rider.
    GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility,ECR_Ignore);
    GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_WorldDynamic,ECR_Ignore);
    auto AttachShape=[this](UShapeComponent* Shape,USkinnedMeshComponent* Parent,FName Bone,const FVector& Offset,const FQuat& Rotation)
    {
        Shape->SetupAttachment(Parent,Bone);
        Shape->SetRelativeLocation(Offset);
        Shape->SetRelativeRotation(Rotation);
        Shape->SetAbsolute(false,false,true);
        Shape->SetRelativeScale3D(FVector::OneVector);
        Shape->SetCollisionObjectType(ECC_WorldDynamic);
        Shape->SetCollisionResponseToAllChannels(ECR_Ignore);
        Shape->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
        Shape->SetCollisionResponseToChannel(ECC_WorldDynamic,ECR_Block);
        Shape->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        Shape->SetGenerateOverlapEvents(false);
        Shape->SetCanEverAffectNavigation(false);
        AddInstanceComponent(Shape);
        Shape->RegisterComponent();
        AirHitVolumes.Add(Shape);
    };
    auto AddSphere=[this,&AttachShape](USkinnedMeshComponent* Parent,FName Bone,FName Name,float Radius)
    {
        if (Parent->GetBoneIndex(Bone)==INDEX_NONE) return;
        auto* Shape=NewObject<USphereComponent>(this,Name);
        Shape->InitSphereRadius(Radius);
        AttachShape(Shape,Parent,Bone,FVector::ZeroVector,FQuat::Identity);
    };
    AddSphere(WingedMount,TEXT("b_Body"),TEXT("AirThorax"),42.f);
    AddSphere(WingedMount,TEXT("b_Head"),TEXT("AirHead"),32.f);
    for (int32 I=0;I<10;++I)
        AddSphere(WingedMount,*FString::Printf(TEXT("b_Tail_%02d"),I),*FString::Printf(TEXT("AirTail%d"),I),I<4?24.f:19.f);
    AddSphere(MountedRider,TEXT("pelvis"),TEXT("AirRiderPelvis"),30.f);
    AddSphere(MountedRider,TEXT("spine_03"),TEXT("AirRiderChest"),30.f);
    AddSphere(MountedRider,TEXT("head"),TEXT("AirRiderHead"),21.f);
    AddSphere(MountedRider,TEXT("calf_l"),TEXT("AirRiderLegL"),17.f);
    AddSphere(MountedRider,TEXT("calf_r"),TEXT("AirRiderLegR"),17.f);

    // A capsule along each wing is rotated by its own animated wing bone.
    // These four thin, forgiving zones also let players deliberately shoot wings.
    if (const auto* Mount=WingedMount->GetSkeletalMeshAsset())
    {
        const auto& Skeleton=Mount->GetRefSkeleton();
        const auto& RefPose=Skeleton.GetRefBonePose();
        const float Scale=WingedMount->GetRelativeScale3D().X;
        const FName Bones[]={TEXT("b_FL_Wing"),TEXT("b_FR_Wing"),TEXT("b_BL_Wing"),TEXT("b_BR_Wing")};
        const FName Names[]={TEXT("AirWingFL"),TEXT("AirWingFR"),TEXT("AirWingBL"),TEXT("AirWingBR")};
        for (int32 I=0;I<4;++I)
        {
            const int32 Index=Skeleton.FindBoneIndex(Bones[I]);
            if (Index==INDEX_NONE) continue;
            FTransform Reference=RefPose[Index];
            for (int32 Parent=Skeleton.GetParentIndex(Index);Parent!=INDEX_NONE;Parent=Skeleton.GetParentIndex(Parent))
                Reference=Reference*RefPose[Parent];
            const float Side=I%2==0?-1.f:1.f;
            const FVector Direction=FVector(I<2?.05f:-.23f,Side,0).GetSafeNormal();
            const FVector Offset=Reference.InverseTransformVectorNoScale(Direction*4.8f);
            const FVector LocalDirection=Reference.InverseTransformVectorNoScale(Direction).GetSafeNormal();
            const FQuat Rotation=FQuat::FindBetweenNormals(FVector::UpVector,LocalDirection);
            auto* Shape=NewObject<UCapsuleComponent>(this,Names[I]);
            Shape->InitCapsuleSize(26.f,4.8f*Scale+26.f);
            AttachShape(Shape,WingedMount,Bones[I],Offset,Rotation);
        }
    }
    if (MountedRider->GetBoneIndex(TEXT("head"))!=INDEX_NONE)
    {
        HostileMarker->AttachToComponent(MountedRider,FAttachmentTransformRules::KeepWorldTransform,TEXT("head"));
        HostileMarker->SetAbsolute(false,true,true);
        HostileMarker->SetWorldScale3D(FVector::OneVector);
        HostileMarker->SetWorldLocation(MountedRider->GetBoneLocationByName(TEXT("head"),EBoneSpaces::WorldSpace)+FVector(0,0,34));
    }
}
void ABeachEnemy::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    // A pawn can be destroyed by the world without reaching the defence or
    // receiving a lethal hit (for example, by falling below the map).
    const bool bWasResolved=IsResolved();
    if (EndPlayReason==EEndPlayReason::Destroyed && !bWasResolved)
        if (auto* GM=Mode(this)) GM->ReportLostEnemy(this);

    if (data.IsValid())
    {
        UGameInstance* GameInstance=UGameplayStatics::GetGameInstance(this);
        UBeachDataSubsystem* DataSubsystem=GameInstance?GameInstance->GetSubsystem<UBeachDataSubsystem>():nullptr;
        TBeachEnemyDataHandler* Handler=DataSubsystem?DataSubsystem->GetEnemyDataHandler():nullptr;
        if (Handler)
            Handler->DestroyData(data);
        else
        {
            data->OnDestroy();
            data.Reset();
        }
    }
    Super::EndPlay(EndPlayReason);
}
void ABeachEnemy::CheckGroundProgress()
{
    if (!data.IsValid() || IsAirborne() || data->IsResolved()) return;
    const float Now=GetWorld()->GetTimeSeconds();
    if (Now<NextProgressCheck) return;
    NextProgressCheck=Now+1.f;
    auto* Pawn=UGameplayStatics::GetPlayerPawn(this,0);
    auto* GM=Mode(this);
    if (!Pawn || !GM) return;
    const FVector Position=GetActorLocation();
    const double Distance=FVector::Dist2D(Position,Pawn->GetActorLocation());
    const bool bOutOfArea=Distance>4500 || FMath::Abs(Position.Z-Pawn->GetActorLocation().Z)>750;
    if (Distance<BestGroundDistance-100.)
    {
        BestGroundDistance=Distance;
        LastGroundProgress=Now;
    }
    if (!bOutOfArea && Now-LastGroundProgress<5.f) return;
    ++GroundRecoveryAttempts;
    if (GM->RecoverGroundEnemy(this,GroundRecoveryAttempts))
    {
        LastGroundProgress=Now;
        BestGroundDistance=FVector::Dist2D(GetActorLocation(),Pawn->GetActorLocation());
        return;
    }
    // If no valid approach point exists, the wave schedules the same type
    // again instead of counting an unreachable actor as a live enemy forever.
    Destroy();
}
void ABeachEnemy::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!data.IsValid()) return;
    if (data->IsResolved())
    {
        if (IsAirborne() && !bAirCrashLanded)
        {
            AirDeathVelocity.Z-=720.f*DeltaSeconds;
            const FVector Start=GetActorLocation();
            const FVector End=Start+AirDeathVelocity*DeltaSeconds;
            FHitResult GroundHit;
            FCollisionQueryParams Query(SCENE_QUERY_STAT(AirCrash),true,this);
            const FCollisionObjectQueryParams GroundObjects(ECC_WorldStatic);
            if (GetWorld()->LineTraceSingleByObjectType(GroundHit,Start,End,GroundObjects,Query))
            {
                SetActorLocation(GroundHit.ImpactPoint+FVector(0,0,30));
                bAirCrashLanded=true;
                UE_LOG(LogTemp,Display,TEXT("AIR_CRASH_LANDED %s"),*GetName());
                SetLifeSpan(.8f);
            }
            else
            {
                SetActorLocation(End);
                AddActorLocalRotation(FRotator(-22.f*DeltaSeconds,12.f*DeltaSeconds,95.f*DeltaSeconds));
            }
        }
        if (Kind==EBeachEnemyKind::Ant || Kind==EBeachEnemyKind::Spider)
        {
            const float Previous=GroundDeathElapsed;
            GroundDeathElapsed+=DeltaSeconds;
            const float Roll=FMath::SmoothStep(0.f,.55f,GroundDeathElapsed)*62.f;
            SetActorLocationAndRotation(GroundDeathLocation,GroundDeathRotation+FRotator(0,0,Roll),false,nullptr,ETeleportType::TeleportPhysics);
#if !UE_BUILD_SHIPPING
            if (Previous<.55f && GroundDeathElapsed>=.55f && FParse::Param(FCommandLine::Get(),TEXT("BeachWaveRecoveryTest")))
                UE_LOG(LogTemp,Display,TEXT("MOUNT_DEATH_STABLE kind=%d drift=%.2f"),static_cast<int32>(Kind),FVector::Dist(GroundDeathLocation,GetActorLocation()));
#endif
        }        return;
    }
    if (Mode(this) && Mode(this)->bCombatActive && !Mode(this)->bFinished)
    {
        if (data->GetHp()<=0) { Die(); return; }
        Advance(DeltaSeconds);
        if (!data.IsValid() || data->IsResolved()) return;
        CheckGroundProgress();
        if (IsActorBeingDestroyed()) return;
        if (Kind==EBeachEnemyKind::Spider && GetWorld()->GetTimeSeconds()>=NextWebTime)
        {
            auto* Pawn=UGameplayStatics::GetPlayerPawn(this,0);
            if (Pawn && FVector::DistSquared(Pawn->GetActorLocation(),GetActorLocation())<FMath::Square(2100.))
            {
                FActorSpawnParameters Params; Params.Owner=this;
                Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
                if (auto* Shot=GetWorld()->SpawnActor<ABeachWebShot>(GetActorLocation()+FVector(0,0,40),GetActorRotation(),Params))
                    Shot->Initialize(Pawn);
                NextWebTime=GetWorld()->GetTimeSeconds()+3.5f;
            }
        }
    }
}
void ABeachEnemy::ApproachDefence(float DeltaSeconds)
{
    auto* Pawn = UGameplayStatics::GetPlayerPawn(this,0);
    if (!Pawn) return;
    FVector To = Pawn->GetActorLocation()-GetActorLocation();
    if (IsAirborne()) To.Z+=150; else To.Z = 0;
    AddMovementInput(To.GetSafeNormal(),1);
    if (HostileMarker) HostileMarker->SetWorldRotation((Pawn->GetActorLocation()+FVector(0,0,220)-HostileMarker->GetComponentLocation()).Rotation());
}
void ABeachEnemy::CheckReachedDefence()
{
    auto* Pawn = UGameplayStatics::GetPlayerPawn(this,0);
    const double Distance=Pawn?(IsAirborne()?FVector::Dist(Pawn->GetActorLocation()+FVector(0,0,150),GetActorLocation()):FVector::Dist2D(Pawn->GetActorLocation(),GetActorLocation())):1.e9;
    if (data.IsValid() && !data->IsResolved() && Pawn && Distance < 285) {
        data->MarkResolved(false);
        if (auto* GM = Mode(this)) GM->ResolveWaveEnemy(this,false);
        Destroy();
    }
}
float ABeachEnemy::TakeDamage(float Damage, FDamageEvent const& Event, AController* InstigatorController, AActor* Causer)
{
    if (IsResolved()) return 0;
    ReceiveShot(Damage);
    return Damage;
}
bool ABeachEnemy::ReduceHealth(float Damage)
{
    if (!data.IsValid()) return false;
    if (auto* GM=Mode(this); GM && GM->GetLogicCluster() && GM->GetLogicCluster()->IsInitialized())
        return GM->GetLogicCluster()->ApplyEnemyDamage(*data,Damage);
    return data->ApplyDamage(Damage);
}
void ABeachEnemy::Die()
{
    if (!data.IsValid() || data->IsResolved()) return;
    data->MarkResolved(true);
    const FVector LastVelocity=GetVelocity();
    if (auto* GM=Mode(this)) GM->ResolveWaveEnemy(this,true);
    if (HostileMarker) HostileMarker->SetVisibility(false);
    GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    for (auto& Volume:AirHitVolumes) if (Volume) Volume->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    GetCharacterMovement()->StopMovementImmediately();
    ConsumeMovementInputVector();
    GetCharacterMovement()->DisableMovement();
    DetachFromControllerPendingDestroy();
    if (IsAirborne())
    {
        AirDeathVelocity=LastVelocity*.35f+FVector(0,0,-140);
        WingedMount->SetPlayRate(.22f);
        SetLifeSpan(3.2f);
        UE_LOG(LogTemp,Display,TEXT("AIR_CRASH_STARTED %s"),*GetName());
        return;
    }
    if (Kind==EBeachEnemyKind::Ant || Kind==EBeachEnemyKind::Spider)
    {
        // Mounted enemies use a posed visible rider. The hidden character mesh
        // must never enter ragdoll physics or launch the mount/nearby enemies.
        GetMesh()->SetSimulatePhysics(false);
        GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        GroundDeathLocation=GetActorLocation();
        GroundDeathRotation=GetActorRotation();
        GroundDeathElapsed=0;
        SetLifeSpan(1.8f);
        return;
    }
    if (MountedRider) MountedRider->SetVisibility(false);
    GetMesh()->SetCollisionProfileName(TEXT("Ragdoll"));
    GetMesh()->SetCollisionResponseToAllChannels(ECR_Ignore);
    GetMesh()->SetCollisionResponseToChannel(ECC_WorldStatic,ECR_Block);
    GetMesh()->SetCollisionEnabled(ECollisionEnabled::PhysicsOnly);
    GetMesh()->SetSimulatePhysics(true);
    SetLifeSpan(3.f);
}
ABeachWebShot::ABeachWebShot()
{
    PrimaryActorTick.bCanEverTick=true;
    RootComponent=CreateDefaultSubobject<USceneComponent>(TEXT("WebRoot"));
    Web=MeshPart(this,RootComponent,TEXT("FlyingWeb"),TEXT("/Game/cobweb/StaticMeshes/SM_Cobwebs_01_Cobwebs_M_0.SM_Cobwebs_01_Cobwebs_M_0"),FVector::ZeroVector,FVector::OneVector);
    if (UStaticMesh* Mesh=Web->GetStaticMesh())
    {
        const auto B=Mesh->GetBounds();
        const double Scale=160./FMath::Max(1.,B.BoxExtent.GetMax()*2);
        Web->SetRelativeScale3D(FVector(Scale));
        Web->SetRelativeLocation(-B.Origin*Scale);
    }
    InitialLifeSpan=5.f;
}
void ABeachWebShot::Initialize(APawn* InTarget) { Target=InTarget; }
void ABeachWebShot::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!IsValid(Target) || !Mode(this) || !Mode(this)->bCombatActive) { Destroy(); return; }
    const FVector Destination=Target->GetActorLocation()+FVector(0,0,150);
    const FVector Delta=Destination-GetActorLocation();
    const float Step=680*DeltaSeconds;
    if (Delta.Size()<=Step+110)
    {
        Mode(this)->ApplyWebDebuff();
        Destroy();
        return;
    }
    SetActorLocationAndRotation(GetActorLocation()+Delta.GetSafeNormal()*Step,Delta.Rotation());
}
ABeachBirdEffect::ABeachBirdEffect()
{
    PrimaryActorTick.bCanEverTick=true;
    RootComponent=CreateDefaultSubobject<USceneComponent>(TEXT("BirdRoot"));
    Bird=CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Bird"));
    Bird->SetupAttachment(RootComponent);
    Bird->SetSkeletalMeshAsset(Asset<USkeletalMesh>(TEXT("/Game/birds/SkeletalMeshes/Object_7.Object_7")));
    Bird->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    if (USkeletalMesh* Mesh=Bird->GetSkeletalMeshAsset())
    {
        const auto B=Mesh->GetBounds();
        const double Scale=150./FMath::Max(1.,B.BoxExtent.GetMax()*2);
        Bird->SetRelativeScale3D(FVector(Scale));
        Bird->SetRelativeLocation(-B.Origin*Scale);
    }
    InitialLifeSpan=2.2f;
}
void ABeachBirdEffect::Initialize(const FVector& End)
{
    StartLocation=GetActorLocation(); EndLocation=End;
    if (auto* Anim=Asset<UAnimationAsset>(TEXT("/Game/birds/SkeletalMeshes/sceneScene.sceneScene"))) Bird->PlayAnimation(Anim,true);
}
void ABeachBirdEffect::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    Elapsed+=DeltaSeconds;
    const float T=FMath::Clamp(Elapsed/1.6f,0.f,1.f);
    SetActorLocationAndRotation(FMath::Lerp(StartLocation,EndLocation,T)+FVector(0,0,250*FMath::Sin(T*PI)),(EndLocation-StartLocation).Rotation());
}

ABeachGameMode::ABeachGameMode()
{
    PrimaryActorTick.bCanEverTick = true;
    DefaultPawnClass = ABeachTurret::StaticClass();
    HUDClass = ABeachHUD::StaticClass();
    EnemyClass = ABeachEnemy::StaticClass();
}
AActor* ABeachGameMode::ChoosePlayerStart_Implementation(AController* Player)
{
    for (TActorIterator<APlayerStart> It(GetWorld());It;++It)
        if (It->ActorHasTag(TEXT("BeachCombatStart"))) return *It;
    return Super::ChoosePlayerStart_Implementation(Player);
}
void ABeachGameMode::BeginPlay()
{
    Super::BeginPlay();
    NextWaveTime = 0; TotalWaves=2;
#if !UE_BUILD_SHIPPING
    bWaveRecoveryTest=FParse::Param(FCommandLine::Get(),TEXT("BeachWaveRecoveryTest"));
    bAirZoneTest=FParse::Param(FCommandLine::Get(),TEXT("BeachAirZoneTest"));
    bMountCombatCheck=FParse::Param(FCommandLine::Get(),TEXT("BeachMountCombatCheck"));
    bMountPreview=FParse::Param(FCommandLine::Get(),TEXT("BeachMountPreview"));
    bDemo=FParse::Param(FCommandLine::Get(),TEXT("BeachDemo"));
    if (bDemo) if (auto* Session=Cast<UBeachTravelSession>(GetGameInstance())) Session->LoadProfile(TEXT("_CampaignRegression_"));
    bVerifyView=FParse::Param(FCommandLine::Get(),TEXT("BeachVerifyView")) || FParse::Param(FCommandLine::Get(),TEXT("BeachIntroTest"));
#endif

    if (UGameInstance* GameInstance = GetGameInstance())
    {
        if (UBeachDataSubsystem* DataSubsystem = GameInstance->GetSubsystem<UBeachDataSubsystem>(); DataSubsystem && DataSubsystem->IsReady())
        {
            LogicCluster = NewObject<UBeachLogicCluster>(this, TEXT("BeachLogicCluster"));
            if (LogicCluster)
            {
                LogicCluster->Initialize(DataSubsystem);
            }
        }
    }
}

void ABeachGameMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (LogicCluster)
    {
        LogicCluster->Shutdown();
        LogicCluster = nullptr;
    }

    Super::EndPlay(EndPlayReason);
}
void ABeachGameMode::InitializeIntro()
{
    auto* Turret=Cast<ABeachTurret>(UGameplayStatics::GetPlayerPawn(this,0));
    if (!Turret) return;
    bIntroInitialized=true;
    bool DirectCombat=false;
    if (auto* Session=Cast<UBeachTravelSession>(GetGameInstance()))
    {
        DirectCombat=Session->bRestartDirectly;
        Session->bRestartDirectly=false;
    }
#if !UE_BUILD_SHIPPING
    DirectCombat=DirectCombat || bDemo || FParse::Param(FCommandLine::Get(),TEXT("BeachVerifyView"));
#endif
    if (IntroDirectorClass)
    {
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        IntroDirector=GetWorld()->SpawnActor<ABeachIntroDirector>(IntroDirectorClass,FVector::ZeroVector,FRotator::ZeroRotator,Params);
        if (IntroDirector)
        {
            IntroDirector->Initialize(this,Turret,DirectCombat);
            return;
        }
    }
    BeginCombat();
}
void ABeachGameMode::BeginCombat()
{
    if (bCombatActive) return;
    bCombatActive=true;
    bCampaignStarted=true;
    CombatStartTime=GetWorld()->GetTimeSeconds();
    NextWaveTime=CombatStartTime+3.f;
    if (auto* Turret=Cast<ABeachTurret>(UGameplayStatics::GetPlayerPawn(this,0))) { Turret->YawPivot->SetRelativeRotation(FRotator::ZeroRotator); Turret->PitchPivot->SetRelativeRotation(FRotator(bAirCombat?4.f:-3.5f,0,0)); }
    if (auto* PC=UGameplayStatics::GetPlayerController(this,0))
    {
        PC->bShowMouseCursor=false;
        PC->SetInputMode(FInputModeGameOnly());
        if (auto* HUD=Cast<ABeachHUD>(PC->GetHUD())) HUD->SetBattleHUDVisible(true);
    }
    UE_LOG(LogTemp,Display,TEXT("DEFENCE_COMBAT_STARTED stage=%d air=%d waves=%d"),Stage,bAirCombat,TotalWaves);
}
void ABeachGameMode::EndCombatForTravel()
{
    bCombatActive=false;
    if (auto* PC=UGameplayStatics::GetPlayerController(this,0))
        if (auto* HUD=Cast<ABeachHUD>(PC->GetHUD())) HUD->SetBattleHUDVisible(false);
}
void ABeachGameMode::BeginAirCombat()
{
    bAirCombat=true;
    Wave=0; Remaining=0; ActiveEnemies=0; TotalWaves=Stage==1?1:2;
    LiveEnemies.Reset(); RequeuedKinds.Reset();
    BeginCombat();
}
FTransform ABeachGameMode::GetStationTransform(int32 Station) const
{
    const FName Tag=Station==1?FName(TEXT("BeachCombatStart")):FName(*FString::Printf(TEXT("BeachStation%d"),Station));
    for (TActorIterator<APlayerStart> It(GetWorld());It;++It)
        if (It->ActorHasTag(Tag)) return It->GetActorTransform();
    if (Station==2) return FTransform(FRotator(0,180,0),FVector(1900,2400,1420));
    if (Station==3) return FTransform(FRotator(0,45,0),FVector(-4900,-8400,1480));
    return FTransform(FRotator(0,180,0),FVector(2500,-2500,1383.526));
}
void ABeachGameMode::StartNextSegment()
{
    if (!IntroDirector) { EndMatchResult(true); return; }
    if (bAirCombat)
    {
        EndCombatForTravel();
        bAirCombat=false;
        ++Stage;
        Wave=0; Remaining=0; ActiveEnemies=0;
        LiveEnemies.Reset(); RequeuedKinds.Reset();
        TotalWaves=Stage==3?3:2;
        // Reward a successful flight with a small hull repair.
        Health=FMath::Min(100.f,Health+18.f);
        IntroDirector->BeginStageLanding();
        UE_LOG(LogTemp,Display,TEXT("CAMPAIGN_LANDING station=%d"),Stage);
    }
    else if (Stage<3)
    {
        EndCombatForTravel();
        IntroDirector->BeginStageFlight(GetStationTransform(Stage+1));
        UE_LOG(LogTemp,Display,TEXT("CAMPAIGN_TAKEOFF station=%d"),Stage);
    }
    else EndMatchResult(true);
}
void ABeachGameMode::TogglePauseMenu()
{
    if (!bCampaignStarted || bFinished || !PauseWidgetClass) return;
    auto* PC=UGameplayStatics::GetPlayerController(this,0);
    if (!PC) return;
    if (!bPausedByMenu)
    {
        PauseWidget=CreateWidget<UBeachPauseWidget>(PC,PauseWidgetClass);
        if (!PauseWidget) return;
        PauseWidget->InitializeMode(this);
        PauseWidget->AddToViewport(100);
        bPausedByMenu=true;
        UGameplayStatics::SetGamePaused(this,true);
        PC->bShowMouseCursor=true;
        FInputModeGameAndUI Input;
        Input.SetWidgetToFocus(PauseWidget->TakeWidget());
        Input.SetHideCursorDuringCapture(false);
        PC->SetInputMode(Input);
        PauseWidget->SetKeyboardFocus();
    }
    else
    {
        bPausedByMenu=false;
        UGameplayStatics::SetGamePaused(this,false);
        if (PauseWidget) PauseWidget->RemoveFromParent();
        PauseWidget=nullptr;
        PC->bShowMouseCursor=false;
        PC->SetInputMode(FInputModeGameOnly());
    }
}
void ABeachGameMode::ReturnToMenu()
{
    if (auto* Session=Cast<UBeachTravelSession>(GetGameInstance()))
    {
        Session->SaveProfile();
        Session->bRestartDirectly=false;
        Session->bReturnToMenu=true;
        if (Session->Username.IsEmpty()) Session->LoadProfile(TEXT("旅客"));
    }
    UGameplayStatics::SetGamePaused(this,false);
    UGameplayStatics::OpenLevel(this,FName(*UGameplayStatics::GetCurrentLevelName(this,true)));
}
void ABeachGameMode::SetSupplyMessage(const FString& Text)
{
    SupplyMessage=Text; MessageUntil=GetWorld()->GetTimeSeconds()+2.6f;
}
float ABeachGameMode::FireIntervalScale() const
{
    const float Now=GetWorld()->GetTimeSeconds();
    return (Now<WebUntil?2.4f:1.f)*(Now<FrenzyUntil?.46f:1.f);
}
float ABeachGameMode::RoundDamageScale() const { return GetWorld()->GetTimeSeconds()<FrenzyUntil?1.5f:1.f; }
void ABeachGameMode::ApplyWebDebuff()
{
    if (!bCombatActive || bFinished) return;
    WebUntil=FMath::Max(WebUntil,GetWorld()->GetTimeSeconds()+4.f);
    SetSupplyMessage(TEXT("蛛网命中！射速降低"));
    UE_LOG(LogTemp,Display,TEXT("CAMPAIGN_WEB"));
}
void ABeachGameMode::UseSupply(EBeachSupply Supply)
{
    if (!bCombatActive || bFinished || bPausedByMenu) return;
    auto* Session=Cast<UBeachTravelSession>(GetGameInstance());
    if (!Session || !Session->Profile) return;
    if (Supply==EBeachSupply::RiceWine && Health>=100 && WebUntil<=GetWorld()->GetTimeSeconds())
    { SetSupplyMessage(TEXT("生命已满，当前无负面状态")); return; }
    if (Supply==EBeachSupply::Firestorm && bAirCombat)
    { SetSupplyMessage(TEXT("喷火仅可用于地面战斗")); return; }
    if (Supply==EBeachSupply::Birds && !bAirCombat)
    { SetSupplyMessage(TEXT("飞鸟大招仅可用于空战")); return; }
    if (!Session->Consume(Supply))
    { SetSupplyMessage(TEXT("物资不足，可在商店购买")); return; }
    switch (Supply)
    {
        case EBeachSupply::RiceWine:
            Health=FMath::Min(100.f,Health+35);
            WebUntil=0;
            SetSupplyMessage(TEXT("米酒：恢复生命，负面状态解除"));
            break;
        case EBeachSupply::SpicyNoodles:
            FrenzyUntil=GetWorld()->GetTimeSeconds()+10;
            SetSupplyMessage(TEXT("火鸡面：狂暴 10 秒"));
            break;
        case EBeachSupply::Firestorm: PerformFirestorm(); SetSupplyMessage(TEXT("喷火！")); break;
        case EBeachSupply::Birds: PerformBirdStrike(); SetSupplyMessage(TEXT("飞鸟突袭！")); break;
        default: break;
    }
    UE_LOG(LogTemp,Display,TEXT("CAMPAIGN_SUPPLY used=%d gold=%d"),static_cast<int32>(Supply),Session->Profile->Gold);
}
void ABeachGameMode::PerformFirestorm()
{
    auto* Turret=Cast<ABeachTurret>(UGameplayStatics::GetPlayerPawn(this,0));
    if (!Turret) return;
    FVector Center=Turret->CalculateAimPoint();
    FVector Offset=Center-Turret->GetActorLocation();
    if (Offset.Size2D()>2400 || Offset.Size2D()<300)
        Center=Turret->GetActorLocation()+Turret->YawPivot->GetForwardVector()*1500;
    FHitResult Ground;
    FCollisionQueryParams Q(SCENE_QUERY_STAT(FirestormGround),true,Turret);
    if (GetWorld()->LineTraceSingleByChannel(Ground,Center+FVector(0,0,1500),Center-FVector(0,0,2000),ECC_Visibility,Q)) Center=Ground.ImpactPoint;
    if (auto* System=Asset<UNiagaraSystem>(TEXT("/Game/Vefects/Free_Fire/Shared/Particles/NS_Fire_Floor_02.NS_Fire_Floor_02")))
    {
        for (int32 Index=0;Index<5;++Index)
        {
            const float A=Index*2*PI/5;
            const FVector Position=Center+FVector(FMath::Cos(A)*260,FMath::Sin(A)*260,0);
            if (auto* FX=UNiagaraFunctionLibrary::SpawnSystemAtLocation(this,System,Position,FRotator::ZeroRotator,FVector(2.5),true,true))
            {
                FTimerHandle Timer;
                GetWorldTimerManager().SetTimer(Timer,FTimerDelegate::CreateWeakLambda(FX,[FX]{ FX->Deactivate(); FX->DestroyComponent(); }),3.f,false);
            }
        }
    }
    TArray<ABeachEnemy*> Targets;
    for (TActorIterator<ABeachEnemy> It(GetWorld());It;++It)
        if (It->data.IsValid() && It->data->GetHp()>0 && !It->IsAirborne() && FVector::Dist2D(It->GetActorLocation(),Center)<780) Targets.Add(*It);
    for (auto* Target:Targets) UGameplayStatics::ApplyDamage(Target,190,Turret->GetController(),Turret,UDamageType::StaticClass());
}
void ABeachGameMode::PerformBirdStrike()
{
    auto* Turret=Cast<ABeachTurret>(UGameplayStatics::GetPlayerPawn(this,0));
    if (!Turret) return;
    TArray<ABeachEnemy*> Targets;
    for (TActorIterator<ABeachEnemy> It(GetWorld());It;++It)
        if (It->data.IsValid() && It->data->GetHp()>0 && It->IsAirborne() && FVector::Dist(It->GetActorLocation(),Turret->GetActorLocation())<4500) Targets.Add(*It);
    for (auto* Target:Targets)
    {
        const FVector Destination=Target->GetActorLocation();
        for (int32 I=0;I<3;++I)
        {
            const FVector Start=Turret->GetActorLocation()+Turret->GetActorRightVector()*(I-1)*140+FVector(0,0,300+I*100);
            if (auto* Bird=GetWorld()->SpawnActor<ABeachBirdEffect>(Start,(Destination-Start).Rotation())) Bird->Initialize(Destination);
        }
        UGameplayStatics::ApplyDamage(Target,190,Turret->GetController(),Turret,UDamageType::StaticClass());
    }
    if (Targets.IsEmpty())
        for(int32 I=0;I<4;++I)
        {
            FVector Start=Turret->GetActorLocation()+Turret->GetActorRightVector()*(I-1.5f)*120+FVector(0,0,320);
            if (auto* Bird=GetWorld()->SpawnActor<ABeachBirdEffect>(Start,Turret->GetActorRotation())) Bird->Initialize(Start+Turret->GetActorForwardVector()*2200+FVector(0,0,200));
        }
}
void ABeachGameMode::RestartDefence()
{
    if (auto* Session=Cast<UBeachTravelSession>(GetGameInstance())) Session->bRestartDirectly=true;
    UGameplayStatics::OpenLevel(this,FName(*UGameplayStatics::GetCurrentLevelName(this,true)));
}
void ABeachGameMode::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
#if !UE_BUILD_SHIPPING
    if (bMountPreview) { TickMountPreview(); return; }
#endif
    if (bFinished) return;
    if (!bIntroInitialized) InitializeIntro();
    if (!bCombatActive) return;
    if (GetWorld()->GetTimeSeconds()>MessageUntil) SupplyMessage.Empty();
    WaveTick();
#if !UE_BUILD_SHIPPING
    if (bDemo) TickDemo();
    if (bVerifyView)
    {
        const float Now=GetWorld()->GetTimeSeconds()-CombatStartTime;
        if (Now>=5.0f && VerifyShotCount==0)
        {
            FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("BeachVerification/Approaching_01.png")),true,false);
            ++VerifyShotCount;
        }
        if (Now>=9.0f && VerifyShotCount==1)
        {
            FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("BeachVerification/Approaching_02.png")),true,false);
            ++VerifyShotCount;
        }
    }
#endif
}
#if !UE_BUILD_SHIPPING
void ABeachGameMode::TickMountPreview()
{
    auto* PC=UGameplayStatics::GetPlayerController(this,0);
    auto* Pawn=UGameplayStatics::GetPlayerPawn(this,0);
    if (!PC || !Pawn || MountPreviewFrame>=9 || GetWorld()->GetTimeSeconds()<MountPreviewAt) return;
    const FString Directory=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("MountVerification"));
    IFileManager::Get().MakeDirectory(*Directory,true);
    const int32 KindIndex=MountPreviewFrame/3;
    const int32 ViewIndex=MountPreviewFrame%3;
    const EBeachEnemyKind Kind=static_cast<EBeachEnemyKind>(KindIndex+2);
    const FVector Center=Pawn->GetActorLocation()+FVector(0,0,1100);
    if (ViewIndex==0)
    {
        if (PreviewMount) PreviewMount->Destroy();
        if (!PreviewCamera)
        {
            PreviewCamera=GetWorld()->SpawnActor<ACameraActor>();
            PreviewCamera->GetCameraComponent()->SetFieldOfView(42.f);
            PC->SetViewTarget(PreviewCamera);
            if (auto* HUD=Cast<ABeachHUD>(PC->GetHUD())) HUD->SetBattleHUDVisible(false);
        }
        const FTransform Transform(FRotator::ZeroRotator,Center);
        auto Class=EnemyClass;
        if (const auto* Variant=EnemyVariants.Find(Kind);Variant && *Variant) Class=*Variant;
        PreviewMount=GetWorld()->SpawnActorDeferred<ABeachEnemy>(Class,Transform,nullptr,nullptr,ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
        PreviewMount->ConfigureKind(Kind);
        UGameplayStatics::FinishSpawningActor(PreviewMount,Transform);
        PreviewMount->GetCharacterMovement()->DisableMovement();
        PreviewMount->HostileMarker->SetVisibility(false);
        for (const FName Bone:{FName(TEXT("pelvis")),FName(TEXT("head")),FName(TEXT("thigh_l")),FName(TEXT("calf_l")),FName(TEXT("foot_l"))})
            UE_LOG(LogTemp,Display,TEXT("MOUNT_RIDER %d %s local=%s world_offset=%s"),KindIndex,*Bone.ToString(),*PreviewMount->MountedRider->GetBoneLocationByName(Bone,EBoneSpaces::ComponentSpace).ToString(),*(PreviewMount->MountedRider->GetBoneLocationByName(Bone,EBoneSpaces::WorldSpace)-Center).ToString());
    }
    const FVector Target=Center+FVector(0,0,5);
    const FVector Views[]={FVector(0,-680,75),FVector(575,-460,345),FVector(675,0,48)};
    const FVector Position=Target+Views[ViewIndex];
    PreviewCamera->SetActorLocationAndRotation(Position,(Target-Position).Rotation());
    const FString File=Directory/FString::Printf(TEXT("Mount_%d_%d.png"),KindIndex,ViewIndex);
    FTimerHandle CaptureTimer;
    GetWorldTimerManager().SetTimer(CaptureTimer,FTimerDelegate::CreateLambda([File](){ FScreenshotRequest::RequestScreenshot(File,false,false); }),ViewIndex==0?5.0f:1.0f,false);
    MountPreviewAt=GetWorld()->GetTimeSeconds()+(ViewIndex==0?6.f:2.f);
    ++MountPreviewFrame;
}
void ABeachGameMode::TickDemo()
{
    auto* Turret=Cast<ABeachTurret>(UGameplayStatics::GetPlayerPawn(this,0));
    if (!Turret) return;
    if (bAirZoneTest && bAirCombat && CrashScreenshots<2)
    {
        if (!CrashObservation.IsValid())
        {
            for (TActorIterator<ABeachEnemy> It(GetWorld());It;++It)
                if (It->IsAirborne() && It->data.IsValid() && It->data->GetHp()<=0) { CrashObservation=*It; CrashObservedAt=GetWorld()->GetTimeSeconds(); break; }
        }
        if (CrashObservation.IsValid())
        {
            const FVector Aim=CrashObservation->GetAimLocation();
            const FRotator Delta=((Aim-Turret->Camera->GetComponentLocation()).Rotation()-Turret->Camera->GetComponentRotation()).GetNormalized();
            Turret->AimInput(FVector2D(FMath::Clamp(Delta.Yaw,-3.f,3.f)/Turret->GetSensitivity(),FMath::Clamp(Delta.Pitch,-3.f,3.f)/Turret->GetSensitivity()));
            Turret->Camera->SetFieldOfView(42.f);
            const float Elapsed=GetWorld()->GetTimeSeconds()-CrashObservedAt;
            const float CaptureTime=CrashScreenshots==0?.15f:.85f;
            if (Elapsed>=CaptureTime)
            {
                const FString Folder=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("MountVerification"));
                IFileManager::Get().MakeDirectory(*Folder,true);
                FScreenshotRequest::RequestScreenshot(Folder/FString::Printf(TEXT("AirCrash_%d.png"),CrashScreenshots),true,false);
                UE_LOG(LogTemp,Display,TEXT("AIR_CRASH_CAPTURE phase=%d position=%s"),CrashScreenshots,*CrashObservation->GetActorLocation().ToString());
                ++CrashScreenshots;
            }
            return;
        }
    }
    ABeachEnemy* Target=nullptr;
    double Closest=1.e12;
    for (TActorIterator<ABeachEnemy> It(GetWorld());It;++It)
    {
        if (!It->data.IsValid() || It->data->GetHp()<=0) continue;
        if (bWaveRecoveryTest && RecoveryTestAnt.Get()==*It && FVector::Dist2D(It->GetActorLocation(),Turret->GetActorLocation())>4500) continue;
        const double Dist=FVector::DistSquared(It->GetActorLocation(),Turret->GetActorLocation());
        if (Dist<Closest) { Closest=Dist; Target=*It; }
    }
    if (bMountCombatCheck && ObservedMount.IsValid() && ObservedMount->data.IsValid() && ObservedMount->data->GetHp()>0) Target=ObservedMount.Get();
    if (!Target) return;
    if (bMountCombatCheck && Target->Kind>=EBeachEnemyKind::Ant && !CapturedMountKinds.Contains(Target->Kind) && !ObservedMount.IsValid())
    {
        ObservedMount=Target;
        MountObservationTime=GetWorld()->GetTimeSeconds();
    }
    FVector Aim=Target->GetAimLocation();
    if (bAirZoneTest && Target->IsAirborne())
    {
        const FName Zone=Target->data->GetHp()>66.f?(Kills%2==0?FName(TEXT("AirTail6")):FName(TEXT("AirWingFL"))):Target->data->GetHp()>32.f?FName(TEXT("AirRiderChest")):FName(TEXT("AirHead"));
        Aim=Target->GetAirHitAimLocation(Zone);
    }
    const FRotator Delta=((Aim-Turret->Camera->GetComponentLocation()).Rotation()-Turret->Camera->GetComponentRotation()).GetNormalized();
    Turret->AimInput(FVector2D(FMath::Clamp(Delta.Yaw,-3.f,3.f)/Turret->GetSensitivity(),FMath::Clamp(Delta.Pitch,-3.f,3.f)/Turret->GetSensitivity()));
    if (bMountCombatCheck && ObservedMount.IsValid())
    {
        if (ObservedMount->data.IsValid() && ObservedMount->data->GetHp()<=0) ObservedMount.Reset();
        else
        {
            const float Elapsed=GetWorld()->GetTimeSeconds()-MountObservationTime;
            Turret->Camera->SetFieldOfView(42.f);
            if (Elapsed>=2.8f && !CapturedMountKinds.Contains(Target->Kind))
            {
                const FString Directory=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("MountVerification"));
                IFileManager::Get().MakeDirectory(*Directory,true);
                const FString File=Directory/FString::Printf(TEXT("Combat_%d.png"),static_cast<int32>(Target->Kind));
                FScreenshotRequest::RequestScreenshot(File,true,false);
                CapturedMountKinds.Add(Target->Kind);
                UE_LOG(LogTemp,Display,TEXT("MOUNT_COMBAT_CAPTURE kind=%d distance=%.0f"),static_cast<int32>(Target->Kind),FVector::Dist(Target->GetActorLocation(),Turret->GetActorLocation()));
            }
            if (Elapsed<(Target->Kind==EBeachEnemyKind::Spider?4.2f:3.15f)) return;
            ObservedMount.Reset();
        }
    }
    const float AimTolerance=Target->IsAirborne()?.35f:1.2f;
    if (FMath::Abs(Delta.Yaw)<AimTolerance && FMath::Abs(Delta.Pitch)<AimTolerance) Turret->FireInput();
}
#endif
EBeachEnemyKind ABeachGameMode::ChooseEnemyKind() const
{
    if (bAirCombat) return EBeachEnemyKind::Dragonfly;
    const int32 Pattern=SpawnIndex%6;
    if (Stage==1) return Wave>1 && Pattern%3==1?EBeachEnemyKind::Runner:EBeachEnemyKind::Soldier;
    if (Stage==2)
    {
        if (Pattern==2 || Pattern==5) return EBeachEnemyKind::Ant;
        if (Pattern==4 && Wave>=2) return EBeachEnemyKind::Spider;
        return Pattern==1?EBeachEnemyKind::Runner:EBeachEnemyKind::Soldier;
    }
    if (Pattern==1 || Pattern==4) return EBeachEnemyKind::Spider;
    if (Pattern==2 || Pattern==5) return EBeachEnemyKind::Ant;
    return Pattern==0?EBeachEnemyKind::Runner:EBeachEnemyKind::Soldier;
}
bool ABeachGameMode::FindGroundSpawn(const APawn* Pawn,float ForwardDistance,float Lateral,float Radius,float HalfHeight,const AActor* Ignore,FVector& Result) const
{
    if (!Pawn) return false;
    const FVector Origin=Pawn->GetActorLocation();
    const FVector Forward=Pawn->GetActorForwardVector();
    const FVector Right=Pawn->GetActorRightVector();
    const float DistanceOffsets[]={0,-280,280,-560,560,-840,840};
    const float LaneOffsets[]={0,-220,220,-440,440,-660,660};
    FCollisionQueryParams GroundQuery(SCENE_QUERY_STAT(SafeGroundSpawn),true,Pawn);
    FCollisionQueryParams ClearanceQuery(SCENE_QUERY_STAT(SafeGroundClearance),false,Pawn);
    if (Ignore) { GroundQuery.AddIgnoredActor(Ignore); ClearanceQuery.AddIgnoredActor(Ignore); }
    const FCollisionObjectQueryParams GroundObjects(ECC_WorldStatic);
    const FCollisionShape Capsule=FCollisionShape::MakeCapsule(Radius,HalfHeight);
    for (const float DistanceOffset:DistanceOffsets)
    {
        const float Distance=ForwardDistance+DistanceOffset;
        if (Distance<550 || Distance>3000) continue;
        for (const float LaneOffset:LaneOffsets)
        {
            FVector Candidate=Origin+Forward*Distance+Right*(Lateral+LaneOffset);
            FHitResult Ground;
            if (!GetWorld()->LineTraceSingleByObjectType(Ground,Candidate+FVector(0,0,1200),Candidate-FVector(0,0,1800),GroundObjects,GroundQuery)) continue;
            if (Ground.ImpactNormal.Z<.60f || FMath::Abs(Ground.ImpactPoint.Z-Origin.Z)>480.f) continue;
            Candidate.Z=Ground.ImpactPoint.Z+HalfHeight+8;
            if (GetWorld()->OverlapBlockingTestByChannel(Candidate,FQuat::Identity,ECC_Pawn,Capsule,ClearanceQuery)) continue;
            Result=Candidate;
            return true;
        }
    }
    return false;
}
bool ABeachGameMode::RecoverGroundEnemy(ABeachEnemy* Enemy,int32 Attempt)
{
    if (!Enemy || !LiveEnemies.Contains(TWeakObjectPtr<ABeachEnemy>(Enemy)) || Enemy->IsResolved()) return false;
    auto* Pawn=UGameplayStatics::GetPlayerPawn(this,0);
    if (!Pawn) return false;
    const FVector Before=Enemy->GetActorLocation();
    const float DesiredDistance=FMath::Max(650.f,1700.f-300.f*Attempt);
    const float Lane=FMath::Clamp(FVector::DotProduct(Before-Pawn->GetActorLocation(),Pawn->GetActorRightVector()),-420.,420.);
    const auto* Capsule=Enemy->GetCapsuleComponent();
    FVector Destination;
    if (!FindGroundSpawn(Pawn,DesiredDistance,Lane,Capsule->GetScaledCapsuleRadius(),Capsule->GetScaledCapsuleHalfHeight(),Enemy,Destination)) return false;
    auto* Movement=Enemy->GetCharacterMovement();
    Movement->StopMovementImmediately();
    Enemy->ConsumeMovementInputVector();
    const FRotator Facing((Pawn->GetActorLocation()-Destination).Rotation());
    Enemy->SetActorLocationAndRotation(Destination,FRotator(0,Facing.Yaw,0),false,nullptr,ETeleportType::TeleportPhysics);
    Movement->SetMovementMode(MOVE_Walking);
    UE_LOG(LogTemp,Display,TEXT("WAVE_ENEMY_RECOVERED kind=%d attempt=%d from=%s to=%s"),static_cast<int32>(Enemy->Kind),Attempt,*Before.ToString(),*Destination.ToString());
    return true;
}
void ABeachGameMode::RefreshLiveEnemies()
{
    for (auto It=LiveEnemies.CreateIterator();It;++It)
    {
        const auto* Enemy=It.Key().Get();
        if (!IsValid(Enemy) || Enemy->IsActorBeingDestroyed())
        {
            RequeuedKinds.Add(It.Value());
            ++Remaining;
            UE_LOG(LogTemp,Display,TEXT("WAVE_LOST_REQUEUED kind=%d remaining=%d"),static_cast<int32>(It.Value()),Remaining);
            It.RemoveCurrent();
        }
    }
    ActiveEnemies=LiveEnemies.Num();
}
void ABeachGameMode::UpdateWaves()
{
    RefreshLiveEnemies();
    const float Now=GetWorld()->GetTimeSeconds();
    if (ActiveEnemies==0 && Remaining==0 && Now>=NextWaveTime)
    {
        if (Wave>=TotalWaves) { StartNextSegment(); return; }
        ++Wave;
        Remaining=bAirCombat?AirWaveDifficulty(Stage,Wave).Count:3+Stage*2+Wave;
        NextSpawnTime=Now;
        UE_LOG(LogTemp,Display,TEXT("DEFENCE_WAVE %d station=%d air=%d count=%d"),Wave,Stage,bAirCombat,Remaining);
        if (bAirCombat)
        {
            const auto& Air=AirWaveDifficulty(Stage,Wave);
            UE_LOG(LogTemp,Display,TEXT("AIR_WAVE_TUNING station=%d wave=%d health=%.0f speed=%.0f damage=%.0f interval=%.2f"),Stage,Wave,Air.Health,Air.Speed,Air.Damage,Air.Interval);
        }
    }
    if (Remaining<=0 || Now<NextSpawnTime) return;
    auto* Pawn=UGameplayStatics::GetPlayerPawn(this,0);
    if (!Pawn) return;
    const bool bReplacement=!RequeuedKinds.IsEmpty();
    const EBeachEnemyKind Kind=bReplacement?RequeuedKinds[0]:ChooseEnemyKind();
    const bool Mounted=Kind==EBeachEnemyKind::Ant || Kind==EBeachEnemyKind::Spider || Kind==EBeachEnemyKind::Dragonfly;
    const float HalfHeight=Mounted?125.f:88.f;
    const float Radius=Mounted?75.f:35.f;
    static const float Lanes[]={0,-220,220,-420,420};
    const auto& Air=AirWaveDifficulty(Stage,Wave);
    const float Lateral=Lanes[SpawnIndex%UE_ARRAY_COUNT(Lanes)]*(bAirCombat?Air.LaneScale:(Mounted?1.35f:1.f));
    FVector Spawn=Pawn->GetActorLocation()+Pawn->GetActorForwardVector()*(bAirCombat?Air.Distance:2200)+Pawn->GetActorRightVector()*Lateral;
    if (bAirCombat) Spawn.Z+=200+((SpawnIndex%3)-1)*Air.HeightSpread;
    else if (!FindGroundSpawn(Pawn,2200,Lateral,Radius,HalfHeight,nullptr,Spawn))
    {
        if (!FindGroundSpawn(Pawn,1000,Lateral,Radius,HalfHeight,nullptr,Spawn))
        {
            // Existing living enemies may temporarily occupy every safe lane.
            NextSpawnTime=Now+.4f;
            return;
        }
    }
    TSubclassOf<ABeachEnemy> Class=EnemyClass;
    if (const auto* Variant=EnemyVariants.Find(Kind); Variant && *Variant) Class=*Variant;
    const FTransform Transform((-Pawn->GetActorForwardVector()).Rotation(),Spawn);
    if (auto* Enemy=GetWorld()->SpawnActorDeferred<ABeachEnemy>(Class,Transform,nullptr,nullptr,ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
    {
        Enemy->ConfigureKind(Kind);
        if (bAirCombat) Enemy->ConfigureAirDifficulty(Air.Health,Air.Speed,Air.Damage);
        // Register before BeginPlay: even a pawn destroyed during spawning
        // must be accounted for exactly once and replaced if necessary.
        LiveEnemies.Add(TWeakObjectPtr<ABeachEnemy>(Enemy),Kind);
        ActiveEnemies=LiveEnemies.Num();
        --Remaining;
        ++SpawnIndex;
        if (bReplacement) RequeuedKinds.RemoveAt(0);
        UGameplayStatics::FinishSpawningActor(Enemy,Transform);
        if (IsValid(Enemy) && !Enemy->IsActorBeingDestroyed())
        {
            UE_LOG(LogTemp,Display,TEXT("DEFENCE_SPAWN kind=%d station=%d air=%d pos=%s"),static_cast<int32>(Kind),Stage,bAirCombat,*Enemy->GetActorLocation().ToString());
            if (bReplacement) UE_LOG(LogTemp,Display,TEXT("WAVE_REPLACEMENT_SPAWNED kind=%d"),static_cast<int32>(Kind));
#if !UE_BUILD_SHIPPING
            if (bWaveRecoveryTest && Stage==2 && !bAirCombat && Kind==EBeachEnemyKind::Ant)
            {
                if (!bDisplacedTestAnt)
                {
                    bDisplacedTestAnt=true;
                    RecoveryTestAnt=Enemy;
                    Enemy->GetCharacterMovement()->StopMovementImmediately();
                    Enemy->GetCharacterMovement()->DisableMovement();
                    Enemy->SetActorLocation(Spawn+Pawn->GetActorRightVector()*6000,false,nullptr,ETeleportType::TeleportPhysics);
                    UE_LOG(LogTemp,Display,TEXT("WAVE_TEST_ANT_DISPLACED"));
                }
                else if (!bLostTestAnt && !bReplacement)
                {
                    bLostTestAnt=true;
                    UE_LOG(LogTemp,Display,TEXT("WAVE_TEST_ANT_DESTROYED_UNEXPECTEDLY"));
                    Enemy->Destroy();
                }
            }
#endif
        }
    }
    NextSpawnTime=Now+(bAirCombat?Air.Interval:FMath::Max(.85f,1.75f-Stage*.13f-Wave*.1f));
}
void ABeachGameMode::ReportEnemy(bool bKilled)
{
    // Kept for existing Blueprint callers. Only a terminal actor can be
    // resolved; the native death and arrival paths use its exact identity.
    ABeachEnemy* Candidate=nullptr;
    const auto* Pawn=UGameplayStatics::GetPlayerPawn(this,0);
    for (const auto& Pair:LiveEnemies)
    {
        auto* Enemy=Pair.Key.Get();
        if (!Enemy) continue;
        if (Enemy->data.IsValid() && ((bKilled && Enemy->data->GetHp()<=0) || (!bKilled && Pawn && FVector::Dist2D(Pawn->GetActorLocation(),Enemy->GetActorLocation())<285)))
        { Candidate=Enemy; break; }
    }
    if (Candidate) { if (bKilled) Candidate->Die(); else Candidate->CheckReachedDefence(); }
}
void ABeachGameMode::ResolveWaveEnemy(ABeachEnemy* Enemy,bool bKilled)
{
    if (!Enemy || !LiveEnemies.Remove(TWeakObjectPtr<ABeachEnemy>(Enemy))) return;
    ActiveEnemies=LiveEnemies.Num();
    if (bFinished) return;
    if (bKilled)
    {
        ++Kills;
        if (auto* Session=Cast<UBeachTravelSession>(GetGameInstance())) Session->RecordKill(Enemy->Kind);
    }
    else if (Enemy->data.IsValid()) Health=FMath::Max(0.f,Health-Enemy->data->GetContactDamage());
    UE_LOG(LogTemp,Display,TEXT("DEFENCE_RESOLVED kind=%d killed=%d kills=%d health=%.0f active=%d"),static_cast<int32>(Enemy->Kind),bKilled,Kills,Health,ActiveEnemies);
    if (Health<=0) { EndMatchResult(false); return; }
    if (ActiveEnemies==0 && Remaining==0) NextWaveTime=GetWorld()->GetTimeSeconds()+3.5f;
}
void ABeachGameMode::ReportLostEnemy(ABeachEnemy* Enemy)
{
    if (!Enemy || !LiveEnemies.Remove(TWeakObjectPtr<ABeachEnemy>(Enemy))) return;
    ActiveEnemies=LiveEnemies.Num();
    if (bCombatActive && !bFinished)
    {
        RequeuedKinds.Add(Enemy->Kind);
        ++Remaining;
        UE_LOG(LogTemp,Display,TEXT("WAVE_LOST_REQUEUED kind=%d remaining=%d"),static_cast<int32>(Enemy->Kind),Remaining);
    }
}
void ABeachGameMode::EndMatchResult(bool bWon)
{
    if (bFinished) return;
    bFinished=true; bVictory=bWon;
    UE_LOG(LogTemp,Display,TEXT("DEFENCE_RESULT victory=%d kills=%d health=%.0f"),bWon,Kills,Health);
    if (bWon)
    {
        if (auto* Session=Cast<UBeachTravelSession>(GetGameInstance())) Session->AwardNoodles();
        if (IntroDirector) { EndCombatForTravel(); IntroDirector->BeginEpilogue(); }
    }
}

void UBeachStatusWidget::NativeConstruct()
{
    Super::NativeConstruct();
    if (auto* Button=Cast<UButton>(GetWidgetFromName(TEXT("RestartButton"))))
        Button->OnClicked.AddDynamic(this,&UBeachStatusWidget::RestartFromButton);
    if (auto* Button=Cast<UButton>(GetWidgetFromName(TEXT("ResultMenuButton")))) Button->OnClicked.AddDynamic(this,&UBeachStatusWidget::MenuFromResult);
}
void UBeachStatusWidget::NativeTick(const FGeometry& Geometry, float DeltaSeconds)
{
    Super::NativeTick(Geometry,DeltaSeconds);
    RefreshStatus();
    UpdateSupplies();
}
void UBeachStatusWidget::UpdateScore()
{
    if (auto* GM=Mode(this))
    {
        if (auto* Score=Cast<UTextBlock>(GetWidgetFromName(TEXT("Score"))))
            Score->SetText(FText::FromString(GM->bAirCombat?
                FString::Printf(TEXT("空战  %d/%d  击杀 %d"),GM->Wave,GM->TotalWaves,GM->Kills):
                FString::Printf(TEXT("第 %d 站  %d/%d  击杀 %d"),GM->Stage,GM->Wave,GM->TotalWaves,GM->Kills)));
        if (auto* Hostiles=Cast<UTextBlock>(GetWidgetFromName(TEXT("Hostiles"))))
            Hostiles->SetText(FText::FromString(FString::Printf(TEXT("剩余敌人  %02d"),GM->ActiveEnemies+GM->Remaining)));
        if (auto* Countdown=Cast<UTextBlock>(GetWidgetFromName(TEXT("Countdown"))))
        {
            const bool Waiting=!GM->bFinished && GM->ActiveEnemies==0 && GM->Remaining==0;
            Countdown->SetVisibility(Waiting?ESlateVisibility::HitTestInvisible:ESlateVisibility::Collapsed);
            Countdown->SetText(FText::FromString(FString::Printf(TEXT("下一波　%d"),FMath::Max(0,FMath::CeilToInt(GM->NextWaveTime-GetWorld()->GetTimeSeconds())))));
        }
    }
}
void UBeachStatusWidget::UpdateIntegrity()
{
    if (auto* GM=Mode(this))
    {
        if (auto* Health=Cast<UProgressBar>(GetWidgetFromName(TEXT("Health"))))
        {
            Health->SetPercent(GM->Health/100);
            Health->SetFillColorAndOpacity(GM->Health>30?FLinearColor(.18f,.75f,.56f):FLinearColor(1,.19f,.14f));
        }
        if (auto* Label=Cast<UTextBlock>(GetWidgetFromName(TEXT("HealthLabel"))))
            Label->SetText(FText::FromString(FString::Printf(TEXT("飞艇生命　%03d%%"),FMath::RoundToInt(GM->Health))));
    }
}
void UBeachStatusWidget::UpdateSupplies()
{
    auto* GM=Mode(this);
    auto* Session=Cast<UBeachTravelSession>(GetGameInstance());
    if (!GM || !Session || !Session->Profile) return;
    const auto* Profile=Session->Profile.Get();
    if (auto* Gold=Cast<UTextBlock>(GetWidgetFromName(TEXT("GoldLabel"))))
        Gold->SetText(FText::FromString(FString::Printf(TEXT("金币 %d"),Profile->Gold)));
    for (int32 I=0;I<4;++I)
        if (auto* Qty=Cast<UTextBlock>(GetWidgetFromName(*FString::Printf(TEXT("SupplyCount%d"),I))))
            Qty->SetText(FText::FromString(FString::Printf(TEXT("%d"),Profile->Supplies[I])));
    const float Now=GetWorld()->GetTimeSeconds();
    FString Buffs;
    if (GM->WebUntil>Now) Buffs+=FString::Printf(TEXT("蛛网 %.0fs "),GM->WebUntil-Now);
    if (GM->FrenzyUntil>Now) Buffs+=FString::Printf(TEXT("狂暴 %.0fs"),GM->FrenzyUntil-Now);
    if (auto* Status=Cast<UTextBlock>(GetWidgetFromName(TEXT("CombatStatus"))))
        Status->SetText(FText::FromString(GM->SupplyMessage.IsEmpty()?Buffs:GM->SupplyMessage+TEXT("  ")+Buffs));
}
void UBeachStatusWidget::MenuFromResult() { if (auto* GM=Mode(this)) GM->ReturnToMenu(); }
void UBeachStatusWidget::UpdateResult()
{
    auto* GM=Mode(this);
    if (!GM || !GM->bFinished || bShowingResult) return;
    bShowingResult=true;
    if (auto* Panel=GetWidgetFromName(TEXT("ResultPanel"))) Panel->SetVisibility(ESlateVisibility::Visible);
    if (auto* Crosshair=GetWidgetFromName(TEXT("Crosshair"))) Crosshair->SetVisibility(ESlateVisibility::Collapsed);
    if (auto* Title=Cast<UTextBlock>(GetWidgetFromName(TEXT("ResultTitle"))))
        Title->SetText(FText::FromString(GM->bVictory?TEXT("COAST SECURED"):TEXT("DEFENCE BREACHED")));
    if (auto* Summary=Cast<UTextBlock>(GetWidgetFromName(TEXT("ResultScore"))))
        Summary->SetText(FText::FromString(FString::Printf(TEXT("KILLS  %d     /     WAVE  %d"),GM->Kills,GM->Wave)));
    if (auto* PC=GetOwningPlayer())
    {
        PC->bShowMouseCursor=true;
        PC->SetInputMode(FInputModeGameAndUI());
    }
}
void UBeachStatusWidget::RestartFromButton()
{
    if (auto* GM=Mode(this)) GM->RestartDefence();
}
void ABeachHUD::BeginPlay()
{
    Super::BeginPlay();
    if (UGameInstance* GameInstance=GetGameInstance())
    {
        if (UBeachDataSubsystem* DataSubsystem=GameInstance->GetSubsystem<UBeachDataSubsystem>(); DataSubsystem && DataSubsystem->GetEventHub())
            EnemyHealthChangedHandle=DataSubsystem->GetEventHub()->OnHealthChanged.AddUObject(this,&ABeachHUD::HandleEnemyHealthChanged);
    }
    if (auto* GM=Mode(this))
        if (GM->StatusWidgetClass)
        {
            Status=CreateWidget<UBeachStatusWidget>(GetOwningPlayerController(),GM->StatusWidgetClass);
            if (Status) { Status->SetVisibility(GM->bCombatActive?ESlateVisibility::SelfHitTestInvisible:ESlateVisibility::Collapsed); Status->AddToViewport(); }
        }
}
void ABeachHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (UGameInstance* GameInstance=GetGameInstance())
    {
        if (UBeachDataSubsystem* DataSubsystem=GameInstance->GetSubsystem<UBeachDataSubsystem>(); DataSubsystem && DataSubsystem->GetEventHub())
            DataSubsystem->GetEventHub()->OnHealthChanged.Remove(EnemyHealthChangedHandle);
    }
    EnemyHealthChangedHandle.Reset();
    Super::EndPlay(EndPlayReason);
}
void ABeachHUD::HandleEnemyHealthChanged(const FBeachHealthChangedEvent& Event)
{
    if (!GetWorld()) return;
    HitFeedbackUntil=GetWorld()->GetTimeSeconds()+.36f;
    HitTargetHealth=FMath::Clamp(Event.NewHealth/FMath::Max(1.f,Event.MaxHealth),0.f,1.f);
    bLastHitKilled=Event.bDead;
}
void ABeachHUD::SetBattleHUDVisible(bool bVisible)
{
    if (Status) Status->SetVisibility(bVisible?ESlateVisibility::SelfHitTestInvisible:ESlateVisibility::Collapsed);
}
void ABeachHUD::DrawHUD()
{
    Super::DrawHUD();
    if (Canvas && GetWorld()->GetTimeSeconds()<HitFeedbackUntil)
    {
        const float X=Canvas->ClipX*.5f,Y=Canvas->ClipY*.5f;
        const FLinearColor Color=bLastHitKilled?FLinearColor(1,.62f,.22f):FLinearColor(1,.95f,.87f);
        DrawLine(X-18,Y-18,X-9,Y-9,Color,2.5f);
        DrawLine(X+18,Y-18,X+9,Y-9,Color,2.5f);
        DrawLine(X-18,Y+18,X-9,Y+9,Color,2.5f);
        DrawLine(X+18,Y+18,X+9,Y+9,Color,2.5f);
        DrawRect(FLinearColor(.02f,.025f,.03f,.85f),X-39,Y+31,78,6);
        DrawRect(Color,X-37,Y+32,74*HitTargetHealth,4);
    }
    if (Status) return;
    auto* GM = Mode(this);
    if (!GM || !GM->bCombatActive || !Canvas) return;
    const float W = Canvas->ClipX, H = Canvas->ClipY, X = W*.5f, Y = H*.5f;
    const FLinearColor White(.9,.96,1), Amber(1,.63,.22), Dark(.018,.031,.04,.84);
    DrawRect(Dark,24,24,280,124);
    DrawText(TEXT("ISLAND  /  COASTAL DEFENCE"),Amber,38,33,GEngine->GetSmallFont(),1.05);
    DrawText(FString::Printf(TEXT("WAVE  %02d / %02d"),GM->Wave,GM->TotalWaves),White,38,57,GEngine->GetMediumFont(),1.2);
    DrawText(FString::Printf(TEXT("KILLS  %03d     HOSTILES  %02d"),GM->Kills,GM->ActiveEnemies+GM->Remaining),White,38,96,GEngine->GetSmallFont(),1.1);
    DrawRect(Dark,W-305,24,281,88);
    DrawText(FString::Printf(TEXT("BASE INTEGRITY    %03d%%"),FMath::RoundToInt(GM->Health)),White,W-290,35,GEngine->GetSmallFont(),1.1);
    DrawRect(FLinearColor(.1,.13,.14),W-290,65,251,16);
    DrawRect(GM->Health>30?FLinearColor(.18,.75,.56):FLinearColor(1,.19,.14),W-290,65,251*GM->Health/100,16);
    for (int i=1;i<5;++i) DrawRect(Dark,W-290+251*i/5,65,2,16);
    if (!GM->bFinished)
    {
        DrawLine(X-18,Y,X-6,Y,White,2); DrawLine(X+6,Y,X+18,Y,White,2);
        DrawLine(X,Y-18,X,Y-6,White,2); DrawLine(X,Y+6,X,Y+18,White,2);
        DrawRect(Amber,X-1,Y-1,2,2);
        DrawText(TEXT("MOUSE  AIM     LMB  FIRE     RMB  OPTICS"),White,28,H-45,GEngine->GetSmallFont(),1);
        if (GM->Remaining==0 && GM->ActiveEnemies==0) {
            const FString Tip = FString::Printf(TEXT("下一波　%d"),FMath::Max(0,FMath::CeilToInt(GM->NextWaveTime-GetWorld()->GetTimeSeconds())));
            DrawRect(Dark,X-136,100,272,36); DrawText(Tip,Amber,X-105,108,GEngine->GetSmallFont(),1.2);
        }
    }
    else
    {
        DrawRect(FLinearColor(.005,.012,.018,.86),0,0,W,H);
        DrawText(GM->bVictory?TEXT("COAST SECURED"):TEXT("DEFENCE BREACHED"),GM->bVictory?White:Amber,X-200,Y-100,GEngine->GetLargeFont(),1.5);
        DrawText(FString::Printf(TEXT("KILLS  %d    /    WAVE  %d"),GM->Kills,GM->Wave),White,X-120,Y-28,GEngine->GetMediumFont(),1.2);
        DrawRect(Amber,X-135,Y+38,270,52);
        DrawText(TEXT("PRESS R TO REDEPLOY"),Dark,X-117,Y+53,GEngine->GetSmallFont(),1.3);
    }
}





