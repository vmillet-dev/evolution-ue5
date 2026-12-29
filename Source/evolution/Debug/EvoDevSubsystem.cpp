// Evolution — development tools.

#include "Debug/EvoDevSubsystem.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoBiomeSet.h"
#include "Environment/EvoEnvironmentFactor.h"
#include "Ecology/EvoFoodResource.h"
#include "Simulation/EvoSpeciesArchetype.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Powers/EvoPowerDefinition.h"
#include "Simulation/EvoLevelDefinition.h"
#include "Planet/EvoPlanet.h"
#include "Simulation/EvoHexGrid.h"
#include "Planet/EvoOrbitCameraPawn.h"
#include "Game/EvoPlayerController.h"
#include "UI/EvoHUDWidget.h"
#include "UI/EvoBirthPageWidget.h"
#include "UI/EvoObserveWidget.h"
#include "Planet/EvoSkyEnvironment.h"
#include "Planet/EvoVegetationComponent.h"
#include "Planet/EvoGroundCoverComponent.h"
#include "Planet/EvoCellParticlesComponent.h"
#include "Planet/EvoAmbientLifeComponent.h"
#include "Creatures/EvoCreatureRendererComponent.h"
#include "UI/EvoPlaceReading.h"
#include "Misc/App.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Genetics/EvoInnovationDefinition.h"
#include "Narrative/EvoJournalSubsystem.h"
#include "Save/EvoSaveSubsystem.h"
#include "Save/EvoSaveGame.h"
#include "Kismet/GameplayStatics.h"
#include "Algo/Reverse.h"
#include "UObject/Package.h"
#include "Engine/GameInstance.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "UnrealClient.h"
#include "Camera/PlayerCameraManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/CommandLine.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Misc/DateTime.h"

namespace EvoDevPrivate
{
	static FVector DirectionFromLatLon(float Latitude, float Longitude)
	{
		const float Lat = FMath::DegreesToRadians(Latitude);
		const float Lon = FMath::DegreesToRadians(Longitude);
		return FVector(FMath::Cos(Lat) * FMath::Cos(Lon), FMath::Cos(Lat) * FMath::Sin(Lon), FMath::Sin(Lat));
	}

	static AEvoPlanet* FindPlanet(UWorld* World)
	{
		for (TActorIterator<AEvoPlanet> It(World); It; ++It) { return *It; }
		return nullptr;
	}

	static AEvoOrbitCameraPawn* FindCamera(UWorld* World)
	{
		for (TActorIterator<AEvoOrbitCameraPawn> It(World); It; ++It) { return *It; }
		return nullptr;
	}

	static float ArgFloat(const TArray<FString>& Args, int32 Index, float Default)
	{
		return Args.IsValidIndex(Index) ? FCString::Atof(*Args[Index]) : Default;
	}

	// Defined with the bench helpers below.
	static FString FormatLayers(const UEvoSimulationSubsystem& Simulation, const FEvoHabitatMeasures& M);
	static FString FormatBiomes(const UEvoSimulationSubsystem& Simulation, const FEvoHabitatMeasures& M);
}

#if !UE_BUILD_SHIPPING
using namespace EvoDevPrivate;

static FAutoConsoleCommandWithWorldAndArgs GEvoCameraCommand(TEXT("evo.Camera"), TEXT("evo.Camera <altitude> [latitude longitude]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (AEvoOrbitCameraPawn* Camera = FindCamera(World))
		{
			Camera->JumpTo(DirectionFromLatLon(ArgFloat(Args, 1, 25.f), ArgFloat(Args, 2, 30.f)), ArgFloat(Args, 0, 2.f));
		}
	}));

// A warm low coast (land cell next to the sea), the camera centred on the water line: breakers, swash and spray (shore.txt).
static FAutoConsoleCommandWithWorldAndArgs GEvoViewShoreCommand(TEXT("evo.ViewShore"), TEXT("evo.ViewShore <altitude> [index]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		UEvoSimulationSubsystem* Simulation = World ? World->GetSubsystem<UEvoSimulationSubsystem>() : nullptr;
		AEvoPlanet* Planet = FindPlanet(World);
		if (!Simulation || !Simulation->HasWorld() || !Planet)
		{
			return;
		}
		const TArray<float>& Altitudes = Simulation->GetAltitudes();
		const TArray<float>& Temperatures = Simulation->GetTemperatures();
		const FEvoHexGrid& Grid = Simulation->GetGrid();
		struct FShore { float Score; int32 Land; int32 Sea; };
		TArray<FShore> Shores;
		for (int32 Cell = 0; Cell < Simulation->GetNumCells(); ++Cell)
		{
			if (Altitudes[Cell] < 0.f || Altitudes[Cell] > 0.12f || Temperatures[Cell] < 8.f)
			{
				continue;
			}
			int32 Sea = INDEX_NONE, SeaCount = 0;
			for (const int32 Neighbor : Grid.GetNeighbors(Cell))
			{
				if (Altitudes[Neighbor] < 0.f)
				{
					++SeaCount;
					Sea = (Sea == INDEX_NONE || Altitudes[Neighbor] > Altitudes[Sea]) ? Neighbor : Sea;
				}
			}
			if (Sea != INDEX_NONE)
			{
				// Straight gentle coasts first (two or three sea neighbours, low land: a beach).
				Shores.Add({ -FMath::Abs(SeaCount - 2.5f) - Altitudes[Cell] * 5.f, Cell, Sea });
			}
		}
		if (Shores.IsEmpty())
		{
			UE_LOG(LogEvolution, Warning, TEXT("evo.ViewShore: no warm low coast"));
			return;
		}
		Shores.Sort([](const FShore& A, const FShore& B) { return A.Score != B.Score ? A.Score > B.Score : A.Land < B.Land; });
		const FShore& Pick = Shores[FMath::Clamp(FMath::RoundToInt(ArgFloat(Args, 1, 0.f)), 0, Shores.Num() - 1)];
		const FVector Direction = (Planet->GetCellNormal(Pick.Land) + Planet->GetCellNormal(Pick.Sea)).GetSafeNormal();
		for (TActorIterator<AEvoSkyEnvironment> It(World); It; ++It) { It->PointSunAt((Direction + FVector(0.f, 0.f, 0.35f)).GetSafeNormal()); }
		if (AEvoOrbitCameraPawn* Camera = FindCamera(World))
		{
			Camera->StopFollowing();
			Camera->JumpTo(Direction, ArgFloat(Args, 0, 0.1f));
		}
		UE_LOG(LogEvolution, Display, TEXT("evo.ViewShore: land cell %d (altitude %.3f), sea cell %d, %d coasts"), Pick.Land, Altitudes[Pick.Land], Pick.Sea, Shores.Num());
	}));

static FAutoConsoleCommandWithWorldAndArgs GEvoSpeedCommand(TEXT("evo.Speed"), TEXT("evo.Speed <0|1|10|100>"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (UEvoSimulationSubsystem* Simulation = World ? World->GetSubsystem<UEvoSimulationSubsystem>() : nullptr)
		{
			const int32 Speed = FMath::RoundToInt(ArgFloat(Args, 0, 1.f));
			Simulation->SetTimeSpeed(Speed <= 0 ? EEvoTimeSpeed::Paused : Speed < 10 ? EEvoTimeSpeed::Normal : Speed < 100 ? EEvoTimeSpeed::Fast : EEvoTimeSpeed::VeryFast);
		}
	}));

static FAutoConsoleCommandWithWorldAndArgs GEvoPowerCommand(TEXT("evo.Power"), TEXT("evo.Power <slot> <latitude> <longitude> [repeat]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		UEvoPowerSubsystem* Powers = World ? World->GetSubsystem<UEvoPowerSubsystem>() : nullptr;
		UEvoSimulationSubsystem* Simulation = World ? World->GetSubsystem<UEvoSimulationSubsystem>() : nullptr;
		if (!Powers || !Simulation || !Simulation->HasWorld())
		{
			return;
		}
		const int32 Slot = FMath::RoundToInt(ArgFloat(Args, 0, 1.f)) - 1;
		if (!Powers->GetAvailablePowers().IsValidIndex(Slot))
		{
			return;
		}
		// "herd" instead of latitude / longitude: the most crowded cell.
		const bool bHerd = Args.IsValidIndex(1) && Args[1].Equals(TEXT("herd"), ESearchCase::IgnoreCase);
		int32 Cell = INDEX_NONE;
		if (bHerd)
		{
			const TArray<uint16>& Counts = Simulation->GetCreatureCounts();
			for (int32 Index = 0; Index < Counts.Num(); ++Index)
			{
				Cell = (Counts[Index] > 0 && (Cell == INDEX_NONE || Counts[Index] > Counts[Cell])) ? Index : Cell;
			}
			if (Cell == INDEX_NONE)
			{
				return;
			}
		}
		else
		{
			Cell = Simulation->GetGrid().FindNearestCell(FVector3f(DirectionFromLatLon(ArgFloat(Args, 1, 0.f), ArgFloat(Args, 2, 0.f))));
		}
		const int32 Repeat = FMath::Max(1, FMath::RoundToInt(ArgFloat(Args, bHerd ? 2 : 3, 1.f)));
		for (int32 Index = 0; Index < Repeat; ++Index)
		{
			FText Reason;
			Powers->AddEnergy(Powers->GetAvailablePowers()[Slot]->Cost);
			if (!Powers->ExecutePower(Powers->GetAvailablePowers()[Slot], Cell, Reason))
			{
				UE_LOG(LogEvolution, Warning, TEXT("evo.Power failed: %s"), *Reason.ToString());
			}
		}
	}));

static FAutoConsoleCommandWithWorldAndArgs GEvoHeatmapCommand(TEXT("evo.Heatmap"), TEXT("evo.Heatmap <0..4>"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (AEvoPlanet* Planet = FindPlanet(World))
		{
			Planet->SetHeatmapLayer(FMath::Max(0, FMath::RoundToInt(ArgFloat(Args, 0, 0.f))));
		}
	}));

static FAutoConsoleCommandWithWorldAndArgs GEvoFollowCommand(TEXT("evo.Follow"), TEXT("evo.Follow: follow a creature"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		const UEvoSimulationSubsystem* Simulation = World ? World->GetSubsystem<UEvoSimulationSubsystem>() : nullptr;
		AEvoPlayerController* Controller = World ? Cast<AEvoPlayerController>(World->GetFirstPlayerController()) : nullptr;
		if (Simulation && Controller && Simulation->GetCreatures().Num() > 0)
		{
			const int32 Index = FMath::Clamp(FMath::RoundToInt(ArgFloat(Args, 0, 0.f)), 0, Simulation->GetCreatures().Num() - 1);
			Controller->FollowCreature(Simulation->GetCreatures()[Index].Id);
		}
	}));

static FAutoConsoleCommandWithWorldAndArgs GEvoSkipCommand(TEXT("evo.Skip"), TEXT("evo.Skip <seconds>: simulate instantly"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (UEvoSimulationSubsystem* Simulation = World ? World->GetSubsystem<UEvoSimulationSubsystem>() : nullptr)
		{
			Simulation->RunHeadless(ArgFloat(Args, 0, 60.f));
		}
	}));

static FAutoConsoleCommandWithWorldAndArgs GEvoLineageCommand(TEXT("evo.Lineage"), TEXT("evo.Lineage [speciesId]: log lineage records and individual identities"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		UEvoDevSubsystem::LogLineage(World, Args.IsValidIndex(0) ? FCString::Atoi(*Args[0]) : INDEX_NONE);
	}));

static FAutoConsoleCommandWithWorldAndArgs GEvoGalleryCommand(TEXT("evo.Gallery"), TEXT("evo.Gallery [speciesId|close]: open the species tree and the gallery of ancestors (default: the deepest living lineage), or close it"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		const UEvoSimulationSubsystem* Simulation = World ? World->GetSubsystem<UEvoSimulationSubsystem>() : nullptr;
		AEvoPlayerController* Controller = World ? Cast<AEvoPlayerController>(World->GetFirstPlayerController()) : nullptr;
		if (!Simulation || !Controller || !Controller->GetHUDWidget()) { return; }
		if (Args.IsValidIndex(0) && Args[0].Equals(TEXT("close"), ESearchCase::IgnoreCase))
		{
			// Whatever led to it: the world again, and nobody waits any more.
			Controller->GetHUDWidget()->GetBirthPage()->Forget();
			if (Controller->GetHUDWidget()->IsPageOpen()) { Controller->GetHUDWidget()->ClosePages(); }
			else { Controller->GetHUDWidget()->CloseDialog(); }
			return;
		}
		int32 SpeciesId = Args.IsValidIndex(0) && Args[0].IsNumeric() ? FCString::Atoi(*Args[0]) : INDEX_NONE;
		if (Args.IsValidIndex(0) && !Args[0].IsNumeric())
		{
			const FEvoSpecies* Named = Simulation->GetAllSpecies().FindByPredicate([&](const FEvoSpecies& S) { return S.Name.ToString() == Args[0]; });
			SpeciesId = Named ? Named->Id : INDEX_NONE;
		}
		else if (!Args.IsValidIndex(0))
		{
			for (const FEvoSpecies& S : Simulation->GetAllSpecies())
			{
				const FEvoSpecies* Best = Simulation->FindSpecies(SpeciesId);
				if (!S.bExtinct && (!Best || S.LineageDepth > Best->LineageDepth)) { SpeciesId = S.Id; }
			}
		}
		const FEvoSpecies* Shown = Simulation->FindSpecies(SpeciesId);
		if (!Shown) { UE_LOG(LogEvolution, Warning, TEXT("evo.Gallery: no species %d"), SpeciesId); return; }
		Controller->SetInspectedSpecies(SpeciesId);
		Controller->GetHUDWidget()->ShowLineage(SpeciesId);
		UE_LOG(LogEvolution, Display, TEXT("evo.Gallery: %s (%d species in the tree, depth %d)"), *Shown->Name.ToString(),
			Simulation->GetAllSpecies().Num(), Shown->LineageDepth);
	}));

static FAutoConsoleCommandWithWorldAndArgs GEvoCreatureCommand(TEXT("evo.Creature"), TEXT("evo.Creature [index]: log a creature's genotype, phenotype and performance by biome"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		UEvoDevSubsystem::LogCreature(World, Args.IsValidIndex(0) ? FCString::Atoi(*Args[0]) : 0);
	}));

static FAutoConsoleCommandWithWorldAndArgs GEvoTestTraitsCommand(TEXT("evo.TestTraits"), TEXT("evo.TestTraits: self-test of phenotype traits on a temporary copy of the genome config"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		UEvoDevSubsystem::TestTraits(World);
	}));

static FAutoConsoleCommandWithWorldAndArgs GEvoSelectionCommand(TEXT("evo.Selection"), TEXT("evo.Selection [speciesId]: log the selection report of the living species (or one)"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		UEvoDevSubsystem::LogSelection(World, Args.IsValidIndex(0) ? FCString::Atoi(*Args[0]) : INDEX_NONE);
	}));

static FAutoConsoleCommandWithWorldAndArgs GEvoConfigCommand(TEXT("evo.Config"), TEXT("evo.Config <property> [value]: read or set a number of the simulation config for this session (tests, control runs); Food.<Id>.<property> for a food resource"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		const UEvoSimulationSubsystem* Simulation = World ? World->GetSubsystem<UEvoSimulationSubsystem>() : nullptr;
		UObject* Container = Simulation ? Simulation->GetConfig() : nullptr;
		FString Name = Args.IsValidIndex(0) ? Args[0] : FString();
		FString Prefix, Rest, FoodId;
		if (Container && Name.Split(TEXT("."), &Prefix, &Rest) && Prefix == TEXT("Food") && Rest.Split(TEXT("."), &FoodId, &Name))
		{
			// A food resource of the config: Food.<Id>.<property>.
			Container = const_cast<UEvoFoodResource*>(Simulation->GetFood(Simulation->FindFood(FName(*FoodId))));
		}
		// A path through structs: Fields.Calendar.SeasonTilt, Thermal.HeatingCost (phase 7E-2).
		TArray<FString> Path;
		Name.ParseIntoArray(Path, TEXT("."));
		const UStruct* Owner = Container ? Container->GetClass() : nullptr;
		void* Data = Container;
		FProperty* Property = nullptr;
		for (int32 Part = 0; Owner && Part < Path.Num(); ++Part)
		{
			Property = FindFProperty<FProperty>(Owner, FName(*Path[Part]));
			if (!Property) { break; }
			if (Part + 1 < Path.Num())
			{
				const FStructProperty* Struct = CastField<FStructProperty>(Property);
				Data = Struct ? Struct->ContainerPtrToValuePtr<void>(Data) : nullptr;
				Owner = Struct ? Struct->Struct.Get() : nullptr;
				Property = nullptr;
			}
		}
		if (!Property || !Data)
		{
			UE_LOG(LogEvolution, Warning, TEXT("evo.Config: unknown property %s"), Args.IsValidIndex(0) ? *Args[0] : TEXT("-"));
			return;
		}
		void* Value = Property->ContainerPtrToValuePtr<void>(Data);
		if (Args.IsValidIndex(1))
		{
			if (const FFloatProperty* Float = CastField<FFloatProperty>(Property)) { Float->SetPropertyValue(Value, FCString::Atof(*Args[1])); }
			else if (const FIntProperty* Int = CastField<FIntProperty>(Property)) { Int->SetPropertyValue(Value, FCString::Atoi(*Args[1])); }
			else if (const FBoolProperty* Bool = CastField<FBoolProperty>(Property)) { Bool->SetPropertyValue(Value, FCString::ToBool(*Args[1])); }
			else { UE_LOG(LogEvolution, Warning, TEXT("evo.Config: %s is not a number"), *Args[0]); return; }
		}
		FString Text;
		Property->ExportTextItem_Direct(Text, Value, nullptr, nullptr, PPF_None);
		UE_LOG(LogEvolution, Display, TEXT("evo.Config: %s = %s"), *Args[0], *Text);
	}));

static FAutoConsoleCommandWithWorldAndArgs GEvoEventsCommand(TEXT("evo.Events"), TEXT("evo.Events [count] [speciesId]: log the last structured events and check the history"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		UEvoDevSubsystem::LogEvents(World, Args.IsValidIndex(0) ? FCString::Atoi(*Args[0]) : 20, Args.IsValidIndex(1) ? FCString::Atoi(*Args[1]) : INDEX_NONE);
	}));

static FAutoConsoleCommandWithWorldAndArgs GEvoChecksumCommand(TEXT("evo.Checksum"), TEXT("evo.Checksum: log the hash of the simulation state"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (const UEvoSimulationSubsystem* Simulation = World ? World->GetSubsystem<UEvoSimulationSubsystem>() : nullptr)
		{
			UE_LOG(LogEvolution, Display, TEXT("evo.Checksum: t=%.1fs %d creatures checksum=%08x fields=%08x"), Simulation->GetSimTime(), Simulation->GetTotalPopulation(), Simulation->ComputeStateChecksum(), Simulation->ComputeFieldChecksum());
		}
	}));

