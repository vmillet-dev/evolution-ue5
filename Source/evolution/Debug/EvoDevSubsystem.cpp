// Evolution — development tools.

#include "Debug/EvoDevSubsystem.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Environment/EvoEnvironmentFactor.h"
#include "Creatures/EvoSpeciesArchetype.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Powers/EvoPowerDefinition.h"
#include "Objectives/EvoLevelDefinition.h"
#include "Planet/EvoPlanet.h"
#include "Planet/EvoHexGrid.h"
#include "Core/EvoOrbitCameraPawn.h"
#include "Core/EvoPlayerController.h"
#include "Planet/EvoSkyEnvironment.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Narrative/EvoJournalSubsystem.h"
#include "Save/EvoSaveSubsystem.h"
#include "Save/EvoSaveGame.h"
#include "Kismet/GameplayStatics.h"
#include "Algo/Reverse.h"
#include "Engine/GameInstance.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "UnrealClient.h"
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
		const int32 Cell = Simulation->GetGrid().FindNearestCell(FVector3f(DirectionFromLatLon(ArgFloat(Args, 1, 0.f), ArgFloat(Args, 2, 0.f))));
		const int32 Repeat = FMath::Max(1, FMath::RoundToInt(ArgFloat(Args, 3, 1.f)));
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

