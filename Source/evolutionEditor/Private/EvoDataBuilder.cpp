// Evolution — effects, data assets, input, gameplay Blueprints, maps and project settings.

#include "EvoContentBuilder.h"
#include "EvoBuilderUtils.h"

#include "Core/EvoSettings.h"
#include "Core/EvoInputConfig.h"
#include "Game/EvoGameInstance.h"
#include "Game/EvoGameMode.h"
#include "Planet/EvoOrbitCameraPawn.h"
#include "Game/EvoPlayerController.h"
#include "Planet/EvoPlanet.h"
#include "Planet/EvoSkyEnvironment.h"
#include "Powers/EvoPowerDefinition.h"
#include "Powers/EvoPowerEffect.h"
#include "Simulation/EvoLevelDefinition.h"
#include "Objectives/EvoObjective.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoBiomeSet.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Planet/EvoVegetationComponent.h"
#include "Planet/EvoAmbientLifeComponent.h"
#include "Planet/EvoFloraSet.h"
#include "Creatures/EvoCreatureRendererComponent.h"
#include "Creatures/EvoCreatureVisualSet.h"
#include "Creatures/EvoCreatureActor.h"

#include "Engine/Blueprint.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "GameFramework/PlayerStart.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialParameterCollection.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "UObject/Package.h"

#define LOCTEXT_NAMESPACE "EvoContent"

namespace EvoDataPrivate
{
	template <typename T>
	T* NewAsset(const FString& PackagePath, bool& bOutCreated)
	{
		bOutCreated = false;
		const FString Name = FPackageName::GetShortName(PackagePath);
		if (FPaths::FileExists(FPackageName::LongPackageNameToFilename(PackagePath, FPackageName::GetAssetPackageExtension())))
		{
			return LoadObject<T>(nullptr, *(PackagePath + TEXT(".") + Name));
		}
		bOutCreated = true;
		return NewObject<T>(CreatePackage(*PackagePath), *Name, RF_Public | RF_Standalone);
	}

	static void SetMesh(UStaticMeshComponent* Component, UStaticMesh* Mesh, UMaterialInterface* Material)
	{
		if (!Component)
		{
			return;
		}
		Component->SetStaticMesh(Mesh);
		if (Material)
		{
			Component->SetMaterial(0, Material);
		}
	}

}

// ------------------------------------------------------------------------------------------------
// Power effects (Blueprint children of AEvoPowerEffect)