static FAutoConsoleCommandWithWorldAndArgs GEvoSaveRemappedCommand(TEXT("evo.SaveRemapped"), TEXT("evo.SaveRemapped [slot]: save with reversed gene / module layouts plus unknown entries (test of the save remapping)"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		UEvoSaveSubsystem* Saves = (World && World->GetGameInstance()) ? World->GetGameInstance()->GetSubsystem<UEvoSaveSubsystem>() : nullptr;
		const FString Slot = Args.IsValidIndex(0) ? Args[0] : FString(TEXT("EvoRemapped"));
		UEvoSaveGame* Save = (Saves && Saves->SaveWorldToSlot(World, Slot)) ? Cast<UEvoSaveGame>(UGameplayStatics::LoadGameFromSlot(Slot, 0)) : nullptr;
		if (!Save)
		{
			UE_LOG(LogEvolution, Warning, TEXT("evo.SaveRemapped %s: FAILED"), *Slot);
			return;
		}
		// As if the save came from a game whose genome config listed its genes and modules differently.
		FEvoSimulationSnapshot& Snapshot = Save->Simulation;
		TArray<FName> Genes = Snapshot.GeneLayout;
		TArray<FName> Modules = Snapshot.ModuleLayout;
		Algo::Reverse(Genes);
		Algo::Reverse(Modules);
		Genes.Insert(TEXT("RemapTestGene"), 0);
		Modules.Insert(TEXT("RemapTestModule"), 0);
		FEvoGenomeRemap Remap = FEvoGenomeRemap::Make(Snapshot.GeneLayout, Snapshot.ModuleLayout, Genes, Modules);
		Remap.GeneFill[0] = 0.123f;
		Remap.ModuleFill[0] = 1;
		UEvoSimulationSubsystem::RemapSnapshot(Snapshot, Remap);
		Snapshot.GeneLayout = Genes;
		Snapshot.ModuleLayout = Modules;
		const bool bSaved = UGameplayStatics::SaveGameToSlot(Save, Slot, 0);
		UE_LOG(LogEvolution, Display, TEXT("evo.SaveRemapped %s: %s (%d genes, %d modules in the saved layout)"), *Slot, bSaved ? TEXT("OK") : TEXT("FAILED"), Genes.Num(), Modules.Num());
	}));

static FAutoConsoleCommandWithWorldAndArgs GEvoSaveCommand(TEXT("evo.Save"), TEXT("evo.Save [slot]: save the world (default slot EvoDev, never the player slot)"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		UEvoSaveSubsystem* Saves = (World && World->GetGameInstance()) ? World->GetGameInstance()->GetSubsystem<UEvoSaveSubsystem>() : nullptr;
		const FString Slot = Args.IsValidIndex(0) ? Args[0] : FString(TEXT("EvoDev"));
		const bool bSaved = Saves && Saves->SaveWorldToSlot(World, Slot);
		UE_LOG(LogEvolution, Display, TEXT("evo.Save %s: %s"), *Slot, bSaved ? TEXT("OK") : TEXT("FAILED"));
	}));

static FAutoConsoleCommandWithWorldAndArgs GEvoLoadCommand(TEXT("evo.Load"), TEXT("evo.Load [slot]: load a saved world (default slot EvoDev)"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		UEvoSaveSubsystem* Saves = (World && World->GetGameInstance()) ? World->GetGameInstance()->GetSubsystem<UEvoSaveSubsystem>() : nullptr;
		const FString Slot = Args.IsValidIndex(0) ? Args[0] : FString(TEXT("EvoDev"));
		const bool bLoaded = Saves && Saves->LoadWorldFromSlot(World, Slot);
		UE_LOG(LogEvolution, Display, TEXT("evo.Load %s: %s"), *Slot, bLoaded ? TEXT("OK") : TEXT("FAILED"));
	}));

static FAutoConsoleCommandWithWorldAndArgs GEvoCoolHerdCommand(TEXT("evo.CoolHerd"), TEXT("evo.CoolHerd <degrees> <radius>: cool the area around the main herd"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		UEvoSimulationSubsystem* Simulation = World ? World->GetSubsystem<UEvoSimulationSubsystem>() : nullptr;
		if (!Simulation || Simulation->GetCreatures().Num() == 0)
		{
			return;
		}
		TArray<int32> Cells;
		TArray<float> Weights;
		Simulation->GetGrid().GatherCellsInRadius(Simulation->GetCreatures()[0].Cell, ArgFloat(Args, 1, 5.f), Cells, Weights);
		Simulation->AddTemperatureOffset(Cells, Weights, ArgFloat(Args, 0, -20.f), false);
		UE_LOG(LogEvolution, Display, TEXT("Cooled %d cells by %.0f degrees"), Cells.Num(), ArgFloat(Args, 0, -20.f));
	}));

static FAutoConsoleCommandWithWorldAndArgs GEvoDriftCommand(TEXT("evo.Drift"), TEXT("evo.Drift <degrees per minute> <max>: global climate change"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (UEvoSimulationSubsystem* Simulation = World ? World->GetSubsystem<UEvoSimulationSubsystem>() : nullptr)
		{
			Simulation->SetClimateDrift(ArgFloat(Args, 0, -2.f), ArgFloat(Args, 1, 15.f));
		}
	}));

static FAutoConsoleCommandWithWorldAndArgs GEvoGlidingCommand(TEXT("evo.Gliding"), TEXT("evo.Gliding: report realized glides and individual prerequisites"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		const UEvoSimulationSubsystem* Sim = World ? World->GetSubsystem<UEvoSimulationSubsystem>() : nullptr;
		if (!Sim || !Sim->GetConfig() || !Sim->GetConfig()->Gliding)
		{
			return;
		}
		for (const FEvoSpecies& S : Sim->GetAllSpecies())
		{
			const FEvoGlidingPotential P = Sim->GetGlidingPotential(S.Id);
			UE_LOG(LogEvolution, Display, TEXT("Gliding #%d %s: level=%d module=%d trait=%d habitat=%d together=%d landings=%d"),
				S.Id, *S.Name.ToString(), P.BestLevel, P.WithModule, P.WithTrait, P.InHabitat, P.Ready, S.Glides);
		}
		for (const FEvoCreature& C : Sim->GetCreatures())
		{
			if (C.State == EEvoCreatureState::Gliding)
			{
				UE_LOG(LogEvolution, Display, TEXT("In flight #%d species=%d from=%d to=%d layer=%d progress=%.3f"), C.Id, C.SpeciesId, C.Cell, C.TargetCell, C.TargetLayer, C.MoveProgress);
			}
		}
	}));

static FAutoConsoleCommandWithWorldAndArgs GEvoTestGlidingCommand(TEXT("evo.TestGliding"), TEXT("evo.TestGliding: test an airborne animal and controls on copies, after evo.FindGlide"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		const UEvoSimulationSubsystem* Sim = World ? World->GetSubsystem<UEvoSimulationSubsystem>() : nullptr;
		const UEvoGenomeConfig* Genome = Sim ? Sim->GetGenomeConfig() : nullptr;
		const UEvoInnovationDefinition* Def = Sim && Sim->GetConfig() ? Sim->GetConfig()->Gliding.Get() : nullptr;
		const FEvoCreature* Flyer = Sim ? Sim->GetCreatures().FindByPredicate([](const FEvoCreature& C) { return C.State == EEvoCreatureState::Gliding; }) : nullptr;
		if (!Genome || !Def || !Flyer)
		{
			UE_LOG(LogEvolution, Display, TEXT("evo.TestGliding: FAILED (no flight to test)"));
			return;
		}
		int32 Failures = 0;
		auto Check = [&Failures](const TCHAR* Label, bool bPassed)
		{
			Failures += !bPassed;
			UE_LOG(LogEvolution, Display, TEXT("  %s %s"), bPassed ? TEXT("PASS") : TEXT("FAIL"), Label);
		};
		FEvoCreature Control = *Flyer;
		Control.State = EEvoCreatureState::Walking;
		Check(TEXT("eligible at take-off"), Sim->CanLaunchGlide(Control));
		Check(TEXT("faster than moving along branches"), Sim->GetCreatureMoveRate(*Flyer) > Sim->GetCreatureMoveRate(Control));
		Check(TEXT("out of hunting reach only in the air"), !Flyer->IsInHuntingReach(Flyer->Layer) && Control.IsInHuntingReach(Flyer->Layer));
		Control.Genome.SetModule(Genome->FindModule(Def->RequiredModule), Def->MinLevel - 1);
		Control.Phenotype = Sim->ComputePhenotype(Control.Genome, Control.Archetype);
		Check(TEXT("insufficient membrane"), !Sim->CanLaunchGlide(Control));
		Check(TEXT("membrane costs basal energy"), Control.Phenotype.BaseBurn < Flyer->Phenotype.BaseBurn);
		Control = *Flyer;
		Control.Genome.Set(Genome->FindGene(Genome->ClimbingGene), 0.f);
		Control.Phenotype = Sim->ComputePhenotype(Control.Genome, Control.Archetype);
		Check(TEXT("insufficient climbing"), !Sim->CanLaunchGlide(Control));
		Control = *Flyer;
		Control.Cell = Sim->GetTreeCover().IndexOfByPredicate([](float Cover) { return Cover == 0.f; });
		Check(TEXT("no canopy"), Control.Cell != INDEX_NONE && !Sim->CanLaunchGlide(Control));
		UE_LOG(LogEvolution, Display, TEXT("evo.TestGliding: %s (%d failure(s))"), Failures == 0 ? TEXT("PASSED") : TEXT("FAILED"), Failures);
	}));

static FAutoConsoleCommandWithWorldAndArgs GEvoNewGameCommand(TEXT("evo.NewGame"), TEXT("evo.NewGame <seed>: restart the level with this seed, paused"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		UEvoSimulationSubsystem* Sim = World ? World->GetSubsystem<UEvoSimulationSubsystem>() : nullptr;
		if (!Sim || !Sim->GetLevel() || Args.IsEmpty()) { return; }
		Sim->StartNewGame(Sim->GetLevel(), FCString::Atoi(*Args[0]));
		Sim->SetTimeSpeed(EEvoTimeSpeed::Paused);
		UE_LOG(LogEvolution, Display, TEXT("evo.NewGame: seed %d"), Sim->GetSeed());
	}));

static FAutoConsoleCommandWithWorldAndArgs GEvoBenchRunCommand(TEXT("evo.BenchRun"), TEXT("evo.BenchRun <minutes> [predatorMinute]: simulate until that minute with the predator rule of evo.Bench (watch a bench game at any moment)"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		UEvoSimulationSubsystem* Sim = World ? World->GetSubsystem<UEvoSimulationSubsystem>() : nullptr;
		if (!Sim || !Sim->HasWorld()) { return; }
		const int32 Minutes = FMath::CeilToInt(ArgFloat(Args, 0, 10.f));
		const int32 PredatorMinute = FMath::RoundToInt(ArgFloat(Args, 1, 0.f));
		const int32 StepsPerMinute = FMath::CeilToInt(60.f / Sim->GetStepDuration());
		bool bPredators = false;
		for (int32 Minute = FMath::FloorToInt(Sim->GetSimTime() / 60.f); Minute < Minutes; ++Minute)
		{
			if (PredatorMinute > 0 && Minute >= PredatorMinute && !bPredators && Sim->GetTotalPopulation() >= 60)
			{
				UEvoDevSubsystem::IntroducePredators(World, 8);
				bPredators = true;
			}
			for (int32 Step = 0; Step < StepsPerMinute; ++Step)
			{
				Sim->RunHeadless(Sim->GetStepDuration());
			}
		}
		UE_LOG(LogEvolution, Display, TEXT("evo.BenchRun: t=%.0fs, %d creatures, predators introduced %d"), Sim->GetSimTime(), Sim->GetTotalPopulation(), bPredators ? 1 : 0);
	}));

static FAutoConsoleCommandWithWorldAndArgs GEvoUntilSplitCommand(TEXT("evo.UntilSplit"), TEXT("evo.UntilSplit <kind> [minutes] [predatorMinute]: simulate until a speciation of that kind (Geographic, Island, Climatic, Ecological, Behavioural); predators as in evo.Bench"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		UEvoSimulationSubsystem* Sim = World ? World->GetSubsystem<UEvoSimulationSubsystem>() : nullptr;
		const bool bAny = !Args.IsEmpty() && Args[0] == TEXT("Any");
		const int64 Kind = Args.IsEmpty() || bAny ? INDEX_NONE : StaticEnum<EEvoSplitKind>()->GetValueByNameString(Args[0]);
		if (!Sim || (Kind == INDEX_NONE && !bAny)) { UE_LOG(LogEvolution, Warning, TEXT("evo.UntilSplit: unknown kind")); return; }
		const int32 Minutes = FMath::CeilToInt(ArgFloat(Args, 1, 90.f));
		const int32 PredatorMinute = FMath::RoundToInt(ArgFloat(Args, 2, 0.f));
		const int32 Known = Sim->GetAllSpecies().Num();
		const int32 StepsPerMinute = FMath::CeilToInt(60.f / Sim->GetStepDuration());
		bool bPredators = false;
		for (int32 Minute = FMath::FloorToInt(Sim->GetSimTime() / 60.f); Minute < Minutes; ++Minute)
		{
			// The same rule as the bench, so a bench game can be replayed and watched.
			if (PredatorMinute > 0 && Minute >= PredatorMinute && !bPredators && Sim->GetTotalPopulation() >= 60)
			{
				UEvoDevSubsystem::IntroducePredators(World, 8);
				bPredators = true;
			}
			for (int32 Step = 0; Step < StepsPerMinute; ++Step)
			{
				Sim->RunHeadless(Sim->GetStepDuration());
				for (int32 Id = Known; Id < Sim->GetAllSpecies().Num(); ++Id)
				{
					const FEvoSpecies& S = Sim->GetAllSpecies()[Id];
					if (bAny ? S.ParentSpeciesId == INDEX_NONE : static_cast<int64>(S.SplitKind) != Kind) { continue; }
					const FEvoSpecies* Parent = Sim->FindSpecies(S.ParentSpeciesId);
					UE_LOG(LogEvolution, Display, TEXT("evo.UntilSplit: %s (id %d) from %s at %.1fs"), *S.Name.ToString(), S.Id,
						Parent ? *Parent->Name.ToString() : TEXT("-"), Sim->GetSimTime());
					return;
				}
			}
		}
		UE_LOG(LogEvolution, Display, TEXT("evo.UntilSplit: no %s speciation before %d min"), *Args[0], Minutes);
	}));

static FAutoConsoleCommandWithWorldAndArgs GEvoFindGlideCommand(TEXT("evo.FindGlide"), TEXT("evo.FindGlide <seed> [minutes]: restart and pause during the first natural glide"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		UEvoSimulationSubsystem* Sim = World ? World->GetSubsystem<UEvoSimulationSubsystem>() : nullptr;
		if (!Sim || !Sim->GetLevel() || Args.IsEmpty())
		{
			return;
		}
		Sim->StartNewGame(Sim->GetLevel(), FCString::Atoi(*Args[0]));
		Sim->SetTimeSpeed(EEvoTimeSpeed::Paused);
		const int32 Steps = FMath::CeilToInt(ArgFloat(Args, 1, 30.f) * 60.f / Sim->GetStepDuration());
		for (int32 Step = 0; Step < Steps; ++Step)
		{
			Sim->RunHeadless(Sim->GetStepDuration());
			for (const FEvoCreature& C : Sim->GetCreatures())
			{
				if (C.State == EEvoCreatureState::Gliding && C.MoveProgress >= 0.4f)
				{
					if (AEvoPlayerController* PC = Cast<AEvoPlayerController>(World->GetFirstPlayerController()))
					{
						PC->FollowCreature(C.Id);
					}
					UE_LOG(LogEvolution, Display, TEXT("evo.FindGlide: #%d at %.1fs"), C.Id, (Step + 1) * Sim->GetStepDuration());
					return;
				}
			}
		}
		UE_LOG(LogEvolution, Display, TEXT("evo.FindGlide: no glide found"));
	}));

