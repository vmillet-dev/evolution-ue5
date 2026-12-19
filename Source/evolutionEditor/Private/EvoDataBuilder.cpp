// Evolution — effects, data assets, input, gameplay Blueprints, maps and project settings.

#include "EvoContentBuilder.h"
#include "EvoBuilderUtils.h"

#include "Core/EvoSettings.h"
#include "Core/EvoInputConfig.h"
#include "Core/EvoGameInstance.h"
#include "Core/EvoGameMode.h"
#include "Core/EvoOrbitCameraPawn.h"
#include "Core/EvoPlayerController.h"
#include "Planet/EvoPlanet.h"
#include "Planet/EvoSkyEnvironment.h"
#include "Powers/EvoPowerDefinition.h"
#include "Powers/EvoPowerEffect.h"
#include "Objectives/EvoLevelDefinition.h"
#include "Objectives/EvoObjective.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoBiomeSet.h"
#include "Genetics/EvoGenomeConfig.h"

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

	static FEvoGenome MakeGenome(float Size, float Speed, float Vision, float Cold, float Heat, float Metabolism, float Hue, int32 Legs = 2)
	{
		FEvoGenome G;
		G.Set(EEvoGene::Size, Size);
		G.Set(EEvoGene::Speed, Speed);
		G.Set(EEvoGene::Vision, Vision);
		G.Set(EEvoGene::ColdTolerance, Cold);
		G.Set(EEvoGene::HeatTolerance, Heat);
		G.Set(EEvoGene::Metabolism, Metabolism);
		G.Hue = Hue;
		G.LegPairs = Legs;
		return G;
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
}

// ------------------------------------------------------------------------------------------------
// Data assets and input

