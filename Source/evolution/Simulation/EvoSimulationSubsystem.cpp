// Evolution — simulation subsystem: lifecycle, time, queries and player commands.

#include "Simulation/EvoSimulationSubsystem.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoSimulationCVars.h"
#include "Simulation/EvoBiomeSet.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Objectives/EvoLevelDefinition.h"
#include "Planet/EvoHexGrid.h"
#include "Planet/EvoPlanetGenerator.h"
#include "Core/EvoSettings.h"
#include "Engine/World.h"

namespace EvoCVars
{
	TAutoConsoleVariable<float> MutationScale(TEXT("evo.MutationScale"), 1.f, TEXT("Global multiplier on mutation strength."));
	TAutoConsoleVariable<float> PlantGrowthScale(TEXT("evo.PlantGrowthScale"), 1.f, TEXT("Global multiplier on plant growth."));
	TAutoConsoleVariable<float> MetabolismScale(TEXT("evo.MetabolismScale"), 1.f, TEXT("Global multiplier on creature energy burn."));
}

UEvoSimulationSubsystem::UEvoSimulationSubsystem()
{
}

UEvoSimulationSubsystem* UEvoSimulationSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UEvoSimulationSubsystem>() : nullptr;
}

bool UEvoSimulationSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UEvoSimulationSubsystem::Deinitialize()
{
	bRunning = false;
	Creatures.Reset();
	Species.Reset();
	Grid.Reset();
	Super::Deinitialize();
}

TStatId UEvoSimulationSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UEvoSimulationSubsystem, STATGROUP_Tickables);
}

// ------------------------------------------------------------------------------------------------
// Lifecycle

void UEvoSimulationSubsystem::LoadConfigs(UEvoLevelDefinition* InLevel)
{
	const UEvoProjectSettings& Settings = UEvoProjectSettings::Get();
	Level = InLevel;
	Config = (InLevel && InLevel->SimulationConfigOverride) ? InLevel->SimulationConfigOverride.Get() : Settings.LoadSimulationConfig();
	GenomeConfig = Settings.LoadGenomeConfig();
	BiomeSet = Settings.LoadBiomeSet();
}

void UEvoSimulationSubsystem::InitializeLayers(int32 Subdivisions)
{
	if (!Grid.IsValid() || Grid->GetSubdivisions() != Subdivisions)
	{
		Grid = MakeShared<FEvoHexGrid>();
		Grid->Generate(Subdivisions);
	}

	const int32 N = Grid->Num();
	Altitude.Init(0.f, N);
	BaseTemperature.Init(0.f, N);
	Temperature.Init(0.f, N);
	TemperatureOffset.Init(0.f, N);
	TransientTemperature.Init(0.f, N);
	Humidity.Init(0.f, N);
	HumidityOffset.Init(0.f, N);
	Fertility.Init(0.5f, N);
	Biomass.Init(0.f, N);
	BiomassCapacity.Init(0.f, N);
	WaterInfluence.Init(0.f, N);
	ScratchLayer.Init(0.f, N);
	Biome.Init(static_cast<uint8>(EEvoBiome::Plain), N);
	NextToWater.Init(0, N);
	CreatureCount.Init(0, N);
	CellMass.Init(0.f, N);
	ChunkVersions.Init(0, FEvoHexGrid::NumChunks);

	Creatures.Reset();
	PendingDeaths.Reset();
	Species.Reset();
	NextCreatureId = 1;
}