static FAutoConsoleCommandWithWorldAndArgs GEvoViewHerdCommand(TEXT("evo.ViewHerd"), TEXT("evo.ViewHerd <altitude> [index|canopy|glide|route|carcass|<food Id>|depleted <food Id>|seeding|fire|mutation|gene <gene Id>|legs <pairs> [ground]]: light and look at a creature (legs: follow the first animal with that many leg pairs, 0 = legless, ground: standing on the ground; carcass or a food Id: the cell holding the most of that food; depleted: the most eaten cell among those that grow it best; seeding / fire / mutation: the cell with the latest seeds, the hottest fire, the strongest rays; gene: follow the creature with the highest value of that gene)"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		const UEvoSimulationSubsystem* Simulation = World ? World->GetSubsystem<UEvoSimulationSubsystem>() : nullptr;
		AEvoPlanet* Planet = FindPlanet(World);
		// Cells chosen by what the visuals show (seedlings, fires, rays, eaten food), for screenshots.
		if (Simulation && Planet && Args.IsValidIndex(1))
		{
			const FString Kind = Args[1].ToLower();
			const int32 Depleted = Kind == TEXT("depleted") && Args.IsValidIndex(2) ? Simulation->FindFood(FName(*Args[2])) : INDEX_NONE;
			if (Depleted != INDEX_NONE || Kind == TEXT("seeding") || Kind == TEXT("fire") || Kind == TEXT("mutation"))
			{
				int32 Best = INDEX_NONE;
				float BestScore = -UE_BIG_NUMBER;
				const float MaxDisplay = Depleted != INDEX_NONE ? Simulation->GetFoodDisplayMax(Depleted) : 1.f;
				for (int32 Cell = 0; Cell < Simulation->GetNumCells(); ++Cell)
				{
					float Score = 0.f;
					if (Depleted != INDEX_NONE)
					{
						const float Potential = Simulation->GetFoodPotential(Depleted, Cell);
						Score = Potential >= 0.5f * MaxDisplay ? 1.f - Simulation->GetFoodAmount(Depleted, Cell) / Potential : -1.f;
					}
					else if (Kind == TEXT("seeding")) { Score = Simulation->GetSeedingTimes()[Cell]; }
					else if (Kind == TEXT("fire")) { Score = Simulation->GetTransientTemperatures()[Cell]; }
					else { Score = Simulation->GetMutationBoost()[Cell]; }
					if (Score > BestScore) { BestScore = Score; Best = Cell; }
				}
				UE_LOG(LogEvolution, Display, TEXT("evo.ViewHerd %s: cell %d (score %.2f)"), *Kind, Best, BestScore);
				if (Best != INDEX_NONE)
				{
					const FVector Direction = Planet->GetCellNormal(Best);
					for (TActorIterator<AEvoSkyEnvironment> It(World); It; ++It) { It->PointSunAt((Direction + FVector(0.f, 0.f, 0.35f)).GetSafeNormal()); }
					if (AEvoOrbitCameraPawn* Camera = FindCamera(World)) { Camera->JumpTo(Direction, ArgFloat(Args, 0, 0.2f)); }
				}
				return;
			}
		}
		const int32 ViewedFood = !Simulation || !Args.IsValidIndex(1) ? INDEX_NONE
			: (Args[1].Equals(TEXT("carcass"), ESearchCase::IgnoreCase) ? Simulation->GetCarcassFood() : Simulation->FindFood(FName(*Args[1])));
		const bool bRoute = Args.IsValidIndex(1) && Args[1].Equals(TEXT("route"), ESearchCase::IgnoreCase);
		if (Simulation && Planet && (ViewedFood != INDEX_NONE || bRoute))
		{
			int32 Best = INDEX_NONE;
			float BestAmount = 0.f;
			if (bRoute)
			{
				for (const auto& S : Simulation->GetAllSpecies())
				{
					if (S.Ecology.Routes.IsEmpty()) { continue; }
					const auto& Cells = S.Ecology.Routes.Last().Cells;
					if (Cells.Num() > BestAmount) { Best = Cells[Cells.Num() / 2]; BestAmount = Cells.Num(); }
				}
			}
			for (int32 Cell = 0; !bRoute && Cell < Simulation->GetNumCells(); ++Cell)
			{
				if (Simulation->GetFoodAmount(ViewedFood, Cell) > BestAmount)
				{
					BestAmount = Simulation->GetFoodAmount(ViewedFood, Cell);
					Best = Cell;
				}
			}
			UE_LOG(LogEvolution, Display, TEXT("evo.ViewHerd %s: cell %d holds %.1f"), bRoute ? TEXT("route") : *Simulation->GetFood(ViewedFood)->Id.ToString(), Best, BestAmount);
			if (Best != INDEX_NONE)
			{
				const FVector Direction = Planet->GetCellNormal(Best);
				for (TActorIterator<AEvoSkyEnvironment> It(World); It; ++It)
				{
					It->PointSunAt((Direction + FVector(0.f, 0.f, 0.35f)).GetSafeNormal());
				}
				if (AEvoOrbitCameraPawn* Camera = FindCamera(World))
				{
					Camera->JumpTo(Direction, ArgFloat(Args, 0, 0.2f));
				}
			}
			return;
		}
		if (!Simulation || !Planet || Simulation->GetCreatures().Num() == 0)
		{
			return;
		}
		// "canopy" instead of an index: the first creature living in the trees.
		int32 Index = FMath::Clamp(FMath::RoundToInt(ArgFloat(Args, 1, 0.f)), 0, Simulation->GetCreatures().Num() - 1);
		if (Args.IsValidIndex(1) && Args[1].Equals(TEXT("canopy"), ESearchCase::IgnoreCase))
		{
			Index = FMath::Max(0, Simulation->GetCreatures().IndexOfByPredicate([](const FEvoCreature& C) { return C.bAlive && C.Layer == static_cast<uint8>(EEvoHabitatLayer::Canopy); }));
		}
		else if (Args.IsValidIndex(1) && Args[1].Equals(TEXT("glide"), ESearchCase::IgnoreCase))
		{
			Index = Simulation->GetCreatures().IndexOfByPredicate([](const FEvoCreature& C) { return C.bAlive && C.State == EEvoCreatureState::Gliding; });
			if (Index == INDEX_NONE) { return; }
		}
		bool bFollow = false;
		// Behaviours to look at (followed): a layer, a hunter, a sick animal, a seed carrier, an animal in the night.
		if (Args.IsValidIndex(1))
		{
			const FString Kind = Args[1].ToLower();
			const UEnum* Layers = StaticEnum<EEvoHabitatLayer>();
			const int64 Layer = Kind == TEXT("layer") && Args.IsValidIndex(2) ? Layers->GetValueByNameString(Args[2]) : INDEX_NONE;
			TFunction<bool(const FEvoCreature&)> Wanted;
			if (Layer != INDEX_NONE) { Wanted = [Layer](const FEvoCreature& C) { return C.Layer == Layer; }; }
			else if (Kind == TEXT("hunter")) { Wanted = [](const FEvoCreature& C) { return C.Diet != EEvoDiet::Herbivore; }; }
			else if (Kind == TEXT("sick")) { Wanted = [](const FEvoCreature& C) { return C.Ecology.Fever > 0.f; }; }
			else if (Kind == TEXT("carrier")) { Wanted = [](const FEvoCreature& C) { return C.Ecology.SeedLife > 0.f; }; }
			else if (Kind == TEXT("night")) { Wanted = [Simulation](const FEvoCreature& C) { return Simulation->IsCellNight(C.Cell); }; }
			else if (Kind == TEXT("legs") && Args.IsValidIndex(2))
			{
				// A body plan: the first animal with that many leg pairs (0 = legless).
				// "ground" after the count: only an animal standing on the ground (not swimming, climbing or digging).
				const int32 Pairs = FCString::Atoi(*Args[2]);
				const bool bGround = Args.IsValidIndex(3) && Args[3].Equals(TEXT("ground"), ESearchCase::IgnoreCase);
				Wanted = [Pairs, bGround](const FEvoCreature& C) { return C.Phenotype.Body.LegPairs == Pairs && (!bGround || C.Layer == static_cast<uint8>(EEvoHabitatLayer::Ground)); };
			}
			if (Wanted)
			{
				Index = Simulation->GetCreatures().IndexOfByPredicate([&Wanted](const FEvoCreature& C) { return C.bAlive && Wanted(C); });
				UE_LOG(LogEvolution, Display, TEXT("evo.ViewHerd %s: creature %d"), *Kind, Index != INDEX_NONE ? Simulation->GetCreatures()[Index].Id : -1);
				if (Index == INDEX_NONE) { return; }
				bFollow = true;
			}
		}
		if (Args.IsValidIndex(2) && Args[1].Equals(TEXT("gene"), ESearchCase::IgnoreCase))
		{
			// The living creature that carries the most of a gene (to look at what it changes on the body).
			const int32 Gene = Simulation->GetGenomeConfig() ? Simulation->GetGenomeConfig()->FindGene(FName(*Args[2])) : INDEX_NONE;
			float Best = -1.f;
			Index = INDEX_NONE;
			for (int32 K = 0; Gene != INDEX_NONE && K < Simulation->GetCreatures().Num(); ++K)
			{
				const FEvoCreature& C = Simulation->GetCreatures()[K];
				if (C.bAlive && C.Genome.Genes[Gene] > Best)
				{
					Best = C.Genome.Genes[Gene];
					Index = K;
				}
			}
			if (Index == INDEX_NONE) { return; }
			UE_LOG(LogEvolution, Display, TEXT("evo.ViewHerd gene %s: creature %d (species %d) carries %.2f"), *Args[2], Simulation->GetCreatures()[Index].Id, Simulation->GetCreatures()[Index].SpeciesId, Best);
			bFollow = true;
		}
		const FEvoCreature& Viewed = Simulation->GetCreatures()[Index];
		FVector Direction = Planet->GetCellNormal(Viewed.Cell);
		if (Viewed.State == EEvoCreatureState::Gliding)
		{
			Direction = FMath::Lerp(Direction, Planet->GetCellNormal(Viewed.TargetCell), Viewed.MoveProgress).GetSafeNormal();
		}
		for (TActorIterator<AEvoSkyEnvironment> It(World); It; ++It)
		{
			It->PointSunAt((Direction + FVector(0.f, 0.f, 0.35f)).GetSafeNormal());
		}
		if (AEvoOrbitCameraPawn* Camera = FindCamera(World))
		{
			Camera->JumpTo(Direction, ArgFloat(Args, 0, 0.2f));
			AEvoPlayerController* Controller = Cast<AEvoPlayerController>(World->GetFirstPlayerController());
			if (bFollow && Controller)
			{
				// Through the controller: the inspector shows the species of the followed creature.
				Controller->FollowCreature(Viewed.Id);
			}
			else if (Viewed.State == EEvoCreatureState::Gliding || bFollow)
			{
				Camera->FollowCreature(Viewed.Id);
			}
		}
	}));

static FAutoConsoleCommandWithWorldAndArgs GEvoSelectCommand(TEXT("evo.Select"), TEXT("evo.Select <slot>: select a power (0 = none)"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (AEvoPlayerController* Controller = World ? Cast<AEvoPlayerController>(World->GetFirstPlayerController()) : nullptr)
		{
			Controller->SelectPower(FMath::RoundToInt(ArgFloat(Args, 0, 0.f)) - 1);
		}
	}));

static FAutoConsoleCommandWithWorldAndArgs GEvoStatsCommand(TEXT("evo.Stats"), TEXT("evo.Stats: log species statistics"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		UEvoDevSubsystem::LogStatistics(World);
	}));

static FAutoConsoleCommandWithWorldAndArgs GEvoBenchCommand(TEXT("evo.Bench"), TEXT("evo.Bench <seeds> <minutes> [predatorMinute] [checkDeterminism] [seedStart] [powerSlot] [powerMinute]: headless test bench (CSV in Saved/Bench); seedStart other than 1000 plays unseen seeds, powerSlot > 0 has the player use that power on the most crowded cell"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		UEvoDevSubsystem::RunBench(World, FMath::RoundToInt(ArgFloat(Args, 0, 10.f)), ArgFloat(Args, 1, 10.f), FMath::RoundToInt(ArgFloat(Args, 2, 0.f)), ArgFloat(Args, 3, 0.f) > 0.f,
			FMath::RoundToInt(ArgFloat(Args, 4, 1000.f)), FMath::RoundToInt(ArgFloat(Args, 5, 0.f)), FMath::RoundToInt(ArgFloat(Args, 6, 10.f)));
	}));

static FAutoConsoleCommandWithWorldAndArgs GEvoPredatorsCommand(TEXT("evo.Predators"), TEXT("evo.Predators [count]: introduce carnivores next to the biggest herd"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		UEvoDevSubsystem::IntroducePredators(World, FMath::RoundToInt(ArgFloat(Args, 0, 8.f)));
	}));

static FAutoConsoleCommandWithWorldAndArgs GEvoShotCommand(TEXT("evo.Shot"), TEXT("evo.Shot <name> [noui]: screenshot (noui: the scene alone, without the interface)"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		const FString Name = Args.IsValidIndex(0) ? Args[0] : TEXT("shot");
		const bool bShowUI = !(Args.IsValidIndex(1) && Args[1].Equals(TEXT("noui"), ESearchCase::IgnoreCase));
		// The scene alone: the cells highlighted under the cursor are hidden too (until a shot with the interface).
		if (AEvoPlanet* Planet = EvoDevPrivate::FindPlanet(World))
		{
			Planet->SetBrushPreviewHidden(!bShowUI);
		}
		const FString Path = FPaths::ConvertRelativePathToFull(FPaths::ScreenShotDir() / TEXT("Evolution") / (Name + TEXT(".png")));
		FScreenshotRequest::RequestScreenshot(Path, bShowUI, false);
		UE_LOG(LogEvolution, Display, TEXT("Screenshot requested: %s"), *Path);
	}));

static FAutoConsoleCommandWithWorldAndArgs GEvoSunCommand(TEXT("evo.Sun"), TEXT("evo.Sun [latitude longitude]: while paused, turns the sun towards that point of the planet (default: the camera's side, from the upper left)"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		AEvoSkyEnvironment* Sky = nullptr;
		for (TActorIterator<AEvoSkyEnvironment> It(World); It; ++It) { Sky = *It; break; }
		if (!Sky)
		{
			return;
		}
		FVector Direction = Args.Num() >= 2 ? DirectionFromLatLon(ArgFloat(Args, 0, 0.f), ArgFloat(Args, 1, 0.f)) : FVector::UpVector;
		const APlayerController* Controller = World->GetFirstPlayerController();
		if (Args.Num() < 2 && Controller && Controller->PlayerCameraManager)
		{
			// Light from behind the camera, raised and shifted to the left: soft relief, no flat front lighting.
			const FVector CameraDir = Controller->PlayerCameraManager->GetCameraLocation().GetSafeNormal();
			const FRotator CameraRotation = Controller->PlayerCameraManager->GetCameraRotation();
			const FVector Up = FRotationMatrix(CameraRotation).GetScaledAxis(EAxis::Z);
			const FVector Right = FRotationMatrix(CameraRotation).GetScaledAxis(EAxis::Y);
			Direction = (CameraDir + Up * 0.55f - Right * 0.6f).GetSafeNormal();
		}
		Sky->PointSunAt(Direction);
	}));

static FAutoConsoleCommandWithWorldAndArgs GEvoQuitCommand(TEXT("evo.Quit"), TEXT("evo.Quit"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		FPlatformMisc::RequestExit(false, TEXT("evo.Quit"));
	}));
#endif

bool UEvoDevSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
#if UE_BUILD_SHIPPING
	return false;
#else
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
#endif
}

TStatId UEvoDevSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UEvoDevSubsystem, STATGROUP_Tickables);
}

void UEvoDevSubsystem::Deinitialize()
{
	if (bCarryScript && CarriedLines.IsEmpty())
	{
		// What is left of a wait goes on in the next world: the journey takes its time out of it.
		if (ScriptWait > 0.f && ScriptLine < ScriptLines.Num()) { CarriedLines.Add(FString::Printf(TEXT("wait %.2f"), ScriptWait)); }
		for (int32 I = ScriptLine; I < ScriptLines.Num(); ++I) { CarriedLines.Add(ScriptLines[I]); }
	}
	Super::Deinitialize();
}

static FAutoConsoleCommand GEvoCarryCommand(TEXT("evo.CarryScript"), TEXT("evo.CarryScript: the rest of the script goes on after the next map opens"), FConsoleCommandDelegate::CreateLambda([]() { UEvoDevSubsystem::bCarryScript = true; }));

void UEvoDevSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (bCarryScript && !CarriedLines.IsEmpty())
	{
		bScriptLoaded = true;
		ScriptLines = MoveTemp(CarriedLines);
		CarriedLines.Reset();
		return;
	}

	FString ScriptPath;
	// -EvoPlay=: the same commands in the game of a player (former saves copied, moments kept by themselves and when it closes), but only in a folder of its own
	// (-UserDir=, Tools/PlayCopy.ps1): never on the saves of the real one.
	FString Apart;
	const bool bPlay = FParse::Value(FCommandLine::Get(), TEXT("EvoPlay="), ScriptPath) && FParse::Value(FCommandLine::Get(), TEXT("UserDir="), Apart) && !Apart.IsEmpty();
	if (!bScriptLoaded && (bPlay || FParse::Value(FCommandLine::Get(), TEXT("EvoScript="), ScriptPath)))
	{
		bScriptLoaded = true;
		FString Content;
		if (FFileHelper::LoadFileToString(Content, *ScriptPath))
		{
			Content.ParseIntoArrayLines(ScriptLines);
			UE_LOG(LogEvolution, Display, TEXT("Running test script %s (%d lines)"), *ScriptPath, ScriptLines.Num());
		}
	}
}

#if !UE_BUILD_SHIPPING
static FAutoConsoleCommandWithWorldAndArgs GEvoVisualsCommand(TEXT("evo.Visuals"), TEXT("evo.Visuals: log what the living world draws (flora per type, particles per effect, decorative animals, cost)"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		using namespace EvoDevPrivate;
		AEvoPlanet* Planet = FindPlanet(World);
		const UEvoVegetationComponent* Vegetation = Planet ? Planet->GetVegetation() : nullptr;
		if (!Vegetation || !Vegetation->Flora)
		{
			return;
		}
		FString Flora;
		int32 Total = 0;
		for (int32 T = 0; T < Vegetation->Flora->Types.Num(); ++T)
		{
			const int32 Drawn = Vegetation->GetDrawnInstances(T);
			Total += Drawn;
			if (Drawn > 0) { Flora += FString::Printf(TEXT(" %s=%d"), *Vegetation->Flora->Types[T].Name.ToString(), Drawn); }
		}
		UE_LOG(LogEvolution, Display, TEXT("evo.Visuals flora: %d instances over %d slots, update %.2f ms (slots %.2f ms):%s"), Total, Vegetation->GetSlotCount(), Vegetation->GetLastUpdateMs(), Vegetation->GetLastLoopMs(), *Flora);
		if (const UEvoGroundCoverComponent* Cover = Planet->GetGroundCover())
		{
			FString Types;
			for (int32 T = 0; T < Vegetation->Flora->GroundCover.Num(); ++T)
			{
				if (const int32 Drawn = Cover->GetDrawnItems(T)) { Types += FString::Printf(TEXT(" %s=%d"), *Vegetation->Flora->GroundCover[T].Name.ToString(), Drawn); }
			}
			UE_LOG(LogEvolution, Display, TEXT("evo.Visuals ground cover: %d items, rebuild %.2f ms:%s"), Cover->GetDrawnItems(), Cover->GetLastUpdateMs(), *Types);
		}
		if (const UEvoCellParticlesComponent* Particles = Planet->GetCellParticles())
		{
			FString Effects;
			for (int32 E = 0; E < Vegetation->Flora->Particles.Num(); ++E)
			{
				Effects += FString::Printf(TEXT(" %s=%d/%d (%d cells)"), *Vegetation->Flora->Particles[E].Name.ToString(), Particles->GetEffectParticles(E), Particles->GetEffectCapacity(E), Particles->GetDrawnCells(E));
			}
			UE_LOG(LogEvolution, Display, TEXT("evo.Visuals particles: %d drawn:%s"), Particles->GetDrawnParticles(), *Effects);
		}
		if (const UEvoCreatureRendererComponent* Renderer = Planet->GetCreatureRenderer())
		{
			UE_LOG(LogEvolution, Display, TEXT("evo.Visuals behaviours: %d particles, %d migration markers"), Renderer->GetBehaviourParticles(), Renderer->GetRouteMarkers());
			UE_LOG(LogEvolution, Display, TEXT("evo.Visuals creatures: %d drawn (beyond the horizon: skipped), %d in detail (feet on the relief), %d skeleton beads, update %.2f ms (poses and states %.2f, assembly %.2f, buffers %.2f; skeletons %.2f summed over the threads)"),
				Renderer->GetDrawnCreatures(), Renderer->GetDetailedCreatures(), Renderer->GetSkeletonBeads(), Renderer->GetLastUpdateMs(),
				Renderer->GetLastUpdateMs() - Renderer->GetLastAppendMs() - Renderer->GetLastFlushMs(), Renderer->GetLastAppendMs(), Renderer->GetLastFlushMs(), Renderer->GetLastBuildMs());
		}
		if (const UEvoAmbientLifeComponent* Ambient = Planet->GetAmbientLife())
		{
			const AEvoOrbitCameraPawn* Camera = FindCamera(World);
			UE_LOG(LogEvolution, Display, TEXT("evo.Visuals decorative animals: visibility %.2f at camera altitude %.2f, frame %.1f ms"), Ambient->GetVisibility(), Camera ? Camera->GetAltitudeRatio() : -1.f, FApp::GetDeltaTime() * 1000.0);
		}
	}));

static FAutoConsoleCommandWithWorldAndArgs GEvoHabitatsCommand(TEXT("evo.Habitats"), TEXT("evo.Habitats: access, meals, costs and births per habitat layer and biome since the world was created or loaded"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		const UEvoSimulationSubsystem* Simulation = World ? World->GetSubsystem<UEvoSimulationSubsystem>() : nullptr;
		if (!Simulation || !Simulation->HasWorld()) { return; }
		UE_LOG(LogEvolution, Display, TEXT("evo.Habitats layers:%s"), *EvoDevPrivate::FormatLayers(*Simulation, Simulation->GetHabitatMeasures()));
		UE_LOG(LogEvolution, Display, TEXT("evo.Habitats biomes:%s"), *EvoDevPrivate::FormatBiomes(*Simulation, Simulation->GetHabitatMeasures()));
	}));