void FEvoContentBuilder::BuildEffects()
{
	using namespace EvoDataPrivate;
	UStaticMesh* Ring = LoadAsset<UStaticMesh>(TEXT("/Game/Meshes/SM_Ring"));
	UStaticMesh* Sphere = LoadAsset<UStaticMesh>(TEXT("/Game/Meshes/SM_LowPolySphere"));
	UStaticMesh* Meteor = LoadAsset<UStaticMesh>(TEXT("/Game/Meshes/SM_Meteor"));
	UMaterialInterface* FX = LoadAsset<UMaterialInterface>(TEXT("/Game/Materials/M_FX"));
	UMaterialInterface* MeteorMaterial = LoadAsset<UMaterialInterface>(TEXT("/Game/Materials/M_Meteor"));

	auto MakeEffect = [&](const TCHAR* Path, UClass* Parent, EEvoParticleMotion Motion, int32 Count, float Size, float Travel, float Duration, float RingEnd)
	{
		bool bCreated = false;
		UBlueprint* Blueprint = CreateBlueprint(Path, Parent, bCreated);
		if (!bCreated || !Blueprint)
		{
			return;
		}
		UObject* Defaults = Blueprint->GeneratedClass->GetDefaultObject();
		SetMesh(EvoBuilder::Component<UStaticMeshComponent>(Defaults, TEXT("Ring")), Ring, FX);
		SetMesh(EvoBuilder::Component<UInstancedStaticMeshComponent>(Defaults, TEXT("Particles")), Sphere, FX);
		EvoBuilder::SetValue<uint8>(Defaults, TEXT("ParticleMotion"), static_cast<uint8>(Motion));
		EvoBuilder::SetValue<int32>(Defaults, TEXT("ParticleCount"), Count);
		EvoBuilder::SetValue<float>(Defaults, TEXT("ParticleSize"), Size);
		EvoBuilder::SetValue<float>(Defaults, TEXT("ParticleTravel"), Travel);
		EvoBuilder::SetValue<float>(Defaults, TEXT("Duration"), Duration);
		EvoBuilder::SetValue<float>(Defaults, TEXT("RingEndScale"), RingEnd);
		if (Parent == AEvoMeteorEffect::StaticClass())
		{
			SetMesh(EvoBuilder::Component<UStaticMeshComponent>(Defaults, TEXT("Rock")), Meteor, MeteorMaterial);
			SetMesh(EvoBuilder::Component<UStaticMeshComponent>(Defaults, TEXT("Flash")), Sphere, FX);
			SetMesh(EvoBuilder::Component<UInstancedStaticMeshComponent>(Defaults, TEXT("Trail")), Sphere, FX);
		}
		SaveAsset(Blueprint);
	};

	MakeEffect(TEXT("/Game/VFX/BP_FX_Water"), AEvoPowerEffect::StaticClass(), EEvoParticleMotion::Rise, 30, 16.f, 0.6f, 1.5f, 1.1f);
	MakeEffect(TEXT("/Game/VFX/BP_FX_Terrain"), AEvoPowerEffect::StaticClass(), EEvoParticleMotion::Burst, 26, 18.f, 0.5f, 1.3f, 1.1f);
	MakeEffect(TEXT("/Game/VFX/BP_FX_Cold"), AEvoPowerEffect::StaticClass(), EEvoParticleMotion::Fall, 44, 11.f, 1.3f, 1.8f, 1.2f);
	MakeEffect(TEXT("/Game/VFX/BP_FX_Heat"), AEvoPowerEffect::StaticClass(), EEvoParticleMotion::Rise, 36, 10.f, 1.4f, 1.8f, 1.2f);
	MakeEffect(TEXT("/Game/VFX/BP_FX_Rain"), AEvoPowerEffect::StaticClass(), EEvoParticleMotion::Fall, 60, 7.f, 1.6f, 1.9f, 1.15f);
	MakeEffect(TEXT("/Game/VFX/BP_FX_Seed"), AEvoPowerEffect::StaticClass(), EEvoParticleMotion::Fall, 30, 9.f, 1.0f, 1.6f, 1.0f);
	MakeEffect(TEXT("/Game/VFX/BP_FX_Life"), AEvoPowerEffect::StaticClass(), EEvoParticleMotion::Swirl, 40, 9.f, 1.2f, 2.0f, 0.9f);
	MakeEffect(TEXT("/Game/VFX/BP_FX_Meteor"), AEvoMeteorEffect::StaticClass(), EEvoParticleMotion::Burst, 46, 22.f, 0.9f, 2.4f, 1.6f);
	MakeEffect(TEXT("/Game/VFX/BP_FX_Drought"), AEvoPowerEffect::StaticClass(), EEvoParticleMotion::Rise, 34, 9.f, 1.2f, 1.8f, 1.2f);
	MakeEffect(TEXT("/Game/VFX/BP_FX_Predator"), AEvoPowerEffect::StaticClass(), EEvoParticleMotion::Swirl, 30, 10.f, 1.1f, 2.0f, 0.9f);
	MakeEffect(TEXT("/Game/VFX/BP_FX_Mutation"), AEvoPowerEffect::StaticClass(), EEvoParticleMotion::Fall, 70, 6.f, 2.2f, 2.4f, 1.3f);
	MakeEffect(TEXT("/Game/VFX/BP_FX_Epidemic"), AEvoPowerEffect::StaticClass(), EEvoParticleMotion::Swirl, 50, 8.f, 1.0f, 2.2f, 1.2f);
	MakeEffect(TEXT("/Game/VFX/BP_FX_Volcano"), AEvoPowerEffect::StaticClass(), EEvoParticleMotion::Burst, 60, 20.f, 1.6f, 2.8f, 1.5f);
}

// ------------------------------------------------------------------------------------------------
// Data assets and input