void UEvoSimulationSubsystem::StartNewGame(UEvoLevelDefinition* InLevel, int32 SeedOverride)
{
	LoadConfigs(InLevel);

	Seed = SeedOverride != 0 ? SeedOverride : ((InLevel && InLevel->Seed != 0) ? InLevel->Seed : FMath::RandRange(1, MAX_int32 - 1));
	Rng.Initialize(Seed);

	const FEvoPlanetGenParams Params = InLevel ? InLevel->Planet : FEvoPlanetGenParams();
	InitializeLayers(Params.GridSubdivisions);
	EvoPlanetGenerator::GenerateAltitudes(*Grid, Params, Seed, Altitude);

	for (float& F : Fertility)
	{
		F = Params.BaseFertility;
	}

	SimTime = 0.0;
	StepCount = 0;
	Accumulator = 0.f;
	NextStatsTime = 0.0;
	NextHistoryTime = 0.0;
	CurrentHistoryInterval = Config->HistoryInterval;
	GlobalTemperatureDrift = 0.f;
	ClimateDriftRate = Params.TemperatureDriftPerMinute;
	ClimateDriftMax = Params.MaxTemperatureDrift;

	RecomputeWaterInfluence();
	SettleClimate(4);

	for (int32 Cell = 0; Cell < Grid->Num(); ++Cell)
	{
		BiomassCapacity[Cell] = ComputePlantCapacity(Cell);
		Biomass[Cell] = BiomassCapacity[Cell] * Params.InitialPlantFraction;
	}
	ClassifyBiomes();

	if (InLevel)
	{
		for (const FEvoSpeciesSpawn& Spawn : InLevel->InitialSpecies)
		{
			const int32 SpeciesId = CreateSpecies(Spawn.Name, Spawn.Genome);
			SpawnCreatures(SpeciesId, Spawn.Genome, FindSpawnCell(true), Spawn.Count, Spawn.SpreadRadius);
		}
	}

	++TerrainVersion;
	++WorldGeneration;
	for (int32& Version : ChunkVersions)
	{
		++Version;
	}

	bRunning = true;
	TimeSpeed = EEvoTimeSpeed::Normal;
	SpeedBeforePause = EEvoTimeSpeed::Normal;
	UpdateStatistics(true);

	UE_LOG(LogEvolution, Log, TEXT("Simulation started: seed %d, %d cells, %d creatures"), Seed, Grid->Num(), Creatures.Num());
	OnSimulationStarted.Broadcast();
}

// ------------------------------------------------------------------------------------------------
// Time

void UEvoSimulationSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!bRunning || IsPaused() || !Config)
	{
		return;
	}

	const float StepDt = GetStepDuration();
	Accumulator += DeltaTime * GetTimeScale();

	const double StartSeconds = FPlatformTime::Seconds();
	int32 Steps = 0;
	while (Accumulator >= StepDt && Steps < Config->MaxStepsPerFrame)
	{
		StepSimulation(StepDt);
		Accumulator -= StepDt;
		++Steps;
		if ((FPlatformTime::Seconds() - StartSeconds) * 1000.0 > Config->FrameBudgetMs)
		{
			break;
		}
	}

	// Never accumulate a backlog we cannot catch up with: the simulation slows down instead of freezing the game.
	Accumulator = FMath::Min(Accumulator, StepDt);
}

void UEvoSimulationSubsystem::RunHeadless(float Seconds)
{
	if (!bRunning || !Config)
	{
		return;
	}
	const float StepDt = GetStepDuration();
	const int64 Steps = FMath::CeilToInt64(Seconds / StepDt);
	for (int64 Step = 0; Step < Steps; ++Step)
	{
		StepSimulation(StepDt);
	}
}

void UEvoSimulationSubsystem::StepSimulation(float Dt)
{
	SimTime += Dt;
	++StepCount;

	const int32 ClimateInterval = FMath::Max(1, Config->ClimateUpdateInterval);
	if (StepCount % ClimateInterval == 0)
	{
		UpdateClimate(Dt * ClimateInterval);
	}
	if (StepCount % 2 == 0)
	{
		UpdatePlants(Dt * 2.f);
	}

	UpdateCreatures(Dt);
	RemoveDeadCreatures();

	if (SimTime >= NextStatsTime)
	{
		const bool bHistory = SimTime >= NextHistoryTime;
		UpdateStatistics(bHistory);
		NextStatsTime = SimTime + Config->StatsInterval;
	}
}