static FAutoConsoleCommandWithWorldAndArgs GEvoCellInfoCommand(TEXT("evo.CellInfo"), TEXT("evo.CellInfo [cell]: log the text the hover panel shows for a cell (default: the most crowded cell)"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		const UEvoSimulationSubsystem* Simulation = World ? World->GetSubsystem<UEvoSimulationSubsystem>() : nullptr;
		if (!Simulation || !Simulation->HasWorld())
		{
			return;
		}
		int32 Cell = Args.IsValidIndex(0) && Args[0].IsNumeric() ? FCString::Atoi(*Args[0]) : INDEX_NONE;
		if (Cell == INDEX_NONE)
		{
			const TArray<uint16>& Counts = Simulation->GetCreatureCounts();
			for (int32 Index = 0; Index < Counts.Num(); ++Index)
			{
				Cell = (Cell == INDEX_NONE || Counts[Index] > Counts[Cell]) ? Index : Cell;
			}
		}
		UE_LOG(LogEvolution, Display, TEXT("evo.CellInfo %d: %s"), Cell, *EvoPlace::Describe(*Simulation, Cell).ToString());
	}));

static FAutoConsoleCommandWithWorldAndArgs GEvoTestCameraCommand(TEXT("evo.TestCamera"), TEXT("evo.TestCamera [seconds] [photo]: simulate rendered while the camera tours the planet (far, close, follow, heatmaps), then compare with a headless replay of the same steps"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (UEvoDevSubsystem* Dev = World ? World->GetSubsystem<UEvoDevSubsystem>() : nullptr)
		{
			Dev->StartCameraTest(EvoDevPrivate::ArgFloat(Args, 0, 60.f), Args.Contains(TEXT("photo")));
		}
	}));
#endif

void UEvoDevSubsystem::StartCameraTest(float Seconds, bool bPhoto)
{
	bCameraPhoto = bPhoto;
	UEvoSimulationSubsystem* Sim = GetWorld()->GetSubsystem<UEvoSimulationSubsystem>();
	if (!Sim || !Sim->HasWorld() || !Sim->GetLevel())
	{
		UE_LOG(LogEvolution, Display, TEXT("evo.TestCamera: FAILED (no world)"));
		return;
	}
	// Reference: the same steps without rendering, from the same restored state.
	FEvoSimulationSnapshot Start;
	Sim->CaptureSnapshot(Start);
	Sim->RestoreSnapshot(Sim->GetLevel(), Start);
	const int64 StartStep = Sim->GetStepCount();
	Sim->RunHeadless(Seconds);
	CameraTestReference = Sim->ComputeStateChecksum();
	CameraTestTarget = Sim->GetStepCount();
	Sim->RestoreSnapshot(Sim->GetLevel(), Start);
	if (Sim->GetStepCount() != StartStep)
	{
		UE_LOG(LogEvolution, Display, TEXT("evo.TestCamera: FAILED (restored step %lld instead of %lld)"), Sim->GetStepCount(), StartStep);
		return;
	}
	Sim->PauseAtStep(CameraTestTarget);
	Sim->SetTimeSpeed(EEvoTimeSpeed::Fast);
	bCameraTest = true;
	CameraTestTimer = 0.f;
	CameraTestMoves = 0;
	UE_LOG(LogEvolution, Display, TEXT("evo.TestCamera: %lld steps rendered from step %lld, reference %08x"), CameraTestTarget - StartStep, StartStep, CameraTestReference);
}

void UEvoDevSubsystem::TickCameraTest(float DeltaTime)
{
	using namespace EvoDevPrivate;
	UWorld* World = GetWorld();
	UEvoSimulationSubsystem* Sim = World->GetSubsystem<UEvoSimulationSubsystem>();
	if (!Sim)
	{
		bCameraTest = false;
		return;
	}
	if (Sim->GetStepCount() >= CameraTestTarget)
	{
		bCameraTest = false;
		const uint32 Checksum = Sim->ComputeStateChecksum();
		if (AEvoPlanet* Planet = FindPlanet(World)) { Planet->SetHeatmapLayer(0); }
		UE_LOG(LogEvolution, Display, TEXT("evo.TestCamera: %s (rendered %08x, headless %08x, %d camera moves, step %lld)"),
			Checksum == CameraTestReference && Sim->GetStepCount() == CameraTestTarget ? TEXT("PASSED") : TEXT("FAILED"), Checksum, CameraTestReference, CameraTestMoves, Sim->GetStepCount());
		return;
	}
	// A major event may pause the game: the test goes on.
	if (Sim->IsPaused())
	{
		Sim->PauseAtStep(CameraTestTarget);
		Sim->SetTimeSpeed(EEvoTimeSpeed::Fast);
	}
	CameraTestTimer -= DeltaTime;
	if (CameraTestTimer > 0.f)
	{
		return;
	}
	CameraTestTimer = 0.6f;
	AEvoOrbitCameraPawn* Camera = FindCamera(World);
	AEvoPlanet* Planet = FindPlanet(World);
	if (!Camera || !Planet || Sim->GetCreatures().IsEmpty())
	{
		return;
	}
	// Watching without the interface: another hour of the light at each move, and a photograph now and then.
	const AEvoPlayerController* Player = bCameraPhoto ? Cast<AEvoPlayerController>(World->GetFirstPlayerController()) : nullptr;
	if (UEvoHUDWidget* HUD = Player ? Player->GetHUDWidget() : nullptr)
	{
		if (!HUD->IsObserving() && !HUD->IsPageOpen()) { HUD->ToggleObservation(); }
		HUD->GetObserve()->SetHour(float((CameraTestMoves * 5) % 24));
		if (CameraTestMoves % 3 == 1) { HUD->GetObserve()->Shoot(); }
	}
	// Far orbit, close-up on a creature, following one, heatmaps: every view the player can take.
	const TArray<FEvoCreature>& Creatures = Sim->GetCreatures();
	const FEvoCreature& Target = Creatures[(CameraTestMoves * 7919) % Creatures.Num()];
	switch (CameraTestMoves % 5)
	{
	case 0: Camera->StopFollowing(); Camera->JumpTo(DirectionFromLatLon(20.f, CameraTestMoves * 40.f), 2.f); break;
	case 1: Camera->JumpTo(Planet->GetCellNormal(Target.Cell), 0.08f); break;
	case 2: Camera->FollowCreature(Target.Id); break;
	case 3: Planet->SetHeatmapLayer(1 + CameraTestMoves % 6); Camera->Zoom(3.f); break;
	default: Planet->SetHeatmapLayer(0); Camera->StopFollowing(); Camera->JumpTo(Planet->GetCellNormal(Target.Cell), 0.4f); break;
	}
	++CameraTestMoves;
}

void UEvoDevSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (bCameraTest)
	{
		TickCameraTest(DeltaTime);
	}
	if (ScriptLine >= ScriptLines.Num())
	{
		return;
	}
	ScriptWait -= DeltaTime;
	while (ScriptWait <= 0.f && ScriptLine < ScriptLines.Num())
	{
		const FString Line = ScriptLines[ScriptLine++].TrimStartAndEnd();
		if (Line.IsEmpty() || Line.StartsWith(TEXT("#")))
		{
			continue;
		}
		if (Line.StartsWith(TEXT("wait ")))
		{
			ScriptWait = FCString::Atof(*Line.Mid(5));
			break;
		}
		UE_LOG(LogEvolution, Display, TEXT("Script> %s"), *Line);
		GEngine->Exec(GetWorld(), *Line);
	}
}

void UEvoDevSubsystem::LogCreature(UWorld* World, int32 Index)
{
	const UEvoSimulationSubsystem* Simulation = World ? World->GetSubsystem<UEvoSimulationSubsystem>() : nullptr;
	const UEvoGenomeConfig* GenomeConfig = Simulation ? Simulation->GetGenomeConfig() : nullptr;
	if (!Simulation || !GenomeConfig || !Simulation->GetCreatures().IsValidIndex(Index))
	{
		UE_LOG(LogEvolution, Warning, TEXT("evo.Creature: no creature at index %d"), Index);
		return;
	}
	const FEvoCreature& C = Simulation->GetCreatures()[Index];
	const FEvoPhenotype& P = C.Phenotype;
	const FEvoSpecies* Species = Simulation->FindSpecies(C.SpeciesId);
	const int32 NumFactors = Simulation->GetNumFactors();

	// 1) Genotype: what it inherited.
	FString Genes, Modules, Traits, Tolerances;
	for (int32 G = 0; G < GenomeConfig->NumGenes(); ++G)
	{
		Genes += FString::Printf(TEXT("%s=%.2f "), *GenomeConfig->Genes[G].Id.ToString(), C.Genome.Genes[G]);
	}
	for (int32 M = 0; M < GenomeConfig->NumModules(); ++M)
	{
		Modules += FString::Printf(TEXT("%s=%d "), *GenomeConfig->Modules[M].Id.ToString(), C.Genome.GetModule(M));
	}
	UE_LOG(LogEvolution, Display, TEXT("Creature #%d (%s, generation %d, parent #%d)"), C.Id, Species ? *Species->Name.ToString() : TEXT("?"), C.Generation, C.ParentId);
	UE_LOG(LogEvolution, Display, TEXT("  genotype: %s| modules: %s"), *Genes, *Modules);

	// 2) Phenotype: the body it produced.
	for (int32 T = 0; T < GenomeConfig->NumTraits(); ++T)
	{
		Traits += FString::Printf(TEXT("%s=%.2f "), *GenomeConfig->Traits[T].Id.ToString(), P.Traits[T]);
	}
	auto Bound = [](float Value) { return FMath::Abs(Value) >= 1e30f ? FString(Value < 0.f ? TEXT("-inf") : TEXT("+inf")) : FString::Printf(TEXT("%.1f"), Value); };
	for (int32 F = 0; F < NumFactors; ++F)
	{
		Tolerances += FString::Printf(TEXT("%s=[%s, %s] "), Simulation->GetFactor(F) ? *Simulation->GetFactor(F)->Id.ToString() : TEXT("?"), *Bound(P.Tolerance[F].Low), *Bound(P.Tolerance[F].High));
	}
	UE_LOG(LogEvolution, Display, TEXT("  phenotype: %s"), *Traits);
	UE_LOG(LogEvolution, Display, TEXT("    mass=%.2f energy=%.0f burn=%.2f/s speed=%.2f cells/s vision=%d rings lifespan=%.0fs maturity=%.0fs litter=%d defense=%.2f comfort: %s"),
		P.BodyMass, P.MaxEnergy, P.BaseBurn, P.Speed, P.VisionRings, P.Lifespan, P.MaturityAge, P.LitterSize, P.Defense, *Tolerances);
	const FEvoBodyPlan& Plan = P.Body;
	UE_LOG(LogEvolution, Display, TEXT("    body plan: %s, %d leg pairs, trunk %.2f neck %.2f tail %.2f legs %.2f girths (head at %.2f, length %.2f) | mass x%.2f stature x%.2f graze %.2f balance %.2f | gait ground x%.2f burrow x%.2f water x%.2f, grip x%.2f, move cost x%.2f, armour load x%.2f, undulation %.2f"),
		*StaticEnum<EEvoBodyForm>()->GetNameStringByValue(static_cast<int64>(Plan.Form)), Plan.LegPairs, Plan.TrunkLength, Plan.NeckLength, Plan.TailLength, Plan.LegLength, Plan.HeadHeight, Plan.TotalLength,
		Plan.MassScale, Plan.Stature, Plan.GrazeEase, Plan.Balance, Plan.GroundGait, Plan.BurrowGait, Plan.SwimGait, Plan.Grip, Plan.MoveCost, Plan.LoadPenalty, Plan.Undulation);
	// The body graph as developed (phase 7B): each pair, where it stands, how grown, what it does.
	const FEvoDevelopedBody& D = P.Developed;
	FString Pairs;
	for (int32 I = 0; I < D.NumPairs; ++I)
	{
		const FEvoDevelopedPair& Pair = D.Pairs[I];
		Pairs += FString::Printf(TEXT("[#%d %s %s at %.2f, growth %.2f, contact %.2f, bears %.2f, push %.2f] "), Pair.Key,
			*StaticEnum<EEvoAppendageIdentity>()->GetNameStringByValue(static_cast<int64>(Pair.Identity)), *StaticEnum<EEvoLimbRole>()->GetNameStringByValue(static_cast<int64>(Pair.Role)),
			Pair.X, Pair.Growth, Pair.Contact, Pair.Bearing, Pair.Traction);
	}
	UE_LOG(LogEvolution, Display, TEXT("    body graph (%s): %d segments, %d pairs (%.2f bearing, %d free, %d dormant) %s| centre of mass %.2f, support %.2f, upright %.2f, traction %.2f, upkeep %.2f pairs"),
		D.bConverted ? TEXT("from the Legs module") : TEXT("inherited"), D.NumSegments, D.ExpressedPairs, D.BearingPairs, D.FreePairs, D.DormantPairs, *Pairs,
		D.CenterOfMass, D.Support, D.Uprightness, D.Traction, D.UpkeepPairs);
	// Hands (phase 7D): what each tip does, and the foods this body reaches from where it stands.
	FString Tips, Access;
	for (int32 I = 0; I < D.NumPairs; ++I)
	{
		const FEvoDevelopedPair& Pair = D.Pairs[I];
		if (Pair.Digits == 0 && Pair.Claw == 0.f && Pair.Opposition == 0.f && Pair.StrideShare == 1.f && Pair.Vane == 0.f && Pair.Webbing == 0.f) { continue; }
		Tips += FString::Printf(TEXT("[#%d %s, %d digits, claw %.2f, thumb %.2f, membrane %.2f, webbing %.2f, runs %.2f, grasps %.3f, digs %.3f, flies %.2f, swims %.2f] "), Pair.Key,
			*StaticEnum<EEvoLimbTip>()->GetNameStringByValue(static_cast<int64>(Pair.Tip)), Pair.Digits, Pair.Claw, Pair.Opposition, Pair.Vane, Pair.Webbing, Pair.StrideShare, Pair.Grasp, Pair.Dig, Pair.FlyShare, Pair.SwimShare);
	}
	for (int32 F = 0; F < Simulation->GetNumFoods(); ++F)
	{
		FEvoFoodAccess A;
		const bool bReached = Simulation->EvaluateFoodAccess(P, C.Archetype, F, C.Cell, C.Layer, A);
		if (!bReached && A.Refusal == EEvoFoodRefusal::Layer) { continue; }
		Access += FString::Printf(TEXT("%s: %s%s rate x%.2f floor %.1f value %.2f%s; "), *Simulation->GetFood(F)->Id.ToString(),
			*StaticEnum<EEvoFoodAccessKind>()->GetNameStringByValue(static_cast<int64>(A.Kind)),
			A.Refusal != EEvoFoodRefusal::None ? *FString::Printf(TEXT(" (%s)"), *StaticEnum<EEvoFoodRefusal>()->GetNameStringByValue(static_cast<int64>(A.Refusal))) : TEXT(""),
			A.RateScale, A.Floor, A.Value, A.Handling > 0.f ? *FString::Printf(TEXT(", handling %.2f"), A.Handling) : TEXT(""));
	}
	UE_LOG(LogEvolution, Display, TEXT("    hands: grasp %.3f (on the move %.3f), dig %.3f, %d hands, %d wings (lift %.2f levels), %d fins (paddle %.2f levels), stride spent %.2f, coordination %.2f pairs, balance lever %.3f %s| foods from here: %s"),
		D.Grasp, D.CarryGrasp, D.Dig, D.Hands, D.Wings, D.Lift, D.Fins, D.Paddle, D.StrideSpent, D.NeuralUpkeep, D.BalanceLever, *Tips, *Access);

	// 3) Performance: how that body does here and in each biome.
	auto StressText = [&](const TArray<float>& Stress)
	{
		FString Text;
		for (int32 F = 0; F < Stress.Num(); ++F)
		{
			Text += FString::Printf(TEXT("%s=%.2f "), Simulation->GetFactor(F) ? *Simulation->GetFactor(F)->Id.ToString() : TEXT("?"), Stress[F]);
		}
		return Text;
	};
	const FEvoHabitatPerformance Here = Simulation->EvaluateCreaturePerformance(C.Id, C.Cell);
	UE_LOG(LogEvolution, Display, TEXT("  performance here (cell %d, %s): food=%.2f burn=%.2f balance=%+.2f /s damage=%.3f /s viable=%s stress: %s"),
		Here.Cell, *StaticEnum<EEvoBiome>()->GetNameStringByValue(static_cast<int64>(Here.Biome)), Here.FoodIntake, Here.EnergyBurn, Here.EnergyBalance, Here.HealthDamage,
		Here.bViable ? TEXT("yes") : TEXT("no"), *StressText(Here.FactorStress));

	// Main pressure of a biome: the factor costing the most health, else the most energy (common units).
	struct FBiomeSum { int32 Cells = 0; int32 Viable = 0; double Balance = 0.0; TArray<double> Damage; TArray<double> Burn; };
	TArray<FBiomeSum> Biomes;
	Biomes.SetNum(EvoBiomeCount);
	for (int32 Cell = 0; Cell < Simulation->GetNumCells(); ++Cell)
	{
		const FEvoHabitatPerformance Perf = Simulation->EvaluatePerformance(P, C.Archetype, Cell);
		if (!Perf.bWalkable || !Biomes.IsValidIndex(static_cast<int32>(Perf.Biome)))
		{
			continue;
		}
		FBiomeSum& Sum = Biomes[static_cast<int32>(Perf.Biome)];
		++Sum.Cells;
		Sum.Viable += Perf.bViable ? 1 : 0;
		Sum.Balance += Perf.EnergyBalance;
		Sum.Damage.SetNumZeroed(Perf.FactorDamage.Num());
		Sum.Burn.SetNumZeroed(Perf.FactorBurn.Num());
		for (int32 F = 0; F < Perf.FactorDamage.Num(); ++F)
		{
			Sum.Damage[F] += Perf.FactorDamage[F];
			Sum.Burn[F] += Perf.FactorBurn[F];
		}
	}
	for (int32 B = 0; B < EvoBiomeCount; ++B)
	{
		const FBiomeSum& Sum = Biomes[B];
		if (Sum.Cells == 0)
		{
			continue;
		}
		auto Largest = [](const TArray<double>& Cost)
		{
			int32 Best = INDEX_NONE;
			for (int32 F = 0; F < Cost.Num(); ++F)
			{
				if (Cost[F] > 1e-6 && (Best == INDEX_NONE || Cost[F] > Cost[Best])) { Best = F; }
			}
			return Best;
		};
		const int32 Worst = Largest(Sum.Damage) != INDEX_NONE ? Largest(Sum.Damage) : Largest(Sum.Burn);
		UE_LOG(LogEvolution, Display, TEXT("    %-9s cells=%4d viable=%3.0f%% balance=%+.2f /s main pressure=%s"),
			*StaticEnum<EEvoBiome>()->GetNameStringByValue(B), Sum.Cells, 100.0 * Sum.Viable / Sum.Cells, Sum.Balance / Sum.Cells,
			Worst != INDEX_NONE && Simulation->GetFactor(Worst) ? *Simulation->GetFactor(Worst)->Id.ToString() : TEXT("-"));
	}
}