void FEvoContentBuilder::BuildData()
{
	using namespace EvoDataPrivate;
	bool bCreated = false;

	if (UEvoSimulationConfig* Config = NewAsset<UEvoSimulationConfig>(TEXT("/Game/Data/DA_SimulationConfig"), bCreated); bCreated) { SaveAsset(Config); }
	if (UEvoGenomeConfig* Genome = NewAsset<UEvoGenomeConfig>(TEXT("/Game/Data/DA_Genome"), bCreated); bCreated) { SaveAsset(Genome); }
	if (UEvoBiomeSet* Biomes = NewAsset<UEvoBiomeSet>(TEXT("/Game/Data/DA_Biomes"), bCreated); bCreated) { SaveAsset(Biomes); }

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
	UInputAction* TogglePause = MakeAction(TEXT("IA_TogglePause"), EInputActionValueType::Boolean);
	UInputAction* SpeedUp = MakeAction(TEXT("IA_SpeedUp"), EInputActionValueType::Boolean);
	UInputAction* SpeedDown = MakeAction(TEXT("IA_SpeedDown"), EInputActionValueType::Boolean);
	UInputAction* Undo = MakeAction(TEXT("IA_Undo"), EInputActionValueType::Boolean);
	UInputAction* CycleHeatmap = MakeAction(TEXT("IA_CycleHeatmap"), EInputActionValueType::Boolean);
	TArray<UInputAction*> Slots;
	for (int32 Slot = 1; Slot <= 9; ++Slot)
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

		const FKey SlotKeys[9] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine };
		const FKey NumpadKeys[9] = { EKeys::NumPadOne, EKeys::NumPadTwo, EKeys::NumPadThree, EKeys::NumPadFour, EKeys::NumPadFive, EKeys::NumPadSix, EKeys::NumPadSeven, EKeys::NumPadEight, EKeys::NumPadNine };
		for (int32 Slot = 0; Slot < 9; ++Slot)
		{
			Context->MapKey(Slots[Slot], SlotKeys[Slot]);
			Context->MapKey(Slots[Slot], NumpadKeys[Slot]);
		}
		SaveAsset(Context);
	}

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

	// ---- Powers
	struct FPowerSpec
	{
		const TCHAR* Asset; FText Name; FText Description; const TCHAR* Icon; const TCHAR* Effect;
		FLinearColor Color; EEvoPowerEffect Type; float Strength; float Radius; float Cost;
		bool bContinuous; float Repeat; bool bConfirm; bool bUndoable; float Delay;
	};
	const FPowerSpec Specs[] =
	{
		{ TEXT("DA_Power_Water"), LOCTEXT("PowerWater", "Water"), LOCTEXT("PowerWaterDesc", "Digs the ground below sea level: creates seas and lakes, and brings moisture around them."),
			TEXT("T_Icon_Water"), TEXT("BP_FX_Water"), FLinearColor(0.25f, 0.62f, 1.f), EEvoPowerEffect::LowerTerrain, 0.11f, 2.f, 4.f, true, 0.16f, false, true, 0.f },
		{ TEXT("DA_Power_Raise"), LOCTEXT("PowerRaise", "Land"), LOCTEXT("PowerRaiseDesc", "Raises the ground: new land, hills and cold mountains. Undo with Ctrl+Z for 10 seconds."),
			TEXT("T_Icon_Raise"), TEXT("BP_FX_Terrain"), FLinearColor(0.92f, 0.65f, 0.38f), EEvoPowerEffect::RaiseTerrain, 0.1f, 2.f, 3.f, true, 0.16f, false, true, 0.f },
		{ TEXT("DA_Power_Cool"), LOCTEXT("PowerCool", "Cool"), LOCTEXT("PowerCoolDesc", "Lowers the target temperature of a zone; the real temperature follows slowly."),
			TEXT("T_Icon_Cold"), TEXT("BP_FX_Cold"), FLinearColor(0.62f, 0.9f, 1.f), EEvoPowerEffect::ChangeTemperature, -2.5f, 3.f, 3.f, true, 0.25f, false, false, 0.f },
		{ TEXT("DA_Power_Heat"), LOCTEXT("PowerHeat", "Warm"), LOCTEXT("PowerHeatDesc", "Raises the target temperature of a zone; the real temperature follows slowly."),
			TEXT("T_Icon_Heat"), TEXT("BP_FX_Heat"), FLinearColor(1.f, 0.55f, 0.22f), EEvoPowerEffect::ChangeTemperature, 2.5f, 3.f, 3.f, true, 0.25f, false, false, 0.f },
		{ TEXT("DA_Power_Rain"), LOCTEXT("PowerRain", "Rain"), LOCTEXT("PowerRainDesc", "Makes a zone wetter for a while: plants grow on dry land."),
			TEXT("T_Icon_Rain"), TEXT("BP_FX_Rain"), FLinearColor(0.45f, 0.72f, 0.95f), EEvoPowerEffect::ChangeHumidity, 0.18f, 3.f, 4.f, true, 0.3f, false, false, 0.f },
		{ TEXT("DA_Power_Seed"), LOCTEXT("PowerSeed", "Sow"), LOCTEXT("PowerSeedDesc", "Adds plants to a zone (they only last where the climate suits them)."),
			TEXT("T_Icon_Seed"), TEXT("BP_FX_Seed"), FLinearColor(0.48f, 0.92f, 0.42f), EEvoPowerEffect::SeedPlants, 0.3f, 2.f, 3.f, true, 0.25f, false, false, 0.f },
		{ TEXT("DA_Power_Life"), LOCTEXT("PowerLife", "Introduce life"), LOCTEXT("PowerLifeDesc", "Places a group of a brand new herbivore species."),
			TEXT("T_Icon_Life"), TEXT("BP_FX_Life"), FLinearColor(1.f, 0.82f, 0.4f), EEvoPowerEffect::IntroduceSpecies, 1.f, 1.5f, 25.f, false, 0.2f, false, false, 0.f },
		{ TEXT("DA_Power_Meteor"), LOCTEXT("PowerMeteor", "Meteor"), LOCTEXT("PowerMeteorDesc", "Partial extinction: a crater, fire, then fertile ashes and new niches. Click twice to confirm."),
			TEXT("T_Icon_Meteor"), TEXT("BP_FX_Meteor"), FLinearColor(1.f, 0.35f, 0.15f), EEvoPowerEffect::Meteor, 0.45f, 3.f, 40.f, false, 0.2f, true, false, 1.6f },
	};

	TArray<UEvoPowerDefinition*> Powers;
	for (const FPowerSpec& Spec : Specs)
	{
		UEvoPowerDefinition* Power = NewAsset<UEvoPowerDefinition>(FString(TEXT("/Game/Data/Powers/")) + Spec.Asset, bCreated);
		if (bCreated)
		{
			Power->DisplayName = Spec.Name;
			Power->Description = Spec.Description;
			Power->Icon = LoadAsset<UTexture2D>(FString(TEXT("/Game/UI/Icons/")) + Spec.Icon);
			Power->EffectClass = LoadBlueprintClass(FString(TEXT("/Game/VFX/")) + Spec.Effect);
			Power->Color = Spec.Color;
			Power->Effect = Spec.Type;
			Power->Strength = Spec.Strength;
			Power->RadiusCells = Spec.Radius;
			Power->Cost = Spec.Cost;
			Power->bContinuous = Spec.bContinuous;
			Power->RepeatInterval = Spec.Repeat;
			Power->bRequiresConfirmation = Spec.bConfirm;
			Power->bUndoable = Spec.bUndoable;
			Power->ImpactDelay = Spec.Delay;
			if (Spec.Type == EEvoPowerEffect::IntroduceSpecies)
			{
				Power->SpawnCount = 12;
				Power->SpawnGenome = MakeGenome(0.45f, 0.45f, 0.4f, 0.3f, 0.3f, 0.5f, 0.55f);
			}
			SaveAsset(Power);
		}
		Powers.Add(Power);
	}

	// ---- Levels
	UEvoLevelDefinition* Prototype = NewAsset<UEvoLevelDefinition>(TEXT("/Game/Data/Levels/DA_Level_Prototype"), bCreated);
	if (bCreated)
	{
		Prototype->Title = LOCTEXT("ProtoTitle", "First breath");
		Prototype->Description = LOCTEXT("ProtoDesc", "An arid planet with a single sea and one herbivore species. Make life thrive, then help it face the cold.");
		Prototype->Seed = 2026;
		Prototype->Planet.GridSubdivisions = 16;
		Prototype->Planet.OceanCoverage = 0.3f;
		Prototype->Planet.NoiseFrequency = 1.25f;
		Prototype->Planet.RidgeStrength = 0.4f;
		Prototype->Planet.LandExponent = 1.5f;
		Prototype->Planet.InitialPlantFraction = 0.5f;
		Prototype->Planet.HumidityScale = 0.8f;

		FEvoSpeciesSpawn& Founders = Prototype->InitialSpecies.AddDefaulted_GetRef();
		Founders.Genome = MakeGenome(0.4f, 0.4f, 0.35f, 0.22f, 0.3f, 0.5f, 0.93f);
		Founders.Count = 22;
		Founders.SpreadRadius = 2.5f;

		UEvoObjective_Population* Population = NewObject<UEvoObjective_Population>(Prototype);
		Population->TargetPopulation = 300;
		Population->Description = LOCTEXT("ObjPopulation", "Reach 300 creatures in one species");
		Population->EnergyReward = 30.f;
		Prototype->Objectives.Add(Population);

		UEvoObjective_TemperatureTolerance* Cold = NewObject<UEvoObjective_TemperatureTolerance>(Prototype);
		Cold->TargetTemperature = -10.f;
		Cold->RequiredIndividuals = 25;
		Cold->Description = LOCTEXT("ObjCold", "Evolve a species that survives -10 \u00B0C");
		Cold->EnergyReward = 40.f;
		Cold->ClimateDriftPerMinute = -1.6f;
		Cold->MaxClimateDrift = 14.f;
		Prototype->Objectives.Add(Cold);

		for (UEvoPowerDefinition* Power : Powers)
		{
			Prototype->Powers.Add(Power);
		}
		Prototype->StartingEnergy = 60.f;
		Prototype->MaxEnergy = 100.f;
		Prototype->EnergyRegenPerSecond = 0.8f;

		auto AddHint = [Prototype](const FText& Text, float Delay, int32 ObjectiveIndex, float Duration)
		{
			FEvoTutorialHint& Hint = Prototype->Hints.AddDefaulted_GetRef();
			Hint.Text = Text;
			Hint.Delay = Delay;
			Hint.ObjectiveIndex = ObjectiveIndex;
			Hint.Duration = Duration;
		};
		AddHint(LOCTEXT("Hint1", "Welcome, gardener god. Right-drag to turn the planet, scroll to zoom in on your first creatures."), 2.f, 0, 10.f);
		AddHint(LOCTEXT("Hint2", "Life needs water: press 1 and hold the left button on dry land to dig a lake. The shores turn green."), 14.f, 0, 13.f);
		AddHint(LOCTEXT("Hint3", "Press 6 to sow plants, 5 to bring rain, and speed up time with the x10 button."), 32.f, 0, 12.f);
		AddHint(LOCTEXT("Hint4", "The great cold is coming: the whole planet cools down. Cool the zones where your creatures live (3) to speed up the selection of thick fur, or warm a refuge (4) if they suffer too much."), 3.f, 1, 16.f);
		AddHint(LOCTEXT("Hint5", "Watch the cold tolerance bar in the inspector (right) and the journal: adaptation takes a few minutes at x10."), 30.f, 1, 14.f);
		SaveAsset(Prototype);
	}

	UEvoLevelDefinition* Background = NewAsset<UEvoLevelDefinition>(TEXT("/Game/Data/Levels/DA_Level_MenuBackground"), bCreated);
	if (bCreated)
	{
		Background->Title = LOCTEXT("MenuTitle", "Main menu planet");
		Background->Seed = 77;
		Background->Planet.OceanCoverage = 0.42f;
		Background->Planet.InitialPlantFraction = 0.85f;
		Background->Planet.HumidityScale = 1.1f;
		Background->bUseDivineEnergy = false;
		Background->bIsBackgroundLevel = true;
		const float Hues[3] = { 0.93f, 0.55f, 0.12f };
		for (const float Hue : Hues)
		{
			FEvoSpeciesSpawn& Spawn = Background->InitialSpecies.AddDefaulted_GetRef();
			Spawn.Genome = MakeGenome(FMath::Frac(Hue * 3.f), 0.5f, 0.4f, 0.3f, 0.3f, 0.5f, Hue, Hue > 0.5f ? 2 : 3);
			Spawn.Count = 30;
		}
		SaveAsset(Background);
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

		UMaterialInterface* Vegetation = Material(TEXT("M_Vegetation"));
		SetMesh(EvoBuilder::Component<UStaticMeshComponent>(Defaults, TEXT("PineTrees")), Mesh(TEXT("SM_TreePine")), Vegetation);
		SetMesh(EvoBuilder::Component<UStaticMeshComponent>(Defaults, TEXT("RoundTrees")), Mesh(TEXT("SM_TreeRound")), Vegetation);
		SetMesh(EvoBuilder::Component<UStaticMeshComponent>(Defaults, TEXT("Bushes")), Mesh(TEXT("SM_Bush")), Vegetation);

		UMaterialInterface* Creature = Material(TEXT("M_Creature"));
		SetMesh(EvoBuilder::Component<UStaticMeshComponent>(Defaults, TEXT("CreatureBodies")), Mesh(TEXT("SM_CreatureBody")), Creature);
		SetMesh(EvoBuilder::Component<UStaticMeshComponent>(Defaults, TEXT("CreatureHeads")), Mesh(TEXT("SM_CreatureHead")), Creature);
		SetMesh(EvoBuilder::Component<UStaticMeshComponent>(Defaults, TEXT("CreatureEyes")), Mesh(TEXT("SM_LowPolySphere")), Material(TEXT("M_CreatureEye")));
		SetMesh(EvoBuilder::Component<UStaticMeshComponent>(Defaults, TEXT("CreaturePupils")), Mesh(TEXT("SM_LowPolySphere")), Material(TEXT("M_CreaturePupil")));
		SetMesh(EvoBuilder::Component<UStaticMeshComponent>(Defaults, TEXT("CreatureEars")), Mesh(TEXT("SM_Cone")), Creature);
		SetMesh(EvoBuilder::Component<UStaticMeshComponent>(Defaults, TEXT("CreatureLegs")), Mesh(TEXT("SM_CreatureLeg")), Creature);
		SetMesh(EvoBuilder::Component<UStaticMeshComponent>(Defaults, TEXT("CreatureTails")), Mesh(TEXT("SM_Cone")), Creature);
		SetMesh(EvoBuilder::Component<UStaticMeshComponent>(Defaults, TEXT("CloudPuffs")), Mesh(TEXT("SM_CloudPuff")), Material(TEXT("M_Cloud")));

		EvoBuilder::SetObject(Defaults, TEXT("PreviewLevel"), LoadAsset<UObject>(TEXT("/Game/Data/Levels/DA_Level_Prototype")));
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
	Settings->MenuBackgroundLevel = TSoftObjectPtr<UEvoLevelDefinition>(FSoftObjectPath(TEXT("/Game/Data/Levels/DA_Level_MenuBackground.DA_Level_MenuBackground")));
	Settings->PlanetMap = FSoftObjectPath(TEXT("/Game/Maps/L_Planet.L_Planet"));
	Settings->MainMenuMap = FSoftObjectPath(TEXT("/Game/Maps/L_MainMenu.L_MainMenu"));
	Settings->TryUpdateDefaultConfigFile();
}

#undef LOCTEXT_NAMESPACE