void FEvoContentBuilder::BuildData()
{
	using namespace EvoDataPrivate;
	bool bCreated = false;

	// Genes, environment factors, archetypes, creature looks, flora, powers and levels.
	BuildGameplayData();

	// ---- Input
	auto MakeAction = [&](const TCHAR* Name, EInputActionValueType Type) -> UInputAction*
	{
		bool bNew = false;
		UInputAction* Action = NewAsset<UInputAction>(FString(TEXT("/Game/Data/Input/")) + Name, bNew);
		if (bNew)
		{
			Action->ValueType = Type;
			SaveAsset(Action);
		}
		return Action;
	};
	UInputAction* Orbit = MakeAction(TEXT("IA_Orbit"), EInputActionValueType::Axis2D);
	UInputAction* OrbitDrag = MakeAction(TEXT("IA_OrbitDrag"), EInputActionValueType::Boolean);
	UInputAction* KeyboardOrbit = MakeAction(TEXT("IA_KeyboardOrbit"), EInputActionValueType::Axis2D);
	UInputAction* Zoom = MakeAction(TEXT("IA_Zoom"), EInputActionValueType::Axis1D);
	UInputAction* UsePower = MakeAction(TEXT("IA_UsePower"), EInputActionValueType::Boolean);
	UInputAction* Cancel = MakeAction(TEXT("IA_Cancel"), EInputActionValueType::Boolean);
	if (!Cancel->bTriggerWhenPaused)
	{
		// The pause menu freezes the engine: Escape is the only key that still answers, to close it.
		Cancel->bTriggerWhenPaused = true;
		SaveAsset(Cancel);
	}
	UInputAction* TogglePause = MakeAction(TEXT("IA_TogglePause"), EInputActionValueType::Boolean);
	UInputAction* SpeedUp = MakeAction(TEXT("IA_SpeedUp"), EInputActionValueType::Boolean);
	UInputAction* SpeedDown = MakeAction(TEXT("IA_SpeedDown"), EInputActionValueType::Boolean);
	UInputAction* Undo = MakeAction(TEXT("IA_Undo"), EInputActionValueType::Boolean);
	UInputAction* CycleHeatmap = MakeAction(TEXT("IA_CycleHeatmap"), EInputActionValueType::Boolean);
	UInputAction* Observe = MakeAction(TEXT("IA_Observe"), EInputActionValueType::Boolean);
	UInputAction* NextHerd = MakeAction(TEXT("IA_NextHerd"), EInputActionValueType::Boolean);
	UInputAction* Follow = MakeAction(TEXT("IA_Follow"), EInputActionValueType::Boolean);
	UInputAction* Book = MakeAction(TEXT("IA_Book"), EInputActionValueType::Boolean);
	TArray<UInputAction*> Slots;
	for (int32 Slot = 1; Slot <= 10; ++Slot)
	{
		Slots.Add(MakeAction(*FString::Printf(TEXT("IA_PowerSlot%d"), Slot), EInputActionValueType::Boolean));
	}

	UInputMappingContext* Context = NewAsset<UInputMappingContext>(TEXT("/Game/Data/Input/IMC_Planet"), bCreated);
	if (bCreated)
	{
		auto Swizzle = [Context]() { UInputModifierSwizzleAxis* M = NewObject<UInputModifierSwizzleAxis>(Context); M->Order = EInputAxisSwizzle::YXZ; return M; };
		auto Negate = [Context]() { return NewObject<UInputModifierNegate>(Context); };

		Context->MapKey(Orbit, EKeys::Mouse2D);
		Context->MapKey(OrbitDrag, EKeys::RightMouseButton);
		Context->MapKey(OrbitDrag, EKeys::MiddleMouseButton);
		Context->MapKey(Zoom, EKeys::MouseWheelAxis);
		Context->MapKey(UsePower, EKeys::LeftMouseButton);
		Context->MapKey(Cancel, EKeys::Escape);
		Context->MapKey(TogglePause, EKeys::SpaceBar);
		Context->MapKey(SpeedUp, EKeys::Add);
		Context->MapKey(SpeedUp, EKeys::Equals);
		Context->MapKey(SpeedDown, EKeys::Subtract);
		Context->MapKey(SpeedDown, EKeys::Hyphen);
		Context->MapKey(Undo, EKeys::Z);
		Context->MapKey(CycleHeatmap, EKeys::H);

		// Keyboard orbit on the arrow keys (layout independent, no clash with Ctrl+Z).
		Context->MapKey(KeyboardOrbit, EKeys::Right);
		Context->MapKey(KeyboardOrbit, EKeys::Left).Modifiers.Add(Negate());
		Context->MapKey(KeyboardOrbit, EKeys::Up).Modifiers.Add(Swizzle());
		{
			FEnhancedActionKeyMapping& Down = Context->MapKey(KeyboardOrbit, EKeys::Down);
			Down.Modifiers.Add(Swizzle());
			Down.Modifiers.Add(Negate());
		}

		const FKey SlotKeys[10] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine, EKeys::Zero };
		const FKey NumpadKeys[10] = { EKeys::NumPadOne, EKeys::NumPadTwo, EKeys::NumPadThree, EKeys::NumPadFour, EKeys::NumPadFive, EKeys::NumPadSix, EKeys::NumPadSeven, EKeys::NumPadEight, EKeys::NumPadNine, EKeys::NumPadZero };
		for (int32 Slot = 0; Slot < 10; ++Slot)
		{
			Context->MapKey(Slots[Slot], SlotKeys[Slot]);
			Context->MapKey(Slots[Slot], NumpadKeys[Slot]);
		}
		SaveAsset(Context);
	}
	// Keys added since: put in the mapping of the project without touching the others.
	auto AddKey = [Context](UInputAction* Action, const FKey& Key)
	{
		if (Context->GetMappings().ContainsByPredicate([Action](const FEnhancedActionKeyMapping& Mapping) { return Mapping.Action == Action; })) { return; }
		Context->MapKey(Action, Key);
		SaveAsset(Context);
	};
	AddKey(Observe, EKeys::P);
	AddKey(NextHerd, EKeys::Tab);
	AddKey(Follow, EKeys::F);
	AddKey(Book, EKeys::L);

	UEvoInputConfig* InputConfig = NewAsset<UEvoInputConfig>(TEXT("/Game/Data/Input/DA_InputConfig"), bCreated);
	if (bCreated)
	{
		InputConfig->MappingContext = Context;
		InputConfig->Orbit = Orbit;
		InputConfig->OrbitDrag = OrbitDrag;
		InputConfig->KeyboardOrbit = KeyboardOrbit;
		InputConfig->Zoom = Zoom;
		InputConfig->UsePower = UsePower;
		InputConfig->Cancel = Cancel;
		InputConfig->TogglePause = TogglePause;
		InputConfig->SpeedUp = SpeedUp;
		InputConfig->SpeedDown = SpeedDown;
		InputConfig->Undo = Undo;
		InputConfig->CycleHeatmap = CycleHeatmap;
		for (UInputAction* Action : Slots)
		{
			InputConfig->PowerSlots.Add(Action);
		}
		SaveAsset(InputConfig);
	}
	if (!InputConfig->Observe || !InputConfig->NextHerd || !InputConfig->Follow || !InputConfig->Book)
	{
		InputConfig->Observe = Observe;
		InputConfig->NextHerd = NextHerd;
		InputConfig->Follow = Follow;
		InputConfig->Book = Book;
		SaveAsset(InputConfig);
	}
}