void UEvoDevSubsystem::TestTraits(UWorld* World)
{
	const UEvoSimulationSubsystem* Simulation = World ? World->GetSubsystem<UEvoSimulationSubsystem>() : nullptr;
	const UEvoGenomeConfig* GenomeConfig = Simulation ? Simulation->GetGenomeConfig() : nullptr;
	if (!Simulation || !GenomeConfig || Simulation->GetCreatures().Num() == 0)
	{
		return;
	}
	const FEvoCreature& C = Simulation->GetCreatures()[0];
	const UEvoSpeciesArchetype* Archetype = Simulation->GetArchetype(C.Archetype);
	UEvoGenomeConfig* Copy = DuplicateObject<UEvoGenomeConfig>(GenomeConfig, GetTransientPackage());
	const FName Legs = GenomeConfig->LegsModule;
	const int32 LegsIndex = GenomeConfig->FindModule(Legs);
	const int32 SpeedIndex = GenomeConfig->FindGene(GenomeConfig->SpeedGene);

	auto AddTrait = [Copy](const TCHAR* Id, float Base, FName Gene, FName Module, float Weight, FName Required, float Max)
	{
		FEvoTraitDefinition& Trait = Copy->Traits.AddDefaulted_GetRef();
		Trait.Id = Id;
		Trait.Base = Base;
		FEvoTraitTerm& Term = Trait.Terms.AddDefaulted_GetRef();
		Term.Gene = Gene;
		Term.Module = Module;
		Term.Weight = Weight;
		Trait.RequiredModule = Required;
		Trait.MaxValue = Max;
	};
	AddTrait(TEXT("TestModuleTerm"), 0.f, NAME_None, Legs, 0.25f, NAME_None, 1.f);
	AddTrait(TEXT("TestGated"), 0.2f, GenomeConfig->SpeedGene, NAME_None, 1.f, Legs, 2.f);
	AddTrait(TEXT("TestUnknownGene"), 0.3f, TEXT("NoSuchGene"), NAME_None, 5.f, NAME_None, 1.f);
	// Threshold: only the part of the gene above it counts (below it, the term adds nothing).
	AddTrait(TEXT("TestThresholdBelow"), 0.5f, GenomeConfig->SpeedGene, NAME_None, -1.f, NAME_None, 1.f);
	Copy->Traits.Last().Terms[0].Threshold = 1.f;
	AddTrait(TEXT("TestThresholdAbove"), 0.5f, GenomeConfig->SpeedGene, NAME_None, 1.f, NAME_None, 2.f);
	Copy->Traits.Last().Terms[0].Threshold = 0.1f;

	FEvoGenome NoLegs = C.Genome;
	NoLegs.SetModule(LegsIndex, 0);
	const float Speed = C.Genome.Get(SpeedIndex);
	const int32 Pairs = C.Genome.GetModule(LegsIndex);
	int32 Failures = 0;
	auto Check = [&Failures](const TCHAR* What, float Actual, float Expected)
	{
		const bool bOk = FMath::IsNearlyEqual(Actual, Expected, 1e-5f);
		Failures += bOk ? 0 : 1;
		UE_LOG(LogEvolution, Display, TEXT("  %s %s: %.4f (expected %.4f)"), bOk ? TEXT("PASS") : TEXT("FAIL"), What, Actual, Expected);
	};
	UE_LOG(LogEvolution, Display, TEXT("evo.TestTraits on creature #%d (legs %d, speed gene %.3f):"), C.Id, Pairs, Speed);
	Check(TEXT("module term (0.25 x legs)"), Copy->GetTraitValue(C.Genome, TEXT("TestModuleTerm")), FMath::Min(1.f, 0.25f * Pairs));
	Check(TEXT("gated trait, module present"), Copy->GetTraitValue(C.Genome, TEXT("TestGated")), FMath::Clamp(0.2f + Speed, 0.f, 2.f));
	Check(TEXT("gated trait, module absent"), Copy->GetTraitValue(NoLegs, TEXT("TestGated")), 0.f);
	Check(TEXT("unknown gene ignored"), Copy->GetTraitValue(C.Genome, TEXT("TestUnknownGene")), 0.3f);
	Check(TEXT("missing trait"), Copy->GetTraitValue(C.Genome, TEXT("NoSuchTrait")), 0.f);
	Check(TEXT("term below its threshold"), Copy->GetTraitValue(C.Genome, TEXT("TestThresholdBelow")), 0.5f);
	Check(TEXT("term above its threshold (0.5 + speed - 0.1)"), Copy->GetTraitValue(C.Genome, TEXT("TestThresholdAbove")), FMath::Clamp(0.5f + FMath::Max(0.f, Speed - 0.1f), 0.f, 2.f));
	if (Archetype)
	{
		// Extra traits do not change the physiology: same body as the live creature.
		const FEvoPhenotype P = Copy->ComputePhenotype(C.Genome, Archetype->Tuning, Simulation->GetFactors());
		Check(TEXT("same body mass"), P.BodyMass, C.Phenotype.BodyMass);
		Check(TEXT("same speed"), P.Speed, C.Phenotype.Speed);
		Check(TEXT("same basal burn"), P.BaseBurn, C.Phenotype.BaseBurn);
		// Default locomotion: the speed gene, lower for climbers (long arms, claws).
		const int32 ClimbingGene = Copy->FindGene(Copy->ClimbingGene);
		const float Climbing = ClimbingGene != INDEX_NONE ? C.Genome.Get(ClimbingGene) : 0.f;
		Check(TEXT("locomotion = speed - 0.25 x climbing"), P.GetTrait(Copy->FindTrait(Copy->LocomotionTrait)), FMath::Clamp(Speed - (ClimbingGene != INDEX_NONE ? 0.25f * Climbing : 0.f), 0.f, 1.f));
	}
	UE_LOG(LogEvolution, Display, TEXT("evo.TestTraits: %s (%d failure(s))"), Failures == 0 ? TEXT("PASSED") : TEXT("FAILED"), Failures);
}

void UEvoDevSubsystem::LogSelection(UWorld* World, int32 OnlySpeciesId)
{
	const UEvoSimulationSubsystem* Simulation = World ? World->GetSubsystem<UEvoSimulationSubsystem>() : nullptr;
	if (!Simulation)
	{
		return;
	}
	const UEnum* ImpactEnum = StaticEnum<EEvoPressureImpact>();
	for (const FEvoSpecies& S : Simulation->GetAllSpecies())
	{
		const bool bWanted = OnlySpeciesId != INDEX_NONE ? S.Id == OnlySpeciesId : !S.bExtinct;
		const FEvoSelectionReport& R = S.SelectionReport;
		if (!bWanted)
		{
			continue;
		}
		if (R.WindowSeconds <= 0.f)
		{
			UE_LOG(LogEvolution, Display, TEXT("Selection %s: no report yet"), *S.Name.ToString());
			continue;
		}
		UE_LOG(LogEvolution, Display, TEXT("Selection %s [t=%.0f..%.0fs]: population %.0f, births %d, deaths %d (%+.0f%%/min), lifespan %.0fs, old age %.2f of a lifetime"),
			*S.Name.ToString(), R.StartTime, R.StartTime + R.WindowSeconds, R.MeanPopulation, R.Births, R.Deaths, 100.f * R.GrowthPerMinute, R.MeanLifespan, R.OldAgeRisk);
		UE_LOG(LogEvolution, Display, TEXT("  energy per individual: in food %.2f (fruit %.2f) + hunted meat %.2f /s, out basal %.2f + movement %.2f + environment %.2f + young %.2f /s"),
			R.FoodEnergy, R.FruitEnergy, R.MeatEnergy, R.BasalBurn, R.MoveBurn, R.EnvironmentBurn, R.ReproductionCost);
		FString Diet;
		for (int32 F = 0; F < R.FoodSources.Num(); ++F)
		{
			const UEvoFoodResource* Food = Simulation->GetFood(F);
			Diet += FString::Printf(TEXT(" %s %.2f"), Food ? *Food->Id.ToString() : TEXT("?"), R.FoodSources[F]);
		}
		UE_LOG(LogEvolution, Display, TEXT("  diet (energy per individual per second):%s, hunting %.2f"), *Diet, R.MeatEnergy);

		// Most severe first.
		TArray<int32> Order;
		for (int32 Index = 0; Index < R.Pressures.Num(); ++Index) { Order.Add(Index); }
		Order.StableSort([&R](int32 A, int32 B) { return R.Pressures[A].Severity > R.Pressures[B].Severity; });
		for (const int32 Index : Order)
		{
			const FEvoSelectionPressure& P = R.Pressures[Index];
			FString Detail = FString::Printf(TEXT("deaths %d, lifetime risk %.2f"), P.Deaths, P.LifetimeRisk);
			switch (P.Kind)
			{
			case EEvoSelectionPressure::Environment: Detail += FString::Printf(TEXT(", energy +%.0f%%"), 100.f * P.EnergyCost); break;
			case EEvoSelectionPressure::Predation: Detail += P.EscapeRate >= 0.f ? FString::Printf(TEXT(", escaped %.0f%% of attacks"), 100.f * P.EscapeRate) : FString(TEXT(", never attacked")); break;
			case EEvoSelectionPressure::Competition: Detail = FString::Printf(TEXT("food %s %.0f%%, births prevented %.0f%%"), P.EnergyCost >= 0.f ? TEXT("lost") : TEXT("won"), 100.f * FMath::Abs(P.EnergyCost), 100.f * P.BlockedBirthShare); break;
			case EEvoSelectionPressure::Reproduction: Detail = FString::Printf(TEXT("%.1f offspring per lifetime"), P.LifetimeOffspring); break;
			case EEvoSelectionPressure::Development: Detail = FString::Printf(TEXT("%d conceptions did not develop (%.1f%%)"), P.Deaths, 100.f * P.FailedConceptionShare); break;
			default: break;
			}
			UE_LOG(LogEvolution, Display, TEXT("  %s%-13s %-16s severity %.2f  (%s)"), Index == R.MainPressure ? TEXT("> ") : TEXT("  "),
				*P.DisplayName.ToString(), *ImpactEnum->GetDisplayNameTextByValue(static_cast<int64>(P.Impact)).ToString(), P.Severity, *Detail);
		}
	}
}

void UEvoDevSubsystem::LogEvents(UWorld* World, int32 Count, int32 OnlySpeciesId)
{
	const UEvoSimulationSubsystem* Simulation = World ? World->GetSubsystem<UEvoSimulationSubsystem>() : nullptr;
	if (!Simulation)
	{
		return;
	}
	const TArray<FEvoEvent>& Events = Simulation->GetEvents();
	auto EnumName = [](const UEnum* Enum, int64 Value) { return Enum->GetNameStringByValue(Value); };
	auto SpeciesName = [Simulation](int32 Id) { const FEvoSpecies* S = Simulation->FindSpecies(Id); return S ? S->Name.ToString() : FString(TEXT("?")); };

	TArray<const FEvoEvent*> Shown;
	for (int32 Index = Events.Num() - 1; Index >= 0 && Shown.Num() < Count; --Index)
	{
		if (OnlySpeciesId == INDEX_NONE || Events[Index].Involves(OnlySpeciesId))
		{
			Shown.Insert(&Events[Index], 0);
		}
	}
	for (const FEvoEvent* E : Shown)
	{
		FString SpeciesList;
		for (const FEvoEventSpecies& S : E->Species)
		{
			SpeciesList += FString::Printf(TEXT("%s%s %s(%d)"), SpeciesList.IsEmpty() ? TEXT("") : TEXT(", "), *EnumName(StaticEnum<EEvoEventRole>(), static_cast<int64>(S.Role)), *SpeciesName(S.SpeciesId), S.Count);
		}
		const FEvoEventCause& C = E->Cause;
		FString Cause = EnumName(StaticEnum<EEvoEventCauseKind>(), static_cast<int64>(C.Kind));
		if (C.Kind == EEvoEventCauseKind::Pressure)
		{
			Cause += TEXT(":") + EnumName(StaticEnum<EEvoSelectionPressure>(), static_cast<int64>(C.Pressure));
			if (C.Pressure == EEvoSelectionPressure::Environment)
			{
				Cause += FString::Printf(TEXT("[%d]"), C.FactorIndex);
			}
		}
		if (!C.Source.IsNone() || !C.SourceName.IsEmpty())
		{
			Cause += FString::Printf(TEXT(" source=%s \"%s\""), *C.Source.ToString(), *C.SourceName.ToString());
		}
		Cause += FString::Printf(TEXT(" value=%.3g"), C.Value);
		if (C.EventId != INDEX_NONE)
		{
			Cause += FString::Printf(TEXT(" after #%d"), C.EventId);
		}
		const FEvoEventContext& X = E->Context;
		FString Context = FString::Printf(TEXT("cell %d biome %s pop %d gen %d, world %d in %d species, drift %+.1f"),
			X.Cell, X.Biome >= 0 && X.Biome < EvoBiomeCount ? *EnumName(StaticEnum<EEvoBiome>(), X.Biome) : TEXT("-"), X.Population, X.Generation, X.TotalPopulation, X.LivingSpecies, X.TemperatureDrift);
		if (X.bHasMainPressure)
		{
			Context += FString::Printf(TEXT(", main pressure %s%s %.2f"), *EnumName(StaticEnum<EEvoSelectionPressure>(), static_cast<int64>(X.MainPressure)),
				X.MainPressure == EEvoSelectionPressure::Environment ? *FString::Printf(TEXT("[%d]"), X.MainPressureFactor) : TEXT(""), X.MainPressureSeverity);
		}
		const FEvoEventConsequence& R = E->Consequence;
		UE_LOG(LogEvolution, Display, TEXT("#%d t=%.0fs %s (%s, %s) | %s"), E->Id, E->Time, *EnumName(StaticEnum<EEvoEventType>(), static_cast<int64>(E->Type)),
			*EnumName(StaticEnum<EEvoEventCategory>(), static_cast<int64>(E->Category)), *EnumName(StaticEnum<EEvoEventImportance>(), static_cast<int64>(E->Importance)),
			*UEvoJournalSubsystem::DescribeSimulationEvent(*Simulation, *E).ToString());
		UE_LOG(LogEvolution, Display, TEXT("    species: %s | cause: %s"), SpeciesList.IsEmpty() ? TEXT("-") : *SpeciesList, *Cause);
		UE_LOG(LogEvolution, Display, TEXT("    context: %s | consequence: %s %.3g -> %.3g, count %d, over %.0fs"), *Context,
			R.Trait.IsNone() ? TEXT("-") : *R.Trait.ToString(), R.Before, R.After, R.Count, R.Duration);
	}

	// Summary and consistency of the whole history.
	TMap<FString, int32> ByType;
	int32 ByCategory[5] = {};
	int32 ByImportance[3] = {};
	int32 Unordered = 0;
	int32 BadCauses = 0;
	int32 LinkedCauses = 0;
	for (int32 Index = 0; Index < Events.Num(); ++Index)
	{
		const FEvoEvent& E = Events[Index];
		++ByType.FindOrAdd(EnumName(StaticEnum<EEvoEventType>(), static_cast<int64>(E.Type)));
		++ByCategory[FMath::Clamp(static_cast<int32>(E.Category), 0, 4)];
		++ByImportance[FMath::Clamp(static_cast<int32>(E.Importance), 0, 2)];
		if (Index > 0 && (E.Id <= Events[Index - 1].Id || E.Time < Events[Index - 1].Time))
		{
			++Unordered;
		}
		if (E.Cause.EventId != INDEX_NONE)
		{
			// A cause is always an earlier event (it may have been dropped from a full history).
			const FEvoEvent* CauseEvent = Simulation->FindEvent(E.Cause.EventId);
			(E.Cause.EventId >= E.Id || (CauseEvent && CauseEvent->Time > E.Time)) ? ++BadCauses : ++LinkedCauses;
		}
	}
	FString Types;
	for (const TPair<FString, int32>& Pair : ByType)
	{
		Types += FString::Printf(TEXT(" %s=%d"), *Pair.Key, Pair.Value);
	}
	UE_LOG(LogEvolution, Display, TEXT("evo.Events: %d events (next id %d) | biological %d, ecological %d, geographic %d, catastrophic %d, historic %d | minor %d, notable %d, major %d | causes linked %d"),
		Events.Num(), Events.Num() > 0 ? Events.Last().Id + 1 : 0, ByCategory[0], ByCategory[1], ByCategory[2], ByCategory[3], ByCategory[4], ByImportance[0], ByImportance[1], ByImportance[2], LinkedCauses);
	UE_LOG(LogEvolution, Display, TEXT("evo.Events types:%s"), *Types);
	UE_LOG(LogEvolution, Display, TEXT("evo.Events check: %s (%d out of order, %d causes not earlier)"), Unordered == 0 && BadCauses == 0 ? TEXT("PASSED") : TEXT("FAILED"), Unordered, BadCauses);
	if (const UEvoJournalSubsystem* Journal = World->GetSubsystem<UEvoJournalSubsystem>())
	{
		const int32 Linked = Journal->GetEntries().FilterByPredicate([](const FEvoJournalEntry& Entry) { return Entry.EventId != INDEX_NONE; }).Num();
		UE_LOG(LogEvolution, Display, TEXT("evo.Events journal: %d entries, %d told from events"), Journal->GetEntries().Num(), Linked);
	}
}