float UEvoSimulationSubsystem::GetStepDuration() const
{
	return Config ? Config->GetStepDuration() : 0.1f;
}

float UEvoSimulationSubsystem::GetInterpolationAlpha() const
{
	return IsPaused() ? 0.f : FMath::Clamp(Accumulator / GetStepDuration(), 0.f, 1.f);
}

float UEvoSimulationSubsystem::GetTimeScale() const
{
	if (!Config)
	{
		return 1.f;
	}
	switch (TimeSpeed)
	{
	case EEvoTimeSpeed::Paused:		return 0.f;
	case EEvoTimeSpeed::Normal:		return Config->NormalSpeed;
	case EEvoTimeSpeed::Fast:		return Config->FastSpeed;
	case EEvoTimeSpeed::VeryFast:	return Config->VeryFastSpeed;
	}
	return 1.f;
}

void UEvoSimulationSubsystem::SetTimeSpeed(EEvoTimeSpeed NewSpeed)
{
	if (NewSpeed == TimeSpeed)
	{
		return;
	}
	if (NewSpeed == EEvoTimeSpeed::Paused)
	{
		SpeedBeforePause = TimeSpeed;
	}
	TimeSpeed = NewSpeed;
	OnTimeSpeedChanged.Broadcast(TimeSpeed);
}

void UEvoSimulationSubsystem::TogglePause()
{
	SetTimeSpeed(IsPaused() ? (SpeedBeforePause == EEvoTimeSpeed::Paused ? EEvoTimeSpeed::Normal : SpeedBeforePause) : EEvoTimeSpeed::Paused);
}

void UEvoSimulationSubsystem::IncreaseSpeed()
{
	switch (TimeSpeed)
	{
	case EEvoTimeSpeed::Paused:	SetTimeSpeed(EEvoTimeSpeed::Normal); break;
	case EEvoTimeSpeed::Normal:	SetTimeSpeed(EEvoTimeSpeed::Fast); break;
	default:					SetTimeSpeed(EEvoTimeSpeed::VeryFast); break;
	}
}

void UEvoSimulationSubsystem::DecreaseSpeed()
{
	switch (TimeSpeed)
	{
	case EEvoTimeSpeed::VeryFast:	SetTimeSpeed(EEvoTimeSpeed::Fast); break;
	case EEvoTimeSpeed::Fast:		SetTimeSpeed(EEvoTimeSpeed::Normal); break;
	default:						SetTimeSpeed(EEvoTimeSpeed::Paused); break;
	}
}

// ------------------------------------------------------------------------------------------------
// Queries

int32 UEvoSimulationSubsystem::GetNumCells() const
{
	return Grid.IsValid() ? Grid->Num() : 0;
}

float UEvoSimulationSubsystem::GetMaxBiomass() const
{
	return Config ? Config->MaxBiomass : 100.f;
}

float UEvoSimulationSubsystem::GetTargetTemperature(int32 Cell) const
{
	if (!Temperature.IsValidIndex(Cell))
	{
		return 0.f;
	}
	const float GlobalOffset = (Level ? Level->Planet.GlobalTemperatureOffset : 0.f) + GlobalTemperatureDrift;
	return BaseTemperature[Cell] + GlobalOffset + TemperatureOffset[Cell] + TransientTemperature[Cell];
}

FEvoCellInfo UEvoSimulationSubsystem::GetCellInfo(int32 Cell) const
{
	FEvoCellInfo Info;
	if (!Temperature.IsValidIndex(Cell))
	{
		return Info;
	}
	Info.Cell = Cell;
	Info.Biome = static_cast<EEvoBiome>(Biome[Cell]);
	Info.bIsWater = Altitude[Cell] < 0.f;
	Info.Altitude = Altitude[Cell];
	Info.Temperature = Temperature[Cell];
	Info.TargetTemperature = GetTargetTemperature(Cell);
	Info.Humidity = Humidity[Cell];
	Info.Food = Biomass[Cell] / GetMaxBiomass();
	Info.CreatureCount = CreatureCount[Cell];
	return Info;
}