// ------------------------------------------------------------------------------------------------
// Gameplay Blueprints (thin wrappers: logic in C++, tuning in the Class Defaults)

void FEvoContentBuilder::BuildBlueprints()
{
	using namespace EvoDataPrivate;
	bool bCreated = false;

	UObject* InputConfig = LoadAsset<UObject>(TEXT("/Game/Data/Input/DA_InputConfig"));

	if (UBlueprint* BP = CreateBlueprint(TEXT("/Game/Blueprints/BP_EvoGameInstance"), UEvoGameInstance::StaticClass(), bCreated); BP && bCreated)
	{
		SaveAsset(BP);
	}

	if (UBlueprint* BP = CreateBlueprint(TEXT("/Game/Blueprints/BP_OrbitCamera"), AEvoOrbitCameraPawn::StaticClass(), bCreated); BP && bCreated)
	{
		EvoBuilder::SetObject(BP->GeneratedClass->GetDefaultObject(), TEXT("InputConfig"), InputConfig);
		SaveAsset(BP);
	}

	if (UBlueprint* BP = CreateBlueprint(TEXT("/Game/Blueprints/BP_EvoPlayerController"), AEvoPlayerController::StaticClass(), bCreated); BP && bCreated)
	{
		UObject* Defaults = BP->GeneratedClass->GetDefaultObject();
		EvoBuilder::SetObject(Defaults, TEXT("InputConfig"), InputConfig);
		EvoBuilder::SetObject(Defaults, TEXT("HUDWidgetClass"), LoadBlueprintClass(TEXT("/Game/UI/Widgets/WBP_HUD")));
		EvoBuilder::SetObject(Defaults, TEXT("PauseMenuClass"), LoadBlueprintClass(TEXT("/Game/UI/Widgets/WBP_PauseMenu")));
		SaveAsset(BP);
	}

	if (UBlueprint* BP = CreateBlueprint(TEXT("/Game/Blueprints/BP_MenuPlayerController"), AEvoMenuPlayerController::StaticClass(), bCreated); BP && bCreated)
	{
		EvoBuilder::SetObject(BP->GeneratedClass->GetDefaultObject(), TEXT("MainMenuClass"), LoadBlueprintClass(TEXT("/Game/UI/Widgets/WBP_MainMenu")));
		SaveAsset(BP);
	}

	UClass* CameraClass = LoadBlueprintClass(TEXT("/Game/Blueprints/BP_OrbitCamera"));
	if (UBlueprint* BP = CreateBlueprint(TEXT("/Game/Blueprints/BP_EvoGameMode"), AEvoGameMode::StaticClass(), bCreated); BP && bCreated)
	{
		AGameModeBase* Defaults = Cast<AGameModeBase>(BP->GeneratedClass->GetDefaultObject());
		Defaults->DefaultPawnClass = CameraClass;
		Defaults->PlayerControllerClass = LoadBlueprintClass(TEXT("/Game/Blueprints/BP_EvoPlayerController"));
		SaveAsset(BP);
	}
	if (UBlueprint* BP = CreateBlueprint(TEXT("/Game/Blueprints/BP_MenuGameMode"), AEvoMenuGameMode::StaticClass(), bCreated); BP && bCreated)
	{
		AGameModeBase* Defaults = Cast<AGameModeBase>(BP->GeneratedClass->GetDefaultObject());
		Defaults->DefaultPawnClass = CameraClass;
		Defaults->PlayerControllerClass = LoadBlueprintClass(TEXT("/Game/Blueprints/BP_MenuPlayerController"));
		SaveAsset(BP);
	}

	if (UBlueprint* BP = CreateBlueprint(TEXT("/Game/Blueprints/BP_Planet"), AEvoPlanet::StaticClass(), bCreated); BP && bCreated)
	{
		UObject* Defaults = BP->GeneratedClass->GetDefaultObject();
		auto Mesh = [this](const TCHAR* Name) { return LoadAsset<UStaticMesh>(FString(TEXT("/Game/Meshes/")) + Name); };
		auto Material = [this](const TCHAR* Name) { return LoadAsset<UMaterialInterface>(FString(TEXT("/Game/Materials/")) + Name); };

		if (UPrimitiveComponent* Terrain = EvoBuilder::Component<UPrimitiveComponent>(Defaults, TEXT("Terrain"))) { Terrain->SetMaterial(0, Material(TEXT("M_Terrain"))); }
		if (UPrimitiveComponent* Water = EvoBuilder::Component<UPrimitiveComponent>(Defaults, TEXT("Water"))) { Water->SetMaterial(0, Material(TEXT("M_Water"))); }
		if (UPrimitiveComponent* Atmosphere = EvoBuilder::Component<UPrimitiveComponent>(Defaults, TEXT("Atmosphere"))) { Atmosphere->SetMaterial(0, Material(TEXT("M_Atmosphere"))); }
		if (UPrimitiveComponent* Brush = EvoBuilder::Component<UPrimitiveComponent>(Defaults, TEXT("BrushPreview"))) { Brush->SetMaterial(0, Material(TEXT("M_BrushPreview"))); }

		SetMesh(EvoBuilder::Component<UStaticMeshComponent>(Defaults, TEXT("CloudPuffs")), Mesh(TEXT("SM_CloudPuff")), Material(TEXT("M_Cloud")));

		// Flora and creature looks are data assets (DA_Flora, DA_Visuals_*): swap meshes there.
		if (UEvoVegetationComponent* Vegetation = EvoBuilder::Component<UEvoVegetationComponent>(Defaults, TEXT("Vegetation")))
		{
			Vegetation->Flora = LoadAsset<UEvoFloraSet>(TEXT("/Game/Data/DA_Flora"));
		}
		if (UEvoCreatureRendererComponent* Renderer = EvoBuilder::Component<UEvoCreatureRendererComponent>(Defaults, TEXT("CreatureRenderer")))
		{
			Renderer->FallbackVisuals = LoadAsset<UEvoCreatureVisualSet>(TEXT("/Game/Data/Creatures/DA_Visuals_Herbivore"));
		}
		if (UEvoAmbientLifeComponent* Ambient = EvoBuilder::Component<UEvoAmbientLifeComponent>(Defaults, TEXT("AmbientLife")))
		{
			UMaterialInterface* Creature = Material(TEXT("M_Creature"));
			FEvoAmbientFlock& Birds = Ambient->Flocks.AddDefaulted_GetRef();
			Birds.Name = TEXT("Birds");
			Birds.Mesh = Mesh(TEXT("SM_Bird"));
			Birds.Material = Creature;
			Birds.Habitat = EEvoAmbientHabitat::Land;
			Birds.Groups = 7;
			Birds.PerGroup = 7;
			Birds.Height = 0.09f;
			Birds.Size = 0.09f;
			Birds.Speed = 1.6f;
			Birds.Spread = 0.8f;
			Birds.Color = FLinearColor(0.92f, 0.92f, 0.95f);
			Birds.WobbleDegrees = 12.f;

			FEvoAmbientFlock& Fish = Ambient->Flocks.AddDefaulted_GetRef();
			Fish.Name = TEXT("Fish");
			Fish.Mesh = Mesh(TEXT("SM_Fish"));
			Fish.Material = Creature;
			Fish.Habitat = EEvoAmbientHabitat::Sea;
			Fish.Groups = 10;
			Fish.PerGroup = 9;
			Fish.Height = 0.004f;
			Fish.Size = 0.07f;
			Fish.Speed = 0.8f;
			Fish.Spread = 0.7f;
			Fish.Color = FLinearColor(0.95f, 0.6f, 0.25f);
			Fish.WobbleDegrees = 18.f;
			Fish.bCastShadow = false;
		}

		EvoBuilder::SetObject(Defaults, TEXT("PreviewLevel"), LoadAsset<UObject>(TEXT("/Game/Data/Levels/DA_Level_Prototype")));
		SaveAsset(BP);
	}

	// Starting point for real creature models: assign it to a visual set (CloseUpActorClass) once it has a mesh.
	if (UBlueprint* BP = CreateBlueprint(TEXT("/Game/Blueprints/BP_CreatureCloseUp"), AEvoCreatureActor::StaticClass(), bCreated); BP && bCreated)
	{
		SaveAsset(BP);
	}

	if (UBlueprint* BP = CreateBlueprint(TEXT("/Game/Blueprints/BP_SkyEnvironment"), AEvoSkyEnvironment::StaticClass(), bCreated); BP && bCreated)
	{
		UObject* Defaults = BP->GeneratedClass->GetDefaultObject();
		SetMesh(EvoBuilder::Component<UStaticMeshComponent>(Defaults, TEXT("SunDisk")), LoadAsset<UStaticMesh>(TEXT("/Game/Meshes/SM_LowPolySphere")), LoadAsset<UMaterialInterface>(TEXT("/Game/Materials/M_Sun")));
		SetMesh(EvoBuilder::Component<UStaticMeshComponent>(Defaults, TEXT("SkyDome")), LoadAsset<UStaticMesh>(TEXT("/Game/Meshes/SM_SkyDome")), LoadAsset<UMaterialInterface>(TEXT("/Game/Materials/M_Sky")));
		EvoBuilder::SetObject(Defaults, TEXT("PlanetParameters"), LoadAsset<UMaterialParameterCollection>(TEXT("/Game/Materials/MPC_Planet")));
		SaveAsset(BP);
	}
}