void UEvoDevSubsystem::LogLineage(UWorld* World, int32 OnlySpeciesId)
{
	const UEvoSimulationSubsystem* Simulation = World ? World->GetSubsystem<UEvoSimulationSubsystem>() : nullptr;
	const UEvoGenomeConfig* GenomeConfig = Simulation ? Simulation->GetGenomeConfig() : nullptr;
	if (!Simulation || !GenomeConfig)
	{
		return;
	}
	const TArray<FEvoSpecies>& AllSpecies = Simulation->GetAllSpecies();
	auto NameOf = [&AllSpecies](int32 Id) { return AllSpecies.IsValidIndex(Id) ? AllSpecies[Id].Name.ToString() : FString(TEXT("?")); };
	const UEnum* EventEnum = StaticEnum<EEvoLineageEventType>();

	for (const FEvoSpecies& S : AllSpecies)
	{
		if (OnlySpeciesId != INDEX_NONE && S.Id != OnlySpeciesId)
		{
			continue;
		}
		FString Ancestry;
		for (const int32 Id : Simulation->GetSpeciesAncestry(S.Id))
		{
			Ancestry += (Ancestry.IsEmpty() ? TEXT("") : TEXT(" < ")) + NameOf(Id);
		}
		FString Daughters;
		for (const int32 Id : Simulation->GetDaughterSpecies(S.Id))
		{
			Daughters += (Daughters.IsEmpty() ? TEXT("") : TEXT(", ")) + NameOf(Id);
		}
		const float Change = S.AncestorForms.Num() > 0 ? GenomeConfig->GeneticDistance(S.AncestorForms[0].MeanGenome, S.AncestorForms.Last().MeanGenome) : 0.f;
		UE_LOG(LogEvolution, Display, TEXT("Lineage #%d %s [%s pop=%d gen=%d]: lineage=%s depth=%d ancestry=%s daughters=%s"),
			S.Id, *S.Name.ToString(), S.bExtinct ? TEXT("extinct") : TEXT("living"), S.Population, S.MaxGeneration,
			*NameOf(S.LineageId), S.LineageDepth, *Ancestry, Daughters.IsEmpty() ? TEXT("-") : *Daughters);
		UE_LOG(LogEvolution, Display, TEXT("  founded t=%.0fs gen=%d  type specimen #%d (parent #%d, gen %d, born t=%.0fs)  forms=%d every %.0fs, change since the first=%.3f"),
			S.FoundedTime, S.FoundedGeneration, S.TypeSpecimen.CreatureId, S.TypeSpecimen.ParentId, S.TypeSpecimen.Generation, S.TypeSpecimen.BirthTime,
			S.AncestorForms.Num(), S.AncestorFormInterval, Change);
		FString Events;
		for (const FEvoLineageEvent& Event : S.KeyEvents)
		{
			Events += FString::Printf(TEXT("%s[t=%.0f g=%d %s"), Events.IsEmpty() ? TEXT("") : TEXT(" "), Event.Time, Event.Generation,
				*EventEnum->GetNameStringByValue(static_cast<int64>(Event.Type)));
			if (Event.OtherSpeciesId != INDEX_NONE) { Events += TEXT(" ") + NameOf(Event.OtherSpeciesId); }
			if (Event.Value != 0) { Events += FString::Printf(TEXT(" %d"), Event.Value); }
			if (!Event.Trait.IsNone()) { Events += TEXT(" ") + Event.Trait.ToString(); }
			if (Event.CreatureId != INDEX_NONE) { Events += FString::Printf(TEXT(" #%d"), Event.CreatureId); }
			Events += TEXT("]");
		}
		UE_LOG(LogEvolution, Display, TEXT("  events: %s"), *Events);
	}

	// Individual identities: parents known, parents still alive, own mutations.
	TSet<int32> LivingIds;
	for (const FEvoCreature& C : Simulation->GetCreatures())
	{
		if (C.bAlive) { LivingIds.Add(C.Id); }
	}
	int32 Living = 0, KnownParent = 0, TwoParents = 0, LivingParent = 0, OlderParent = 0;
	double MutationSum = 0.0;
	const FEvoCreature* Example = nullptr;
	for (const FEvoCreature& C : Simulation->GetCreatures())
	{
		if (!C.bAlive || (OnlySpeciesId != INDEX_NONE && C.SpeciesId != OnlySpeciesId))
		{
			continue;
		}
		++Living;
		MutationSum += C.MutationDistance;
		if (C.ParentId != INDEX_NONE)
		{
			++KnownParent;
			TwoParents += C.OtherParentId != INDEX_NONE;
			LivingParent += LivingIds.Contains(C.ParentId) ? 1 : 0;
			OlderParent += C.ParentId < C.Id ? 1 : 0;
			if (!Example || C.Generation > Example->Generation) { Example = &C; }
		}
	}
	UE_LOG(LogEvolution, Display, TEXT("Individuals: %d living, %d with two parents, %d with a known parent (%d parents older than their child, %d still alive), mean own mutations=%.4f"),
		Living, TwoParents, KnownParent, OlderParent, LivingParent, Living > 0 ? MutationSum / Living : 0.0);
	if (Example)
	{
		FEvoCreatureView View;
		Simulation->GetCreatureView(Example->Id, View);
		UE_LOG(LogEvolution, Display, TEXT("  youngest line: #%d gen=%d parent=#%d other=%d species=%s lineage=%s born t=%.0fs own mutations=%.4f"),
			View.Id, View.Generation, View.ParentId, View.OtherParentId, *NameOf(View.SpeciesId), *NameOf(View.LineageId), View.BirthTime, View.MutationDistance);
	}
}

void UEvoDevSubsystem::LogStatistics(UWorld* World)
{
	const UEvoSimulationSubsystem* Simulation = World ? World->GetSubsystem<UEvoSimulationSubsystem>() : nullptr;
	const UEvoGenomeConfig* GenomeConfig = Simulation ? Simulation->GetGenomeConfig() : nullptr;
	if (!Simulation || !GenomeConfig)
	{
		return;
	}
	double TemperatureSum = 0.0;
	int32 Stressed = 0;
	for (const FEvoCreature& C : Simulation->GetCreatures())
	{
		TemperatureSum += Simulation->GetCellInfo(C.Cell).Temperature;
		for (int32 F = 0; F < Simulation->GetNumFactors(); ++F)
		{
			bool bAbove = false;
			if (Simulation->GetFactor(F) && Simulation->GetFactor(F)->ComputeStress(C.Phenotype.Tolerance[F], Simulation->GetFactorValue(F, C.Cell), bAbove) > 0.f)
			{
				++Stressed;
				break;
			}
		}
	}
	const int32 Count = FMath::Max(1, Simulation->GetCreatures().Num());
	UE_LOG(LogEvolution, Display, TEXT("t=%.0fs  population=%d (herbivores %d, carnivores %d)  species=%d  mean temperature under creatures=%.1fC  stressed=%d"),
		Simulation->GetSimTime(), Simulation->GetTotalPopulation(), Simulation->GetPopulationByDiet(EEvoDiet::Herbivore), Simulation->GetPopulationByDiet(EEvoDiet::Carnivore),
		Simulation->GetLivingSpeciesCount(), TemperatureSum / Count, Stressed);
	if (const UEvoJournalSubsystem* Journal = World->GetSubsystem<UEvoJournalSubsystem>())
	{
		UE_LOG(LogEvolution, Display, TEXT("  journal: %d entries, last: %s"), Journal->GetEntries().Num(), Journal->GetEntries().Num() > 0 ? *Journal->GetEntries().Last().Message.ToString() : TEXT("-"));
	}
	for (const FEvoSpecies& S : Simulation->GetAllSpecies())
	{
		FString Genes;
		for (int32 G = 0; G < GenomeConfig->NumGenes(); ++G)
		{
			Genes += FString::Printf(TEXT("%s=%.2f "), *GenomeConfig->Genes[G].Id.ToString(), S.GeneMean.Values[G]);
		}
		FString Deaths;
		for (int32 Cause = 0; Cause < S.DeathsByCause.Num(); ++Cause)
		{
			if (S.DeathsByCause[Cause] > 0)
			{
				Deaths += FString::Printf(TEXT("%s:%d "), *Simulation->GetDeathCauseName(Cause).ToString(), S.DeathsByCause[Cause]);
			}
		}
		UE_LOG(LogEvolution, Display, TEXT("  %s [%s%s] pop=%d (canopy %d) peak=%d gen=%d %slegs=%.1f litter=%.1f comfort=[%.0f, %.0f] deaths: %s"),
			*S.Name.ToString(), S.Diet == EEvoDiet::Carnivore ? TEXT("carnivore") : TEXT("herbivore"), S.ParentSpeciesId != INDEX_NONE ? TEXT(", daughter") : TEXT(""),
			S.Population, S.CanopyPopulation, S.PeakPopulation, S.MaxGeneration, *Genes, S.MeanLegPairs, S.MeanLitterSize, S.MeanColdLimit, S.MeanHeatLimit, *Deaths);
	}
}

void UEvoDevSubsystem::IntroducePredators(UWorld* World, int32 Count)
{
	UEvoSimulationSubsystem* Simulation = World ? World->GetSubsystem<UEvoSimulationSubsystem>() : nullptr;
	if (!Simulation || !Simulation->HasWorld())
	{
		return;
	}
	int32 Carnivores = INDEX_NONE;
	for (int32 Index = 0; Index < Simulation->GetNumArchetypes(); ++Index)
	{
		if (Simulation->GetArchetype(Index)->Diet == EEvoDiet::Carnivore) { Carnivores = Index; break; }
	}
	// Densest herbivore cell.
	const TArray<uint16>& Counts = Simulation->GetCreatureCounts();
	int32 BestCell = INDEX_NONE;
	int32 Best = 0;
	for (int32 Cell = 0; Cell < Counts.Num(); ++Cell)
	{
		if (Counts[Cell] > Best) { Best = Counts[Cell]; BestCell = Cell; }
	}
	if (Carnivores == INDEX_NONE || BestCell == INDEX_NONE)
	{
		UE_LOG(LogEvolution, Warning, TEXT("evo.Predators: no carnivore archetype or no herd"));
		return;
	}
	const FEvoGenome Founder = Simulation->MakeFounderGenome(Carnivores);
	const int32 SpeciesId = Simulation->CreateSpecies(FText::GetEmpty(), Founder, Carnivores);
	const int32 Spawned = Simulation->SpawnCreatures(SpeciesId, Founder, BestCell, Count, 2.f);
	UE_LOG(LogEvolution, Display, TEXT("evo.Predators: %d carnivores introduced at cell %d"), Spawned, BestCell);
}

namespace EvoDevPrivate
{
	/** Measurements of one bench run (one seed). */
	struct FEvoBenchRun
	{
		/** Milestones of body forms (phase 7D-2): minute of each form (legs regained, upright, hands) and stage, -1 never. */
		float Milestones[EvoMilestones::Count][3] = { { -1.f, -1.f, -1.f }, { -1.f, -1.f, -1.f }, { -1.f, -1.f, -1.f } };
		int32 Grasps = 0, YoungTaken = 0, Wrestles = 0;
		int32 NicheMinutes = 0;
		int32 HunterMinutes = 0;
		int32 NicheBiome = INDEX_NONE;
		int32 SpeciesA = INDEX_NONE, SpeciesB = INDEX_NONE;
		int32 Seed = 0;
		bool bAlive = false;
		int32 FinalPopulation = 0;
		int32 Peak = 0;
		int32 Herbivores = 0;
		int32 Carnivores = 0;
		int32 LivingSpecies = 0;
		int32 SpeciesTotal = 0;
		int32 Speciations = 0;
		int32 Extinctions = 0;
		int32 MaxGeneration = 0;
		/** Mean weighted standard deviation of the genes inside each species (population-weighted). */
		float Diversity = 0.f;
		/** Mean genetic distance between living creatures and the founders of their root lineage. */
		float Drift = 0.f;
		/** Share of land cells with a canopy, share of creatures living in it; plant eaters: mean climbing gene, share able to climb. */
		float Forest = 0.f;
		float Canopy = 0.f;
		float Climbing = 0.f;
		float Climbers = 0.f;
		/** Body plans of the living creatures: count per form (EEvoBodyForm), mean shape genes, mean mass factor and stature. */
		int32 Forms[5] = {};
		float NeckGene = 0.f;
		float TailGene = 0.f;
		float BodyGene = 0.f;
		float LegGene = 0.f;
		float MassScale = 0.f;
		float Stature = 0.f;
		/** Body graph (phase 7B/7C): pairs per living animal by role, dormant pairs, share with a graph of their own. */
		float Expressed = 0.f, Bearing = 0.f, Auxiliary = 0.f, Vestigial = 0.f, Dormant = 0.f, WithGraph = 0.f;
		/** Tips of the limbs (phase 7D): means over expressed pairs, then grasp, stride spent and share with a hand per animal. */
		float Dexterity = 0.f, Claw = 0.f, Digits = 0.f, Opposition = 0.f, Grasp = 0.f, StrideSpent = 0.f, WithHands = 0.f;
		int32 Glides = 0;
		int32 GlidingSpecies = 0;
		int32 Membranes = 0;
		/** Daughter species by kind of speciation (EEvoSplitKind). */
		int32 SplitKinds[6] = {};
		/** Food web, from the last selection reports: share of all the energy eaten drawn from each food resource, then from hunting. */
		float FoodShares[EvoMaxFoods + 1] = {};
		/** Living species drawing at least 10 % of their energy from each food resource, then from hunting. */
		int32 Eaters[EvoMaxFoods + 1] = {};
		/** Mean diet overlap (Pianka, 0 = no food in common, 1 = same diet) over the pairs of living species; -1 below two species. */
		float DietOverlap = -1.f;
		/** Mean carcass stock per land cell. */
		float CarcassStock = 0.f;
		FEvoSpeciationDiagnostics Checks;
		/** Access, meals, costs and births per layer and biome over the whole game. */
		FEvoHabitatMeasures Habitats;
		/** Islands: arrivals on another land mass, matings between natives of different land masses, their offspring. */
		int32 Crossings = 0, IslandMatings = 0, IslandOffspring = 0;
		double MeanStepMs = 0.0;
		double MaxStepMs = 0.0;
		uint32 Checksum = 0;
		/** -1 not checked, 0 mismatch, 1 replay identical. */
		int32 Deterministic = -1;
		FString Curve;
	};

	static void MeasureGenetics(const UEvoSimulationSubsystem& Simulation, FEvoBenchRun& Run)
	{
		const UEvoGenomeConfig* GenomeConfig = Simulation.GetGenomeConfig();
		const TArray<FEvoSpecies>& AllSpecies = Simulation.GetAllSpecies();
		const TArray<FEvoCreature>& Creatures = Simulation.GetCreatures();
		const int32 NumGenes = GenomeConfig->NumGenes();
		float WeightSum = 0.f;
		for (int32 G = 0; G < NumGenes; ++G) { WeightSum += GenomeConfig->Genes[G].SpeciationWeight; }

		// Within-species spread: two passes per species on the living creatures.
		TArray<TArray<double>> Sum, SumSq;
		TArray<int32> Count;
		Sum.SetNum(AllSpecies.Num());
		SumSq.SetNum(AllSpecies.Num());
		Count.SetNumZeroed(AllSpecies.Num());
		for (int32 Id = 0; Id < AllSpecies.Num(); ++Id)
		{
			Sum[Id].SetNumZeroed(NumGenes);
			SumSq[Id].SetNumZeroed(NumGenes);
		}
		double DriftSum = 0.0;
		int32 Living = 0;
		for (const FEvoCreature& C : Creatures)
		{
			if (!C.bAlive || !AllSpecies.IsValidIndex(C.SpeciesId))
			{
				continue;
			}
			++Count[C.SpeciesId];
			for (int32 G = 0; G < NumGenes; ++G)
			{
				Sum[C.SpeciesId][G] += C.Genome.Genes[G];
				SumSq[C.SpeciesId][G] += C.Genome.Genes[G] * C.Genome.Genes[G];
			}
			int32 Root = C.SpeciesId;
			for (int32 Guard = 0; Guard < AllSpecies.Num() && AllSpecies[Root].ParentSpeciesId != INDEX_NONE && AllSpecies.IsValidIndex(AllSpecies[Root].ParentSpeciesId); ++Guard)
			{
				Root = AllSpecies[Root].ParentSpeciesId;
			}
			DriftSum += GenomeConfig->GeneticDistance(C.Genome, AllSpecies[Root].FounderGenome);
			++Living;
		}
		double Diversity = 0.0;
		for (int32 Id = 0; Id < AllSpecies.Num(); ++Id)
		{
			if (Count[Id] == 0 || WeightSum <= 0.f)
			{
				continue;
			}
			double Spread = 0.0;
			for (int32 G = 0; G < NumGenes; ++G)
			{
				const double Mean = Sum[Id][G] / Count[Id];
				Spread += GenomeConfig->Genes[G].SpeciationWeight * FMath::Sqrt(FMath::Max(0.0, SumSq[Id][G] / Count[Id] - Mean * Mean));
			}
			Diversity += Spread / WeightSum * Count[Id];
		}
		Run.Diversity = Living > 0 ? static_cast<float>(Diversity / Living) : 0.f;
		Run.Drift = Living > 0 ? static_cast<float>(DriftSum / Living) : 0.f;
	}

	/** What the living species ate over their last selection report window (energy per second, all individuals). */
	static void MeasureFoodWeb(const UEvoSimulationSubsystem& Simulation, FEvoBenchRun& Run)
	{
		const int32 NumFoods = FMath::Min(Simulation.GetNumFoods(), EvoMaxFoods);
		const int32 Carcass = Simulation.GetCarcassFood();
		double Totals[EvoMaxFoods + 1] = {};
		TArray<TArray<double>> Diets;
		for (const FEvoSpecies& S : Simulation.GetAllSpecies())
		{
			const FEvoSelectionReport& R = S.SelectionReport;
			if (S.bExtinct || R.WindowSeconds <= 0.f)
			{
				continue;
			}
			// Diet of the species: share of its energy from each food, hunting last.
			TArray<double>& Diet = Diets.AddDefaulted_GetRef();
			Diet.Init(0.0, NumFoods + 1);
			double Eaten = R.MeatEnergy;
			for (int32 F = 0; F < NumFoods && F < R.FoodSources.Num(); ++F)
			{
				Totals[F] += R.FoodSources[F] * R.MeanPopulation;
				Eaten += R.FoodSources[F];
				Diet[F] = R.FoodSources[F];
			}
			Totals[NumFoods] += R.MeatEnergy * R.MeanPopulation;
			Diet[NumFoods] = R.MeatEnergy;
			if (Eaten <= 0.0)
			{
				Diets.Pop();
				continue;
			}
			for (int32 F = 0; F <= NumFoods; ++F)
			{
				Diet[F] /= Eaten;
				Run.Eaters[F] += Diet[F] >= 0.1 ? 1 : 0;
			}
		}
		// Niche overlap of the species two by two (Pianka): how much of their food they share.
		double Overlap = 0.0;
		int32 Pairs = 0;
		for (int32 A = 0; A < Diets.Num(); ++A)
		{
			for (int32 B = A + 1; B < Diets.Num(); ++B)
			{
				double Shared = 0.0, SquaresA = 0.0, SquaresB = 0.0;
				for (int32 F = 0; F <= NumFoods; ++F)
				{
					Shared += Diets[A][F] * Diets[B][F];
					SquaresA += Diets[A][F] * Diets[A][F];
					SquaresB += Diets[B][F] * Diets[B][F];
				}
				Overlap += SquaresA > 0.0 && SquaresB > 0.0 ? Shared / FMath::Sqrt(SquaresA * SquaresB) : 0.0;
				++Pairs;
			}
		}
		Run.DietOverlap = Pairs > 0 ? static_cast<float>(Overlap / Pairs) : -1.f;
		double All = 0.0;
		for (int32 F = 0; F <= NumFoods; ++F) { All += Totals[F]; }
		for (int32 F = 0; F <= NumFoods; ++F) { Run.FoodShares[F] = All > 0.0 ? static_cast<float>(Totals[F] / All) : 0.f; }
		if (Carcass != INDEX_NONE)
		{
			double Stock = 0.0;
			int32 Land = 0;
			for (int32 Cell = 0; Cell < Simulation.GetNumCells(); ++Cell)
			{
				if (Simulation.GetAltitudes()[Cell] >= 0.f)
				{
					Stock += Simulation.GetFoodAmount(Carcass, Cell);
					++Land;
				}
			}
			Run.CarcassStock = Land > 0 ? static_cast<float>(Stock / Land) : 0.f;
		}
	}

	/** Per layer: share of the life spent there, energy per second while eating, balance per second lived there (meals minus every cost). */
	static FString FormatLayers(const UEvoSimulationSubsystem& Simulation, const FEvoHabitatMeasures& M)
	{
		double Total = 0.0;
		for (int32 L = 0; L < EvoLayerCount; ++L) { Total += M.LayerSeconds[L]; }
		FString Out;
		for (int32 L = 0; L < EvoLayerCount; ++L)
		{
			if (M.LayerSeconds[L] <= 0.0) { continue; }
			const FEvoHabitat* H = Simulation.Habitat(static_cast<uint8>(L));
			const FString Name = H ? H->Name.ToString() : StaticEnum<EEvoHabitatLayer>()->GetNameStringByValue(L);
			Out += FString::Printf(TEXT("  %s access=%.1f%% meal=%.2f/s net=%+.3f/s"), *Name, 100.0 * M.LayerSeconds[L] / FMath::Max(Total, 1e-6),
				M.LayerMealSeconds[L] > 0.0 ? M.LayerMealEnergy[L] / M.LayerMealSeconds[L] : 0.0, (M.LayerMealEnergy[L] - M.LayerBurn[L]) / M.LayerSeconds[L]);
		}
		return Out;
	}