int32 UEvoSimulationSubsystem::GetSpeciesPopulation(int32 SpeciesId) const
{
	const FEvoSpecies* Found = FindSpecies(SpeciesId);
	return Found ? Found->Population : 0;
}

int32 UEvoSimulationSubsystem::GetLivingSpeciesCount(int32 MinPopulation) const
{
	int32 Count = 0;
	for (const FEvoSpecies& S : Species)
	{
		Count += (!S.bExtinct && S.Population >= MinPopulation) ? 1 : 0;
	}
	return Count;
}

TArray<int32> UEvoSimulationSubsystem::GetSpeciesIds(bool bIncludeExtinct) const
{
	TArray<int32> Ids;
	for (const FEvoSpecies& S : Species)
	{
		if (bIncludeExtinct || !S.bExtinct)
		{
			Ids.Add(S.Id);
		}
	}
	return Ids;
}

const FEvoSpecies* UEvoSimulationSubsystem::FindSpecies(int32 SpeciesId) const
{
	return Species.IsValidIndex(SpeciesId) ? &Species[SpeciesId] : nullptr;
}

bool UEvoSimulationSubsystem::GetSpecies(int32 SpeciesId, FEvoSpecies& OutSpecies) const
{
	if (const FEvoSpecies* Found = FindSpecies(SpeciesId))
	{
		OutSpecies = *Found;
		return true;
	}
	return false;
}

void UEvoSimulationSubsystem::RenameSpecies(int32 SpeciesId, const FText& NewName)
{
	if (Species.IsValidIndex(SpeciesId) && !NewName.IsEmptyOrWhitespace())
	{
		Species[SpeciesId].Name = NewName;
	}
}

const FEvoCreature* UEvoSimulationSubsystem::FindCreature(int32 CreatureId) const
{
	return Creatures.FindByPredicate([CreatureId](const FEvoCreature& C) { return C.Id == CreatureId; });
}

bool UEvoSimulationSubsystem::GetCreatureView(int32 CreatureId, FEvoCreatureView& OutView) const
{
	const FEvoCreature* C = FindCreature(CreatureId);
	if (!C)
	{
		return false;
	}
	OutView.Id = C->Id;
	OutView.SpeciesId = C->SpeciesId;
	OutView.Generation = C->Generation;
	OutView.Genome = C->Genome;
	OutView.EnergyRatio = C->Energy / FMath::Max(C->Stats.MaxEnergy, 1.f);
	OutView.Health = C->Health;
	OutView.Age = C->Age;
	OutView.Lifespan = C->Stats.Lifespan;
	OutView.ColdLimit = C->Stats.ColdLimit;
	OutView.HeatLimit = C->Stats.HeatLimit;
	OutView.Cell = C->Cell;
	OutView.State = C->State;
	return true;
}

int32 UEvoSimulationSubsystem::CountTolerantIndividuals(float InTemperature, bool bCold, int32& OutSpeciesId) const
{
	TArray<int32> Counts;
	Counts.Init(0, Species.Num());
	for (const FEvoCreature& C : Creatures)
	{
		const bool bTolerant = bCold ? (C.Stats.ColdLimit <= InTemperature) : (C.Stats.HeatLimit >= InTemperature);
		if (bTolerant && Counts.IsValidIndex(C.SpeciesId))
		{
			++Counts[C.SpeciesId];
		}
	}
	int32 Best = 0;
	OutSpeciesId = INDEX_NONE;
	for (int32 Index = 0; Index < Counts.Num(); ++Index)
	{
		if (Counts[Index] > Best)
		{
			Best = Counts[Index];
			OutSpeciesId = Index;
		}
	}
	return Best;
}

