#include "BeachBuildCommandlet.h"
#include "BeachDefense.h"
#include "BeachIntro.h"
#include "Config/BeachEnemyConfig.h"
#include "Config/BeachShopConfig.h"
#if WITH_EDITOR
#include "FileHelpers.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "K2Node_Event.h"
#include "K2Node_EnhancedInputAction.h"
#include "K2Node_CallFunction.h"
#include "K2Node_IfThenElse.h"
#include "Engine/Blueprint.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "GameFramework/PlayerStart.h"
#include "Materials/MaterialExpression.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkeletalMesh.h"
#include "InstancedFoliageActor.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "WidgetBlueprint.h"
#include "WidgetBlueprintOperationUtils.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Components/ProgressBar.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/EditableTextBox.h"
#include "Components/Slider.h"
#include "Factories/TextureFactory.h"
#include "Engine/Texture2D.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Styling/SlateTypes.h"
#include "Styling/CoreStyle.h"
#include "Factories/SoundFactory.h"
#include "Sound/SoundWave.h"
#include "Misc/Paths.h"
#include "EdGraphSchema_K2.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputCoreTypes.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionTextureSample.h"
#include "MaterialEditingLibrary.h"
#include "UObject/SavePackage.h"
#include "Misc/PackageName.h"
#endif