	/** Per biome: share of the life spent there, energy eaten per second lived there, births per 100 creature-minutes. */
	static FString FormatBiomes(const UEvoSimulationSubsystem& Simulation, const FEvoHabitatMeasures& M)
	{
		double Total = 0.0;
		for (int32 B = 0; B < EvoBiomeCount; ++B) { Total += M.BiomeSeconds[B]; }
		const UEvoBiomeSet* Biomes = Simulation.GetBiomeSet();
		FString Out;
		for (int32 B = 0; B < EvoBiomeCount; ++B)
		{
			if (M.BiomeSeconds[B] <= 0.0) { continue; }
			const FString Name = Biomes ? Biomes->GetBiomeName(static_cast<EEvoBiome>(B)).ToString() : FString::FromInt(B);
			Out += FString::Printf(TEXT("  %s access=%.1f%% intake=%.3f/s births=%.2f"), *Name, 100.0 * M.BiomeSeconds[B] / FMath::Max(Total, 1e-6),
				M.BiomeEnergy[B] / M.BiomeSeconds[B], 100.0 * 60.0 * M.BiomeBirths[B] / M.BiomeSeconds[B]);
		}
		return Out;
	}

	static FString FormatFoodShares(const UEvoSimulationSubsystem& Simulation, const float* Shares)
	{
		FString Text;
		const int32 NumFoods = FMath::Min(Simulation.GetNumFoods(), EvoMaxFoods);
		for (int32 F = 0; F < NumFoods; ++F)
		{
			const UEvoFoodResource* Food = Simulation.GetFood(F);
			Text += FString::Printf(TEXT("%s=%.1f%% "), Food ? *Food->Id.ToString() : TEXT("?"), 100.f * Shares[F]);
		}
		return Text + FString::Printf(TEXT("hunting=%.1f%%"), 100.f * Shares[NumFoods]);
	}

	/** "Grass 2 Fruit 0 ... hunting 1": a count per food resource, then hunting. */
	static FString FormatFoodCounts(const UEvoSimulationSubsystem& Simulation, const int32* Counts)
	{
		FString Text;
		const int32 NumFoods = FMath::Min(Simulation.GetNumFoods(), EvoMaxFoods);
		for (int32 F = 0; F < NumFoods; ++F)
		{
			const UEvoFoodResource* Food = Simulation.GetFood(F);
			Text += FString::Printf(TEXT("%s %d "), Food ? *Food->Id.ToString() : TEXT("?"), Counts[F]);
		}
		return Text + FString::Printf(TEXT("hunting %d"), Counts[NumFoods]);
	}

	/** Plays one seed headless and measures it. */
	// Consecutive minute samples for the SAME pair and biome. Diet is the measured energy budget.
	static void MeasureCoexistence(const UEvoSimulationSubsystem& Simulation, FEvoBenchRun& Run, TMap<FIntVector, int32>& Streaks)
	{
		const auto& Species = Simulation.GetAllSpecies();
		TArray<int32> Counts;
		Counts.Init(0, Species.Num() * EvoBiomeCount);
		for (const FEvoCreature& C : Simulation.GetCreatures())
		{
			++Counts[C.SpeciesId * EvoBiomeCount + Simulation.GetBiomes()[C.Cell]];
		}
		TMap<FIntVector, int32> Next;
		for (const FEvoSpecies& A : Species)
		{
			if (A.Population < 3) { continue; }
			for (const FEvoSpecies& B : Species)
			{
				if (B.Id <= A.Id || B.Population < 3) { continue; }
				for (int32 Biome = 0; Biome < EvoBiomeCount; ++Biome)
				{
					if (Counts[A.Id * EvoBiomeCount + Biome] < 3 || Counts[B.Id * EvoBiomeCount + Biome] < 3) { continue; }
					// Global diets could differ simply because the species also visit different biomes.
					const auto& X = A.SelectionReport.LocalDiet[Biome];
					const auto& Y = B.SelectionReport.LocalDiet[Biome];
					double XY = 0.0, XX = 0.0, YY = 0.0;
					for (int32 I = 0; I <= EvoMaxFoods; ++I)
					{
						XY += X[I] * Y[I];
						XX += FMath::Square(X[I]);
						YY += FMath::Square(Y[I]);
					}
					if (XX * YY <= 0.0 || XY >= 0.8 * FMath::Sqrt(XX * YY)) { continue; }
					const FIntVector Pair(A.Id, B.Id, Biome);
					const int32 Minutes = 1 + Streaks.FindRef(Pair);
					Next.Add(Pair, Minutes);
					if (A.Diet != B.Diet) { Run.HunterMinutes = FMath::Max(Run.HunterMinutes, Minutes); }
					else if (Minutes > Run.NicheMinutes)
					{
						Run.NicheMinutes = Minutes;
						Run.NicheBiome = Biome;
						Run.SpeciesA = A.Id;
						Run.SpeciesB = B.Id;
					}
				}
			}
		}
		Streaks = MoveTemp(Next);
	}

	static FEvoBenchRun PlayBenchSeed(UWorld* World, UEvoSimulationSubsystem& Simulation, UEvoLevelDefinition* Level, int32 Seed, float Minutes, int32 PredatorMinute, int32 PowerSlot = 0, int32 PowerMinute = 10)
	{
		FEvoBenchRun Run;
		Run.Seed = Seed;
		Simulation.StartNewGame(Level, Seed);
		bool bPredatorsIntroduced = false;
		double TotalSeconds = 0.0;
		int64 TotalSteps = 0;
		TMap<FIntVector, int32> Streaks;
		for (int32 Minute = 0; Minute < FMath::CeilToInt(Minutes); ++Minute)
		{
			// Like a sensible player: predators only once the herd is big enough.
			if (PredatorMinute > 0 && Minute >= PredatorMinute && !bPredatorsIntroduced && Simulation.GetTotalPopulation() >= 60)
			{
				UEvoDevSubsystem::IntroducePredators(World, 8);
				bPredatorsIntroduced = true;
			}
			// The player's power, once, on the most crowded cell (as evo.Power <slot> herd).
			if (PowerSlot > 0 && Minute == PowerMinute)
			{
				UEvoPowerSubsystem* Powers = World->GetSubsystem<UEvoPowerSubsystem>();
				const TArray<uint16>& Counts = Simulation.GetCreatureCounts();
				int32 Cell = INDEX_NONE;
				for (int32 Index = 0; Index < Counts.Num(); ++Index) { Cell = (Counts[Index] > 0 && (Cell == INDEX_NONE || Counts[Index] > Counts[Cell])) ? Index : Cell; }
				if (Powers && Cell != INDEX_NONE && Powers->GetAvailablePowers().IsValidIndex(PowerSlot - 1))
				{
					UEvoPowerDefinition* Power = Powers->GetAvailablePowers()[PowerSlot - 1];
					Powers->AddEnergy(Power->Cost);
					FText Reason;
					Powers->ExecutePower(Power, Cell, Reason);
				}
			}
			const int64 StepsBefore = Simulation.GetStepCount();
			const double Start = FPlatformTime::Seconds();
			Simulation.RunHeadless(60.f);
			const double Elapsed = FPlatformTime::Seconds() - Start;
			MeasureCoexistence(Simulation, Run, Streaks);
			const int64 Steps = FMath::Max<int64>(1, Simulation.GetStepCount() - StepsBefore);
			TotalSeconds += Elapsed;
			TotalSteps += Steps;
			Run.MaxStepMs = FMath::Max(Run.MaxStepMs, Elapsed * 1000.0 / Steps);
			Run.Peak = FMath::Max(Run.Peak, Simulation.GetTotalPopulation());
			Run.Curve += FString::Printf(TEXT("%d "), Simulation.GetTotalPopulation());
		}
		Run.MeanStepMs = TotalSteps > 0 ? TotalSeconds * 1000.0 / TotalSteps : 0.0;
		Run.FinalPopulation = Simulation.GetTotalPopulation();
		Run.bAlive = Run.FinalPopulation > 0;
		Run.Herbivores = Simulation.GetPopulationByDiet(EEvoDiet::Herbivore);
		Run.Carnivores = Simulation.GetPopulationByDiet(EEvoDiet::Carnivore);
		Run.LivingSpecies = Simulation.GetLivingSpeciesCount();
		Run.SpeciesTotal = Simulation.GetAllSpecies().Num();
		for (const FEvoSpecies& S : Simulation.GetAllSpecies())
		{
			Run.Speciations += S.ParentSpeciesId != INDEX_NONE ? 1 : 0;
			Run.Extinctions += S.bExtinct ? 1 : 0;
			Run.MaxGeneration = FMath::Max(Run.MaxGeneration, S.MaxGeneration);
			Run.Glides += S.Glides;
			Run.GlidingSpecies += S.Glides > 0;
			if (S.ParentSpeciesId != INDEX_NONE) { ++Run.SplitKinds[FMath::Min(5, static_cast<int32>(S.SplitKind))]; }
		}
		Run.Checks = Simulation.GetSpeciationDiagnostics();
		Run.Habitats = Simulation.GetHabitatMeasures();
		for (const FEvoBodyMilestone& M : Simulation.GetLifeRegistry().Milestones)
		{
			const int32 Form = EvoMilestones::IndexOf(M.Id);
			if (Form != INDEX_NONE) { Run.Milestones[Form][FMath::Clamp(static_cast<int32>(M.Stage), 0, 2)] = M.Time / 60.f; }
		}
		Run.Grasps = Simulation.GetCarryLedger().Grasps;
		Run.YoungTaken = Simulation.GetCarryLedger().YoungTaken;
		Run.Wrestles = Simulation.GetCarryLedger().Wrestles;
		for (const FEvoSpecies& S : Simulation.GetAllSpecies())
		{
			Run.Crossings += S.Ecology.Crossings;
			Run.IslandMatings += S.Ecology.IslandMatings;
			Run.IslandOffspring += S.Ecology.IslandOffspring;
		}
		MeasureFoodWeb(Simulation, Run);
		MeasureGenetics(Simulation, Run);
		int32 Land = 0, Wooded = 0, InCanopy = 0, PlantEaters = 0, Climbers = 0;
		double ClimbingSum = 0.0;
		// The gene, not the trait: the trait also rises when bodies shrink (small bodies climb better).
		const int32 ClimbingGene = Simulation.GetGenomeConfig()->FindGene(Simulation.GetGenomeConfig()->ClimbingGene);
		const UEvoInnovationDefinition* Glide = Simulation.GetConfig()->Gliding;
		const int32 Module = Glide ? Simulation.GetGenomeConfig()->FindModule(Glide->RequiredModule) : INDEX_NONE;
		for (int32 Cell = 0; Cell < Simulation.GetNumCells(); ++Cell)
		{
			const bool bLand = Simulation.GetAltitudes()[Cell] >= 0.f;
			Land += bLand ? 1 : 0;
			Wooded += bLand && Simulation.HasCanopy(Cell) ? 1 : 0;
		}
		const UEvoGenomeConfig* Genetics = Simulation.GetGenomeConfig();
		const int32 ShapeGenes[4] = { Genetics->FindGene(Genetics->BodyPlan.NeckLengthTrait), Genetics->FindGene(Genetics->BodyPlan.TailLengthTrait),
			Genetics->FindGene(Genetics->BodyPlan.BodyLengthTrait), Genetics->FindGene(Genetics->BodyPlan.LegLengthTrait) };
		double ShapeSums[6] = {};
		double GraphSums[6] = {};
		double TipSums[4] = {}, HandSums[3] = {};
		int64 TipPairs = 0;
		int32 Alive = 0;
		for (const FEvoCreature& C : Simulation.GetCreatures())
		{
			if (C.bAlive)
			{
				++Alive;
				++Run.Forms[FMath::Clamp(static_cast<int32>(C.Phenotype.Body.Form), 0, 4)];
				for (int32 K = 0; K < 4; ++K) { ShapeSums[K] += C.Genome.Get(ShapeGenes[K]); }
				ShapeSums[4] += C.Phenotype.Body.MassScale;
				ShapeSums[5] += C.Phenotype.Body.Stature;
				const FEvoDevelopedBody& D = C.Phenotype.Developed;
				GraphSums[0] += D.ExpressedPairs;
				GraphSums[1] += D.BearingPairs;
				for (int32 P = 0; P < D.NumPairs; ++P)
				{
					GraphSums[2] += D.Pairs[P].Role == EEvoLimbRole::Auxiliary;
					GraphSums[3] += D.Pairs[P].Role == EEvoLimbRole::Vestigial;
				}
				GraphSums[4] += D.DormantPairs;
				GraphSums[5] += !D.bConverted;
				const FEvoBodyGenome& Tips = C.Genome.BodyGraph;
				for (int32 P = 0; P < Tips.NumPairs; ++P)
				{
					if (!Tips.Pairs[P].IsExpressed()) { continue; }
					++TipPairs;
					TipSums[0] += Tips.Pairs[P].Dexterity;
					TipSums[1] += Tips.Pairs[P].Claw;
					TipSums[2] += Tips.Pairs[P].Digits;
					TipSums[3] += Tips.Pairs[P].Opposition;
				}
				HandSums[0] += D.Grasp;
				HandSums[1] += D.StrideSpent;
				HandSums[2] += D.Hands > 0;
			}
			InCanopy += C.bAlive && C.Layer == static_cast<uint8>(EEvoHabitatLayer::Canopy) ? 1 : 0;
			Run.Membranes += C.bAlive && C.Genome.GetModule(Module) > 0;
			if (C.bAlive && C.Diet != EEvoDiet::Carnivore)
			{
				++PlantEaters;
				ClimbingSum += C.Genome.Get(ClimbingGene);
				Climbers += Simulation.CanClimb(C.Phenotype) ? 1 : 0;
			}
		}
		Run.Forest = Land > 0 ? static_cast<float>(Wooded) / Land : 0.f;
		Run.Canopy = Run.FinalPopulation > 0 ? static_cast<float>(InCanopy) / Run.FinalPopulation : 0.f;
		Run.Climbing = PlantEaters > 0 ? static_cast<float>(ClimbingSum / PlantEaters) : 0.f;
		Run.Climbers = PlantEaters > 0 ? static_cast<float>(Climbers) / PlantEaters : 0.f;
		if (Alive > 0)
		{
			Run.NeckGene = static_cast<float>(ShapeSums[0] / Alive);
			Run.TailGene = static_cast<float>(ShapeSums[1] / Alive);
			Run.BodyGene = static_cast<float>(ShapeSums[2] / Alive);
			Run.LegGene = static_cast<float>(ShapeSums[3] / Alive);
			Run.MassScale = static_cast<float>(ShapeSums[4] / Alive);
			Run.Stature = static_cast<float>(ShapeSums[5] / Alive);
			Run.Expressed = static_cast<float>(GraphSums[0] / Alive);
			Run.Bearing = static_cast<float>(GraphSums[1] / Alive);
			Run.Auxiliary = static_cast<float>(GraphSums[2] / Alive);
			Run.Vestigial = static_cast<float>(GraphSums[3] / Alive);
			Run.Dormant = static_cast<float>(GraphSums[4] / Alive);
			Run.WithGraph = static_cast<float>(GraphSums[5] / Alive);
			Run.Grasp = static_cast<float>(HandSums[0] / Alive);
			Run.StrideSpent = static_cast<float>(HandSums[1] / Alive);
			Run.WithHands = static_cast<float>(HandSums[2] / Alive);
		}
		if (TipPairs > 0)
		{
			Run.Dexterity = static_cast<float>(TipSums[0] / TipPairs);
			Run.Claw = static_cast<float>(TipSums[1] / TipPairs);
			Run.Digits = static_cast<float>(TipSums[2] / TipPairs);
			Run.Opposition = static_cast<float>(TipSums[3] / TipPairs);
		}
		Run.Checksum = Simulation.ComputeStateChecksum();
		return Run;
	}

	static FString FormatChecks(const FEvoSpeciationDiagnostics& D)
	{
		const int32 Clustered = FMath::Max(1, D.Clustered());
		return FString::Printf(TEXT("examined=%d close=%d noCriterion=%d parentBridge=%d groundBridge=%d canopyBridge=%d hybridVeto=%d noKind=%d splits=%d | far apart: canopyGap mean=%.2f max=%.2f climberGap mean=%.2f max=%.2f niche=%d (climatic %d, bridged %d, other layers %d, diet %d) climberNiche=%d | hybrids %.1f%% (random mating %.1f%%, %d samples), climber niche %.1f%% (%d)"),
			D.Checks, D.Close, D.NoCriterion, D.ParentBridge, D.GroundBridge, D.CanopyBridge, D.HybridVeto, D.NoKind, D.Splits,
			D.CanopyGapSum / Clustered, D.MaxCanopyGap, D.ClimberGapSum / Clustered, D.MaxClimberGap, D.Niche, D.NicheClimatic, D.NicheBridged, D.LayerNiche, D.DietNiche, D.ClimberNiche,
			100.0 * D.HybridShareSum / FMath::Max(1, D.HybridSamples), 100.0 * D.RandomHybridShareSum / FMath::Max(1, D.HybridSamples), D.HybridSamples, 100.0 * D.ClimberHybridShareSum / FMath::Max(1, D.ClimberHybridSamples), D.ClimberHybridSamples);
	}

	static FString FormatSplitKinds(const int32 (&Counts)[6])
	{
		FString Text;
		for (int32 K = 1; K < 6; ++K)
		{
			Text += FString::Printf(TEXT(" %s=%d"), *StaticEnum<EEvoSplitKind>()->GetNameStringByValue(K), Counts[K]);
		}
		return Counts[0] > 0 ? Text + FString::Printf(TEXT(" Unknown=%d"), Counts[0]) : Text;
	}

	struct FEvoBenchRange
	{
		double Sum = 0.0, Min = UE_BIG_NUMBER, Max = -UE_BIG_NUMBER;
		int32 Count = 0;
		void Add(double Value) { Sum += Value; Min = FMath::Min(Min, Value); Max = FMath::Max(Max, Value); ++Count; }
		FString Format(const TCHAR* Name, bool bFine) const
		{
			if (Count == 0) { return FString::Printf(TEXT("%s=-"), Name); }
			return bFine ? FString::Printf(TEXT("%s=%.3f [%.3f..%.3f]"), Name, Sum / Count, Min, Max)
				: FString::Printf(TEXT("%s=%.1f [%.0f..%.0f]"), Name, Sum / Count, Min, Max);
		}
	};
}