// ------------------------------------------------------------------------------------------------
// Maps

void FEvoContentBuilder::BuildMaps()
{
	auto MakeMap = [this](const TCHAR* PackagePath, const TCHAR* GameMode, const TCHAR* PreviewLevel)
	{
		if (AssetExists(PackagePath))
		{
			return;
		}
		UClass* GameModeClass = LoadBlueprintClass(GameMode);
		UClass* PlanetClass = LoadBlueprintClass(TEXT("/Game/Blueprints/BP_Planet"));
		UClass* SkyClass = LoadBlueprintClass(TEXT("/Game/Blueprints/BP_SkyEnvironment"));
		if (!GameModeClass || !PlanetClass || !SkyClass)
		{
			++Errors;
			return;
		}

		UPackage* Package = CreatePackage(PackagePath);
		UWorld* World = UWorld::CreateWorld(EWorldType::Inactive, false, FName(*AssetName(PackagePath)), Package);
		World->SetFlags(RF_Public | RF_Standalone);
		World->GetWorldSettings()->DefaultGameMode = GameModeClass;

		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AActor* Planet = World->SpawnActor<AActor>(PlanetClass, FTransform::Identity, Params);
		if (Planet)
		{
			Planet->SetActorLabel(TEXT("Planet"));
			EvoBuilder::SetObject(Planet, TEXT("PreviewLevel"), LoadAsset<UObject>(PreviewLevel));
			Planet->RerunConstructionScripts();
		}
		if (AActor* Sky = World->SpawnActor<AActor>(SkyClass, FTransform::Identity, Params))
		{
			Sky->SetActorLabel(TEXT("SkyEnvironment"));
		}
		if (AActor* Start = World->SpawnActor<APlayerStart>(APlayerStart::StaticClass(), FTransform(FVector(0.f, 0.f, 30000.f)), Params))
		{
			Start->SetActorLabel(TEXT("PlayerStart"));
		}

		SaveAsset(World);
		World->DestroyWorld(false);
	};

	MakeMap(TEXT("/Game/Maps/L_Planet"), TEXT("/Game/Blueprints/BP_EvoGameMode"), TEXT("/Game/Data/Levels/DA_Level_Prototype"));
	MakeMap(TEXT("/Game/Maps/L_MainMenu"), TEXT("/Game/Blueprints/BP_MenuGameMode"), TEXT("/Game/Data/Levels/DA_Level_MenuBackground"));
}

