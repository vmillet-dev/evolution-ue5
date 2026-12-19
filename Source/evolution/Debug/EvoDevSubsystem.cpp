// Evolution — development tools.

#include "Debug/EvoDevSubsystem.h"
#include "Simulation/EvoSimulationSubsystem.h"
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
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "UnrealClient.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/CommandLine.h"
#include "HAL/IConsoleManager.h"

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
			Planet->SetHeatmapMode(static_cast<EEvoHeatmapMode>(FMath::Clamp(FMath::RoundToInt(ArgFloat(Args, 0, 0.f)), 0, 4)));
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

static FAutoConsoleCommandWithWorldAndArgs GEvoBenchCommand(TEXT("evo.Bench"), TEXT("evo.Bench <seeds> <minutes>: headless test bench"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		UEvoDevSubsystem::RunBench(World, FMath::RoundToInt(ArgFloat(Args, 0, 10.f)), ArgFloat(Args, 1, 10.f));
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

void UEvoDevSubsystem::LogStatistics(UWorld* World)
{
	const UEvoSimulationSubsystem* Simulation = World ? World->GetSubsystem<UEvoSimulationSubsystem>() : nullptr;
	if (!Simulation)
	{
		return;
	}
	double TemperatureSum = 0.0;
	int32 Stressed = 0;
	for (const FEvoCreature& C : Simulation->GetCreatures())
	{
		const float CellTemperature = Simulation->GetCellInfo(C.Cell).Temperature;
		TemperatureSum += CellTemperature;
		Stressed += (CellTemperature < C.Stats.ColdLimit || CellTemperature > C.Stats.HeatLimit) ? 1 : 0;
	}
	const int32 Count = FMath::Max(1, Simulation->GetCreatures().Num());
	UE_LOG(LogEvolution, Display, TEXT("t=%.0fs  population=%d  species=%d  mean temperature under creatures=%.1fC  thermally stressed=%d"), Simulation->GetSimTime(), Simulation->GetTotalPopulation(), Simulation->GetLivingSpeciesCount(), TemperatureSum / Count, Stressed);
	if (const UEvoJournalSubsystem* Journal = World->GetSubsystem<UEvoJournalSubsystem>())
	{
		UE_LOG(LogEvolution, Display, TEXT("  journal: %d entries, last: %s"), Journal->GetEntries().Num(), Journal->GetEntries().Num() > 0 ? *Journal->GetEntries().Last().Message.ToString() : TEXT("-"));
	}
	for (const FEvoSpecies& S : Simulation->GetAllSpecies())
	{
		UE_LOG(LogEvolution, Display, TEXT("  %s pop=%d peak=%d gen=%d size=%.2f speed=%.2f vision=%.2f cold=%.2f heat=%.2f meta=%.2f legs=%.1f comfort=[%.0f, %.0f] deaths(starv/old/cold/heat/cata)=%d/%d/%d/%d/%d"),
			*S.Name.ToString(), S.Population, S.PeakPopulation, S.MaxGeneration,
			S.GeneMean.Values[0], S.GeneMean.Values[1], S.GeneMean.Values[2], S.GeneMean.Values[3], S.GeneMean.Values[4], S.GeneMean.Values[5], S.MeanLegPairs,
			S.MeanColdLimit, S.MeanHeatLimit,
			S.DeathsByCause.IsValidIndex(0) ? S.DeathsByCause[0] : 0, S.DeathsByCause.IsValidIndex(1) ? S.DeathsByCause[1] : 0,
			S.DeathsByCause.IsValidIndex(2) ? S.DeathsByCause[2] : 0, S.DeathsByCause.IsValidIndex(3) ? S.DeathsByCause[3] : 0,
			S.DeathsByCause.IsValidIndex(4) ? S.DeathsByCause[4] : 0);
	}
}

void UEvoDevSubsystem::RunBench(UWorld* World, int32 Seeds, float Minutes)
{
	UEvoSimulationSubsystem* Simulation = World ? World->GetSubsystem<UEvoSimulationSubsystem>() : nullptr;
	if (!Simulation || !Simulation->GetLevel())
	{
		return;
	}
	UEvoLevelDefinition* Level = Simulation->GetLevel();
	const int32 OriginalSeed = Simulation->GetSeed();
	int32 Survivors = 0;

	for (int32 Run = 0; Run < Seeds; ++Run)
	{
		const int32 Seed = 1000 + Run * 7919;
		Simulation->StartNewGame(Level, Seed);
		FString Curve;
		int32 Peak = 0;
		for (int32 Minute = 0; Minute < FMath::CeilToInt(Minutes); ++Minute)
		{
			Simulation->RunHeadless(60.f);
			Peak = FMath::Max(Peak, Simulation->GetTotalPopulation());
			Curve += FString::Printf(TEXT("%d "), Simulation->GetTotalPopulation());
		}
		const bool bAlive = Simulation->GetTotalPopulation() > 0;
		Survivors += bAlive ? 1 : 0;
		UE_LOG(LogEvolution, Display, TEXT("Bench seed %d: %s  peak=%d  population per minute: %s"), Seed, bAlive ? TEXT("ALIVE") : TEXT("EXTINCT"), Peak, *Curve);
		LogStatistics(World);
	}
	UE_LOG(LogEvolution, Display, TEXT("Bench result: %d / %d seeds avoid total extinction over %.0f minutes"), Survivors, Seeds, Minutes);
	Simulation->StartNewGame(Level, OriginalSeed);
}