void UEvoDevSubsystem::RunBench(UWorld* World, int32 Seeds, float Minutes, int32 PredatorMinute, bool bCheckDeterminism, int32 SeedStart, int32 PowerSlot, int32 PowerMinute)
{
	using namespace EvoDevPrivate;
	UEvoSimulationSubsystem* Simulation = World ? World->GetSubsystem<UEvoSimulationSubsystem>() : nullptr;
	if (!Simulation || !Simulation->GetLevel() || !Simulation->GetGenomeConfig())
	{
		return;
	}
	UEvoLevelDefinition* Level = Simulation->GetLevel();
	const int32 OriginalSeed = Simulation->GetSeed();
	TArray<FEvoBenchRun> Runs;
	const double BenchStart = FPlatformTime::Seconds();

	for (int32 Index = 0; Index < Seeds; ++Index)
	{
		const int32 Seed = SeedStart + Index * 7919;
		FEvoBenchRun Run = PlayBenchSeed(World, *Simulation, Level, Seed, Minutes, PredatorMinute, PowerSlot, PowerMinute);
		if (bCheckDeterminism)
		{
			const FEvoBenchRun Replay = PlayBenchSeed(World, *Simulation, Level, Seed, Minutes, PredatorMinute, PowerSlot, PowerMinute);
			Run.Deterministic = (Replay.Checksum == Run.Checksum && Replay.Curve == Run.Curve) ? 1 : 0;
		}
		UE_LOG(LogEvolution, Display, TEXT("Bench seed %d: %s  peak=%d  population per minute: %s"), Seed, Run.bAlive ? TEXT("ALIVE") : TEXT("EXTINCT"), Run.Peak, *Run.Curve);
		UE_LOG(LogEvolution, Display, TEXT("  species living=%d total=%d speciations=%d extinctions=%d  herbivores=%d carnivores=%d  generation=%d  diversity=%.3f drift=%.3f  step=%.3fms (max %.3f)  checksum=%08x%s"),
			Run.LivingSpecies, Run.SpeciesTotal, Run.Speciations, Run.Extinctions, Run.Herbivores, Run.Carnivores, Run.MaxGeneration,
			Run.Diversity, Run.Drift, Run.MeanStepMs, Run.MaxStepMs, Run.Checksum,
			Run.Deterministic < 0 ? TEXT("") : (Run.Deterministic ? TEXT("  replay=IDENTICAL") : TEXT("  replay=MISMATCH")));
		UE_LOG(LogEvolution, Display, TEXT("  coexistence: same diet class %d min (species %d/%d, biome %d), predator/prey %d min"),
			Run.NicheMinutes, Run.SpeciesA, Run.SpeciesB, Run.NicheBiome, Run.HunterMinutes);
		UE_LOG(LogEvolution, Display, TEXT("  forest=%.0f%% of land  canopy=%.0f%% of creatures  climbing gene=%.3f  climbers=%.0f%%"), 100.f * Run.Forest, 100.f * Run.Canopy, Run.Climbing, 100.f * Run.Climbers);
		UE_LOG(LogEvolution, Display, TEXT("  glides=%d glidingSpecies=%d livingWithMembrane=%d"), Run.Glides, Run.GlidingSpecies, Run.Membranes);
		UE_LOG(LogEvolution, Display, TEXT("  body plans: serpentine=%d biped=%d quadruped=%d hexapod=%d octopod=%d  neck=%.3f tail=%.3f body=%.3f legs=%.3f  massScale=%.3f stature=%.3f"),
			Run.Forms[0], Run.Forms[1], Run.Forms[2], Run.Forms[3], Run.Forms[4], Run.NeckGene, Run.TailGene, Run.BodyGene, Run.LegGene, Run.MassScale, Run.Stature);
		UE_LOG(LogEvolution, Display, TEXT("  food web: %s  eaters (10 %%+): %s  dietOverlap=%.2f carcassStock=%.2f"), *FormatFoodShares(*Simulation, Run.FoodShares),
			*FormatFoodCounts(*Simulation, Run.Eaters), Run.DietOverlap, Run.CarcassStock);
		UE_LOG(LogEvolution, Display, TEXT("  speciation kinds:%s"), *FormatSplitKinds(Run.SplitKinds));
		UE_LOG(LogEvolution, Display, TEXT("  speciation checks: %s"), *FormatChecks(Run.Checks));
		LogStatistics(World);
		Runs.Add(MoveTemp(Run));
	}

	// Summary over the seeds (mean [min..max]).
	FEvoBenchRange Final, Peak, Living, Speciations, Extinctions, Generation, Diversity, Drift, Step, StepMax, Forest, Canopy, Climbing, Climbers;
	FEvoBenchRange NeckGene, TailGene, BodyGene, LegGene, MassScale, Stature;
	FEvoBenchRange Expressed, Bearing, Auxiliary, Vestigial, Dormant, WithGraph;
	FEvoBenchRange TipDexterity, TipClaw, TipDigits, TipOpposition, HandGrasp, HandStride, HandShare;
	int32 FormTotals[5] = {}, SeedsWithForm[5] = {}, FormCreatures = 0;
	int32 Survivors = 0, Identical = 0, Checked = 0;
	int32 Discovered = 0, Landings = 0;
	int32 SplitKinds[6] = {}, SeedsWithKind[6] = {};
	FEvoSpeciationDiagnostics Checks;
	float FoodShares[EvoMaxFoods + 1] = {};
	int32 PredatorsAlive = 0;
	int32 SeedsWithEaters[EvoMaxFoods + 1] = {};
	FEvoBenchRange CarcassStock, DietOverlap;
	for (const FEvoBenchRun& Run : Runs)
	{
		for (int32 F = 0; F <= EvoMaxFoods; ++F)
		{
			FoodShares[F] += Run.FoodShares[F] / FMath::Max(1, Runs.Num());
		}
		PredatorsAlive += Run.Carnivores > 0 ? 1 : 0;
		for (int32 F = 0; F <= EvoMaxFoods; ++F)
		{
			SeedsWithEaters[F] += Run.Eaters[F] > 0 ? 1 : 0;
		}
		CarcassStock.Add(Run.CarcassStock);
		if (Run.DietOverlap >= 0.f)
		{
			DietOverlap.Add(Run.DietOverlap);
		}
		const FEvoSpeciationDiagnostics& R = Run.Checks;
		Checks.Checks += R.Checks; Checks.Close += R.Close; Checks.NoCriterion += R.NoCriterion; Checks.ParentBridge += R.ParentBridge;
		Checks.GroundBridge += R.GroundBridge; Checks.CanopyBridge += R.CanopyBridge; Checks.HybridVeto += R.HybridVeto; Checks.NoKind += R.NoKind; Checks.Splits += R.Splits;
		Checks.CanopyGapSum += R.CanopyGapSum; Checks.ClimberGapSum += R.ClimberGapSum;
		Checks.MaxCanopyGap = FMath::Max(Checks.MaxCanopyGap, R.MaxCanopyGap); Checks.MaxClimberGap = FMath::Max(Checks.MaxClimberGap, R.MaxClimberGap);
		Checks.Niche += R.Niche; Checks.NicheClimatic += R.NicheClimatic; Checks.NicheBridged += R.NicheBridged; Checks.ClimberNiche += R.ClimberNiche;
		Checks.HybridShareSum += R.HybridShareSum; Checks.RandomHybridShareSum += R.RandomHybridShareSum; Checks.HybridSamples += R.HybridSamples;
		Checks.ClimberHybridShareSum += R.ClimberHybridShareSum; Checks.ClimberHybridSamples += R.ClimberHybridSamples;
		for (int32 K = 0; K < 6; ++K)
		{
			SplitKinds[K] += Run.SplitKinds[K];
			SeedsWithKind[K] += Run.SplitKinds[K] > 0;
		}
		Survivors += Run.bAlive ? 1 : 0;
		Discovered += Run.Glides > 0;
		Landings += Run.Glides;
		Final.Add(Run.FinalPopulation);
		Peak.Add(Run.Peak);
		Living.Add(Run.LivingSpecies);
		Speciations.Add(Run.Speciations);
		Extinctions.Add(Run.Extinctions);
		Generation.Add(Run.MaxGeneration);
		Step.Add(Run.MeanStepMs);
		StepMax.Add(Run.MaxStepMs);
		Forest.Add(Run.Forest);
		Canopy.Add(Run.Canopy);
		Climbing.Add(Run.Climbing);
		Climbers.Add(Run.Climbers);
		for (int32 F = 0; F < 5; ++F)
		{
			FormTotals[F] += Run.Forms[F];
			FormCreatures += Run.Forms[F];
			SeedsWithForm[F] += Run.Forms[F] > 0 ? 1 : 0;
		}
		if (Run.bAlive)
		{
			NeckGene.Add(Run.NeckGene);
			Expressed.Add(Run.Expressed);
			Bearing.Add(Run.Bearing);
			Auxiliary.Add(Run.Auxiliary);
			Vestigial.Add(Run.Vestigial);
			Dormant.Add(Run.Dormant);
			WithGraph.Add(Run.WithGraph);
			TipDexterity.Add(Run.Dexterity);
			TipClaw.Add(Run.Claw);
			TipDigits.Add(Run.Digits);
			TipOpposition.Add(Run.Opposition);
			HandGrasp.Add(Run.Grasp);
			HandStride.Add(Run.StrideSpent);
			HandShare.Add(Run.WithHands);
			TailGene.Add(Run.TailGene);
			BodyGene.Add(Run.BodyGene);
			LegGene.Add(Run.LegGene);
			MassScale.Add(Run.MassScale);
			Stature.Add(Run.Stature);
			Diversity.Add(Run.Diversity);
			Drift.Add(Run.Drift);
		}
		if (Run.Deterministic >= 0)
		{
			++Checked;
			Identical += Run.Deterministic;
		}
	}
	UE_LOG(LogEvolution, Display, TEXT("Bench result: %d / %d seeds avoid total extinction over %.0f minutes"), Survivors, Seeds, Minutes);
	UE_LOG(LogEvolution, Display, TEXT("Bench summary: %s  %s  %s  %s  %s  %s"),
		*Final.Format(TEXT("population"), false), *Peak.Format(TEXT("peak"), false), *Living.Format(TEXT("livingSpecies"), false),
		*Speciations.Format(TEXT("speciations"), false), *Extinctions.Format(TEXT("extinctions"), false), *Generation.Format(TEXT("generation"), false));
	UE_LOG(LogEvolution, Display, TEXT("Bench summary: %s  %s  %s  %s  wall=%.1fs"),
		*Diversity.Format(TEXT("diversity"), true), *Drift.Format(TEXT("drift"), true), *Step.Format(TEXT("stepMs"), true), *StepMax.Format(TEXT("stepMsMax"), true),
		FPlatformTime::Seconds() - BenchStart);
	UE_LOG(LogEvolution, Display, TEXT("Bench summary: %s  %s  %s  %s"), *Forest.Format(TEXT("forest"), true), *Canopy.Format(TEXT("canopy"), true), *Climbing.Format(TEXT("climbingGene"), true), *Climbers.Format(TEXT("climbers"), true));
	UE_LOG(LogEvolution, Display, TEXT("Bench gliding: %d / %d seeds, %d successful landings"), Discovered, Seeds, Landings);
	{
		// Body plans: share of all living creatures per form, seeds where the form lives, mean shape genes of the survivors.
		FString Forms;
		const TCHAR* FormNames[5] = { TEXT("serpentine"), TEXT("biped"), TEXT("quadruped"), TEXT("hexapod"), TEXT("octopod") };
		for (int32 F = 0; F < 5; ++F)
		{
			Forms += FString::Printf(TEXT("%s %.1f%% (%d seeds)  "), FormNames[F], FormCreatures > 0 ? 100.f * FormTotals[F] / FormCreatures : 0.f, SeedsWithForm[F]);
		}
		UE_LOG(LogEvolution, Display, TEXT("Bench body plans: %s"), *Forms);
		UE_LOG(LogEvolution, Display, TEXT("Bench body plans: %s  %s  %s  %s  %s  %s"), *NeckGene.Format(TEXT("neck"), true), *TailGene.Format(TEXT("tail"), true),
			*BodyGene.Format(TEXT("body"), true), *LegGene.Format(TEXT("legLength"), true), *MassScale.Format(TEXT("massScale"), true), *Stature.Format(TEXT("stature"), true));
		// Body graph: pairs per animal by role (the five forms above stay for history; no gait is chosen by a name).
		UE_LOG(LogEvolution, Display, TEXT("Bench body graph: %s  %s  %s  %s  %s  %s"), *Expressed.Format(TEXT("expressedPairs"), true), *Bearing.Format(TEXT("bearingPairs"), true),
			*Auxiliary.Format(TEXT("auxiliaryPairs"), true), *Vestigial.Format(TEXT("vestigialPairs"), true), *Dormant.Format(TEXT("dormantPairs"), true), *WithGraph.Format(TEXT("ownGraph"), true));
		// Tips of the limbs (phase 7D): what the mutations of the tips left in the living, and what it costs them.
		UE_LOG(LogEvolution, Display, TEXT("Bench hands: %s  %s  %s  %s  %s  %s  %s"), *TipDexterity.Format(TEXT("dexterity"), true), *TipClaw.Format(TEXT("claw"), true),
			*TipDigits.Format(TEXT("digits"), true), *TipOpposition.Format(TEXT("opposition"), true), *HandGrasp.Format(TEXT("grasp"), true),
			*HandStride.Format(TEXT("strideSpent"), true), *HandShare.Format(TEXT("withHands"), true));
	}
	{
		// Milestones of body forms (phase 7D-2): seeds where each was first seen, used, handed down, and the mean minute of it;
		// what the free limbs did (observation: the actions never run without free limbs).
		FString Text;
		const TCHAR* Stages[3] = { TEXT("seen"), TEXT("used"), TEXT("handed") };
		int32 Grasps = 0, YoungTaken = 0, Wrestles = 0;
		for (const FEvoBenchRun& Run : Runs) { Grasps += Run.Grasps; YoungTaken += Run.YoungTaken; Wrestles += Run.Wrestles; }
		for (int32 Form = 0; Form < EvoMilestones::Count; ++Form)
		{
			Text += FString::Printf(TEXT(" %s"), *EvoMilestones::Id(Form).ToString());
			for (int32 Stage = 0; Stage < 3; ++Stage)
			{
				FEvoBenchRange When;
				for (const FEvoBenchRun& Run : Runs) { if (Run.Milestones[Form][Stage] >= 0.f) { When.Add(Run.Milestones[Form][Stage]); } }
				Text += FString::Printf(TEXT(" %s %d/%d (min %.1f)"), Stages[Stage], When.Count, Seeds, When.Count > 0 ? When.Sum / When.Count : -1.0);
			}
			Text += TEXT(";");
		}
		UE_LOG(LogEvolution, Display, TEXT("Bench milestones:%s grasps %d, young carried %d, wrestles %d"), *Text, Grasps, YoungTaken, Wrestles);
	}
	UE_LOG(LogEvolution, Display, TEXT("Bench food web: %s  predators alive in %d / %d seeds  %s"),
		*FormatFoodShares(*Simulation, FoodShares), PredatorsAlive, Seeds, *CarcassStock.Format(TEXT("carcassStock"), true));
	UE_LOG(LogEvolution, Display, TEXT("Bench diets: seeds with a species drawing 10 %%+ of its energy from each food: %s  %s over %d seeds with two species or more"),
		*FormatFoodCounts(*Simulation, SeedsWithEaters), *DietOverlap.Format(TEXT("dietOverlap"), true), DietOverlap.Count);
	FEvoHabitatMeasures AllHabitats;
	for (const FEvoBenchRun& Run : Runs) { AllHabitats.Add(Run.Habitats); }
	int32 Crossings = 0, IslandMatings = 0, IslandOffspring = 0, SeedsCrossing = 0;
	for (const FEvoBenchRun& Run : Runs)
	{
		Crossings += Run.Crossings; IslandMatings += Run.IslandMatings; IslandOffspring += Run.IslandOffspring; SeedsCrossing += Run.Crossings > 0;
	}
	UE_LOG(LogEvolution, Display, TEXT("Bench islands: %d arrivals on another land mass (%d seeds), %d matings between natives of different lands, %d offspring"),
		Crossings, SeedsCrossing, IslandMatings, IslandOffspring);
	UE_LOG(LogEvolution, Display, TEXT("Bench layers:%s"), *FormatLayers(*Simulation, AllHabitats));
	UE_LOG(LogEvolution, Display, TEXT("Bench biomes:%s"), *FormatBiomes(*Simulation, AllHabitats));
	UE_LOG(LogEvolution, Display, TEXT("Bench speciation kinds (total | seeds):%s |%s"), *FormatSplitKinds(SplitKinds), *FormatSplitKinds(SeedsWithKind));
	UE_LOG(LogEvolution, Display, TEXT("Bench speciation checks: %s"), *FormatChecks(Checks));
	if (Checked > 0)
	{
		UE_LOG(LogEvolution, Display, TEXT("Bench determinism: %d / %d seeds replay identically"), Identical, Checked);
	}

	// One CSV per bench, to compare before / after a change.
	FString Csv = TEXT("seed,minutes,predator_minute,alive,population,peak,herbivores,carnivores,living_species,species_total,speciations,extinctions,max_generation,diversity,drift,step_ms,step_ms_max,checksum,deterministic,forest,canopy,climbing_gene,climbers,membranes,gliding_species,glides,split_unknown,split_geographic,split_island,split_climatic,split_ecological,split_behavioural");
	const int32 NumFoods = FMath::Min(Simulation->GetNumFoods(), EvoMaxFoods);
	for (int32 F = 0; F < NumFoods; ++F)
	{
		Csv += FString::Printf(TEXT(",food_%s"), Simulation->GetFood(F) ? *Simulation->GetFood(F)->Id.ToString().ToLower() : TEXT("unknown"));
	}
	Csv += TEXT(",food_hunting");
	for (int32 F = 0; F < NumFoods; ++F)
	{
		Csv += FString::Printf(TEXT(",eaters_%s"), Simulation->GetFood(F) ? *Simulation->GetFood(F)->Id.ToString().ToLower() : TEXT("unknown"));
	}
	Csv += TEXT(",eaters_hunting,diet_overlap,carcass_stock,niche_minutes,hunter_minutes,niche_biome,species_a,species_b\n");
	for (const FEvoBenchRun& Run : Runs)
	{
		Csv += FString::Printf(TEXT("%d,%.0f,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%.4f,%.4f,%.4f,%.4f,%08x,%d,%.4f,%.4f,%.4f,%.4f,%d,%d,%d,%d,%d,%d,%d,%d,%d"),
			Run.Seed, Minutes, PredatorMinute, Run.bAlive ? 1 : 0, Run.FinalPopulation, Run.Peak, Run.Herbivores, Run.Carnivores,
			Run.LivingSpecies, Run.SpeciesTotal, Run.Speciations, Run.Extinctions, Run.MaxGeneration,
			Run.Diversity, Run.Drift, Run.MeanStepMs, Run.MaxStepMs, Run.Checksum, Run.Deterministic, Run.Forest, Run.Canopy, Run.Climbing, Run.Climbers,
			Run.Membranes, Run.GlidingSpecies, Run.Glides,
			Run.SplitKinds[0], Run.SplitKinds[1], Run.SplitKinds[2], Run.SplitKinds[3], Run.SplitKinds[4], Run.SplitKinds[5]);
		for (int32 F = 0; F <= NumFoods; ++F)
		{
			Csv += FString::Printf(TEXT(",%.4f"), Run.FoodShares[F]);
		}
		for (int32 F = 0; F <= NumFoods; ++F)
		{
			Csv += FString::Printf(TEXT(",%d"), Run.Eaters[F]);
		}
		Csv += FString::Printf(TEXT(",%.4f,%.4f,%d,%d,%d,%d,%d\n"), Run.DietOverlap, Run.CarcassStock, Run.NicheMinutes, Run.HunterMinutes, Run.NicheBiome, Run.SpeciesA, Run.SpeciesB);
	}
	const FString CsvPath = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Bench"),
		FString::Printf(TEXT("bench_%s_s%d_m%.0f_p%d.csv"), *FDateTime::Now().ToString(TEXT("%Y%m%d-%H%M%S")), Seeds, Minutes, PredatorMinute));
	if (FFileHelper::SaveStringToFile(Csv, *CsvPath))
	{
		UE_LOG(LogEvolution, Display, TEXT("Bench CSV: %s"), *FPaths::ConvertRelativePathToFull(CsvPath));
	}
	Simulation->StartNewGame(Level, OriginalSeed);
}