// ------------------------------------------------------------------------------------------------
// Project settings (written to Config/DefaultGame.ini)

void FEvoContentBuilder::BuildSettings()
{
	UEvoProjectSettings* Settings = GetMutableDefault<UEvoProjectSettings>();
	Settings->SimulationConfig = TSoftObjectPtr<UEvoSimulationConfig>(FSoftObjectPath(TEXT("/Game/Data/DA_SimulationConfig.DA_SimulationConfig")));
	Settings->GenomeConfig = TSoftObjectPtr<UEvoGenomeConfig>(FSoftObjectPath(TEXT("/Game/Data/DA_Genome.DA_Genome")));
	Settings->BiomeSet = TSoftObjectPtr<UEvoBiomeSet>(FSoftObjectPath(TEXT("/Game/Data/DA_Biomes.DA_Biomes")));
	Settings->DefaultLevel = TSoftObjectPtr<UEvoLevelDefinition>(FSoftObjectPath(TEXT("/Game/Data/Levels/DA_Level_Prototype.DA_Level_Prototype")));
	Settings->Challenges.Reset();
	for (const TCHAR* Name : { TEXT("Glaciation"), TEXT("Archipelago"), TEXT("Refuge") })
	{
		Settings->Challenges.Add(TSoftObjectPtr<UEvoLevelDefinition>(FSoftObjectPath(FString::Printf(TEXT("/Game/Data/Levels/DA_Challenge_%s.DA_Challenge_%s"), Name, Name))));
	}
	Settings->MenuBackgroundLevel = TSoftObjectPtr<UEvoLevelDefinition>(FSoftObjectPath(TEXT("/Game/Data/Levels/DA_Level_MenuBackground.DA_Level_MenuBackground")));
	Settings->PlanetMap = FSoftObjectPath(TEXT("/Game/Maps/L_Planet.L_Planet"));
	Settings->MainMenuMap = FSoftObjectPath(TEXT("/Game/Maps/L_MainMenu.L_MainMenu"));
	Settings->TryUpdateDefaultConfigFile();
}

#undef LOCTEXT_NAMESPACE