static FAutoConsoleCommandWithWorldAndArgs GEvoChecksumCommand(TEXT("evo.Checksum"), TEXT("evo.Checksum: log the hash of the simulation state"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (const UEvoSimulationSubsystem* Simulation = World ? World->GetSubsystem<UEvoSimulationSubsystem>() : nullptr)
		{
			UE_LOG(LogEvolution, Display, TEXT("evo.Checksum: t=%.1fs %d creatures checksum=%08x"), Simulation->GetSimTime(), Simulation->GetTotalPopulation(), Simulation->ComputeStateChecksum());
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

static FAutoConsoleCommandWithWorldAndArgs GEvoViewHerdCommand(TEXT("evo.ViewHerd"), TEXT("evo.ViewHerd <altitude> [index]: light and look at a creature"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		const UEvoSimulationSubsystem* Simulation = World ? World->GetSubsystem<UEvoSimulationSubsystem>() : nullptr;
		AEvoPlanet* Planet = FindPlanet(World);
		if (!Simulation || !Planet || Simulation->GetCreatures().Num() == 0)
		{
			return;
		}
		const int32 Index = FMath::Clamp(FMath::RoundToInt(ArgFloat(Args, 1, 0.f)), 0, Simulation->GetCreatures().Num() - 1);
		const FVector Direction = Planet->GetCellNormal(Simulation->GetCreatures()[Index].Cell);
		for (TActorIterator<AEvoSkyEnvironment> It(World); It; ++It)
		{
			It->PointSunAt((Direction + FVector(0.f, 0.f, 0.35f)).GetSafeNormal());
		}
		if (AEvoOrbitCameraPawn* Camera = FindCamera(World))
		{
			Camera->JumpTo(Direction, ArgFloat(Args, 0, 0.2f));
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

static FAutoConsoleCommandWithWorldAndArgs GEvoBenchCommand(TEXT("evo.Bench"), TEXT("evo.Bench <seeds> <minutes> [predatorMinute] [checkDeterminism]: headless test bench (CSV in Saved/Bench)"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		UEvoDevSubsystem::RunBench(World, FMath::RoundToInt(ArgFloat(Args, 0, 10.f)), ArgFloat(Args, 1, 10.f), FMath::RoundToInt(ArgFloat(Args, 2, 0.f)), ArgFloat(Args, 3, 0.f) > 0.f);
	}));

static FAutoConsoleCommandWithWorldAndArgs GEvoPredatorsCommand(TEXT("evo.Predators"), TEXT("evo.Predators [count]: introduce carnivores next to the biggest herd"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		UEvoDevSubsystem::IntroducePredators(World, FMath::RoundToInt(ArgFloat(Args, 0, 8.f)));
	}));

static FAutoConsoleCommandWithWorldAndArgs GEvoShotCommand(TEXT("evo.Shot"), TEXT("evo.Shot <name>: screenshot"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		const FString Name = Args.IsValidIndex(0) ? Args[0] : TEXT("shot");
		const FString Path = FPaths::ConvertRelativePathToFull(FPaths::ScreenShotDir() / TEXT("Evolution") / (Name + TEXT(".png")));
		FScreenshotRequest::RequestScreenshot(Path, true, false);
		UE_LOG(LogEvolution, Display, TEXT("Screenshot requested: %s"), *Path);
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

void UEvoDevSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	FString ScriptPath;
	if (!bScriptLoaded && FParse::Value(FCommandLine::Get(), TEXT("EvoScript="), ScriptPath))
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

void UEvoDevSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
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
	int32 Living = 0, KnownParent = 0, LivingParent = 0, OlderParent = 0;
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
			LivingParent += LivingIds.Contains(C.ParentId) ? 1 : 0;
			OlderParent += C.ParentId < C.Id ? 1 : 0;
			if (!Example || C.Generation > Example->Generation) { Example = &C; }
		}
	}
	UE_LOG(LogEvolution, Display, TEXT("Individuals: %d living, %d with a known parent (%d parents older than their child, %d still alive), mean own mutations=%.4f"),
		Living, KnownParent, OlderParent, LivingParent, Living > 0 ? MutationSum / Living : 0.0);
	if (Example)
	{
		FEvoCreatureView View;
		Simulation->GetCreatureView(Example->Id, View);
		UE_LOG(LogEvolution, Display, TEXT("  youngest line: #%d gen=%d parent=#%d species=%s lineage=%s born t=%.0fs own mutations=%.4f"),
			View.Id, View.Generation, View.ParentId, *NameOf(View.SpeciesId), *NameOf(View.LineageId), View.BirthTime, View.MutationDistance);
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
			if (Simulation->GetFactor(F) && Simulation->GetFactor(F)->ComputeStress(C.Stats.Tolerance[F], Simulation->GetFactorValue(F, C.Cell), bAbove) > 0.f)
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
		UE_LOG(LogEvolution, Display, TEXT("  %s [%s%s] pop=%d peak=%d gen=%d %slegs=%.1f litter=%.1f comfort=[%.0f, %.0f] deaths: %s"),
			*S.Name.ToString(), S.Diet == EEvoDiet::Carnivore ? TEXT("carnivore") : TEXT("herbivore"), S.ParentSpeciesId != INDEX_NONE ? TEXT(", daughter") : TEXT(""),
			S.Population, S.PeakPopulation, S.MaxGeneration, *Genes, S.MeanLegPairs, S.MeanLitterSize, S.MeanColdLimit, S.MeanHeatLimit, *Deaths);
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

	/** Plays one seed headless and measures it. */
	static FEvoBenchRun PlayBenchSeed(UWorld* World, UEvoSimulationSubsystem& Simulation, UEvoLevelDefinition* Level, int32 Seed, float Minutes, int32 PredatorMinute)
	{
		FEvoBenchRun Run;
		Run.Seed = Seed;
		Simulation.StartNewGame(Level, Seed);
		bool bPredatorsIntroduced = false;
		double TotalSeconds = 0.0;
		int64 TotalSteps = 0;
		for (int32 Minute = 0; Minute < FMath::CeilToInt(Minutes); ++Minute)
		{
			// Like a sensible player: predators only once the herd is big enough.
			if (PredatorMinute > 0 && Minute >= PredatorMinute && !bPredatorsIntroduced && Simulation.GetTotalPopulation() >= 60)
			{
				UEvoDevSubsystem::IntroducePredators(World, 8);
				bPredatorsIntroduced = true;
			}
			const int64 StepsBefore = Simulation.GetStepCount();
			const double Start = FPlatformTime::Seconds();
			Simulation.RunHeadless(60.f);
			const double Elapsed = FPlatformTime::Seconds() - Start;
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
		}
		MeasureGenetics(Simulation, Run);
		Run.Checksum = Simulation.ComputeStateChecksum();
		return Run;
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

void UEvoDevSubsystem::RunBench(UWorld* World, int32 Seeds, float Minutes, int32 PredatorMinute, bool bCheckDeterminism)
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
		const int32 Seed = 1000 + Index * 7919;
		FEvoBenchRun Run = PlayBenchSeed(World, *Simulation, Level, Seed, Minutes, PredatorMinute);
		if (bCheckDeterminism)
		{
			const FEvoBenchRun Replay = PlayBenchSeed(World, *Simulation, Level, Seed, Minutes, PredatorMinute);
			Run.Deterministic = (Replay.Checksum == Run.Checksum && Replay.Curve == Run.Curve) ? 1 : 0;
		}
		UE_LOG(LogEvolution, Display, TEXT("Bench seed %d: %s  peak=%d  population per minute: %s"), Seed, Run.bAlive ? TEXT("ALIVE") : TEXT("EXTINCT"), Run.Peak, *Run.Curve);
		UE_LOG(LogEvolution, Display, TEXT("  species living=%d total=%d speciations=%d extinctions=%d  herbivores=%d carnivores=%d  generation=%d  diversity=%.3f drift=%.3f  step=%.3fms (max %.3f)  checksum=%08x%s"),
			Run.LivingSpecies, Run.SpeciesTotal, Run.Speciations, Run.Extinctions, Run.Herbivores, Run.Carnivores, Run.MaxGeneration,
			Run.Diversity, Run.Drift, Run.MeanStepMs, Run.MaxStepMs, Run.Checksum,
			Run.Deterministic < 0 ? TEXT("") : (Run.Deterministic ? TEXT("  replay=IDENTICAL") : TEXT("  replay=MISMATCH")));
		LogStatistics(World);
		Runs.Add(MoveTemp(Run));
	}

	// Summary over the seeds (mean [min..max]).
	FEvoBenchRange Final, Peak, Living, Speciations, Extinctions, Generation, Diversity, Drift, Step, StepMax;
	int32 Survivors = 0, Identical = 0, Checked = 0;
	for (const FEvoBenchRun& Run : Runs)
	{
		Survivors += Run.bAlive ? 1 : 0;
		Final.Add(Run.FinalPopulation);
		Peak.Add(Run.Peak);
		Living.Add(Run.LivingSpecies);
		Speciations.Add(Run.Speciations);
		Extinctions.Add(Run.Extinctions);
		Generation.Add(Run.MaxGeneration);
		Step.Add(Run.MeanStepMs);
		StepMax.Add(Run.MaxStepMs);
		if (Run.bAlive)
		{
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
	if (Checked > 0)
	{
		UE_LOG(LogEvolution, Display, TEXT("Bench determinism: %d / %d seeds replay identically"), Identical, Checked);
	}

	// One CSV per bench, to compare before / after a change.
	FString Csv = TEXT("seed,minutes,predator_minute,alive,population,peak,herbivores,carnivores,living_species,species_total,speciations,extinctions,max_generation,diversity,drift,step_ms,step_ms_max,checksum,deterministic\n");
	for (const FEvoBenchRun& Run : Runs)
	{
		Csv += FString::Printf(TEXT("%d,%.0f,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%.4f,%.4f,%.4f,%.4f,%08x,%d\n"),
			Run.Seed, Minutes, PredatorMinute, Run.bAlive ? 1 : 0, Run.FinalPopulation, Run.Peak, Run.Herbivores, Run.Carnivores,
			Run.LivingSpecies, Run.SpeciesTotal, Run.Speciations, Run.Extinctions, Run.MaxGeneration,
			Run.Diversity, Run.Drift, Run.MeanStepMs, Run.MaxStepMs, Run.Checksum, Run.Deterministic);
	}
	const FString CsvPath = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Bench"),
		FString::Printf(TEXT("bench_%s_s%d_m%.0f_p%d.csv"), *FDateTime::Now().ToString(TEXT("%Y%m%d-%H%M%S")), Seeds, Minutes, PredatorMinute));
	if (FFileHelper::SaveStringToFile(Csv, *CsvPath))
	{
		UE_LOG(LogEvolution, Display, TEXT("Bench CSV: %s"), *FPaths::ConvertRelativePathToFull(CsvPath));
	}
	Simulation->StartNewGame(Level, OriginalSeed);
}