#if WITH_EDITOR
namespace
{
    const FString Root = TEXT("/Game/BeachDefense/");
    template<typename T> T* NewAsset(const FString& Relative)
    {
        FString Path = Root + Relative;
        const FString Name = FPackageName::GetLongPackageAssetName(Path);
        if (T* Existing = LoadObject<T>(nullptr, *(Path + TEXT(".") + Name))) return Existing;
        UPackage* Package = CreatePackage(*Path);
        T* Asset = NewObject<T>(Package, *Name, RF_Public | RF_Standalone);
        FAssetRegistryModule::AssetCreated(Asset);
        return Asset;
    }
    bool SaveAsset(UObject* Object)
    {
        UPackage* Package = Object->GetOutermost();
        Package->MarkPackageDirty();
        const FString Filename = FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetAssetPackageExtension());
        FSavePackageArgs Args;
        Args.TopLevelFlags = RF_Public | RF_Standalone;
        return UPackage::SavePackage(Package, Object, *Filename, Args);
    }
    UMaterial* Material(const FString& Name, FLinearColor Color, float Metal, float Rough, bool Emissive, bool Decal = false)
    {
        UMaterial* M = NewAsset<UMaterial>(TEXT("Materials/")+Name);
        if (Decal)
        {
            M->MaterialDomain = MD_DeferredDecal;
            M->BlendMode = BLEND_Translucent;
        }
        auto* RGB = CastChecked<UMaterialExpressionConstant3Vector>(UMaterialEditingLibrary::CreateMaterialExpression(M,UMaterialExpressionConstant3Vector::StaticClass(),-550,-100));
        RGB->Constant = Color;
        UMaterialEditingLibrary::ConnectMaterialProperty(RGB,TEXT(""),Emissive?MP_EmissiveColor:MP_BaseColor);
        auto* Metallic = CastChecked<UMaterialExpressionConstant>(UMaterialEditingLibrary::CreateMaterialExpression(M,UMaterialExpressionConstant::StaticClass(),-550,50));
        Metallic->R = Metal;
        UMaterialEditingLibrary::ConnectMaterialProperty(Metallic,TEXT(""),MP_Metallic);
        auto* Roughness = CastChecked<UMaterialExpressionConstant>(UMaterialEditingLibrary::CreateMaterialExpression(M,UMaterialExpressionConstant::StaticClass(),-550,150));
        Roughness->R = Rough;
        UMaterialEditingLibrary::ConnectMaterialProperty(Roughness,TEXT(""),MP_Roughness);
        if (Decal)
        {
            auto* UV = CastChecked<UMaterialExpressionTextureCoordinate>(UMaterialEditingLibrary::CreateMaterialExpression(M,UMaterialExpressionTextureCoordinate::StaticClass(),-750,350));
            auto* Mask = CastChecked<UMaterialExpressionCustom>(UMaterialEditingLibrary::CreateMaterialExpression(M,UMaterialExpressionCustom::StaticClass(),-450,350));
            Mask->Description = TEXT("Chipped impact mask");
            Mask->OutputType = CMOT_Float1;
            Mask->Inputs.SetNum(1);
            Mask->Inputs[0].InputName = TEXT("UV");
            Mask->Inputs[0].Input.Connect(0,UV);
            Mask->Code = TEXT("float2 p=UV-0.5; float r=length(p); float a=atan2(p.y,p.x); float edge=0.34+0.035*sin(a*11)+0.025*sin(a*19); return (1-smoothstep(edge-0.1,edge,r))*0.9;");
            UMaterialEditingLibrary::ConnectMaterialProperty(Mask,TEXT(""),MP_Opacity);
        }
        UMaterialEditingLibrary::RecompileMaterial(M);
        SaveAsset(M);
        return M;
    }
    UBlueprint* Blueprint(UClass* Parent,const FString& Name)
    {
        FString Path = Root+TEXT("Blueprints/")+Name;
        UBlueprint* BP = LoadObject<UBlueprint>(nullptr,*(Path+TEXT(".")+Name));
        if (BP) return BP;
        UPackage* Package = CreatePackage(*Path);
        BP = FKismetEditorUtilities::CreateBlueprint(Parent,Package,*Name,BPTYPE_Normal,UBlueprint::StaticClass(),UBlueprintGeneratedClass::StaticClass(),TEXT("BeachDefense"));
        FAssetRegistryModule::AssetCreated(BP);
        return BP;
    }
    template<typename T> T* GraphNode(UEdGraph* Graph,int X,int Y)
    {
        T* Node = NewObject<T>(Graph);
        Graph->AddNode(Node,true,false);
        Node->CreateNewGuid();
        Node->PostPlacedNewNode();
        Node->NodePosX=X;
        Node->NodePosY=Y;
        return Node;
    }
    UK2Node_Event* Event(UBlueprint* BP,const TCHAR* Name,int Y)
    {
        UEdGraph* Graph = BP->UbergraphPages[0];
        auto* Node = GraphNode<UK2Node_Event>(Graph,0,Y);
        Node->EventReference.SetExternalMember(Name,BP->ParentClass);
        Node->bOverrideFunction = true;
        Node->AllocateDefaultPins();
        return Node;
    }
    UK2Node_CallFunction* Call(UBlueprint* BP,const TCHAR* Name,int X,int Y)
    {
        auto* Node = GraphNode<UK2Node_CallFunction>(BP->UbergraphPages[0],X,Y);
        Node->SetFromFunction(BP->ParentClass->FindFunctionByName(Name));
        Node->AllocateDefaultPins();
        return Node;
    }
    UK2Node_IfThenElse* Branch(UBlueprint* BP,int X,int Y)
    {
        auto* Node=GraphNode<UK2Node_IfThenElse>(BP->UbergraphPages[0],X,Y);
        Node->AllocateDefaultPins();
        return Node;
    }
    void Link(UEdGraphNode* From,const TCHAR* Output,UEdGraphNode* To,const TCHAR* Input)
    {
        UEdGraphPin* A=From->FindPin(Output),*B=To->FindPin(Input);
        if (!A || !B || !GetDefault<UEdGraphSchema_K2>()->TryCreateConnection(A,B))
            UE_LOG(LogTemp,Error,TEXT("Could not connect %s to %s"),Output,Input);
    }
    void Exec(UEdGraphNode* From,UEdGraphNode* To) { Link(From,TEXT("then"),To,TEXT("execute")); }
    void Compile(UBlueprint* BP)
    {
        FKismetEditorUtilities::CompileBlueprint(BP);
        SaveAsset(BP);
    }
    UCanvasPanelSlot* Slot(UCanvasPanel* Parent,UWidget* Child,FVector2D Anchor,FVector2D Offset,FVector2D Size,FVector2D Alignment=FVector2D(0,0))
    {
        auto* S=Parent->AddChildToCanvas(Child);
        S->SetAnchors(FAnchors(Anchor.X,Anchor.Y));
        S->SetAlignment(Alignment);
        S->SetPosition(Offset);
        S->SetSize(Size);
        return S;
    }
    UTextBlock* Label(UWidgetTree* Tree,const TCHAR* Name,const TCHAR* Text,float Size,FLinearColor Color)
    {
        auto* W=Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(),Name);
        W->SetText(FText::FromString(Text));
        W->SetFontSize(Size);
        W->SetColorAndOpacity(FSlateColor(Color));
        W->SetShadowOffset(FVector2D(1,2));
        W->SetShadowColorAndOpacity(FLinearColor(0,0,0,.8f));
        W->SetVisibility(ESlateVisibility::HitTestInvisible);
        return W;
    }
    UImage* Panel(UWidgetTree* Tree,const TCHAR* Name,FLinearColor Color)
    {
        auto* W=Tree->ConstructWidget<UImage>(UImage::StaticClass(),Name);
        W->SetColorAndOpacity(Color);
        W->SetVisibility(ESlateVisibility::HitTestInvisible);
        return W;
    }
    USoundWave* ImportSound(const TCHAR* Name)
    {
        FString Path=Root+TEXT("Audio/")+Name;
        auto* Existing=LoadObject<USoundWave>(nullptr,*(Path+TEXT(".")+Name));
        if (Existing) return Existing;
        FString Filename=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("BeachAudio")/(FString(Name)+TEXT(".wav")));
        bool Cancelled=false;
        auto* Factory=NewObject<USoundFactory>();
        auto* Sound=Cast<USoundWave>(Factory->ImportObject(USoundWave::StaticClass(),CreatePackage(*Path),Name,RF_Public|RF_Standalone,Filename,nullptr,Cancelled));
        if (Sound) { FAssetRegistryModule::AssetCreated(Sound); SaveAsset(Sound); }
        return Sound;
    }
    bool BuildUI()
    {
        const FString Path=Root+TEXT("Blueprints/WBP_MainUI");
        auto* BP=LoadObject<UWidgetBlueprint>(nullptr,*(Path+TEXT(".WBP_MainUI")));
        if (!BP)
        {
            BP=FWidgetBlueprintOperationUtils::CreateWidgetBlueprint(CreatePackage(*Path),TEXT("WBP_MainUI"),BPTYPE_Normal,UBeachStatusWidget::StaticClass(),UCanvasPanel::StaticClass(),TEXT("BeachDefense"),true);
            if (!BP) return false;
            UWidgetTree* Tree=BP->WidgetTree;
            auto* Canvas=CastChecked<UCanvasPanel>(Tree->RootWidget);
            Canvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
            const FLinearColor Dark(.015f,.027f,.035f,.9f), White(.9f,.96f,1), Amber(1,.65f,.24f), Green(.18f,.75f,.56f);
            Slot(Canvas,Panel(Tree,TEXT("ScorePanel"),Dark),{0,0},{24,24},{395,123});
            Slot(Canvas,Panel(Tree,TEXT("Accent"),Amber),{0,0},{24,24},{4,123});
            Slot(Canvas,Label(Tree,TEXT("Brand"),TEXT("ISLAND   /   COASTAL DEFENCE"),18,Amber),{0,0},{42,33},{365,30});
            Slot(Canvas,Label(Tree,TEXT("Score"),TEXT("WAVE  00 / 03     KILLS  000"),24,White),{0,0},{42,65},{365,38});
            Slot(Canvas,Label(Tree,TEXT("Hostiles"),TEXT("HOSTILES REMAINING  00"),16,White),{0,0},{42,108},{365,24});
            Slot(Canvas,Panel(Tree,TEXT("HealthPanel"),Dark),{1,0},{-24,24},{330,93},{1,0});
            Slot(Canvas,Label(Tree,TEXT("HealthLabel"),TEXT("BASE INTEGRITY  100%"),20,White),{1,0},{-42,34},{292,32},{1,0});
            auto* Health=Tree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(),TEXT("Health"));
            Health->SetPercent(1); Health->SetFillColorAndOpacity(Green);
            Health->SetVisibility(ESlateVisibility::HitTestInvisible);
            Slot(Canvas,Health,{1,0},{-42,76},{292,19},{1,0});
            auto* Crosshair=Tree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(),TEXT("Crosshair"));
            Crosshair->SetVisibility(ESlateVisibility::HitTestInvisible);
            Slot(Canvas,Crosshair,{.5,.5},{0,0},{40,40},{.5,.5});
            Slot(Crosshair,Panel(Tree,TEXT("CrossLeft"),White),{0,0},{0,19},{14,2});
            Slot(Crosshair,Panel(Tree,TEXT("CrossRight"),White),{0,0},{26,19},{14,2});
            Slot(Crosshair,Panel(Tree,TEXT("CrossTop"),White),{0,0},{19,0},{2,14});
            Slot(Crosshair,Panel(Tree,TEXT("CrossBottom"),White),{0,0},{19,26},{2,14});
            Slot(Crosshair,Panel(Tree,TEXT("CrossDot"),Amber),{0,0},{19,19},{2,2});
            auto* Countdown=Label(Tree,TEXT("Countdown"),TEXT("NEXT WAVE IN  3"),23,Amber);
            Countdown->SetJustification(ETextJustify::Center);
            Slot(Canvas,Countdown,{.5,0},{0,150},{350,36},{.5,0});
            Slot(Canvas,Label(Tree,TEXT("Controls"),TEXT("MOUSE  AIM     LMB  FIRE     RMB  OPTICS"),17,White),{0,1},{30,-28},{600,35},{0,1});
            auto* Result=Tree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(),TEXT("ResultPanel"));
            auto* ResultSlot=Canvas->AddChildToCanvas(Result);
            ResultSlot->SetAnchors(FAnchors(0,0,1,1)); ResultSlot->SetOffsets(FMargin(0));
            ResultSlot->SetZOrder(10); Result->SetVisibility(ESlateVisibility::Collapsed);
            auto* Shade=Result->AddChildToCanvas(Panel(Tree,TEXT("ResultShade"),FLinearColor(.005f,.012f,.02f,.88f)));
            Shade->SetAnchors(FAnchors(0,0,1,1)); Shade->SetOffsets(FMargin(0));
            auto* ResultTitle=Label(Tree,TEXT("ResultTitle"),TEXT("COAST SECURED"),44,Amber);
            ResultTitle->SetJustification(ETextJustify::Center);
            Slot(Result,ResultTitle,{.5,.5},{0,-100},{650,70},{.5,.5});
            auto* ResultScore=Label(Tree,TEXT("ResultScore"),TEXT("KILLS  00  /  WAVE  0"),25,White);
            ResultScore->SetJustification(ETextJustify::Center);
            Slot(Result,ResultScore,{.5,.5},{0,-20},{450,45},{.5,.5});
            auto* Button=Tree->ConstructWidget<UButton>(UButton::StaticClass(),TEXT("RestartButton"));
            Button->SetBackgroundColor(Amber);
            auto* ButtonText=Label(Tree,TEXT("RestartText"),TEXT("REDEPLOY"),24,FLinearColor(.03f,.04f,.05f));
            ButtonText->SetJustification(ETextJustify::Center);
            Button->AddChild(ButtonText);
            Slot(Result,Button,{.5,.5},{0,66},{260,56},{.5,.5});
            auto* EventNode=Event(BP,TEXT("RefreshStatus"),0);
            auto* Score=Call(BP,TEXT("UpdateScore"),320,0);
            auto* Integrity=Call(BP,TEXT("UpdateIntegrity"),640,0);
            auto* End=Call(BP,TEXT("UpdateResult"),960,0);
            Exec(EventNode,Score); Exec(Score,Integrity); Exec(Integrity,End);
            Tree->ForEachWidget([BP](UWidget* Widget) { if (!BP->WidgetVariableNameToGuidMap.Contains(Widget->GetFName())) BP->WidgetVariableNameToGuidMap.Add(Widget->GetFName(),FGuid::NewGuid()); });
            Compile(BP);
        }
        auto* GM=LoadObject<UBlueprint>(nullptr,*(Root+TEXT("Blueprints/BP_DefenceGameMode.BP_DefenceGameMode")));
        if (!GM || !BP->GeneratedClass) return false;
        CastChecked<ABeachGameMode>(GM->GeneratedClass->GetDefaultObject())->StatusWidgetClass=BP->GeneratedClass;
        auto* Turret=LoadObject<UBlueprint>(nullptr,*(Root+TEXT("Blueprints/BP_Turret.BP_Turret")));
        auto* Projectile=LoadObject<UBlueprint>(nullptr,*(Root+TEXT("Blueprints/BP_Projectile.BP_Projectile")));
        if (Turret)
        {
            auto* CDO=CastChecked<ABeachTurret>(Turret->GeneratedClass->GetDefaultObject());
            bool AlreadyBuilt=false;
            for (UEdGraphNode* Node:Turret->UbergraphPages[0]->Nodes)
                if (Cast<UK2Node_EnhancedInputAction>(Node)) AlreadyBuilt=true;
            if (!AlreadyBuilt)
            {
                auto* Look=GraphNode<UK2Node_EnhancedInputAction>(Turret->UbergraphPages[0],0,950);
                Look->InputAction=CDO->LookAction; Look->AllocateDefaultPins();
                auto* Aim=Call(Turret,TEXT("AimInput"),400,950);
                Link(Look,TEXT("Triggered"),Aim,TEXT("execute"));
                Link(Look,TEXT("ActionValue"),Aim,TEXT("MouseDelta"));
                auto* Fire=GraphNode<UK2Node_EnhancedInputAction>(Turret->UbergraphPages[0],0,1250);
                Fire->InputAction=CDO->FireAction; Fire->AllocateDefaultPins();
                auto* Shot=Call(Turret,TEXT("FireInput"),400,1250);
                Link(Fire,TEXT("Triggered"),Shot,TEXT("execute"));
                Compile(Turret);
                CDO=CastChecked<ABeachTurret>(Turret->GeneratedClass->GetDefaultObject());
            }
            CDO->bUseBlueprintInput=true;
            CDO->FireSound=ImportSound(TEXT("S_TurretFire"));
            SaveAsset(Turret);
        }
        if (Projectile)
        {
            CastChecked<ABeachProjectile>(Projectile->GeneratedClass->GetDefaultObject())->HitSound=ImportSound(TEXT("S_Impact"));
            SaveAsset(Projectile);
        }
        return SaveAsset(GM);
    }
    UWidgetBlueprint* NewWidgetBP(UClass* Parent,const FString& Name)
    {
        const FString Path=Root+TEXT("Blueprints/")+Name;
        if (auto* Existing=LoadObject<UWidgetBlueprint>(nullptr,*(Path+TEXT(".")+Name))) return Existing;
        return FWidgetBlueprintOperationUtils::CreateWidgetBlueprint(CreatePackage(*Path),*Name,BPTYPE_Normal,Parent,UCanvasPanel::StaticClass(),TEXT("BeachIntro"),true);
    }
    void RegisterWidgetGuids(UWidgetBlueprint* BP)
    {
        BP->WidgetTree->ForEachWidget([BP](UWidget* Widget)
        {
            if (!BP->WidgetVariableNameToGuidMap.Contains(Widget->GetFName()))
                BP->WidgetVariableNameToGuidMap.Add(Widget->GetFName(),FGuid::NewGuid());
        });
    }
    UCanvasPanel* FullPanel(UWidgetTree* Tree,UCanvasPanel* Parent,const TCHAR* Name)
    {
        auto* Child=Tree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(),Name);
        auto* ChildSlot=Parent->AddChildToCanvas(Child);
        ChildSlot->SetAnchors(FAnchors(0,0,1,1));
        ChildSlot->SetOffsets(FMargin(0));
        Child->SetVisibility(ESlateVisibility::Collapsed);
        return Child;
    }
    UCanvasPanel* Card(UWidgetTree* Tree,UCanvasPanel* Parent,const TCHAR* Name,FVector2D Anchor,FVector2D Pos,FVector2D Size,FVector2D Align,FLinearColor Tint)
    {
        auto* Child=Tree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(),Name);
        Child->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
        Slot(Parent,Child,Anchor,Pos,Size,Align);
        const FString BackgroundName=FString(Name)+TEXT("_Background");
        Slot(Child,Panel(Tree,*BackgroundName,Tint),{0,0},{0,0},Size);
        return Child;
    }
    UTextBlock* TextAt(UWidgetTree* Tree,UCanvasPanel* Parent,const TCHAR* Name,const TCHAR* Text,float Size,FLinearColor Color,FVector2D Pos,FVector2D Area,bool Wrap=false)
    {
        auto* Result=Label(Tree,Name,Text,Size,Color);
        if (Wrap) { Result->SetAutoWrapText(true); Result->SetWrapTextAt(Area.X); }
        Slot(Parent,Result,{0,0},Pos,Area);
        return Result;
    }
    UButton* ButtonAt(UWidgetTree* Tree,UCanvasPanel* Parent,const TCHAR* Name,const TCHAR* Text,FVector2D Pos,FVector2D Size,FLinearColor Color,FLinearColor TextColor)
    {
        auto* Button=Tree->ConstructWidget<UButton>(UButton::StaticClass(),Name);
        FButtonStyle Style;
        Style.SetNormal(FSlateRoundedBoxBrush(Color,8.f));
        Style.SetHovered(FSlateRoundedBoxBrush(Color*1.16f,8.f));
        Style.SetPressed(FSlateRoundedBoxBrush(Color*.8f,8.f));
        Style.SetNormalPadding(FMargin(10,4));
        Style.SetPressedPadding(FMargin(10,5));
        Button->SetStyle(Style);
        auto* TextWidget=Label(Tree,*(FString(Name)+TEXT("_Label")),Text,30,TextColor);
        TextWidget->SetJustification(ETextJustify::Center);
        TextWidget->SetShadowOffset(FVector2D::ZeroVector);
        Button->AddChild(TextWidget);
        Slot(Parent,Button,{0,0},Pos,Size);
        return Button;
    }
    UTexture2D* ImportNoodlesIcon()
    {
        const FString Path=Root+TEXT("UI/T_Jajangmyeon");
        if (auto* Existing=LoadObject<UTexture2D>(nullptr,*(Path+TEXT(".T_Jajangmyeon")))) return Existing;
        auto* Factory=NewObject<UTextureFactory>();
        bool Cancelled=false;
        const FString Filename=FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("SourceArt/T_Jajangmyeon.png"));
        auto* Texture=Cast<UTexture2D>(Factory->ImportObject(UTexture2D::StaticClass(),CreatePackage(*Path),TEXT("T_Jajangmyeon"),RF_Public|RF_Standalone,Filename,nullptr,Cancelled));
        if (Texture)
        {
            Texture->CompressionSettings=TC_BC7;
            Texture->MipGenSettings=TMGS_NoMipmaps;
            Texture->LODGroup=TEXTUREGROUP_UI;
            Texture->NeverStream=true;
            Texture->PostEditChange();
            FAssetRegistryModule::AssetCreated(Texture);
            SaveAsset(Texture);
        }
        return Texture;
    }
    void RemoveWidgetByName(UWidgetBlueprint* BP,const TCHAR* Name)
    {
        if (auto* Widget=BP->WidgetTree->FindWidget(Name))
        {
            Widget->SetVisibility(ESlateVisibility::Collapsed);
        }
    }
    void SetWidgetPosition(UWidgetBlueprint* BP,const TCHAR* Name,FVector2D Position,FVector2D Size)
    {
        if (auto* Widget=BP->WidgetTree->FindWidget(Name))
            if (auto* Slot=Cast<UCanvasPanelSlot>(Widget->Slot))
            { Slot->SetPosition(Position); Slot->SetSize(Size); }
    }
    void SimplifyTravelUI(UWidgetBlueprint* BP,UWidgetBlueprint* HUD)
    {
        for (auto* Name : {TEXT("NameAccent"),TEXT("NameKicker"),TEXT("StoryAccent"),TEXT("StoryPage"),
                           TEXT("MenuAccent"),TEXT("MenuKicker"),TEXT("MenuFooter"),TEXT("SettingsHint")})
            RemoveWidgetByName(BP,Name);
        SetWidgetPosition(BP,TEXT("NameCard"),{95,0},{675,295});
        SetWidgetPosition(BP,TEXT("NameCard_Background"),{0,0},{675,295});
        SetWidgetPosition(BP,TEXT("NameTitle"),{42,29},{590,70});
        SetWidgetPosition(BP,TEXT("UsernameInput"),{42,111},{586,64});
        SetWidgetPosition(BP,TEXT("NameHint"),{42,178},{575,25});
        if (auto* Hint=Cast<UTextBlock>(BP->WidgetTree->FindWidget(TEXT("NameHint"))))
        { Hint->SetText(FText::GetEmpty()); Hint->SetFontSize(18); }
        SetWidgetPosition(BP,TEXT("SubmitNameButton"),{42,209},{220,60});
        SetWidgetPosition(BP,TEXT("StoryCard"),{0,-62},{1440,270});
        SetWidgetPosition(BP,TEXT("StoryCard_Background"),{0,0},{1440,270});
        SetWidgetPosition(BP,TEXT("StoryText"),{46,32},{1340,160});
        SetWidgetPosition(BP,TEXT("StoryButton"),{1160,191},{225,55});
        SetWidgetPosition(BP,TEXT("MenuCard"),{80,0},{745,575});
        SetWidgetPosition(BP,TEXT("MenuCard_Background"),{0,0},{745,575});
        SetWidgetPosition(BP,TEXT("NoodleIcon"),{38,18},{135,135});
        SetWidgetPosition(BP,TEXT("MenuTitle"),{42,159},{675,145});
        if (auto* Title=Cast<UTextBlock>(BP->WidgetTree->FindWidget(TEXT("MenuTitle")))) Title->SetFontSize(50);
        SetWidgetPosition(BP,TEXT("PlayButton"),{42,328},{655,77});
        SetWidgetPosition(BP,TEXT("SettingsButton"),{42,424},{315,67});
        SetWidgetPosition(BP,TEXT("ShopButton"),{380,424},{317,67});
        SetWidgetPosition(BP,TEXT("SettingsCard"),{80,0},{650,300});
        SetWidgetPosition(BP,TEXT("SettingsCard_Background"),{0,0},{650,300});
        SetWidgetPosition(BP,TEXT("SettingsClose"),{40,227},{200,56});
        RegisterWidgetGuids(BP);
        Compile(BP);

        for (auto* Name : {TEXT("Brand"),TEXT("Accent"),TEXT("RadarLabel")}) RemoveWidgetByName(HUD,Name);
        SetWidgetPosition(HUD,TEXT("ScorePanel"),{24,24},{395,95});
        SetWidgetPosition(HUD,TEXT("Score"),{38,37},{365,38});
        SetWidgetPosition(HUD,TEXT("Hostiles"),{38,77},{365,24});
        for (const TCHAR* Name : {TEXT("HealthPanel"),TEXT("HealthLabel"),TEXT("Health")})
        {
            if (auto* W=HUD->WidgetTree->FindWidget(Name))
            {
                if (auto* S=Cast<UCanvasPanelSlot>(W->Slot))
                {
                    const float Initial=Name==FString(TEXT("HealthPanel"))?345.f:Name==FString(TEXT("HealthLabel"))?355.f:397.f;
                    const FVector2D P=S->GetPosition();
                    S->SetPosition(FVector2D(P.X,Initial));
                }
            }
        }
        RegisterWidgetGuids(HUD);
        Compile(HUD);
    }
    bool InspectTravelScene()
    {
        UWorld* World=UEditorLoadingAndSavingUtils::LoadMap(TEXT("/Game/BeachDefense/Maps/BeachLevel"));
        if (!World) return false;
        for (TActorIterator<AActor> It(World);It;++It)
        {
            AActor* A=*It;
            FVector Origin,Extent;
            A->GetActorBounds(false,Origin,Extent);
            FString Meshes;
            TArray<UStaticMeshComponent*> Parts;
            A->GetComponents(Parts);
            for (auto* Part:Parts)
                if (auto* Mesh=Part->GetStaticMesh().Get())
                    Meshes+=FString::Printf(TEXT("%s(scale:%s;collision:%d) "),*Mesh->GetPathName(),*Part->GetComponentScale().ToString(),static_cast<int32>(Part->GetCollisionEnabled()));
            const bool Huge=Extent.GetMax()>1100 || A->GetActorScale3D().GetAbsMax()>5;
            if (Huge)
                UE_LOG(LogTemp,Display,TEXT("TRAVEL_ACTOR %s type=%s loc=%s scale=%s center=%s extent=%s meshes=%s"),*A->GetActorLabel(),*A->GetClass()->GetName(),*A->GetActorLocation().ToString(),*A->GetActorScale3D().ToString(),*Origin.ToString(),*Extent.ToString(),*Meshes);
        }
        for (FVector P : {FVector(300,-2500,0),FVector(-50,-30,0),FVector(-3050,2250,0)})
        {
            FHitResult Hit;
            if (World->LineTraceSingleByChannel(Hit,P+FVector(0,0,6000),P-FVector(0,0,2000),ECC_Visibility))
                UE_LOG(LogTemp,Display,TEXT("TRAVEL_TRACE %s hit=%s comp=%s impact=%s"),*P.ToString(),*GetNameSafe(Hit.GetActor()),*GetNameSafe(Hit.GetComponent()),*Hit.ImpactPoint.ToString());
        }
        return true;
    }
    bool RepairTravelScene()
    {
        UWorld* World=UEditorLoadingAndSavingUtils::LoadMap(TEXT("/Game/BeachDefense/Maps/BeachLevel"));
        if (!World) return false;
        APlayerStart* Start=nullptr;
        for (TActorIterator<APlayerStart> It(World);It;++It)
        {
            UE_LOG(LogTemp,Display,TEXT("TRAVEL_START_FOUND %s location=%s scale=%s yaw=%.2f"),*It->GetActorLabel(),*It->GetActorLocation().ToString(),*It->GetActorScale3D().ToString(),It->GetActorRotation().Yaw);
            if (It->GetActorLabel()==TEXT("Turret Start") || It->ActorHasTag(TEXT("BeachCombatStart"))) Start=*It;
        }
        if (!Start) Start=World->SpawnActor<APlayerStart>(FVector(2500,-2500,1383.526),FRotator(0,180,0));
        Start->Modify();
        Start->SetActorLabel(TEXT("Turret Start"));
        Start->Tags.AddUnique(TEXT("BeachCombatStart"));
        Start->SetActorScale3D(FVector::OneVector);
        Start->SetActorLocationAndRotation(FVector(2500,-2500,1383.526),FRotator(0,180,0),false,nullptr,ETeleportType::TeleportPhysics);

        int32 Hidden=0;
        for (TActorIterator<AActor> It(World);It;++It)
        {
            AActor* Actor=*It;
            TArray<UStaticMeshComponent*> Statics;
            TArray<USkeletalMeshComponent*> Skins;
            Actor->GetComponents(Statics);
            Actor->GetComponents(Skins);
            bool HasBalloon=Actor->GetName().StartsWith(TEXT("Sketchfab_Scene")) || Actor->GetActorLabel()==TEXT("Plane007_Material__4_0");
            for (auto* Part:Statics)
                if (UStaticMesh* Mesh=Part->GetStaticMesh())
                    if (Mesh->GetPathName().StartsWith(TEXT("/Game/balloon/")) || Mesh->GetPathName().Contains(TEXT("dirigible_-_my_3ds_max_lesson")))
                    {
                        Part->Modify(); Part->SetVisibility(false,true); Part->SetCollisionEnabled(ECollisionEnabled::NoCollision); HasBalloon=true;
                    }
            for (auto* Part:Skins)
                if (USkeletalMesh* Mesh=Part->GetSkeletalMeshAsset())
                    if (Mesh->GetPathName().StartsWith(TEXT("/Game/balloon/")) || Mesh->GetPathName().Contains(TEXT("dirigible_-_my_3ds_max_lesson")))
                    {
                        Part->Modify(); Part->SetVisibility(false,true); Part->SetCollisionEnabled(ECollisionEnabled::NoCollision); HasBalloon=true;
                    }
            if (HasBalloon)
            {
                Actor->Modify();
                Actor->SetActorHiddenInGame(true);
                Actor->SetActorEnableCollision(false);
                TArray<UPrimitiveComponent*> PreviewComponents; Actor->GetComponents(PreviewComponents);
                for (auto* Component:PreviewComponents) { Component->Modify(); Component->SetVisibility(false,true); Component->SetCollisionEnabled(ECollisionEnabled::NoCollision); }
                UE_LOG(LogTemp,Display,TEXT("TRAVEL_PREVIEW_HIDDEN %s location=%s scale=%s"),*Actor->GetActorLabel(),*Actor->GetActorLocation().ToString(),*Actor->GetActorScale3D().ToString());
                ++Hidden;
            }
        }
        UE_LOG(LogTemp,Display,TEXT("TRAVEL_PREVIEW_COUNT %d"),Hidden);
        return UEditorLoadingAndSavingUtils::SaveMap(World,Root+TEXT("Maps/BeachLevel"));
    }
    bool BuildTravelUI()
    {
        auto* BalloonBP=Blueprint(ABeachBalloon::StaticClass(),TEXT("BP_Balloon"));
        Compile(BalloonBP);
        auto* DirectorBP=Blueprint(ABeachIntroDirector::StaticClass(),TEXT("BP_IntroDirector"));
        bool bHasCinematic=false;
        for (UEdGraphNode* Node:DirectorBP->UbergraphPages[0]->Nodes)
            if (auto* Existing=Cast<UK2Node_Event>(Node))
                if (Existing->EventReference.GetMemberName()==TEXT("CinematicTick")) bHasCinematic=true;
        if (!bHasCinematic)
        {
            auto* Tick=Event(DirectorBP,TEXT("CinematicTick"),0);
            auto* Advance=Call(DirectorBP,TEXT("AdvanceSequence"),400,0);
            Exec(Tick,Advance);
            Link(Tick,TEXT("DeltaSeconds"),Advance,TEXT("DeltaSeconds"));
        }
        Compile(DirectorBP);

        auto* Icon=ImportNoodlesIcon();
        auto* IntroBP=NewWidgetBP(UBeachIntroWidget::StaticClass(),TEXT("WBP_Intro"));
        if (!IntroBP) return false;
        UWidgetTree* Tree=IntroBP->WidgetTree;
        auto* RootCanvas=CastChecked<UCanvasPanel>(Tree->RootWidget);
        RootCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
        const FLinearColor Ink(.012f,.022f,.025f,.91f);
        const FLinearColor Light(.96f,.95f,.88f,1);
        const FLinearColor Gold(1,.63f,.20f,1);
        const FLinearColor Teal(.09f,.28f,.27f,1);
        const FLinearColor Slate(.12f,.15f,.17f,1);
        if (!Tree->FindWidget(TEXT("ScenicPanel")))
        {
            auto* Scenic=FullPanel(Tree,RootCanvas,TEXT("ScenicPanel"));
            auto* TopBar=Scenic->AddChildToCanvas(Panel(Tree,TEXT("CinemaTop"),FLinearColor::Black));
            TopBar->SetAnchors(FAnchors(0,0,1,0)); TopBar->SetOffsets(FMargin(0,0,0,105));
            auto* BottomBar=Scenic->AddChildToCanvas(Panel(Tree,TEXT("CinemaBottom"),FLinearColor::Black));
            BottomBar->SetAnchors(FAnchors(0,1,1,1)); BottomBar->SetAlignment(FVector2D(0,1)); BottomBar->SetOffsets(FMargin(0,0,0,120));
            Slot(Scenic,Label(Tree,TEXT("ScenicCaption"),TEXT("01　洗然亭 · 湖畔古亭"),29,Light),{0,1},{74,-60},{680,45},{0,.5});
            auto* Skip=Label(Tree,TEXT("SkipLabel"),TEXT("SPACE　跳过序章"),23,FLinearColor(.8f,.8f,.76f,1));
            Skip->SetJustification(ETextJustify::Right);
            Slot(Scenic,Skip,{1,1},{-70,-55},{350,40},{1,.5});

            auto* NamePanel=FullPanel(Tree,RootCanvas,TEXT("NamePanel"));
            auto* NameCard=Card(Tree,NamePanel,TEXT("NameCard"),{0,.5},{95,0},{675,385},{0,.5},Ink);
            Slot(NameCard,Panel(Tree,TEXT("NameAccent"),Gold),{0,0},{0,0},{6,385});
            TextAt(Tree,NameCard,TEXT("NameKicker"),TEXT("旅程即将开始"),26,Gold,{42,31},{570,43});
            TextAt(Tree,NameCard,TEXT("NameTitle"),TEXT("你叫什么名字？"),47,Light,{42,75},{590,64});
            TextAt(Tree,NameCard,TEXT("NameHint"),TEXT("请输入用户名，旅馆师傅正在等你。"),25,Light,{43,146},{575,44});
            auto* Input=Tree->ConstructWidget<UEditableTextBox>(UEditableTextBox::StaticClass(),TEXT("UsernameInput"));
            Input->SetHintText(FText::FromString(TEXT("用户名 / Username")));
            FEditableTextBoxStyle InputStyle;
            InputStyle.SetFont(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"),28));
            InputStyle.SetForegroundColor(FSlateColor(Light));
            InputStyle.SetBackgroundImageNormal(FSlateRoundedBoxBrush(FLinearColor(.07f,.12f,.13f,1),6.f));
            InputStyle.SetBackgroundImageHovered(FSlateRoundedBoxBrush(FLinearColor(.09f,.16f,.17f,1),6.f));
            InputStyle.SetBackgroundImageFocused(FSlateRoundedBoxBrush(FLinearColor(.10f,.20f,.19f,1),6.f));
            Input->SetWidgetStyle(InputStyle);
            Slot(NameCard,Input,{0,0},{42,206},{586,64});
            ButtonAt(Tree,NameCard,TEXT("SubmitNameButton"),TEXT("继续"),{42,297},{220,65},Gold,Ink);

            auto* StoryPanel=FullPanel(Tree,RootCanvas,TEXT("StoryPanel"));
            auto* StoryCard=Card(Tree,StoryPanel,TEXT("StoryCard"),{.5,1},{0,-62},{1440,300},{.5,1},Ink);
            Slot(StoryCard,Panel(Tree,TEXT("StoryAccent"),Gold),{0,0},{0,0},{6,300});
            TextAt(Tree,StoryCard,TEXT("StoryPage"),TEXT("前情提要　01 / 04"),25,Gold,{46,25},{1200,42});
            auto* StoryText=TextAt(Tree,StoryCard,TEXT("StoryText"),TEXT(""),32,Light,{46,78},{1340,150},true);
            StoryText->SetLineHeightPercentage(1.18f);
            ButtonAt(Tree,StoryCard,TEXT("StoryButton"),TEXT("继续  ›"),{1160,226},{225,55},Gold,Ink);

            auto* MenuPanel=FullPanel(Tree,RootCanvas,TEXT("MenuPanel"));
            auto* MenuCard=Card(Tree,MenuPanel,TEXT("MenuCard"),{0,.5},{80,0},{745,700},{0,.5},FLinearColor(.012f,.022f,.025f,.82f));
            Slot(MenuCard,Panel(Tree,TEXT("MenuAccent"),Gold),{0,0},{0,0},{6,700});
            auto* IconWidget=Tree->ConstructWidget<UImage>(UImage::StaticClass(),TEXT("NoodleIcon"));
            if (Icon) IconWidget->SetBrushFromTexture(Icon,true);
            IconWidget->SetVisibility(ESlateVisibility::HitTestInvisible);
            Slot(MenuCard,IconWidget,{0,0},{36,18},{172,172});
            TextAt(Tree,MenuCard,TEXT("MenuKicker"),TEXT("JAJANGMYEON　/　海岛夺面行动"),24,Gold,{215,58},{500,44});
            auto* Title=TextAt(Tree,MenuCard,TEXT("MenuTitle"),TEXT("旅客获得炸酱面的尝试！"),54,Light,{42,196},{670,162},true);
            Title->SetLineHeightPercentage(1.0f);
            ButtonAt(Tree,MenuCard,TEXT("PlayButton"),TEXT("游戏　›"),{42,392},{655,83},Gold,Ink);
            ButtonAt(Tree,MenuCard,TEXT("SettingsButton"),TEXT("设置"),{42,493},{315,71},Teal,Light);
            ButtonAt(Tree,MenuCard,TEXT("ShopButton"),TEXT("商店"),{380,493},{317,71},Slate,Light);
            TextAt(Tree,MenuCard,TEXT("MenuFooter"),TEXT("韩国・海岛防御　　单人战役"),23,FLinearColor(.72f,.78f,.73f,1),{43,635},{620,39});

            auto* SettingsPanel=FullPanel(Tree,RootCanvas,TEXT("SettingsPanel"));
            auto* SettingsCard=Card(Tree,SettingsPanel,TEXT("SettingsCard"),{0,.5},{80,0},{650,365},{0,.5},Ink);
            TextAt(Tree,SettingsCard,TEXT("SettingsTitle"),TEXT("设置"),43,Light,{40,25},{560,57});
            TextAt(Tree,SettingsCard,TEXT("SensitivityLabel"),TEXT("鼠标灵敏度"),28,Light,{40,111},{420,40});
            TextAt(Tree,SettingsCard,TEXT("SensitivityValue"),TEXT("0.55"),28,Gold,{490,111},{110,40});
            auto* Slider=Tree->ConstructWidget<USlider>(USlider::StaticClass(),TEXT("SensitivitySlider"));
            Slider->SetValue(.36f);
            Slider->SetStepSize(.02f);
            Slider->SetSliderBarColor(Teal);
            Slider->SetSliderHandleColor(Gold);
            Slot(SettingsCard,Slider,{0,0},{40,162},{570,58});
            TextAt(Tree,SettingsCard,TEXT("SettingsHint"),TEXT("鼠标向上抬高视角，向下压低视角。"),24,Light,{40,224},{575,40});
            ButtonAt(Tree,SettingsCard,TEXT("SettingsClose"),TEXT("返回"),{40,288},{200,56},Gold,Ink);
            auto* ShopPanel=FullPanel(Tree,RootCanvas,TEXT("ShopPanel"));
            auto* ShopCard=Card(Tree,ShopPanel,TEXT("ShopCard"),{0,.5},{80,0},{650,285},{0,.5},Ink);
            TextAt(Tree,ShopCard,TEXT("ShopTitle"),TEXT("商店"),43,Light,{40,28},{560,61});
            TextAt(Tree,ShopCard,TEXT("ShopText"),TEXT("补给商店尚未开放。先去夺回你的炸酱面吧！"),27,Light,{40,106},{565,85},true);
            ButtonAt(Tree,ShopCard,TEXT("ShopClose"),TEXT("返回"),{40,200},{200,56},Gold,Ink);

            auto* LandingPanel=FullPanel(Tree,RootCanvas,TEXT("LandingPanel"));
            auto* LandingCard=Card(Tree,LandingPanel,TEXT("LandingCard"),{.5,1},{0,-72},{650,72},{.5,1},FLinearColor(.01f,.02f,.024f,.8f));
            auto* LandingText=TextAt(Tree,LandingCard,TEXT("LandingText"),TEXT("正在降落至防守阵地"),28,Light,{24,14},{602,44});
            LandingText->SetJustification(ETextJustify::Center);

            auto* Refresh=Event(IntroBP,TEXT("RefreshIntro"),0);
            auto* Present=Call(IntroBP,TEXT("UpdatePresentation"),400,0);
            Exec(Refresh,Present);
        }
        RegisterWidgetGuids(IntroBP);
        Compile(IntroBP);

        auto* Director=CastChecked<ABeachIntroDirector>(DirectorBP->GeneratedClass->GetDefaultObject());
        Director->BalloonClass=BalloonBP->GeneratedClass;
        Director->IntroWidgetClass=IntroBP->GeneratedClass;
        SaveAsset(DirectorBP);

        auto* RadarBP=NewWidgetBP(UBeachRadarWidget::StaticClass(),TEXT("WBP_Radar"));
        if (!RadarBP) return false;
        RegisterWidgetGuids(RadarBP);
        Compile(RadarBP);
        auto* HUD=LoadObject<UWidgetBlueprint>(nullptr,*(Root+TEXT("Blueprints/WBP_MainUI.WBP_MainUI")));
        if (!HUD) return false;
        if (!HUD->WidgetTree->FindWidget(TEXT("Radar")))
        {
            auto* HUDCanvas=CastChecked<UCanvasPanel>(HUD->WidgetTree->RootWidget);
            auto* Radar=HUD->WidgetTree->ConstructWidget<UBeachRadarWidget>(TSubclassOf<UBeachRadarWidget>(RadarBP->GeneratedClass.Get()),TEXT("Radar"));
            Slot(HUDCanvas,Radar,{1,0},{-24,24},{305,305},{1,0});
            Slot(HUDCanvas,Label(HUD->WidgetTree,TEXT("RadarLabel"),TEXT("RADAR   /   39 m"),18,Light),{1,0},{-44,332},{263,28},{1,0});
            for (const TCHAR* Name : {TEXT("HealthPanel"),TEXT("HealthLabel"),TEXT("Health")})
            {
                if (auto* W=HUD->WidgetTree->FindWidget(Name))
                    if (auto* S=Cast<UCanvasPanelSlot>(W->Slot)) S->SetPosition(S->GetPosition()+FVector2D(0,345));
            }
            RegisterWidgetGuids(HUD);
            Compile(HUD);
        }
        SimplifyTravelUI(IntroBP,HUD);
        CastChecked<ABeachIntroDirector>(DirectorBP->GeneratedClass->GetDefaultObject())->IntroWidgetClass=IntroBP->GeneratedClass;
        SaveAsset(DirectorBP);
        auto* GM=LoadObject<UBlueprint>(nullptr,*(Root+TEXT("Blueprints/BP_DefenceGameMode.BP_DefenceGameMode")));
        if (!GM) return false;
        auto* GMCDO=CastChecked<ABeachGameMode>(GM->GeneratedClass->GetDefaultObject());
        GMCDO->IntroDirectorClass=DirectorBP->GeneratedClass;
        GMCDO->StatusWidgetClass=HUD->GeneratedClass;
        SaveAsset(GM);
        auto* Turret=LoadObject<UBlueprint>(nullptr,*(Root+TEXT("Blueprints/BP_Turret.BP_Turret")));
        if (Turret)
        {
            SaveAsset(Turret);
        }
        return true;
    }
    UTexture2D* ImportCampaignIcon(const TCHAR* Name)
    {
        const FString Path=Root+TEXT("UI/")+Name;
        if (auto* Existing=LoadObject<UTexture2D>(nullptr,*(Path+TEXT(".")+Name))) return Existing;
        auto* Factory=NewObject<UTextureFactory>();
        bool Cancelled=false;
        const FString Filename=FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("SourceArt")/(FString(Name)+TEXT(".png")));
        auto* Texture=Cast<UTexture2D>(Factory->ImportObject(UTexture2D::StaticClass(),CreatePackage(*Path),Name,RF_Public|RF_Standalone,Filename,nullptr,Cancelled));
        if (Texture)
        {
            Texture->CompressionSettings=TC_BC7;
            Texture->MipGenSettings=TMGS_NoMipmaps;
            Texture->LODGroup=TEXTUREGROUP_UI;
            Texture->NeverStream=true;
            Texture->PostEditChange();
            FAssetRegistryModule::AssetCreated(Texture);
            SaveAsset(Texture);
        }
        return Texture;
    }
    UImage* IconAt(UWidgetTree* Tree,UCanvasPanel* Parent,const TCHAR* Name,UTexture2D* Texture,FVector2D At,FVector2D Size)
    {
        auto* Image=Tree->ConstructWidget<UImage>(UImage::StaticClass(),Name);
        if (Texture) Image->SetBrushFromTexture(Texture,true);
        Image->SetVisibility(ESlateVisibility::HitTestInvisible);
        Slot(Parent,Image,{0,0},At,Size);
        return Image;
    }
    UMaterial* CampaignSkin()
    {
        if (auto* Existing=LoadObject<UMaterial>(nullptr,TEXT("/Game/BeachDefense/Materials/M_TravellerSkin.M_TravellerSkin"))) return Existing;
        auto* M=Material(TEXT("M_TravellerSkin"),FLinearColor(.21f,.29f,.13f),0,.82f,false);
        auto* Normal=Cast<UMaterialExpressionTextureSample>(UMaterialEditingLibrary::CreateMaterialExpression(M,UMaterialExpressionTextureSample::StaticClass(),-550,350));
        if (Normal)
        {
            Normal->Texture=LoadObject<UTexture2D>(nullptr,TEXT("/Game/QuantumCharacter/Textures/Shirt_RolledUp/T_Shirt_RolledUp_Normal.T_Shirt_RolledUp_Normal"));
            Normal->SamplerType=SAMPLERTYPE_Normal;
            if (Normal->Texture) UMaterialEditingLibrary::ConnectMaterialProperty(Normal,TEXT("RGB"),MP_Normal);
        }
        UMaterialEditingLibrary::RecompileMaterial(M);
        SaveAsset(M);
        return M;
    }
    bool BuildCampaignUI()
    {
        const FString BPPath=Root+TEXT("Blueprints/");
        auto* EnemyParent=LoadObject<UBlueprint>(nullptr,*(BPPath+TEXT("BP_Enemy.BP_Enemy")));
        auto* GM=LoadObject<UBlueprint>(nullptr,*(BPPath+TEXT("BP_DefenceGameMode.BP_DefenceGameMode")));
        auto* Intro=LoadObject<UWidgetBlueprint>(nullptr,*(BPPath+TEXT("WBP_Intro.WBP_Intro")));
        auto* HUD=LoadObject<UWidgetBlueprint>(nullptr,*(BPPath+TEXT("WBP_MainUI.WBP_MainUI")));
        if(!EnemyParent || !GM || !Intro || !HUD) return false;
        const FLinearColor Ink(.014f,.024f,.026f,.94f), Light(.94f,.94f,.88f,1), Gold(1,.63f,.20f,1), Teal(.09f,.29f,.27f,1), Slate(.13f,.17f,.18f,1), Plain(.03f,.055f,.057f,.9f);
        const TCHAR* EnemyNames[]={TEXT("BP_EnemySoldier"),TEXT("BP_EnemyRunner"),TEXT("BP_EnemyAnt"),TEXT("BP_EnemySpider"),TEXT("BP_EnemyDragonfly")};
        TMap<EBeachEnemyKind,TSubclassOf<ABeachEnemy>> Classes;
        for (int32 I=0;I<5;++I)
        {
            auto* BP=Blueprint(EnemyParent->GeneratedClass,EnemyNames[I]);
            Compile(BP);
            auto* ClassDefault=CastChecked<ABeachEnemy>(BP->GeneratedClass->GetDefaultObject());
            ClassDefault->Kind=static_cast<EBeachEnemyKind>(I);
            SaveAsset(BP);
            Classes.Add(static_cast<EBeachEnemyKind>(I),BP->GeneratedClass.Get());
        }
        CampaignSkin();
        TArray<UTexture2D*> ItemIcons,EnemyIcons;
        const TUniquePtr<FBeachShopConfig> ShopCatalog=FBeachShopConfig::CreateDefaultConfig();
        for (int32 I=0;I<4;++I) ItemIcons.Add(ImportCampaignIcon(*ShopCatalog->GetProducts()[I].IconName));
        const TArray<TUniquePtr<FBeachEnemyConfig>> EnemyConfigs=FBeachEnemyConfig::CreateDefaultConfigs();
        for (int32 I=0;I<5;++I) EnemyIcons.Add(ImportCampaignIcon(*EnemyConfigs[I]->IconName));
        auto* SkinIcon=ImportCampaignIcon(TEXT("T_SkinCloth"));
        auto* Pause=NewWidgetBP(UBeachPauseWidget::StaticClass(),TEXT("WBP_Pause"));
        if (!Pause) return false;
        if (!Pause->WidgetTree->FindWidget(TEXT("PauseCard")))
        {
            UWidgetTree* Tree=Pause->WidgetTree;
            auto* Canvas=CastChecked<UCanvasPanel>(Tree->RootWidget);
            auto* Shade=Canvas->AddChildToCanvas(Panel(Tree,TEXT("PauseShade"),FLinearColor(0,0,0,.63f)));
            Shade->SetAnchors(FAnchors(0,0,1,1)); Shade->SetOffsets(FMargin(0));
            auto* CardPanel=Card(Tree,Canvas,TEXT("PauseCard"),{.5,.5},{0,0},{490,300},{.5,.5},Ink);
            auto* Title=TextAt(Tree,CardPanel,TEXT("PauseTitle"),TEXT("游戏暂停"),38,Light,{30,25},{430,56});
            Title->SetJustification(ETextJustify::Center);
            ButtonAt(Tree,CardPanel,TEXT("ResumeButton"),TEXT("返回"),{40,105},{410,70},Gold,Ink);
            ButtonAt(Tree,CardPanel,TEXT("ExitButton"),TEXT("退出"),{40,193},{410,65},Slate,Light);
            RegisterWidgetGuids(Pause); Compile(Pause);
        }

        UWidgetTree* Tree=Intro->WidgetTree;
        auto* RootCanvas=CastChecked<UCanvasPanel>(Tree->RootWidget);
        if (!Tree->FindWidget(TEXT("BestiaryPanel")))
        {
            auto* MenuCard=CastChecked<UCanvasPanel>(Tree->FindWidget(TEXT("MenuCard")));
            SetWidgetPosition(Intro,TEXT("SettingsButton"),{42,424},{205,67});
            SetWidgetPosition(Intro,TEXT("ShopButton"),{267,424},{205,67});
            ButtonAt(Tree,MenuCard,TEXT("BestiaryButton"),TEXT("图鉴"),{492,424},{205,67},Slate,Light);

            auto* BestiaryPanel=FullPanel(Tree,RootCanvas,TEXT("BestiaryPanel"));
            auto* BestiaryCard=Card(Tree,BestiaryPanel,TEXT("BestiaryCard"),{.5,.5},{0,0},{1430,820},{.5,.5},Ink);
            TextAt(Tree,BestiaryCard,TEXT("BestiaryTitle"),TEXT("图鉴"),42,Light,{38,20},{450,58});
            TextAt(Tree,BestiaryCard,TEXT("BestiaryCount"),TEXT("0 / 5"),28,Gold,{250,29},{210,44});
            ButtonAt(Tree,BestiaryCard,TEXT("BestiaryClose"),TEXT("返回"),{1190,18},{200,58},Slate,Light);
            for (int32 I=0;I<5;++I)
            {
                const float Y=94+I*139;
                const FString Suffix=FString::FromInt(I);
                Slot(BestiaryCard,Panel(Tree,*(TEXT("EnemyBG")+Suffix),Plain),{0,0},{35,Y},{1360,128});
                IconAt(Tree,BestiaryCard,*(TEXT("EnemyIcon")+Suffix),EnemyIcons[I],{50,Y+8},{112,112});
                TextAt(Tree,BestiaryCard,*(TEXT("EnemyName")+Suffix),TEXT("？？？"),30,Light,{182,Y+8},{520,42});
                TextAt(Tree,BestiaryCard,*(TEXT("EnemyStats")+Suffix),TEXT("生命 ？？　速度 ？？　金币 ？？"),24,Gold,{185,Y+49},{1100,34});
                TextAt(Tree,BestiaryCard,*(TEXT("EnemyDesc")+Suffix),TEXT("首次击败后解锁"),23,Light,{185,Y+88},{1120,32});
            }

            auto* ShopPanel=CastChecked<UCanvasPanel>(Tree->FindWidget(TEXT("ShopPanel")));
            if (auto* Old=Tree->FindWidget(TEXT("ShopCard"))) Old->SetVisibility(ESlateVisibility::Collapsed);
            auto* Shop=Card(Tree,ShopPanel,TEXT("CampaignShopCard"),{.5,.5},{0,0},{1510,855},{.5,.5},Ink);
            TextAt(Tree,Shop,TEXT("CampaignShopTitle"),TEXT("商店"),42,Light,{35,23},{330,59});
            TextAt(Tree,Shop,TEXT("ShopBalance"),TEXT("金币 0　炸酱面 0"),30,Gold,{215,30},{850,45});
            if (auto* Close=Tree->FindWidget(TEXT("ShopClose")))
            {
                Close->RemoveFromParent(); Slot(Shop,Close,{0,0},{1260,25},{210,62});
            }
            const TCHAR* Buttons[]={TEXT("BuyWine"),TEXT("BuySpicy"),TEXT("BuyFire"),TEXT("BuyBirds")};
            for (int32 I=0;I<4;++I)
            {
                const auto& Spec=ShopCatalog->GetProducts()[I];
                const float X=35+(I%2)*730, Y=105+(I/2)*245;
                const FString Suffix=FString::FromInt(I);
                Slot(Shop,Panel(Tree,*(TEXT("ItemBG")+Suffix),Plain),{0,0},{X,Y},{710,228});
                IconAt(Tree,Shop,*(TEXT("ShopIcon")+Suffix),ItemIcons[I],{X+12,Y+25},{153,153});
                TextAt(Tree,Shop,*(TEXT("ItemTitle")+Suffix),*Spec.Name,32,Light,{X+175,Y+12},{510,45});
                TextAt(Tree,Shop,*(TEXT("ItemText")+Suffix),*Spec.Description,23,Light,{X+175,Y+55},{510,80},true);
                TextAt(Tree,Shop,*(TEXT("ItemOwned")+Suffix),*FString::Printf(TEXT("%d 金币　持有 0"),static_cast<int32>(Spec.Costs[0].Count)),24,Gold,{X+175,Y+171},{325,40});
                ButtonAt(Tree,Shop,Buttons[I],TEXT("购买"),{X+500,Y+158},{184,55},Teal,Light);
            }
            Slot(Shop,Panel(Tree,TEXT("SkinBG"),Plain),{0,0},{35,597},{1440,151});
            IconAt(Tree,Shop,TEXT("ShopSkinIcon"),SkinIcon,{52,609},{128,128});
            TextAt(Tree,Shop,TEXT("SkinName"),TEXT("绿色旅行夹克"),31,Light,{201,608},{640,45});
            TextAt(Tree,Shop,TEXT("SkinOwned"),TEXT("兑换需要 1 份炸酱面"),25,Gold,{201,665},{850,40});
            ButtonAt(Tree,Shop,TEXT("BuySkin"),TEXT("兑换"),{1249,640},{203,60},Teal,Light);
            TextAt(Tree,Shop,TEXT("ShopMessage"),TEXT(""),26,Gold,{38,775},{1425,48});

            auto* EndingPanel=FullPanel(Tree,RootCanvas,TEXT("EndingPanel"));
            auto* EndingCard=Card(Tree,EndingPanel,TEXT("EndingCard"),{.5,1},{0,-40},{1000,220},{.5,1},Ink);
            auto* EndingText=TextAt(Tree,EndingCard,TEXT("EndingText"),TEXT("虽然有点冷了……但依旧很好吃！"),35,Light,{24,27},{950,70});
            EndingText->SetJustification(ETextJustify::Center);
            auto* Reward=TextAt(Tree,EndingCard,TEXT("EndingReward"),TEXT("获得炸酱面 ×1"),25,Gold,{25,88},{950,40});
            Reward->SetJustification(ETextJustify::Center);
            ButtonAt(Tree,EndingCard,TEXT("EndingReturn"),TEXT("返回主菜单"),{365,143},{270,58},Gold,Ink);
            RegisterWidgetGuids(Intro); Compile(Intro);
        }

        UWidgetTree* HUDTree=HUD->WidgetTree;
        auto* HUDCanvas=CastChecked<UCanvasPanel>(HUDTree->RootWidget);
        if (!HUDTree->FindWidget(TEXT("SuppliesPanel")))
        {
            SetWidgetPosition(HUD,TEXT("ScorePanel"),{24,24},{450,134});
            SetWidgetPosition(HUD,TEXT("Score"),{38,37},{430,38});
            SetWidgetPosition(HUD,TEXT("Hostiles"),{38,77},{410,24});
            Slot(HUDCanvas,Label(HUDTree,TEXT("GoldLabel"),TEXT("金币 0"),22,Gold),{0,0},{38,109},{405,35});
            auto* Supplies=Card(HUDTree,HUDCanvas,TEXT("SuppliesPanel"),{.5,1},{0,-24},{532,112},{.5,1},FLinearColor(.014f,.025f,.026f,.85f));

            for(int32 I=0;I<4;++I)
            {
                const float X=I*132+5;
                const FString Suffix=FString::FromInt(I);
                Slot(Supplies,Panel(HUDTree,*(TEXT("SupplyBG")+Suffix),Plain),{0,0},{X,6},{122,100});
                IconAt(HUDTree,Supplies,*(TEXT("SupplyIcon")+Suffix),ItemIcons[I],{X+25,10},{70,70});
                TextAt(HUDTree,Supplies,*(TEXT("SupplyKey")+Suffix),*FString::FromInt(I+1),20,Light,{X+8,9},{28,31});
                auto* Count=TextAt(HUDTree,Supplies,*(TEXT("SupplyCount")+Suffix),TEXT("0"),22,Gold,{X+80,72},{38,30});
                Count->SetJustification(ETextJustify::Right);
            }
            auto* Buffs=Label(HUDTree,TEXT("CombatStatus"),TEXT(""),24,Light); Buffs->SetJustification(ETextJustify::Center);
            Slot(HUDCanvas,Buffs,{.5,1},{0,-150},{950,44},{.5,1});
            auto* Result=Cast<UCanvasPanel>(HUDTree->FindWidget(TEXT("ResultPanel")));
            if (Result)
            {
                auto* Button=ButtonAt(HUDTree,Result,TEXT("ResultMenuButton"),TEXT("返回主菜单"),{0,0},{260,56},Slate,Light);
                if (auto* S=Cast<UCanvasPanelSlot>(Button->Slot))
                { S->SetAnchors(FAnchors(.5,.5)); S->SetAlignment(FVector2D(.5,.5)); S->SetPosition(FVector2D(0,145)); }
            }
            RegisterWidgetGuids(HUD); Compile(HUD);
        }

        auto* CDO=CastChecked<ABeachGameMode>(GM->GeneratedClass->GetDefaultObject());
        CDO->EnemyVariants=Classes;
        CDO->PauseWidgetClass=Pause->GeneratedClass;
        CDO->StatusWidgetClass=HUD->GeneratedClass;
        SaveAsset(GM);
        return true;
    }

    bool Ground(UWorld* World,const FVector& XY,FHitResult& Hit)
    {
        FCollisionQueryParams Q(SCENE_QUERY_STAT(FindBeach),true);
        return World->LineTraceSingleByChannel(Hit,FVector(XY.X,XY.Y,6000),FVector(XY.X,XY.Y,-2000),ECC_Visibility,Q);
    }
    AStaticMeshActor* Place(UWorld* World,const TCHAR* Path,const TCHAR* Label,FVector At,float DesiredWidth,float Yaw)
    {
        UStaticMesh* Mesh=LoadObject<UStaticMesh>(nullptr,Path);
        if (!Mesh) return nullptr;
        const FBoxSphereBounds B=Mesh->GetBounds();
        const float Scale=DesiredWidth/FMath::Max(1.0,2*FMath::Max(B.BoxExtent.X,B.BoxExtent.Y));
        const FRotator Rotation(0,Yaw,0);
        FHitResult Hit;
        if (Ground(World,At,Hit)) At.Z=Hit.ImpactPoint.Z;
        FVector Shift=Rotation.RotateVector(B.Origin*Scale);
        At-=FVector(Shift.X,Shift.Y,(B.Origin.Z-B.BoxExtent.Z)*Scale);
        auto* Actor=World->SpawnActor<AStaticMeshActor>(At,Rotation);
        Actor->SetActorLabel(Label);
        Actor->GetStaticMeshComponent()->SetStaticMesh(Mesh);
        Actor->GetStaticMeshComponent()->SetCollisionProfileName(TEXT("BlockAll"));
        Actor->SetActorScale3D(FVector(Scale));
        return Actor;
    }
    bool ClearFireLane(UWorld* World,APlayerStart* StartOverride=nullptr)
    {
        APlayerStart* Start=StartOverride;
        for (TActorIterator<APlayerStart> It(World); It; ++It)
        {
            if (!Start && It->GetActorLabel()==TEXT("Turret Start")) { Start=*It; break; }
        }
        if (!Start) return false;
        const FVector Base=Start->GetActorLocation(), Forward=Start->GetActorForwardVector(), Right=Start->GetActorRightVector();
        auto InLane=[&](const FBox& Bounds,double Length,double HalfWidth)
        {
            if (!Bounds.IsValid) return false;
            const FVector Center=Bounds.GetCenter()-Base, Extent=Bounds.GetExtent();
            const double X=FVector::DotProduct(Center,Forward), Y=FVector::DotProduct(Center,Right);
            const double DX=FVector::DotProduct(Extent,Forward.GetAbs()), DY=FVector::DotProduct(Extent,Right.GetAbs());
            return X+DX>-700 && X-DX<Length && FMath::Abs(Y)<HalfWidth+DY;
        };
        int32 FoliageRemoved=0, MeshesRemoved=0;
        for (TActorIterator<AInstancedFoliageActor> It(World);It;++It)
        {
            AInstancedFoliageActor* Foliage=*It;
            Foliage->Modify();
            Foliage->ForEachFoliageInfo([&](UFoliageType*,FFoliageInfo& Info)
            {
                TArray<int32> Remove;
                auto* Component=Info.GetComponent();
                UStaticMesh* Mesh=Component?Component->GetStaticMesh():nullptr;
                for (int32 Index=0;Index<Info.Instances.Num();++Index)
                {
                    const auto& Instance=Info.Instances[Index];
                    const FBox Bounds=Mesh?Mesh->GetBounds().GetBox().TransformBy(Instance.GetInstanceWorldTransform()):FBox(Instance.Location-FVector(100),Instance.Location+FVector(100));
                    if (InLane(Bounds,3400,1050)) Remove.Add(Index);
                }
                if (!Remove.IsEmpty())
                {
                    FoliageRemoved+=Remove.Num();
                    Info.RemoveInstances(Remove,true);
                }
                return true;
            });
            Foliage->MarkPackageDirty();
        }
        TArray<AStaticMeshActor*> RemoveActors;
        for (TActorIterator<AStaticMeshActor> It(World);It;++It)
        {
            auto* Actor=*It;
            UStaticMesh* Mesh=Actor->GetStaticMeshComponent()->GetStaticMesh();
            if (!Mesh) continue;
            const FString Path=Mesh->GetPathName();
            if (!Path.StartsWith(TEXT("/Game/YunseondoGarden/"))) continue;
            const FBox Bounds=Actor->GetComponentsBoundingBox(true);
            const bool Vegetation=Path.Contains(TEXT("/Vegetation/"));
            const bool Wall=Path.Contains(TEXT("/StoneWall/")) || Mesh->GetName().StartsWith(TEXT("SM_StoneWall"));
            if ((Vegetation && InLane(Bounds,3400,1050)) ||
                (Wall && InLane(Bounds,2500,500) && Bounds.Max.Z>Base.Z+35 && Bounds.Min.Z<Base.Z+200))
            {
                RemoveActors.Add(Actor);
            }
        }
        for (auto* Actor:RemoveActors)
        {
            UE_LOG(LogTemp,Display,TEXT("CLEAR_LANE actor=%s"),*Actor->GetActorLabel());
            World->EditorDestroyActor(Actor,true);
            ++MeshesRemoved;
        }
        UE_LOG(LogTemp,Display,TEXT("CLEAR_LANE foliage=%d static_actors=%d"),FoliageRemoved,MeshesRemoved);
        return true;
    }
    bool UpdateExistingMap()
    {
        UWorld* World=UEditorLoadingAndSavingUtils::LoadMap(TEXT("/Game/BeachDefense/Maps/BeachLevel"));
        if (!World || !ClearFireLane(World)) return false;
        return UEditorLoadingAndSavingUtils::SaveMap(World,Root+TEXT("Maps/BeachLevel"));
    }
    bool FindCampaignStation(UWorld* World,const FVector& Landmark,const TArray<FVector>& Existing,FVector& Best,FRotator& BestRotation)
    {
        float BestScore=-1.e10f;
        for (int32 X=-3000;X<=3000;X+=500)
        for (int32 Y=-3000;Y<=3000;Y+=500)
        {
            const FVector Candidate=Landmark+FVector(X,Y,0);
            FHitResult Start;
            if (!Ground(World,Candidate,Start) || Start.ImpactPoint.Z<1260 || Start.ImpactPoint.Z>1960 || Start.ImpactNormal.Z<.88) continue;
            bool Separated=true;
            for (const FVector& P:Existing)
                if (FVector::Dist2D(P,Start.ImpactPoint)<2600) Separated=false;
            if (!Separated) continue;
            for (int Angle=0;Angle<360;Angle+=45)
            {
                FRotator Rotation(0,Angle,0);
                const FVector F=Rotation.Vector(), R=FRotationMatrix(Rotation).GetScaledAxis(EAxis::Y);
                bool Clear=true;
                float Cost=0;
                for (int D=250;D<=2300 && Clear;D+=250)
                for (int L=-540;L<=540;L+=540)
                {
                    FHitResult Sample;
                    if (!Ground(World,Start.ImpactPoint+F*D+R*L,Sample) || Sample.ImpactPoint.Z<1245 || Sample.ImpactNormal.Z<.77 || FMath::Abs(Sample.ImpactPoint.Z-Start.ImpactPoint.Z)>240)
                    { Clear=false; break; }
                    Cost+=FMath::Abs(Sample.ImpactPoint.Z-Start.ImpactPoint.Z);
                }
                if (!Clear) continue;
                const float Score=-Cost*.024f-FVector::Dist2D(Start.ImpactPoint+F*1900,Landmark)*.016f-FVector::Dist2D(Start.ImpactPoint,Landmark)*.009f;
                if (Score>BestScore)
                {
                    BestScore=Score; Best=Start.ImpactPoint+FVector(0,0,5); BestRotation=Rotation;
                }
            }
        }
        return BestScore>-1.e9f;
    }
    bool BuildCampaignMap()
    {
        UWorld* World=UEditorLoadingAndSavingUtils::LoadMap(TEXT("/Game/BeachDefense/Maps/BeachLevel"));
        if(!World) return false;
        // Disable imported previews while retaining the actual mesh assets for runtime mounts.
        for(TActorIterator<AActor> It(World);It;++It)
        {
            AActor* Actor=*It;
            bool Preview=Actor->GetName().StartsWith(TEXT("Sketchfab_Scene"));
            TArray<UStaticMeshComponent*> Meshes;
            Actor->GetComponents(Meshes);
            for (auto* Part:Meshes)
                if (UStaticMesh* Mesh=Part->GetStaticMesh())
                {
                    const FString Path=Mesh->GetPathName();
                    if (Path.StartsWith(TEXT("/Game/ant/")) || Path.StartsWith(TEXT("/Game/spider/")) || Path.StartsWith(TEXT("/Game/cobweb/"))) Preview=true;
                }
            TArray<USkeletalMeshComponent*> Skins; Actor->GetComponents(Skins);
            for (auto* Part:Skins)
                if (USkeletalMesh* Mesh=Part->GetSkeletalMeshAsset())
                {
                    const FString Path=Mesh->GetPathName();
                    if (Path.StartsWith(TEXT("/Game/birds/")) || Path.Contains(TEXT("/Fab/Birds/"))) Preview=true;
                }
            if (Preview)
            {
                Actor->Modify(); Actor->SetActorHiddenInGame(true); Actor->SetActorEnableCollision(false);
                TArray<UPrimitiveComponent*> Parts; Actor->GetComponents(Parts);
                for (auto* P:Parts) { P->Modify(); P->SetVisibility(false,true); P->SetCollisionEnabled(ECollisionEnabled::NoCollision); }
            }
        }
        TArray<FVector> Existing;
        Existing.Add(FVector(2500,-2500,1383.526));
        const FVector Landmarks[]={FVector(-3050,2251,1187),FVector(-4890,-5975,1466)};
        for(int32 I=0;I<2;++I)
        {
            const int32 Station=I+2;
            const FName Tag(*FString::Printf(TEXT("BeachStation%d"),Station));
            APlayerStart* Start=nullptr;
            for(TActorIterator<APlayerStart> It(World);It;++It)
                if(It->ActorHasTag(Tag)) { Start=*It; break; }
            if (!Start)
            {
                FVector Position; FRotator Rotation;
                if (!FindCampaignStation(World,Landmarks[I],Existing,Position,Rotation))
                {
                    UE_LOG(LogTemp,Error,TEXT("CAMPAIGN_STATION could not locate clear station %d"),Station);
                    return false;
                }
                Start=World->SpawnActor<APlayerStart>(Position,Rotation);
                Start->Tags.Add(Tag);
                Start->SetActorLabel(*FString::Printf(TEXT("Station %d Defence"),Station));
                ClearFireLane(World,Start);
                const FVector F=Start->GetActorForwardVector(),R=Start->GetActorRightVector();
                Place(World,TEXT("/Game/woodencrate_01/StaticMeshes/udribbjqx_tier_2.udribbjqx_tier_2"),*FString::Printf(TEXT("Station%d Supply Crate"),Station),Position+F*650-R*760,145,Rotation.Yaw+20);
                Place(World,TEXT("/Game/sandbag_02/StaticMeshes/SM_yd0laif_tier_2.SM_yd0laif_tier_2"),*FString::Printf(TEXT("Station%d Sandbags"),Station),Position+F*140+R*540,340,Rotation.Yaw+90);
            }
            Existing.Add(Start->GetActorLocation());
            UE_LOG(LogTemp,Display,TEXT("CAMPAIGN_STATION_CREATED %d %s %s"),Station,*Start->GetActorLocation().ToString(),*Start->GetActorRotation().ToString());
        }
        return UEditorLoadingAndSavingUtils::SaveMap(World,Root+TEXT("Maps/BeachLevel"));
    }
    bool BuildMap()
    {
        UWorld* World=UEditorLoadingAndSavingUtils::LoadMap(TEXT("/Game/YunseondoGarden/Map/Demo_Seyeonjeong"));
        if (!World) return false;
        // Look for a broad clear strip around the garden. Measure the actual collision surfaces.
        FVector Best;
        FRotator BestRotation;
        float BestScore=-1.e10f;
        for (int X=-5000; X<=3500; X+=500)
        for (int Y=-10500; Y<=3000; Y+=500)
        {
            FHitResult Start;
            if (!Ground(World,FVector(X,Y,0),Start) || Start.ImpactNormal.Z<.93 || Start.ImpactPoint.Z<1150 || Start.ImpactPoint.Z>1700) continue;
            for (int Angle=0;Angle<360;Angle+=45)
            {
                FRotator Rotation(0,Angle,0);
                FVector F=Rotation.Vector(), R=FRotationMatrix(Rotation).GetScaledAxis(EAxis::Y);
                float Cost=0;
                bool Clear=true;
                for (int D=300;D<=3300 && Clear;D+=300)
                for (int L=-450;L<=450;L+=450)
                {
                    FHitResult Sample;
                    if (!Ground(World,Start.ImpactPoint+F*D+R*L,Sample) || Sample.ImpactNormal.Z<.76 || FMath::Abs(Sample.ImpactPoint.Z-Start.ImpactPoint.Z)>190)
                    { Clear=false; break; }
                    Cost+=FMath::Abs(Sample.ImpactPoint.Z-Start.ImpactPoint.Z);
                }
                if (!Clear) continue;
                FVector End=Start.ImpactPoint+F*3300;
                float Score=-Cost*.025f-FVector::Dist2D(End,FVector(-1000,-2500,0))*.022f;
                if (Score>BestScore) { BestScore=Score; Best=Start.ImpactPoint; BestRotation=Rotation; }
            }
        }
        if (BestScore<-1.e9f)
        {
            // A shallow shore platform leaves the existing demo scenery intact.
            Best=FVector(-1800,-9900,1530);
            BestRotation=FRotator(0,90,0);
            auto* Platform=World->SpawnActor<AStaticMeshActor>(Best+BestRotation.Vector()*1500-FVector(0,0,38),BestRotation);
            Platform->SetActorLabel(TEXT("Defence Landing Platform"));
            Platform->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")));
            Platform->SetActorScale3D(FVector(42,18,.76));
            Platform->GetStaticMeshComponent()->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/WaterMaterials/Materials/M_Sand.M_Sand")));
        }
        UE_LOG(LogTemp,Display,TEXT("DEFENCE_POSITION %s %s Score=%f"),*Best.ToString(),*BestRotation.ToString(),BestScore);
        TArray<APlayerStart*> OldStarts;
        for (TActorIterator<APlayerStart> It(World);It;++It) OldStarts.Add(*It);
        for (auto* Old:OldStarts) Old->Destroy();
        auto* Start=World->SpawnActor<APlayerStart>(Best+FVector(0,0,5),BestRotation);
        Start->SetActorLabel(TEXT("Turret Start"));
        const FVector F=BestRotation.Vector(), R=FRotationMatrix(BestRotation).GetScaledAxis(EAxis::Y);
        Place(World,TEXT("/Game/sandbag_02/StaticMeshes/SM_yd0laif_tier_2.SM_yd0laif_tier_2"),TEXT("Sandbag Left"),Best+F*180-R*420,360,BestRotation.Yaw+90);
        Place(World,TEXT("/Game/sandbag_01/StaticMeshes/Military_Trenches_Barrier_Sandbag_Canvas_Round_01_yd0jcch_Mid.Military_Trenches_Barrier_Sandbag_Canvas_Round_01_yd0jcch_Mid"),TEXT("Sandbag Right"),Best+F*180+R*420,360,BestRotation.Yaw+90);
        Place(World,TEXT("/Game/woodencrate_01/StaticMeshes/udribbjqx_tier_2.udribbjqx_tier_2"),TEXT("Supply Crate 01"),Best+F*1050-R*740,150,BestRotation.Yaw+20);
        Place(World,TEXT("/Game/woodencrate_02/StaticMeshes/SM_xchoej3_tier_2.SM_xchoej3_tier_2"),TEXT("Supply Crate 02"),Best+F*1300+R*720,130,BestRotation.Yaw-22);
        Place(World,TEXT("/Game/rockcliff_01/StaticMeshes/pftjB0_tier_2.pftjB0_tier_2"),TEXT("Coastal Boulder"),Best+F*2300-R*1000,450,BestRotation.Yaw+40);
        Place(World,TEXT("/Game/rockcliff_02/StaticMeshes/vmclacwlw_tier_2.vmclacwlw_tier_2"),TEXT("Coastal Cliff"),Best+F*2900+R*1130,510,BestRotation.Yaw+100);
        auto* Mode=LoadClass<ABeachGameMode>(nullptr,TEXT("/Game/BeachDefense/Blueprints/BP_DefenceGameMode.BP_DefenceGameMode_C"));
        if (!Mode) return false;
        World->GetWorldSettings()->DefaultGameMode=Mode;
        ClearFireLane(World);
        return UEditorLoadingAndSavingUtils::SaveMap(World,Root+TEXT("Maps/BeachLevel"));
    }
    void BuildGraphs()
    {
        auto* Armor=Material(TEXT("M_Armor"),FLinearColor(.11,.16,.12),.72,.48,false);
        auto* Tracer=Material(TEXT("M_Tracer"),FLinearColor(10,3.8,.45),0,.5,true);
        auto* Flame=Material(TEXT("M_Flame"),FLinearColor(22,7,.6),0,.5,true);
        auto* Impact=Material(TEXT("M_Impact"),FLinearColor(.035,.021,.016),0,.93,false,true);
        auto* Look=NewAsset<UInputAction>(TEXT("Input/IA_Aim"));
        Look->ValueType=EInputActionValueType::Axis2D;
        auto* Fire=NewAsset<UInputAction>(TEXT("Input/IA_Fire"));
        auto* Zoom=NewAsset<UInputAction>(TEXT("Input/IA_Optics"));
        auto* Restart=NewAsset<UInputAction>(TEXT("Input/IA_Restart"));
        auto* Mapping=NewAsset<UInputMappingContext>(TEXT("Input/IMC_Defence"));
        Mapping->UnmapAll();
        Mapping->MapKey(Look,EKeys::Mouse2D);
        Mapping->MapKey(Fire,EKeys::LeftMouseButton);
        Mapping->MapKey(Zoom,EKeys::RightMouseButton);
        Mapping->MapKey(Restart,EKeys::R);
        for (UObject* A : {static_cast<UObject*>(Look),static_cast<UObject*>(Fire),static_cast<UObject*>(Zoom),static_cast<UObject*>(Restart),static_cast<UObject*>(Mapping)}) SaveAsset(A);

        auto* Bullet=Blueprint(ABeachProjectile::StaticClass(),TEXT("BP_Projectile"));
        if (Bullet->UbergraphPages[0]->Nodes.Num()<4)
        {
            auto* Hit=Event(Bullet,TEXT("ResolveHit"),0);
            auto* Damage=Call(Bullet,TEXT("DamageEnemy"),320,0);
            auto* If=Branch(Bullet,620,0);
            auto* Place=Call(Bullet,TEXT("PlaceImpact"),910,190);
            auto* Destroy=Call(Bullet,TEXT("FinishImpact"),1220,0);
            Exec(Hit,Damage); Link(Hit,TEXT("Target"),Damage,TEXT("Target"));
            Exec(Damage,If); Link(Damage,TEXT("ReturnValue"),If,TEXT("Condition"));
            Link(If,TEXT("else"),Place,TEXT("execute")); Link(Hit,TEXT("Hit"),Place,TEXT("Hit"));
            Exec(If,Destroy); Exec(Place,Destroy);
        }
        Compile(Bullet);
        auto* BulletCDO=CastChecked<ABeachProjectile>(Bullet->GeneratedClass->GetDefaultObject());
        BulletCDO->ImpactMaterial=Impact;
        BulletCDO->Tracer->SetMaterial(0,Tracer);
        SaveAsset(Bullet);

        auto* Enemy=Blueprint(ABeachEnemy::StaticClass(),TEXT("BP_Enemy"));
        if (Enemy->UbergraphPages[0]->Nodes.Num()<4)
        {
            auto* Advance=Event(Enemy,TEXT("Advance"),0);
            auto* Approach=Call(Enemy,TEXT("ApproachDefence"),340,0);
            auto* Arrival=Call(Enemy,TEXT("CheckReachedDefence"),660,0);
            Exec(Advance,Approach); Link(Advance,TEXT("DeltaSeconds"),Approach,TEXT("DeltaSeconds")); Exec(Approach,Arrival);
            auto* Shot=Event(Enemy,TEXT("ReceiveShot"),350);
            auto* Health=Call(Enemy,TEXT("ReduceHealth"),340,350);
            auto* If=Branch(Enemy,660,350);
            auto* Die=Call(Enemy,TEXT("Die"),920,350);
            Exec(Shot,Health); Link(Shot,TEXT("Damage"),Health,TEXT("Damage"));
            Exec(Health,If); Link(Health,TEXT("ReturnValue"),If,TEXT("Condition")); Exec(If,Die);
        }
        Compile(Enemy);
        auto* Turret=Blueprint(ABeachTurret::StaticClass(),TEXT("BP_Turret"));
        if (Turret->UbergraphPages[0]->Nodes.Num()<4)
        {
            auto* Aim=Event(Turret,TEXT("AimInput"),0);
            auto* Rotate=Call(Turret,TEXT("ApplyAim"),360,0);
            Exec(Aim,Rotate); Link(Aim,TEXT("MouseDelta"),Rotate,TEXT("MouseDelta"));
            auto* FireEvent=Event(Turret,TEXT("FireInput"),350);
            auto* Can=Call(Turret,TEXT("CanFire"),250,530);
            auto* If=Branch(Turret,520,350);
            auto* AimPoint=Call(Turret,TEXT("CalculateAimPoint"),600,580);
            auto* Spawn=Call(Turret,TEXT("SpawnRound"),940,350);
            auto* FX=Call(Turret,TEXT("ShowMuzzleFlash"),1240,350);
            Exec(FireEvent,If); Link(Can,TEXT("ReturnValue"),If,TEXT("Condition"));
            Exec(If,Spawn); Link(AimPoint,TEXT("ReturnValue"),Spawn,TEXT("AimPoint")); Exec(Spawn,FX);
        }
        Compile(Turret);
        auto* TurretCDO=CastChecked<ABeachTurret>(Turret->GeneratedClass->GetDefaultObject());
        TurretCDO->Mapping=Mapping; TurretCDO->LookAction=Look; TurretCDO->FireAction=Fire; TurretCDO->ZoomAction=Zoom; TurretCDO->RestartAction=Restart; TurretCDO->ProjectileClass=Bullet->GeneratedClass;
        TArray<UStaticMeshComponent*> Parts; TurretCDO->GetComponents(Parts);
        for (auto* Part:Parts) Part->SetMaterial(0,Part->GetFName()==TEXT("MuzzleFlame")?Flame:Armor);
        SaveAsset(Turret);

        auto* GM=Blueprint(ABeachGameMode::StaticClass(),TEXT("BP_DefenceGameMode"));
        if (GM->UbergraphPages[0]->Nodes.Num()<4)
        {
            auto* Tick=Event(GM,TEXT("WaveTick"),0);
            auto* Waves=Call(GM,TEXT("UpdateWaves"),400,0);
            Exec(Tick,Waves);
        }
        Compile(GM);
        auto* GMCDO=CastChecked<ABeachGameMode>(GM->GeneratedClass->GetDefaultObject());
        GMCDO->DefaultPawnClass=Turret->GeneratedClass;
        GMCDO->EnemyClass=Enemy->GeneratedClass;
        SaveAsset(GM);
    }
}
#endif