int32 UEvoSimulationSubsystem::FindCreatureNearCell(int32 Cell, int32 MaxRings) const
{
	if (!Grid.IsValid() || !Grid->IsValidCell(Cell))
	{
		return INDEX_NONE;
	}

	TArray<int32> Cells, Rings, FirstSteps;
	Grid->GatherRings(Cell, MaxRings, Cells, Rings, FirstSteps);
	TMap<int32, int32> RingOfCell;
	for (int32 Index = 0; Index < Cells.Num(); ++Index)
	{
		RingOfCell.Add(Cells[Index], Rings[Index]);
	}

	int32 BestId = INDEX_NONE;
	int32 BestRing = MAX_int32;
	for (const FEvoCreature& C : Creatures)
	{
		if (const int32* Ring = RingOfCell.Find(C.Cell))
		{
			if (*Ring < BestRing)
			{
				BestRing = *Ring;
				BestId = C.Id;
			}
		}
	}
	return BestId;
}

void UEvoSimulationSubsystem::ConsumeDeathRecords(TArray<FEvoDeathRecord>& OutRecords)
{
	OutRecords = MoveTemp(PendingDeaths);
	PendingDeaths.Reset();
}

// ------------------------------------------------------------------------------------------------
// Commands

void UEvoSimulationSubsystem::MarkTerrainDirty(TConstArrayView<int32> Cells)
{
	uint32 ChunkMask = 0;
	for (const int32 Cell : Cells)
	{
		ChunkMask |= 1u << Grid->GetChunk(Cell);
		for (const int32 Neighbor : Grid->GetNeighbors(Cell))
		{
			ChunkMask |= 1u << Grid->GetChunk(Neighbor);
		}
	}
	for (int32 Chunk = 0; Chunk < FEvoHexGrid::NumChunks; ++Chunk)
	{
		if (ChunkMask & (1u << Chunk))
		{
			++ChunkVersions[Chunk];
		}
	}
	++TerrainVersion;

	RecomputeWaterInfluence();
	for (const int32 Cell : Cells)
	{
		if (Altitude[Cell] < 0.f)
		{
			Biomass[Cell] = 0.f;
		}
	}
}

void UEvoSimulationSubsystem::ApplyAltitudeDelta(TConstArrayView<int32> Cells, TConstArrayView<float> Weights, float Delta, TArray<float>* OutPreviousAltitudes)
{
	if (!Grid.IsValid())
	{
		return;
	}
	if (OutPreviousAltitudes)
	{
		OutPreviousAltitudes->Reset(Cells.Num());
	}
	for (int32 Index = 0; Index < Cells.Num(); ++Index)
	{
		const int32 Cell = Cells[Index];
		if (OutPreviousAltitudes)
		{
			OutPreviousAltitudes->Add(Altitude[Cell]);
		}
		const float Weight = Weights.IsValidIndex(Index) ? Weights[Index] : 1.f;
		float NewAltitude = FMath::Clamp(Altitude[Cell] + Delta * Weight, -1.f, 1.f);
		// Avoid razor-thin land exactly at sea level (z-fighting with the water).
		if (FMath::Abs(NewAltitude) < 0.01f)
		{
			NewAltitude = Delta > 0.f ? 0.012f : -0.012f;
		}
		Altitude[Cell] = NewAltitude;
	}
	MarkTerrainDirty(Cells);
}

void UEvoSimulationSubsystem::SetAltitudes(TConstArrayView<int32> Cells, TConstArrayView<float> Altitudes)
{
	if (!Grid.IsValid())
	{
		return;
	}
	for (int32 Index = 0; Index < Cells.Num() && Index < Altitudes.Num(); ++Index)
	{
		Altitude[Cells[Index]] = FMath::Clamp(Altitudes[Index], -1.f, 1.f);
	}
	MarkTerrainDirty(Cells);
}

