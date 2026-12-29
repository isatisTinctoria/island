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
    EnsureData();
    if (auto* PC = Cast<APlayerController>(GetController()))
        if (auto* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
            if (Mapping) Subsystem->AddMappingContext(Mapping,0);
    PitchPivot->SetRelativeRotation(FRotator(-3.5f,0,0));
}
void ABeachTurret::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    data.Reset();
    Super::EndPlay(EndPlayReason);
}
void ABeachTurret::EnsureData()
{
    if (data.IsValid())
    {
        return;
    }
    ABeachGameMode* GameMode=Mode(this);
    UBeachLogicCluster* Logic=GameMode?GameMode->GetLogicCluster():nullptr;
    if (!Logic || !Logic->IsInitialized())
    {
        return;
    }
    data=Logic->RequestPlayerTurretData();
    if (data.IsValid())
    {
        if (const UBeachTravelSession* Session=Cast<UBeachTravelSession>(GetGameInstance()))
            Logic->SetTurretSensitivity(data,Session->AimSensitivity);
    }
    else
    {
        UE_LOG(LogTemp,Error,TEXT("BEACH_TURRET_DATA_MISSING"));
    }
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
void ABeachTurret::Zoom(const FInputActionValue&) { if (data.IsValid() && Mode(this) && Mode(this)->IsCombatActive() && !Mode(this)->IsFinished() && Mode(this)->GetLogicCluster()) Mode(this)->GetLogicCluster()->SetTurretZoom(data,true); }
void ABeachTurret::EndZoom(const FInputActionValue&) { if (data.IsValid() && Mode(this) && Mode(this)->GetLogicCluster()) Mode(this)->GetLogicCluster()->SetTurretZoom(data,false); }
void ABeachTurret::RestartMatch(const FInputActionValue&) { if (Mode(this) && Mode(this)->IsFinished()) Mode(this)->RestartDefence(); }
void ABeachTurret::PauseKey() { if (auto* GM=Mode(this)) GM->TogglePauseMenu(); }
void ABeachTurret::UseWine() { UseSupply(EBeachSupply::RiceWine); }
void ABeachTurret::UseSpicy() { UseSupply(EBeachSupply::SpicyNoodles); }
void ABeachTurret::UseFire() { UseSupply(EBeachSupply::Firestorm); }
void ABeachTurret::UseBirds() { UseSupply(EBeachSupply::Birds); }
void ABeachTurret::UseSupply(EBeachSupply Supply) { if (auto* GM=Mode(this)) GM->UseSupply(Supply); }
void ABeachTurret::SetSensitivity(float InSensitivity) { if (data.IsValid() && Mode(this) && Mode(this)->GetLogicCluster()) Mode(this)->GetLogicCluster()->SetTurretSensitivity(data,InSensitivity); }
float ABeachTurret::GetSensitivity() const { return data.IsValid() ? data->GetSensitivity() : .55f; }
void ABeachTurret::ApplyAim(FVector2D MouseDelta)
{
    if (!data.IsValid() || (Mode(this) && (!Mode(this)->IsCombatActive() || Mode(this)->IsFinished()))) return;
    const auto* GM=Mode(this);
    const bool bAir=GM && GM->IsAirCombat();
    const FVector2D Aim=data->ApplyAimDelta(MouseDelta,YawPivot->GetRelativeRotation().Yaw,PitchPivot->GetRelativeRotation().Pitch,bAir);
    YawPivot->SetRelativeRotation(FRotator(0,Aim.X,0));
    PitchPivot->SetRelativeRotation(FRotator(Aim.Y,0,0));
}
bool ABeachTurret::CanFire() const { return ProjectileClass && data.IsValid() && data->IsShotReady() && (!Mode(this) || (Mode(this)->IsCombatActive() && !Mode(this)->IsFinished())); }
bool ABeachTurret::TraceAim(FHitResult& Hit) const
{
    const FVector Start=Camera->GetComponentLocation();
    const FVector End=Start+Camera->GetForwardVector()*30000;
    FCollisionQueryParams Params(SCENE_QUERY_STAT(Aim),true,this);
    const bool bDirectHit=GetWorld()->LineTraceSingleByChannel(Hit,Start,End,ECC_Visibility,Params);
    const auto* GM=Mode(this);
    if (GM && GM->IsAirCombat() && !Cast<ABeachEnemy>(Hit.GetActor()))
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
    UBeachLogicCluster* Logic=GM?GM->GetLogicCluster():nullptr;
    if (!Logic || !Logic->IsInitialized()) return;
    if (!Logic->NotifyTurretShot(data,GM->FireIntervalScale())) return;
    FHitResult AirHit;
    // Aimed air shots use the exact camera ray. A fast airborne target can
    // otherwise leave the muzzle-to-target path before the physical tracer arrives.
    ABeachEnemy* AirTarget=nullptr;
    if (GM && GM->IsAirCombat() && TraceAim(AirHit))
    {
        if (auto* Enemy=Cast<ABeachEnemy>(AirHit.GetActor());Enemy && Enemy->IsAirborne() && Enemy->data.IsValid() && Enemy->data->GetHp()>0)
        {
            AirTarget=Enemy;
            AimPoint=AirHit.ImpactPoint;
        }
    }
    const TBeachDataHandle<const TBeachProjectileData> ProjectileData=Logic->CreatePlayerProjectileData(GM->RoundDamageScale());
    if (!ProjectileData.IsValid())
    {
        UE_LOG(LogTemp,Error,TEXT("BEACH_PROJECTILE_DATA_MISSING"));
        return;
    }
    const FTransform Transform((AimPoint-Muzzle->GetComponentLocation()).Rotation(),Muzzle->GetComponentLocation());
    if (auto* Round=GetWorld()->SpawnActorDeferred<ABeachProjectile>(ProjectileClass,Transform,this,this,ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
    {
        Round->BindData(ProjectileData);
        UGameplayStatics::FinishSpawningActor(Round,Transform);
        if (!IsValid(Round))
        {
            Logic->ReleaseProjectileData(ProjectileData);
            return;
        }
        if (AirTarget) Round->ResolveAirHit(AirTarget,AirHit);
        else if (GM && GM->IsAirCombat()) Round->EnableAirFlight();
    }
    else
    {
        Logic->ReleaseProjectileData(ProjectileData);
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
    EnsureData();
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
        if (ABeachGameMode* GameMode=Mode(this); GameMode && GameMode->GetLogicCluster())
            GameMode->GetLogicCluster()->ReleaseProjectileData(data);
    data.Reset();
    Super::EndPlay(EndPlayReason);
}
void ABeachProjectile::BindData(const TBeachDataHandle<const TBeachProjectileData>& InData) { data=InData; }
void ABeachProjectile::OnHit(UPrimitiveComponent*, AActor* Other, UPrimitiveComponent*, FVector, const FHitResult& Hit)
{
    if (!data.IsValid() || data->IsResolved() || Other == GetOwner()) return;
    ABeachGameMode* GameMode=Mode(this);
    UBeachLogicCluster* Logic=GameMode?GameMode->GetLogicCluster():nullptr;
    if (!Logic || !Logic->TryResolveProjectile(data)) return;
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
    const bool bApplied=Logic->ApplyProjectileDamage(data,Enemy->data);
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
    ABeachGameMode* GameMode=Mode(this);
    UBeachLogicCluster* Logic=GameMode?GameMode->GetLogicCluster():nullptr;
    if (!Logic || !Logic->TryResolveProjectile(data)) return;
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
void ABeachEnemy::BindData(const TBeachDataHandle<const TBeachEnemyData>& InData)
{
    UnbindEnemyDataEvents();
    data=InData;
    if (const TSharedPtr<const TBeachEnemyData> Locked=data.Pin())
    {
        EnemyHealthChangedHandle=Locked->OnHealthChangedEvent.AddUObject(this,&ABeachEnemy::HandleEnemyHealthChangedEvent);
        EnemyDestroyedHandle=Locked->OnDestroyedEvent.AddUObject(this,&ABeachEnemy::HandleEnemyDataDestroyedEvent);
    }
}
void ABeachEnemy::UnbindEnemyDataEvents()
{
    if (const TSharedPtr<const TBeachEnemyData> Locked=data.Pin())
    {
        if (EnemyHealthChangedHandle.IsValid()) Locked->OnHealthChangedEvent.Remove(EnemyHealthChangedHandle);
        if (EnemyDestroyedHandle.IsValid()) Locked->OnDestroyedEvent.Remove(EnemyDestroyedHandle);
    }
    EnemyHealthChangedHandle.Reset();
    EnemyDestroyedHandle.Reset();
}
void ABeachEnemy::HandleEnemyHealthChangedEvent(float OldHealth,float NewHealth)
{
    const TSharedPtr<const TBeachEnemyData> Locked=data.Pin();
    if (!Locked.IsValid()) return;
    if (APlayerController* PC=UGameplayStatics::GetPlayerController(this,0))
        if (ABeachHUD* HUD=Cast<ABeachHUD>(PC->GetHUD()))
            HUD->NotifyEnemyDamaged(Locked->GetHp(),Locked->GetMaxHp(),Locked->IsDead());
}
void ABeachEnemy::HandleEnemyDataDestroyedEvent()
{
    UnbindEnemyDataEvents();
    data.Reset();
}
void ABeachEnemy::BeginPlay()
{
    Super::BeginPlay();
    if (!data.IsValid()) { ConfigureKind(Kind); return; }
    const float MovementSpeed=data->GetRuntimeSpeed();
    LastGroundProgress=GetWorld()->GetTimeSeconds(); NextProgressCheck=LastGroundProgress; GetCharacterMovement()->MaxWalkSpeed=MovementSpeed; GetCharacterMovement()->MaxFlySpeed=MovementSpeed; if (IsAirborne()) { GetCharacterMovement()->SetMovementMode(MOVE_Flying); if (auto* Anim=Asset<UAnimationAsset>(TEXT("/Game/Cinematic_Dragonfly/Animations/ANIM_TestSample.ANIM_TestSample"))) WingedMount->PlayAnimation(Anim,true); }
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
    UnbindEnemyDataEvents();
    if (EndPlayReason==EEndPlayReason::Destroyed && !bWasResolved && data.IsValid())
    {
        if (auto* GM=Mode(this); GM && GM->GetLogicCluster())
            GM->GetLogicCluster()->ReportLostEnemy(data);
    }
    data.Reset();
    Super::EndPlay(EndPlayReason);
}
void ABeachEnemy::CheckGroundProgress()
{
    if (!data.IsValid() || IsAirborne() || data->IsResolved()) return;
    const float Now=GetWorld()->GetTimeSeconds();
    if (Now<NextProgressCheck) return;
    auto* Pawn=UGameplayStatics::GetPlayerPawn(this,0);
    auto* GM=Mode(this);
    if (!Pawn || !GM) return;
    const FBeachSpawnPresentationConfig& Rules=GM->SpawnPresentationConfig;
    NextProgressCheck=Now+Rules.GroundProgressCheckInterval;
    const FVector Position=GetActorLocation();
    const double Distance=FVector::Dist2D(Position,Pawn->GetActorLocation());
    const bool bOutOfArea=Distance>Rules.GroundOutOfAreaDistance || FMath::Abs(Position.Z-Pawn->GetActorLocation().Z)>Rules.GroundOutOfAreaHeight;
    if (Distance<BestGroundDistance-Rules.GroundProgressStep)
    {
        BestGroundDistance=Distance;
        LastGroundProgress=Now;
    }
    if (!bOutOfArea && Now-LastGroundProgress<Rules.GroundStuckTime) return;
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
    if (!data.IsValid() && !bResolvedPresentation) return;
    if (bResolvedPresentation || (data.IsValid() && data->IsResolved()))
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
    if (Mode(this) && Mode(this)->IsCombatActive() && !Mode(this)->IsFinished())
    {
        if (data->GetHp()<=0) { Die(); return; }
        Advance(DeltaSeconds);
        if (!data.IsValid() || data->IsResolved()) return;
        CheckGroundProgress();
        if (IsActorBeingDestroyed()) return;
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
    auto* GM=Mode(this);
    if (data.IsValid() && !IsResolved() && Pawn && GM && Distance < GM->EnemyPresentationConfig.DefenceContactDistance) {
        bResolvedPresentation=true;
        if (GM->GetLogicCluster()) GM->GetLogicCluster()->ResolveWaveEnemy(data,false);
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
        return GM->GetLogicCluster()->ApplyEnemyDamage(data,Damage);
    return false;
}
void ABeachEnemy::Die()
{
    if (!data.IsValid() || IsResolved()) return;
    bResolvedPresentation=true;
    const FVector LastVelocity=GetVelocity();
    if (auto* GM=Mode(this); GM && GM->GetLogicCluster()) GM->GetLogicCluster()->ResolveWaveEnemy(data,true);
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
}
void ABeachWebShot::Initialize(APawn* InTarget,float InSpeed,float InImpactMargin,float InLifetime)
{
    Target=InTarget;
    WebSpeed=InSpeed;
    ImpactMargin=InImpactMargin;
    SetLifeSpan(InLifetime);
}
void ABeachWebShot::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!IsValid(Target) || !Mode(this) || !Mode(this)->IsCombatActive()) { Destroy(); return; }
    const FVector Destination=Target->GetActorLocation()+FVector(0,0,150);
    const FVector Delta=Destination-GetActorLocation();
    const float Step=WebSpeed*DeltaSeconds;
    if (Delta.Size()<=Step+ImpactMargin)
    {
        UE_LOG(LogTemp,Display,TEXT("WEB_SHOT_HIT"));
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
    PrimaryActorTick.bTickEvenWhenPaused = true;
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
#if !UE_BUILD_SHIPPING
    bWaveRecoveryTest=FParse::Param(FCommandLine::Get(),TEXT("BeachWaveRecoveryTest"));
    bAirZoneTest=FParse::Param(FCommandLine::Get(),TEXT("BeachAirZoneTest"));
    bMountCombatCheck=FParse::Param(FCommandLine::Get(),TEXT("BeachMountCombatCheck"));
    bWebHitTest=FParse::Param(FCommandLine::Get(),TEXT("BeachWebHitTest"));
    bTimerPauseTest=FParse::Param(FCommandLine::Get(),TEXT("BeachTimerPauseTest"));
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
                if (LogicCluster->IsInitialized())
                {
                    EnemySpawnRequestedHandle=LogicCluster->OnEnemySpawnRequestedEvent.AddUObject(this,&ABeachGameMode::HandleEnemySpawnRequestedEvent);
                    AreaSkillRequestedHandle=LogicCluster->OnAreaSkillRequestedEvent.AddUObject(this,&ABeachGameMode::HandleAreaSkillRequestedEvent);
                    EnemyWebCastRequestedHandle=LogicCluster->OnEnemyWebCastRequestedEvent.AddUObject(this,&ABeachGameMode::HandleEnemyWebCastRequestedEvent);
                    StageLandingRequestedHandle=LogicCluster->OnStageLandingRequestedEvent.AddUObject(this,&ABeachGameMode::HandleStageLandingRequestedEvent);
                    StageFlightRequestedHandle=LogicCluster->OnStageFlightRequestedEvent.AddUObject(this,&ABeachGameMode::HandleStageFlightRequestedEvent);
                    MatchEndedHandle=LogicCluster->OnMatchEndedEvent.AddUObject(this,&ABeachGameMode::HandleMatchEndedEvent);
                }
            }
        }
    }
}

void ABeachGameMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (LogicCluster)
    {
        LogicCluster->OnEnemySpawnRequestedEvent.Remove(EnemySpawnRequestedHandle);
        EnemySpawnRequestedHandle.Reset();
        LogicCluster->OnAreaSkillRequestedEvent.Remove(AreaSkillRequestedHandle);
        AreaSkillRequestedHandle.Reset();
        LogicCluster->OnEnemyWebCastRequestedEvent.Remove(EnemyWebCastRequestedHandle);
        EnemyWebCastRequestedHandle.Reset();
        LogicCluster->OnStageLandingRequestedEvent.Remove(StageLandingRequestedHandle);
        StageLandingRequestedHandle.Reset();
        LogicCluster->OnStageFlightRequestedEvent.Remove(StageFlightRequestedHandle);
        StageFlightRequestedHandle.Reset();
        LogicCluster->OnMatchEndedEvent.Remove(MatchEndedHandle);
        MatchEndedHandle.Reset();
        LogicCluster->Shutdown();
        LogicCluster = nullptr;
    }

    Super::EndPlay(EndPlayReason);
}
const TBeachCampaignData* ABeachGameMode::GetCampaignData() const
{
    return LogicCluster ? LogicCluster->GetCampaignData() : nullptr;
}
bool ABeachGameMode::IsCombatActive() const { const TBeachCampaignData* Data=GetCampaignData(); return Data && Data->IsCombatActive(); }
bool ABeachGameMode::IsAirCombat() const { const TBeachCampaignData* Data=GetCampaignData(); return Data && Data->IsAirCombat(); }
bool ABeachGameMode::IsFinished() const { const TBeachCampaignData* Data=GetCampaignData(); return Data && Data->IsFinished(); }
bool ABeachGameMode::IsVictory() const { const TBeachCampaignData* Data=GetCampaignData(); return Data && Data->IsVictory(); }
int32 ABeachGameMode::GetStage() const { const TBeachCampaignData* Data=GetCampaignData(); return Data ? Data->GetStage() : 1; }
int32 ABeachGameMode::GetWave() const { const TBeachCampaignData* Data=GetCampaignData(); return Data ? Data->GetWave() : 0; }
int32 ABeachGameMode::GetTotalWaves() const { const TBeachCampaignData* Data=GetCampaignData(); return Data ? Data->GetTotalWaves() : 0; }
int32 ABeachGameMode::GetKills() const { const TBeachCampaignData* Data=GetCampaignData(); return Data ? Data->GetKills() : 0; }
int32 ABeachGameMode::GetActiveEnemies() const { const TBeachCampaignData* Data=GetCampaignData(); return Data ? Data->GetActiveEnemies() : 0; }
int32 ABeachGameMode::GetRemaining() const { const TBeachCampaignData* Data=GetCampaignData(); return Data ? Data->GetRemaining() : 0; }
float ABeachGameMode::GetHealth() const { const TBeachCampaignData* Data=GetCampaignData(); return Data ? Data->GetHealth() : 100.f; }
float ABeachGameMode::GetMaxHealth() const { const TBeachCampaignData* Data=GetCampaignData(); return Data ? Data->GetMaxHealth() : 100.f; }
float ABeachGameMode::GetNextWaveRemainingSeconds() const
{
    const TBeachCampaignData* Data=GetCampaignData();
    if (!Data || !Data->HasWaveTimer()) return 0.f;
    if (const auto Timer=Data->GetWaveTimer().Pin()) return static_cast<float>(Timer->GetRemainingTime().toDouble());
    return 0.f;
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
    if (!LogicCluster || IsCombatActive()) return;
        LogicCluster->BeginCombatPhase();
    ApplyCombatStartPresentation();
}
void ABeachGameMode::ApplyCombatStartPresentation()
{
    bCampaignStarted=true;
    CombatStartTime=GetWorld()->GetTimeSeconds();
    if (auto* Turret=Cast<ABeachTurret>(UGameplayStatics::GetPlayerPawn(this,0))) { Turret->YawPivot->SetRelativeRotation(FRotator::ZeroRotator); Turret->PitchPivot->SetRelativeRotation(FRotator(IsAirCombat()?4.f:-3.5f,0,0)); }
    if (auto* PC=UGameplayStatics::GetPlayerController(this,0))
    {
        PC->bShowMouseCursor=false;
        PC->SetInputMode(FInputModeGameOnly());
        if (auto* HUD=Cast<ABeachHUD>(PC->GetHUD())) HUD->SetBattleHUDVisible(true);
    }
    UE_LOG(LogTemp,Display,TEXT("DEFENCE_COMBAT_STARTED stage=%d air=%d waves=%d"),GetStage(),IsAirCombat(),GetTotalWaves());
}
void ABeachGameMode::EndCombatForTravel()
{
    if (LogicCluster) LogicCluster->EndCombatPhase();
    if (auto* PC=UGameplayStatics::GetPlayerController(this,0))
        if (auto* HUD=Cast<ABeachHUD>(PC->GetHUD())) HUD->SetBattleHUDVisible(false);
}
void ABeachGameMode::BeginAirCombat()
{
    if (!LogicCluster) return;
        LogicCluster->BeginAirCombatPhase();
    ApplyCombatStartPresentation();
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
void ABeachGameMode::PlayStageLandingPresentation()
{
    if (IntroDirector) IntroDirector->BeginStageLanding();
}
void ABeachGameMode::PlayStageFlightPresentation(int32 NextStation)
{
    if (IntroDirector) IntroDirector->BeginStageFlight(GetStationTransform(NextStation));
}
void ABeachGameMode::PlayMatchEnding(bool bWon)
{
    if (bWon && IntroDirector)
    {
        EndCombatForTravel();
        IntroDirector->BeginEpilogue();
    }
}
void ABeachGameMode::TogglePauseMenu()
{
    if (!bCampaignStarted || IsFinished() || !PauseWidgetClass) return;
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
float ABeachGameMode::FireIntervalScale() const
{
    return LogicCluster?LogicCluster->GetFireIntervalScale():1.f;
}
float ABeachGameMode::RoundDamageScale() const { return LogicCluster?LogicCluster->GetRoundDamageScale():1.f; }
void ABeachGameMode::ApplyWebDebuff()
{
    if (LogicCluster)
    {
        LogicCluster->ApplyWebDebuff();
    }
}
void ABeachGameMode::UseSupply(EBeachSupply Supply)
{
    if (LogicCluster && !bPausedByMenu)
    {
        LogicCluster->UseSupply(Supply);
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
    if (LogicCluster) LogicCluster->TickTimers(DeltaSeconds,IsPausedByMenu());
#if !UE_BUILD_SHIPPING
    if (bTimerPauseTest && bTimerPauseStarted && !bTimerPauseResumed)
    {
        TimerPauseElapsed+=DeltaSeconds;
        if (TimerPauseElapsed>=1.5f)
        {
            UE_LOG(LogTemp,Display,TEXT("TIMER_PAUSE_TEST elapsed=%.2f stopped_alive=%d running_alive=%d remaining=%.2f"),
                TimerPauseElapsed,TimerPauseStopped.IsValid()?1:0,TimerPauseRunning.IsValid()?1:0,
                TimerPauseStopped.Pin()?TimerPauseStopped.Pin()->GetRemainingTime().toDouble():0.0);
            bTimerPauseResumed=true;
            TogglePauseMenu();
        }
    }
#endif
    if (IsPausedByMenu()) return;
#if !UE_BUILD_SHIPPING
    if (bMountPreview) { TickMountPreview(); return; }
#endif
    if (IsFinished()) return;
    if (!bIntroInitialized) InitializeIntro();
    if (!IsCombatActive()) return;
#if !UE_BUILD_SHIPPING
    if (bTimerPauseTest && !bTimerPauseStarted && LogicCluster)
    {
        TimerPauseStopped=LogicCluster->CreateTimer(FBeachDateTime::FromMilliseconds(1000),false);
        TimerPauseRunning=LogicCluster->CreateTimer(FBeachDateTime::FromMilliseconds(500),true);
        bTimerPauseStarted=true;
        TogglePauseMenu();
        return;
    }
#endif
#if !UE_BUILD_SHIPPING
    if (bWebHitTest && !bWebHitTestRequested && LogicCluster)
    {
        bWebHitTestRequested=true;
        LogicCluster->ForceNextSpawnSpiderForTest();
    }
#endif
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
    if (bAirZoneTest && IsAirCombat() && CrashScreenshots<2)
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
        const FName Zone=Target->data->GetHp()>66.f?(GetKills()%2==0?FName(TEXT("AirTail6")):FName(TEXT("AirWingFL"))):Target->data->GetHp()>32.f?FName(TEXT("AirRiderChest")):FName(TEXT("AirHead"));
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
void ABeachGameMode::UpdateWaves()
{
    if (LogicCluster) LogicCluster->UpdateWaves();
}
void ABeachGameMode::HandleEnemySpawnRequestedEvent(FGuid RequestId,EBeachEnemyKind Kind)
{
    if (!LogicCluster || !LogicCluster->IsInitialized()) return;
    const float RetryDelay=SpawnPresentationConfig.SpawnRetryDelay;
    if (!IsCombatActive()) { LogicCluster->RejectEnemySpawnRequest(RequestId,RetryDelay); return; }
    APawn* Pawn=UGameplayStatics::GetPlayerPawn(this,0);
    const TBeachCampaignData* Campaign=LogicCluster->GetCampaignData();
    const FBeachWaveConfig* WaveConfig=Campaign?Campaign->GetWaveConfig():nullptr;
    const FBeachWavePresentationConfig* WaveLayout=(Campaign && SpawnPresentationConfig.GetStage(Campaign->GetStage()))
        ? SpawnPresentationConfig.GetWaveLayout(Campaign->GetStage(),Campaign->IsAirCombat(),Campaign->GetWave())
        : nullptr;
    if (!Pawn || !Campaign || !Campaign->config || !WaveConfig || !WaveLayout)
    {
        LogicCluster->RejectEnemySpawnRequest(RequestId,RetryDelay);
        return;
    }
    const FBeachSpawnPresentationConfig& Rules=SpawnPresentationConfig;
    const bool bAirCombat=Campaign->IsAirCombat();
    const bool Mounted=Kind==EBeachEnemyKind::Ant || Kind==EBeachEnemyKind::Spider || Kind==EBeachEnemyKind::Dragonfly;
    const float HalfHeight=Mounted?Rules.MountedSpawnHalfHeight:Rules.InfantrySpawnHalfHeight;
    const float Radius=Mounted?Rules.MountedSpawnRadius:Rules.InfantrySpawnRadius;
    if (Rules.LaneOffsets.IsEmpty()) { LogicCluster->RejectEnemySpawnRequest(RequestId,RetryDelay); return; }
    const float LaneOffset=Rules.LaneOffsets[PresentationSpawnIndex%Rules.LaneOffsets.Num()];
    const float GroundLaneScale=Mounted?Rules.MountedLaneScale:1.f;
    const float LaneScale=WaveLayout->LaneScale*(bAirCombat?1.f:GroundLaneScale);
    const float Lateral=LaneOffset*LaneScale;
    FVector Spawn=Pawn->GetActorLocation()+Pawn->GetActorForwardVector()*WaveLayout->SpawnDistance+Pawn->GetActorRightVector()*Lateral;
    if (bAirCombat)
    {
        Spawn.Z+=WaveLayout->HeightOffset+((PresentationSpawnIndex%FMath::Max(1,Rules.AirHeightPatternSize))-1)*WaveLayout->HeightSpread;
    }
    else if (!FindGroundSpawn(Pawn,WaveLayout->SpawnDistance,Lateral,Radius,HalfHeight,nullptr,Spawn))
    {
        if (!FindGroundSpawn(Pawn,Rules.FallbackGroundDistance,Lateral,Radius,HalfHeight,nullptr,Spawn))
        {
            LogicCluster->RejectEnemySpawnRequest(RequestId,RetryDelay);
            return;
        }
    }
    TSubclassOf<ABeachEnemy> Class=EnemyClass;
    if (const auto* Variant=EnemyVariants.Find(Kind); Variant && *Variant) Class=*Variant;
    const FTransform Transform((-Pawn->GetActorForwardVector()).Rotation(),Spawn);
    ABeachEnemy* Enemy=GetWorld()->SpawnActorDeferred<ABeachEnemy>(Class,Transform,nullptr,nullptr,ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if (!Enemy) { LogicCluster->RejectEnemySpawnRequest(RequestId,RetryDelay); return; }
    Enemy->ConfigureKind(Kind);
    const TBeachDataHandle<const TBeachEnemyData> EnemyData=LogicCluster->CreateEnemyDataForRequest(RequestId);
    if (!EnemyData.IsValid())
    {
        Enemy->Destroy();
        LogicCluster->RejectEnemySpawnRequest(RequestId,RetryDelay);
        return;
    }
    Enemy->BindData(EnemyData);
    ++PresentationSpawnIndex;
    UGameplayStatics::FinishSpawningActor(Enemy,Transform);
    if (!IsValid(Enemy) || Enemy->IsActorBeingDestroyed())
    {
        LogicCluster->ReportLostEnemy(EnemyData);
        return;
    }
    UE_LOG(LogTemp,Display,TEXT("DEFENCE_SPAWN kind=%d station=%d air=%d pos=%s"),static_cast<int32>(Kind),Campaign->GetStage(),bAirCombat,*Enemy->GetActorLocation().ToString());
#if !UE_BUILD_SHIPPING
    if (bWaveRecoveryTest && Campaign->GetStage()==2 && !bAirCombat && Kind==EBeachEnemyKind::Ant)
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
        else if (!bLostTestAnt)
        {
            bLostTestAnt=true;
            UE_LOG(LogTemp,Display,TEXT("WAVE_TEST_ANT_DESTROYED_UNEXPECTEDLY"));
            Enemy->Destroy();
        }
    }
#endif
}
void ABeachGameMode::HandleEnemyWebCastRequestedEvent(FGuid EnemyGuid)
{
    if (!LogicCluster) return;
    ABeachEnemy* Caster=nullptr;
    for (TActorIterator<ABeachEnemy> It(GetWorld());It;++It)
    {
        if (It->GetDataGuid()==EnemyGuid && It->data.IsValid() && It->data->GetHp()>0)
        {
            Caster=*It;
            break;
        }
    }
    APawn* Target=UGameplayStatics::GetPlayerPawn(this,0);
    if (!Caster || !Target)
    {
        LogicCluster->DeferEnemyWebCast(EnemyGuid);
        return;
    }
    if (FVector::DistSquared(Target->GetActorLocation(),Caster->GetActorLocation())>=FMath::Square(EnemyPresentationConfig.WebRange))
    {
        LogicCluster->DeferEnemyWebCast(EnemyGuid);
        return;
    }
    FActorSpawnParameters Params;
    Params.Owner=Caster;
    Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Shot=GetWorld()->SpawnActor<ABeachWebShot>(Caster->GetActorLocation()+FVector(0,0,40),Caster->GetActorRotation(),Params);
    if (Shot)
    {
        Shot->Initialize(Target,EnemyPresentationConfig.WebProjectileSpeed,EnemyPresentationConfig.WebImpactMargin,EnemyPresentationConfig.WebProjectileLifetime);
        UE_LOG(LogTemp,Display,TEXT("WEB_SHOT_FIRED enemy=%s"),*EnemyGuid.ToString());
        LogicCluster->ConfirmEnemyWebCast(EnemyGuid);
    }
    else
    {
        LogicCluster->DeferEnemyWebCast(EnemyGuid);
    }
}
void ABeachGameMode::HandleAreaSkillRequestedEvent(EBeachSupply Supply)
{
    if (!LogicCluster) return;
    const FBeachSupplyPresentationConfig& SupplyConfig=SupplyPresentationConfig;
    auto* Turret=Cast<ABeachTurret>(UGameplayStatics::GetPlayerPawn(this,0));
    if (!Turret) return;
    TArray<FGuid> Targets;
    if (Supply==EBeachSupply::Firestorm)
    {
        FVector Center=Turret->CalculateAimPoint();
        FVector Offset=Center-Turret->GetActorLocation();
        if (Offset.Size2D()>SupplyConfig.FirestormAimMaxDistance || Offset.Size2D()<SupplyConfig.FirestormAimMinDistance)
            Center=Turret->GetActorLocation()+Turret->YawPivot->GetForwardVector()*SupplyConfig.FirestormFallbackAimDistance;
        FHitResult Ground;
        FCollisionQueryParams Query(SCENE_QUERY_STAT(FirestormGround),true,Turret);
        if (GetWorld()->LineTraceSingleByChannel(Ground,Center+FVector(0,0,SupplyConfig.FirestormGroundProbeUp),Center-FVector(0,0,SupplyConfig.FirestormGroundProbeDown),ECC_Visibility,Query))
            Center=Ground.ImpactPoint;
        if (auto* System=Asset<UNiagaraSystem>(TEXT("/Game/Vefects/Free_Fire/Shared/Particles/NS_Fire_Floor_02.NS_Fire_Floor_02")))
        {
            for (int32 Index=0;Index<5;++Index)
            {
                const float Angle=Index*2*PI/5;
                const FVector Position=Center+FVector(FMath::Cos(Angle)*260,FMath::Sin(Angle)*260,0);
                if (auto* FX=UNiagaraFunctionLibrary::SpawnSystemAtLocation(this,System,Position,FRotator::ZeroRotator,FVector(2.5),true,true))
                {
                    FTimerHandle Timer;
                    GetWorldTimerManager().SetTimer(Timer,FTimerDelegate::CreateWeakLambda(FX,[FX]{ FX->Deactivate(); FX->DestroyComponent(); }),3.f,false);
                }
            }
        }
        for (TActorIterator<ABeachEnemy> It(GetWorld());It;++It)
            if (It->data.IsValid() && It->data->GetHp()>0 && !It->IsAirborne() && FVector::Dist2D(It->GetActorLocation(),Center)<SupplyConfig.FirestormTargetRadius)
                Targets.Add(It->GetDataGuid());
    }
    else if (Supply==EBeachSupply::Birds)
    {
        TArray<ABeachEnemy*> TargetActors;
        for (TActorIterator<ABeachEnemy> It(GetWorld());It;++It)
            if (It->data.IsValid() && It->data->GetHp()>0 && It->IsAirborne() && FVector::Dist(It->GetActorLocation(),Turret->GetActorLocation())<SupplyConfig.BirdStrikeSearchRadius)
                TargetActors.Add(*It);
        for (ABeachEnemy* Target:TargetActors)
        {
            const FVector Destination=Target->GetActorLocation();
            for (int32 Index=0;Index<3;++Index)
            {
                const FVector Start=Turret->GetActorLocation()+Turret->GetActorRightVector()*(Index-1)*140+FVector(0,0,300+Index*100);
                if (auto* Bird=GetWorld()->SpawnActor<ABeachBirdEffect>(Start,(Destination-Start).Rotation())) Bird->Initialize(Destination);
            }
            Targets.Add(Target->GetDataGuid());
        }
        if (TargetActors.IsEmpty())
            for (int32 Index=0;Index<4;++Index)
            {
                FVector Start=Turret->GetActorLocation()+Turret->GetActorRightVector()*(Index-1.5f)*120+FVector(0,0,320);
                if (auto* Bird=GetWorld()->SpawnActor<ABeachBirdEffect>(Start,Turret->GetActorRotation())) Bird->Initialize(Start+Turret->GetActorForwardVector()*2200+FVector(0,0,200));
            }
    }
    if (!Targets.IsEmpty()) LogicCluster->ApplyAreaSkillTargets(Supply,Targets);
}
void ABeachGameMode::HandleStageLandingRequestedEvent()
{
    EndCombatForTravel();
    if (HasIntroDirector()) PlayStageLandingPresentation();
    else if (LogicCluster) LogicCluster->EndMatchResult(true);
}
void ABeachGameMode::HandleStageFlightRequestedEvent(int32 NextStation)
{
    EndCombatForTravel();
    if (HasIntroDirector()) PlayStageFlightPresentation(NextStation);
    else if (LogicCluster) LogicCluster->EndMatchResult(true);
}
void ABeachGameMode::HandleMatchEndedEvent(bool bVictory)
{
    if (bVictory && HasIntroDirector()) PlayMatchEnding(true);
}
bool ABeachGameMode::FindGroundSpawn(const APawn* Pawn,float ForwardDistance,float Lateral,float Radius,float HalfHeight,const AActor* Ignore,FVector& Result) const
{
    const TBeachCampaignData* Campaign=GetCampaignData();
    if (!Pawn || !Campaign || !Campaign->config) return false;
    UWorld* World=GetWorld();
    if (!World) return false;
    const FVector Origin=Pawn->GetActorLocation();
    const FVector Forward=Pawn->GetActorForwardVector();
    const FVector Right=Pawn->GetActorRightVector();
    const FBeachSpawnPresentationConfig& Rules=SpawnPresentationConfig;
    FCollisionQueryParams GroundQuery(SCENE_QUERY_STAT(SafeGroundSpawn),true,Pawn);
    FCollisionQueryParams ClearanceQuery(SCENE_QUERY_STAT(SafeGroundClearance),false,Pawn);
    if (Ignore) { GroundQuery.AddIgnoredActor(Ignore); ClearanceQuery.AddIgnoredActor(Ignore); }
    const FCollisionObjectQueryParams GroundObjects(ECC_WorldStatic);
    const FCollisionShape Capsule=FCollisionShape::MakeCapsule(Radius,HalfHeight);
    for (const float DistanceOffset:Rules.SearchDistanceOffsets)
    {
        const float Distance=ForwardDistance+DistanceOffset;
        if (Distance<Rules.SearchMinDistance || Distance>Rules.SearchMaxDistance) continue;
        for (const float LaneOffset:Rules.SearchLateralOffsets)
        {
            FVector Candidate=Origin+Forward*Distance+Right*(Lateral+LaneOffset);
            FHitResult Ground;
            if (!World->LineTraceSingleByObjectType(Ground,Candidate+FVector(0,0,Rules.ProbeUp),Candidate-FVector(0,0,Rules.ProbeDown),GroundObjects,GroundQuery)) continue;
            if (Ground.ImpactNormal.Z<Rules.MinGroundNormalZ || FMath::Abs(Ground.ImpactPoint.Z-Origin.Z)>Rules.MaxHeightFromOrigin) continue;
            Candidate.Z=Ground.ImpactPoint.Z+HalfHeight+Rules.GroundClearance;
            if (World->OverlapBlockingTestByChannel(Candidate,FQuat::Identity,ECC_Pawn,Capsule,ClearanceQuery)) continue;
            Result=Candidate;
            return true;
        }
    }
    return false;
}
void ABeachGameMode::ReportEnemy(bool bKilled)
{
    // Kept for existing Blueprint callers. Only a terminal actor can be
    // resolved; the native death and arrival paths use its exact identity.
    const APlayerController* PC=UGameplayStatics::GetPlayerController(this,0);
    const APawn* Pawn=PC?PC->GetPawn():nullptr;
    for (TActorIterator<ABeachEnemy> It(GetWorld());It;++It)
    {
        ABeachEnemy* Enemy=*It;
        if (!Enemy->data.IsValid() || !LogicCluster || !LogicCluster->IsEnemyLive(Enemy)) continue;
        if ((bKilled && Enemy->data->GetHp()<=0) || (!bKilled && Pawn && FVector::Dist2D(Pawn->GetActorLocation(),Enemy->GetActorLocation())<EnemyPresentationConfig.DefenceContactDistance))
        {
            if (bKilled) Enemy->Die(); else Enemy->CheckReachedDefence();
            break;
        }
    }
}
void ABeachGameMode::ResolveWaveEnemy(ABeachEnemy* Enemy,bool bKilled)
{
    if (LogicCluster && Enemy && Enemy->data.IsValid()) LogicCluster->ResolveWaveEnemy(Enemy->data,bKilled);
}
void ABeachGameMode::ReportLostEnemy(ABeachEnemy* Enemy)
{
    if (LogicCluster && Enemy && Enemy->data.IsValid()) LogicCluster->ReportLostEnemy(Enemy->data);
}
bool ABeachGameMode::RecoverGroundEnemy(ABeachEnemy* Enemy,int32 Attempt)
{
    if (!LogicCluster || !Enemy || !LogicCluster->IsEnemyLive(Enemy) || Enemy->IsResolved()) return false;
    const TBeachCampaignData* Campaign=LogicCluster->GetCampaignData();
    APawn* Pawn=UGameplayStatics::GetPlayerPawn(this,0);
    if (!Campaign || !Campaign->config || !Pawn) return false;
    const FBeachSpawnPresentationConfig& Rules=SpawnPresentationConfig;
    const FVector Before=Enemy->GetActorLocation();
    const float DesiredDistance=FMath::Max(Rules.RecoverMinDistance,Rules.RecoverBaseDistance-Rules.RecoverDistanceStep*Attempt);
    const float Lane=FMath::Clamp(FVector::DotProduct(Before-Pawn->GetActorLocation(),Pawn->GetActorRightVector()),-Rules.RecoverLateralClamp,Rules.RecoverLateralClamp);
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
void ABeachGameMode::EndMatchResult(bool bWon)
{
    if (LogicCluster) LogicCluster->EndMatchResult(bWon);
}

bool UBeachStatusWidget::Initialize()
{
    return Super::Initialize();
}
void UBeachStatusWidget::Reload(UBeachLogicCluster* InLogic,const TBeachCampaignData* InCampaign,const TBeachSupplyData* InSupply)
{
    OnDestroy();
    Logic=InLogic;
    Campaign=InCampaign?InCampaign:(Logic?Logic->GetCampaignData():nullptr);
    SupplyData=InSupply?InSupply:(Logic?Logic->GetSupplyData():nullptr);
    bShowingResult=false;
    if (Campaign)
    {
        CampaignChangedHandle=Campaign->OnChangedEvent.AddUObject(this,&UBeachStatusWidget::HandleCampaignChangedEvent);
        CampaignDestroyedHandle=Campaign->OnDestroyedEvent.AddUObject(this,&UBeachStatusWidget::HandleCampaignDestroyedEvent);
    }
    if (SupplyData)
    {
        SupplyChangedHandle=SupplyData->OnChangedEvent.AddUObject(this,&UBeachStatusWidget::HandleSupplyChangedEvent);
        SupplyDestroyedHandle=SupplyData->OnDestroyedEvent.AddUObject(this,&UBeachStatusWidget::HandleSupplyDestroyedEvent);
    }
    RebindTimerEvents();
    UpdateScore();
    UpdateIntegrity();
    UpdateSupplies();
    UpdateResult();
}
void UBeachStatusWidget::UnbindStatusEvents()
{
    if (Campaign)
    {
        if (CampaignChangedHandle.IsValid()) Campaign->OnChangedEvent.Remove(CampaignChangedHandle);
        if (CampaignDestroyedHandle.IsValid()) Campaign->OnDestroyedEvent.Remove(CampaignDestroyedHandle);
    }
    if (SupplyData)
    {
        if (SupplyChangedHandle.IsValid()) SupplyData->OnChangedEvent.Remove(SupplyChangedHandle);
        if (SupplyDestroyedHandle.IsValid()) SupplyData->OnDestroyedEvent.Remove(SupplyDestroyedHandle);
    }
    CampaignChangedHandle.Reset();
    CampaignDestroyedHandle.Reset();
    SupplyChangedHandle.Reset();
    SupplyDestroyedHandle.Reset();
    UnbindTimerEvents();
}
void UBeachStatusWidget::RebindTimerEvents()
{
    UnbindTimerEvents();
    TArray<TSharedPtr<const TBeachTimerData>> ActiveTimers;
    auto Collect=[&ActiveTimers](const TBeachDataHandle<const TBeachTimerData>& Handle)
    {
        if (const TSharedPtr<const TBeachTimerData> Timer=Handle.Pin())
        {
            ActiveTimers.AddUnique(Timer);
        }
    };
    if (Campaign) Collect(Campaign->GetWaveTimer());
    if (SupplyData)
    {
        Collect(SupplyData->GetWebTimer());
        Collect(SupplyData->GetFrenzyTimer());
        Collect(SupplyData->GetMessageTimer());
    }
    for (const TSharedPtr<const TBeachTimerData>& Timer : ActiveTimers)
    {
        FStatusTimerBinding Binding;
        Binding.Timer=Timer;
        Binding.TimeChangedHandle=Timer->OnTimeChangedEvent.AddUObject(this,&UBeachStatusWidget::HandleTimerTimeChangedEvent);
        Binding.DestroyedHandle=Timer->OnDestroyedEvent.AddUObject(this,&UBeachStatusWidget::HandleTimerDestroyedEvent);
        TimerBindings.Add(MoveTemp(Binding));
    }
}
void UBeachStatusWidget::UnbindTimerEvents()
{
    for (const FStatusTimerBinding& Binding : TimerBindings)
    {
        if (const TSharedPtr<const TBeachTimerData> Timer=Binding.Timer.Pin())
        {
            if (Binding.TimeChangedHandle.IsValid()) Timer->OnTimeChangedEvent.Remove(Binding.TimeChangedHandle);
            if (Binding.DestroyedHandle.IsValid()) Timer->OnDestroyedEvent.Remove(Binding.DestroyedHandle);
        }
    }
    TimerBindings.Reset();
}
void UBeachStatusWidget::OnDestroy()
{
    UnbindStatusEvents();
    Campaign=nullptr;
    SupplyData=nullptr;
    Logic=nullptr;
    bShowingResult=false;
}
void UBeachStatusWidget::HandleCampaignChangedEvent()
{
    RebindTimerEvents();
    UpdateScore();
    UpdateIntegrity();
    UpdateSupplies();
    UpdateResult();
}
void UBeachStatusWidget::HandleCampaignDestroyedEvent() { OnDestroy(); }
void UBeachStatusWidget::HandleSupplyChangedEvent() { RebindTimerEvents(); UpdateSupplies(); }
void UBeachStatusWidget::HandleSupplyDestroyedEvent() { OnDestroy(); }
void UBeachStatusWidget::HandleTimerTimeChangedEvent()
{
    UpdateScore();
    UpdateBattleStatus();
}
void UBeachStatusWidget::HandleTimerDestroyedEvent() { HandleTimerTimeChangedEvent(); }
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
    UpdateProfileLabels();
}
void UBeachStatusWidget::UpdateScore()
{
    if (auto* GM=Mode(this))
    {
        if (auto* Score=Cast<UTextBlock>(GetWidgetFromName(TEXT("Score"))))
            Score->SetText(FText::FromString(GM->IsAirCombat()?
                FString::Printf(TEXT("空战  %d/%d  击杀 %d"),GM->GetWave(),GM->GetTotalWaves(),GM->GetKills()):
                FString::Printf(TEXT("第 %d 站  %d/%d  击杀 %d"),GM->GetStage(),GM->GetWave(),GM->GetTotalWaves(),GM->GetKills())));
        if (auto* Hostiles=Cast<UTextBlock>(GetWidgetFromName(TEXT("Hostiles"))))
            Hostiles->SetText(FText::FromString(FString::Printf(TEXT("剩余敌人  %02d"),GM->GetActiveEnemies()+GM->GetRemaining())));
        if (auto* Countdown=Cast<UTextBlock>(GetWidgetFromName(TEXT("Countdown"))))
        {
            const bool Waiting=!GM->IsFinished() && GM->GetActiveEnemies()==0 && GM->GetRemaining()==0;
            Countdown->SetVisibility(Waiting?ESlateVisibility::HitTestInvisible:ESlateVisibility::Collapsed);
        Countdown->SetText(FText::FromString(FString::Printf(TEXT("下一波　%d"),FMath::Max(0,FMath::CeilToInt(GM->GetNextWaveRemainingSeconds())))));
        }
    }
}
void UBeachStatusWidget::UpdateIntegrity()
{
    if (auto* GM=Mode(this))
    {
        if (auto* Health=Cast<UProgressBar>(GetWidgetFromName(TEXT("Health"))))
        {
            Health->SetPercent(GM->GetHealth()/GM->GetMaxHealth());
            Health->SetFillColorAndOpacity(GM->GetHealth()>30?FLinearColor(.18f,.75f,.56f):FLinearColor(1,.19f,.14f));
        }
        if (auto* Label=Cast<UTextBlock>(GetWidgetFromName(TEXT("HealthLabel"))))
            Label->SetText(FText::FromString(FString::Printf(TEXT("飞艇生命　%03d%%"),FMath::RoundToInt(GM->GetHealth()))));
    }
}
void UBeachStatusWidget::UpdateSupplies()
{
    UpdateProfileLabels();
    UpdateBattleStatus();
}
void UBeachStatusWidget::UpdateProfileLabels()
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
}
void UBeachStatusWidget::UpdateBattleStatus()
{
    FString Buffs;
    const FString Message=SupplyData&&SupplyData->HasMessage()?SupplyData->GetSupplyMessage():FString();
    if (SupplyData && SupplyData->IsWebActive())
        if (const auto Web=SupplyData->GetWebTimer().Pin()) Buffs+=FString::Printf(TEXT("蛛网 %s "),*Web->GetRemainingTime().toString());
    if (SupplyData && SupplyData->IsFrenzyActive())
        if (const auto Frenzy=SupplyData->GetFrenzyTimer().Pin()) Buffs+=FString::Printf(TEXT("狂暴 %s"),*Frenzy->GetRemainingTime().toString());
    if (auto* Status=Cast<UTextBlock>(GetWidgetFromName(TEXT("CombatStatus"))))
        Status->SetText(FText::FromString(Message.IsEmpty()?Buffs:Message+TEXT("  ")+Buffs));
}
void UBeachStatusWidget::MenuFromResult() { if (auto* GM=Mode(this)) GM->ReturnToMenu(); }
void UBeachStatusWidget::UpdateResult()
{
    auto* GM=Mode(this);
    if (!GM || !GM->IsFinished() || bShowingResult) return;
    bShowingResult=true;
    if (auto* Panel=GetWidgetFromName(TEXT("ResultPanel"))) Panel->SetVisibility(ESlateVisibility::Visible);
    if (auto* Crosshair=GetWidgetFromName(TEXT("Crosshair"))) Crosshair->SetVisibility(ESlateVisibility::Collapsed);
    if (auto* Title=Cast<UTextBlock>(GetWidgetFromName(TEXT("ResultTitle"))))
        Title->SetText(FText::FromString(GM->IsVictory()?TEXT("COAST SECURED"):TEXT("DEFENCE BREACHED")));
    if (auto* Summary=Cast<UTextBlock>(GetWidgetFromName(TEXT("ResultScore"))))
        Summary->SetText(FText::FromString(FString::Printf(TEXT("KILLS  %d     /     WAVE  %d"),GM->GetKills(),GM->GetWave())));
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
    if (auto* GM=Mode(this))
        if (GM->StatusWidgetClass)
        {
            Status=CreateWidget<UBeachStatusWidget>(GetOwningPlayerController(),GM->StatusWidgetClass);
            if (Status)
            {
                UBeachLogicCluster* Logic=GM->GetLogicCluster();
                Status->Reload(Logic,GM->GetCampaignData(),Logic?Logic->GetSupplyData():nullptr);
                Status->SetVisibility(GM->IsCombatActive()?ESlateVisibility::SelfHitTestInvisible:ESlateVisibility::Collapsed);
                Status->AddToViewport();
            }
        }
}
void ABeachHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (Status) Status->OnDestroy();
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
    if (!GM || !GM->IsCombatActive() || !Canvas) return;
    const float W = Canvas->ClipX, H = Canvas->ClipY, X = W*.5f, Y = H*.5f;
    const FLinearColor White(.9,.96,1), Amber(1,.63,.22), Dark(.018,.031,.04,.84);
    DrawRect(Dark,24,24,280,124);
    DrawText(TEXT("ISLAND  /  COASTAL DEFENCE"),Amber,38,33,GEngine->GetSmallFont(),1.05);
    DrawText(FString::Printf(TEXT("WAVE  %02d / %02d"),GM->GetWave(),GM->GetTotalWaves()),White,38,57,GEngine->GetMediumFont(),1.2);
    DrawText(FString::Printf(TEXT("KILLS  %03d     HOSTILES  %02d"),GM->GetKills(),GM->GetActiveEnemies()+GM->GetRemaining()),White,38,96,GEngine->GetSmallFont(),1.1);
    DrawRect(Dark,W-305,24,281,88);
    DrawText(FString::Printf(TEXT("BASE INTEGRITY    %03d%%"),FMath::RoundToInt(GM->GetHealth())),White,W-290,35,GEngine->GetSmallFont(),1.1);
    DrawRect(FLinearColor(.1,.13,.14),W-290,65,251,16);
    DrawRect(GM->GetHealth()>30?FLinearColor(.18,.75,.56):FLinearColor(1,.19,.14),W-290,65,251*GM->GetHealth()/GM->GetMaxHealth(),16);
    for (int i=1;i<5;++i) DrawRect(Dark,W-290+251*i/5,65,2,16);
    if (!GM->IsFinished())
    {
        DrawLine(X-18,Y,X-6,Y,White,2); DrawLine(X+6,Y,X+18,Y,White,2);
        DrawLine(X,Y-18,X,Y-6,White,2); DrawLine(X,Y+6,X,Y+18,White,2);
        DrawRect(Amber,X-1,Y-1,2,2);
        DrawText(TEXT("MOUSE  AIM     LMB  FIRE     RMB  OPTICS"),White,28,H-45,GEngine->GetSmallFont(),1);
        if (GM->GetRemaining()==0 && GM->GetActiveEnemies()==0) {
            const FString Tip = FString::Printf(TEXT("下一波　%d"),FMath::Max(0,FMath::CeilToInt(GM->GetNextWaveRemainingSeconds())));
            DrawRect(Dark,X-136,100,272,36); DrawText(Tip,Amber,X-105,108,GEngine->GetSmallFont(),1.2);
        }
    }
    else
    {
        DrawRect(FLinearColor(.005,.012,.018,.86),0,0,W,H);
        DrawText(GM->IsVictory()?TEXT("COAST SECURED"):TEXT("DEFENCE BREACHED"),GM->IsVictory()?White:Amber,X-200,Y-100,GEngine->GetLargeFont(),1.5);
        DrawText(FString::Printf(TEXT("KILLS  %d    /    WAVE  %d"),GM->GetKills(),GM->GetWave()),White,X-120,Y-28,GEngine->GetMediumFont(),1.2);
        DrawRect(Amber,X-135,Y+38,270,52);
        DrawText(TEXT("PRESS R TO REDEPLOY"),Dark,X-117,Y+53,GEngine->GetSmallFont(),1.3);
    }
}