UBeachBuildCommandlet::UBeachBuildCommandlet()
{
    IsClient = false;
    IsEditor = true;
    IsServer = false;
    LogToConsole = true;
}
int32 UBeachBuildCommandlet::Main(const FString& Params)
{
#if WITH_EDITOR
    if (Params.Contains(TEXT("CampaignMap"))) return BuildCampaignMap()?0:1;
    if (Params.Contains(TEXT("CampaignUI"))) return BuildCampaignUI()?0:1;
    if (Params.Contains(TEXT("TravelInspect"))) return InspectTravelScene()?0:1;
    if (Params.Contains(TEXT("TravelRepair"))) return RepairTravelScene()?0:1;
    if (Params.Contains(TEXT("TravelUI"))) return BuildTravelUI()?0:1;
    if (Params.Contains(TEXT("BalloonInspect")))
    {
        const TCHAR* Parts[] = {TEXT("Box003_Material__104_0"),TEXT("Box003_Material__2_0"),TEXT("Box003_Material__42_0"),TEXT("Box003_Material__54_0"),TEXT("Box003_Material__67_0"),TEXT("Box003_Material__91_0"),TEXT("Cylinder005_Material__41_0"),TEXT("Cylinder006_Material__18_0"),TEXT("Cylinder006_Material__5_0"),TEXT("Shape007_Material__5_0")};
        for (auto* Part:Parts)
        {
            auto* Mesh=LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/balloon/StaticMeshes/%s.%s"),Part,Part));
            if (Mesh)
            {
                auto B=Mesh->GetBounds();
                UE_LOG(LogTemp,Display,TEXT("BALLOON_PART %s center=%s extent=%s"),Part,*B.Origin.ToString(),*B.BoxExtent.ToString());
            }
        }
        auto* Skin=LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/balloon/SkeletalMeshes/Plane007_Material__4_0.Plane007_Material__4_0"));
        if (Skin) { auto B=Skin->GetBounds(); UE_LOG(LogTemp,Display,TEXT("BALLOON_SKIN center=%s extent=%s"),*B.Origin.ToString(),*B.BoxExtent.ToString()); }
        return 0;
    }
    if (Params.Contains(TEXT("ClearLane"))) return UpdateExistingMap()?0:1;
    if (Params.Contains(TEXT("UI"))) return BuildUI()?0:1;
    if (Params.Contains(TEXT("Assets"))) { BuildGraphs(); return 0; }
    if (Params.Contains(TEXT("Map"))) return BuildMap()?0:1;
    UE_LOG(LogTemp, Display, TEXT("Loading existing garden maps"));
    for (const TCHAR* Name : {TEXT("/Game/YunseondoGarden/Map/Demo_Seyeonjeong"), TEXT("/Game/YunseondoGarden/Map/L_Overview_Seyeonjeong")})
    {
        UWorld* World = UEditorLoadingAndSavingUtils::LoadMap(Name);
        if (!World) continue;
        UE_LOG(LogTemp, Display, TEXT("GARDEN_MAP %s"),Name);
        for (TActorIterator<AActor> It(World); It; ++It)
        {
            FVector Origin, Extent;
            It->GetActorBounds(false,Origin,Extent);
            UE_LOG(LogTemp, Display, TEXT("GARDEN_ACTOR %s %s center=%s extent=%s"),*It->GetActorLabel(),*It->GetClass()->GetName(),*Origin.ToString(),*Extent.ToString());
        }
    }
#endif
    return 0;
}

