void UEvoSimulationSubsystem::AddTemperatureOffset(TConstArrayView<int32> Cells, TConstArrayView<float> Weights, float DeltaCelsius, bool bTransient)
{
	TArray<float>& Layer = bTransient ? TransientTemperature : TemperatureOffset;
	for (int32 Index = 0; Index < Cells.Num(); ++Index)
	{
		const float Weight = Weights.IsValidIndex(Index) ? Weights[Index] : 1.f;
		Layer[Cells[Index]] = FMath::Clamp(Layer[Cells[Index]] + DeltaCelsius * Weight, -45.f, 45.f);
	}
}

void UEvoSimulationSubsystem::AddHumidityOffset(TConstArrayView<int32> Cells, TConstArrayView<float> Weights, float Delta)
{
	for (int32 Index = 0; Index < Cells.Num(); ++Index)
	{
		const float Weight = Weights.IsValidIndex(Index) ? Weights[Index] : 1.f;
		const int32 Cell = Cells[Index];
		HumidityOffset[Cell] = FMath::Clamp(HumidityOffset[Cell] + Delta * Weight, -1.f, 1.f);
		// Rain is felt immediately, the offset keeps it going for a while.
		Humidity[Cell] = FMath::Clamp(Humidity[Cell] + Delta * Weight * 0.5f, 0.f, 1.f);
	}
}

void UEvoSimulationSubsystem::AddBiomass(TConstArrayView<int32> Cells, TConstArrayView<float> Weights, float CapacityFraction)
{
	const float MaxB = GetMaxBiomass();
	for (int32 Index = 0; Index < Cells.Num(); ++Index)
	{
		const int32 Cell = Cells[Index];
		if (Altitude[Cell] < 0.f)
		{
			continue;
		}
		const float Weight = Weights.IsValidIndex(Index) ? Weights[Index] : 1.f;
		Biomass[Cell] = FMath::Min(Biomass[Cell] + CapacityFraction * MaxB * Weight, MaxB);
		Fertility[Cell] = FMath::Min(Fertility[Cell] + 0.08f * Weight, 1.f);
	}
}

int32 UEvoSimulationSubsystem::CreateSpecies(const FText& Name, const FEvoGenome& Founder)
{
	FEvoSpecies& NewSpecies = Species.AddDefaulted_GetRef();
	NewSpecies.Id = Species.Num() - 1;
	NewSpecies.Name = Name.IsEmptyOrWhitespace() ? GenerateSpeciesName() : Name;
	NewSpecies.FounderGenome = Founder;
	NewSpecies.FoundedTime = static_cast<float>(SimTime);
	NewSpecies.MeanHue = Founder.Hue;
	NewSpecies.DeathsByCause.Init(0, static_cast<int32>(EEvoDeathCause::Count));
	NewSpecies.HistorySampleInterval = CurrentHistoryInterval;

	const int32 Id = NewSpecies.Id;
	OnSpeciesAppeared.Broadcast(Id);
	return Id;
}

int32 UEvoSimulationSubsystem::SpawnCreatures(int32 SpeciesId, const FEvoGenome& Genome, int32 CenterCell, int32 Count, float RadiusCells)
{
	if (!Grid.IsValid() || !Species.IsValidIndex(SpeciesId) || !Grid->IsValidCell(CenterCell))
	{
		return 0;
	}

	TArray<int32> Cells;
	TArray<float> Weights;
	Grid->GatherCellsInRadius(CenterCell, FMath::Max(RadiusCells, 1.f), Cells, Weights);
	Cells.RemoveAll([this](int32 Cell) { return !IsWalkable(Cell); });
	if (Cells.Num() == 0)
	{
		return 0;
	}

	const FEvoGenome Founder = Genome;
	int32 Spawned = 0;
	for (int32 Index = 0; Index < Count && Creatures.Num() < Config->MaxCreatures; ++Index)
	{
		const int32 Cell = Cells[Rng.RandRange(0, Cells.Num() - 1)];
		const FEvoGenome Variant = GenomeConfig->Mutate(Founder, Rng, 0.5f);
		const int32 NewIndex = AddCreature(SpeciesId, Variant, Cell, 1, Rng.FRandRange(0.6f, 0.9f));
		FEvoCreature& C = Creatures[NewIndex];
		C.Age = C.Stats.MaturityAge * Rng.FRandRange(0.6f, 1.05f);
		C.ReproCooldown = Rng.FRandRange(0.f, C.Stats.ReproCooldown);
		++Spawned;
	}
	return Spawned;
}

void UEvoSimulationSubsystem::SetClimateDrift(float DegreesPerMinute, float MaxDrift)
{
	ClimateDriftRate = DegreesPerMinute;
	ClimateDriftMax = FMath::Max(0.f, MaxDrift);
}

int32 UEvoSimulationSubsystem::ApplyImpact(int32 CenterCell, float RadiusCells, float CraterDepth)
{
	if (!Grid.IsValid() || !Grid->IsValidCell(CenterCell))
	{
		return 0;
	}

	TArray<int32> Cells;
	TArray<float> Weights;
	Grid->GatherCellsInRadius(CenterCell, RadiusCells * 1.6f, Cells, Weights);

	const FVector3f Center = Grid->GetCellCenter(CenterCell);
	const float CraterAngle = RadiusCells * Grid->GetMeanCellAngle();
	TSet<int32> DeadlyCells;

	for (int32 Index = 0; Index < Cells.Num(); ++Index)
	{
		const int32 Cell = Cells[Index];
		const float Angle = FMath::Acos(FMath::Clamp(Center | Grid->GetCellCenter(Cell), -1.f, 1.f));
		const float T = Angle / FMath::Max(CraterAngle, KINDA_SMALL_NUMBER);

		// Bowl inside, raised rim around it.
		float Delta;
		if (T < 1.f)
		{
			Delta = -CraterDepth * (1.f - T * T);
			DeadlyCells.Add(Cell);
		}
		else
		{
			Delta = CraterDepth * 0.35f * FMath::Max(0.f, 1.f - FMath::Abs(T - 1.2f) / 0.4f);
		}
		Altitude[Cell] = FMath::Clamp(Altitude[Cell] + Delta, -1.f, 1.f);

		const float Heat = FMath::Max(0.f, 1.f - T / 1.6f);
		Biomass[Cell] *= FMath::Clamp(T - 0.6f, 0.f, 1.f);
		TransientTemperature[Cell] = FMath::Clamp(TransientTemperature[Cell] + 30.f * Heat, -45.f, 45.f);
		Fertility[Cell] = FMath::Min(1.f, Fertility[Cell] + 0.45f * Heat);
	}

	int32 Victims = 0;
	for (FEvoCreature& C : Creatures)
	{
		if (C.bAlive && DeadlyCells.Contains(C.Cell))
		{
			KillCreature(C, EEvoDeathCause::Catastrophe);
			++Victims;
		}
	}
	MarkTerrainDirty(Cells);
	return Victims;
}

bool UEvoSimulationSubsystem::IsWalkable(int32 Cell) const
{
	return Altitude.IsValidIndex(Cell) && Altitude[Cell] >= 0.f;
}

int32 UEvoSimulationSubsystem::FindSpawnCell(bool bPreferCoast)
{
	int32 BestCell = 0;
	float BestScore = -MAX_flt;
	for (int32 Sample = 0; Sample < 400; ++Sample)
	{
		const int32 Cell = Rng.RandRange(0, Grid->Num() - 1);
		if (!IsWalkable(Cell))
		{
			continue;
		}
		float Score = BiomassCapacity[Cell] - FMath::Abs(Temperature[Cell] - 18.f) * 1.5f;
		if (bPreferCoast && NextToWater[Cell])
		{
			Score += 25.f;
		}
		if (Score > BestScore)
		{
			BestScore = Score;
			BestCell = Cell;
		}
	}
	return BestCell;
}
