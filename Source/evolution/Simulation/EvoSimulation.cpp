// Evolution — the living planet: how it starts, and one step of its time.

#include "Simulation/EvoSimulation.h"
#include "Core/EvoSettings.h"
#include "Ecology/EvoFoodResource.h"
#include "Environment/EvoEnvironmentFactor.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Genetics/EvoInnovationDefinition.h"
#include "Simulation/EvoBiomeSet.h"
#include "Simulation/EvoHexGrid.h"
#include "Simulation/EvoLevelDefinition.h"
#include "Simulation/EvoPlanetGenerator.h"
#include "Simulation/EvoSimulationCVars.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoSpeciesArchetype.h"
#include "Misc/ScopeExit.h"

namespace EvoCVars
{
	TAutoConsoleVariable<float> MutationScale(TEXT("evo.MutationScale"), 1.f, TEXT("Global multiplier on mutation strength."));
	TAutoConsoleVariable<FString> LockGenes(TEXT("evo.LockGenes"), TEXT(""), TEXT("Genes and modules (comma separated Ids) that never mutate in new games without the research tree (control runs)."));
	TAutoConsoleVariable<float> PlantGrowthScale(TEXT("evo.PlantGrowthScale"), 1.f, TEXT("Global multiplier on plant growth."));
	TAutoConsoleVariable<float> MetabolismScale(TEXT("evo.MetabolismScale"), 1.f, TEXT("Global multiplier on creature energy burn."));
}

void UEvoSimulation::LoadConfigs(UEvoLevelDefinition* InLevel)
{
	const UEvoProjectSettings& Settings = UEvoProjectSettings::Get();
	Level = InLevel;
	Config = (InLevel && InLevel->SimulationConfigOverride) ? InLevel->SimulationConfigOverride.Get() : Settings.LoadRequired(Settings.SimulationConfig);
	GenomeConfig = Settings.LoadRequired(Settings.GenomeConfig);
	RawConfig = Config.Get();
	Calendar.Follow(RawConfig);
	BiomeSet = Settings.LoadRequired(Settings.BiomeSet);

	Factors.Reset();
	for (UEvoEnvironmentFactor* Factor : Config->EnvironmentFactors)
	{
		if (Factor && Factors.Num() < EvoMaxFactors)
		{
			Factors.Add(Factor);
		}
	}
	TemperatureFactor = FindFactor(TEXT("Temperature"));
	RegulationTrait = GenomeConfig ? GenomeConfig->FindTrait(Config->Thermal.RegulationTrait) : INDEX_NONE;

	Archetypes.Reset();
	RawArchetypes.Reset();
	for (UEvoSpeciesArchetype* Archetype : Config->Archetypes)
	{
		if (Archetype && Archetypes.Num() < 255)
		{
			Archetypes.Add(Archetype);
			RawArchetypes.Add(Archetype);
		}
	}
	if (Archetypes.Num() == 0)
	{
		UE_LOG(LogEvolution, Error, TEXT("Simulation config %s lists no species archetype: creatures cannot live."), *GetNameSafe(Config));
	}
	LoadFoods();
	GlideModule = GenomeConfig && Config->Gliding ? GenomeConfig->FindModule(Config->Gliding->RequiredModule) : INDEX_NONE;
	LoadPlantings();
}

void UEvoSimulation::InitializeLayers(int32 Subdivisions)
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
	HuntRemains.Init(0.f, N);
	PredatorCount.Init(0, N);
	MutationBoost.Init(0.f, N);
	SeedingTime.Init(-1.0e6f, N);
	Zones.Reset();
	Blessings.Reset();
	NextZoneId = 0;
	BlessingsGranted = 0;
	Colonies.Reset();
	SeaLevel = 0.f;
	Ground.Reset();
	HumiditySetting.Reset();
	Rainfall.Reset();
	Calendar.RestoreLevers(FEvoSkyLevers());
	CellLevers.Clear();
	ZoneLayers.Rebuild(*Grid, Zones, {});
	for (FEvoPlanting& Planting : Plantings) { Planting.Cover.Reset(); }
	RefreshFeatureLayers();
	ConsumersStep = -1;
	Lands = FEvoRegions();
	bLandsDirty = true;
	HabitatMeasures = FEvoHabitatMeasures();
	TreeCover.Init(0.f, N);
	Fruit.Init(0.f, N);
	for (int32 I = 0; I < EvoLayerCount; ++I)
	{
		LayerCount[I].Init(0, N);
		LayerPredators[I].Init(0, N);
		LayerMasses[I].Init(0.f, N);
		HabitatIndex[I] = Config->Habitats.IndexOfByPredicate([I](const FEvoHabitat& H) { return static_cast<int32>(H.Layer) == I; });
	}
	FactorValues.SetNum(Factors.Num());
	FactorOffsets.SetNum(Factors.Num());
	for (int32 F = 0; F < Factors.Num(); ++F)
	{
		FactorValues[F].Init(0.f, N);
		FactorOffsets[F].Init(0.f, N);
	}
	// Grass and fruit live in Biomass and Fruit; other foods (carcasses, leaves, insects, seeds) have their own stock.
	FoodStocks.Reset();
	FoodStocks.SetNum(Foods.Num());
	for (int32 F = 0; F < Foods.Num(); ++F)
	{
		if (Foods[F]->Source == EEvoFoodSource::Carcass || Foods[F]->Source == EEvoFoodSource::Produced)
		{
			FoodStocks[F].Init(0.f, N);
		}
	}
	ChunkVersions.Init(0, FEvoHexGrid::NumChunks);

	Creatures.Reset();
	Life = FEvoLifeRegistry();
	LostParents = FEvoLostParents();
	WatchDecisions(INDEX_NONE);
	MilestoneSeen = 0;
	CarryLedger = FEvoCarryLedger();
	PendingDeaths.Reset();
	Species.Reset();
	NextCreatureId = 1;
	Events.Reset();
	NextEventId = 0;
	ClimateEventDrift = 0.f;
	EventCause = FEventCauseScope();
	AllocateFields();
}

void UEvoSimulation::CapturePlanet(FEvoPlanetModel& Out) const
{
	Out = FEvoPlanetModel();
	if (!Grid.IsValid()) { return; }
	Out.GridSubdivisions = Grid->GetSubdivisions();
	Out.World = Setup.World;
	Out.bOwnPlanet = Setup.bOwnPlanet;
	Out.Planet = Setup.Planet;
	Out.SeaLevel = SeaLevel;
	Out.Altitude = Altitude;
	Out.Ground = Ground;
	Out.TemperatureOffset = TemperatureOffset;
	Out.HumiditySetting = HumiditySetting;
	Out.Rainfall = Rainfall;
	Out.Fertility = Fertility;
	for (int32 F = 0; F < Factors.Num(); ++F)
	{
		if (Factors[F] && Factors[F]->UsesOffsetLayer())
		{
			FEvoModelLayer& Layer = Out.Factors.AddDefaulted_GetRef();
			Layer.Id = Factors[F]->Id;
			Layer.Values = FactorOffsets[F];
		}
	}
	// Levers of the world: lasting, so part of the model; the weather of the moment and the trails are not.
	Out.SeasonTilt = Calendar.GetLevers().SeasonTilt;
	Out.DaySeconds = Calendar.GetLevers().DaySeconds;
	Out.YearSeconds = Calendar.GetLevers().YearSeconds;
	CellLevers.Capture(GetGroundKinds(), Out.Levers);
}

void UEvoSimulation::ChoosePlanet(FName World)
{
	// Its own numbers first: they act on the climate as long as the game lasts, not only on its first day.
	const FEvoStartWorld* Start = Level ? Level->FindStart(World) : nullptr;
	PlanetParams = Setup.bOwnPlanet ? Setup.Planet : Start ? Start->Planet : Level ? Level->Planet : FEvoPlanetGenParams();
}

void UEvoSimulation::SetOutcome(EEvoGameOutcome Outcome, EEvoLossReason Reason)
{
	Setup.Outcome = Outcome;
	Setup.Reason = Reason;
	Setup.EndTime = GetSimTime();
	Setup.EndSpecies = GetLivingSpeciesCount(1);
	Setup.EndIndividuals = GetTotalPopulation();
}

int32 UEvoSimulation::CountFirstLineage() const
{
	int32 Count = 0;
	if (Species.IsEmpty()) { return 0; }
	for (const FEvoCreature& C : Creatures) { Count += C.bAlive && Species.IsValidIndex(C.SpeciesId) && Species[C.SpeciesId].LineageId == Species[0].LineageId; }
	return Count;
}

void UEvoSimulation::StartNewGame(UEvoLevelDefinition* InLevel, int32 SeedOverride)
{
	FEvoGameSetup Plain;
	Plain.Seed = SeedOverride;
	StartGame(InLevel, Plain);
}

void UEvoSimulation::StartGame(UEvoLevelDefinition* InLevel, const FEvoGameSetup& InSetup, const FEvoPlanetModel* Model)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Evo_StartGame);
	LoadConfigs(InLevel);

	// Copies first: starting again passes this game's own setup and model.
	const FEvoGameSetup Chosen = InSetup;
	FEvoPlanetModel Shape = Model ? *Model : FEvoPlanetModel();
	Setup = Chosen;
	Setup.Outcome = EEvoGameOutcome::Running;
	Setup.Reason = EEvoLossReason::None;
	Setup.EndTime = 0.f;
	Setup.EndSpecies = Setup.EndIndividuals = -1;
	if (Shape.IsSet())
	{
		Setup.World = Shape.World;
		Setup.bOwnPlanet = Shape.bOwnPlanet;
		Setup.Planet = Shape.Planet;
	}
	Seed = Setup.Seed != 0 ? Setup.Seed : ((InLevel && InLevel->Seed != 0) ? InLevel->Seed : FMath::RandRange(1, MAX_int32 - 1));
	Setup.Seed = Seed;
	Rng.Initialize(Seed);

	ChoosePlanet(Setup.World);
	const FEvoPlanetGenParams Params = PlanetParams;
	InitializeLayers(Shape.IsSet() ? Shape.GridSubdivisions : Params.GridSubdivisions);
	EvoPlanetGenerator::GenerateAltitudes(*Grid, Params, Seed, Altitude);
	EvoPlanetGenerator::GenerateRainfall(*Grid, Params, Seed, Rainfall);

	for (float& F : Fertility)
	{
		F = Params.BaseFertility;
	}
	if (Shape.IsSet() && Shape.Altitude.Num() == Grid->Num())
	{
		// A shaped planet: its relief, its sea and its lasting settings. The life that follows is new.
		auto Take = [this](TArray<float>& Layer, const TArray<float>& Source) { if (Source.Num() == Grid->Num()) { Layer = Source; } };
		Take(Altitude, Shape.Altitude);
		SeaLevel = Shape.SeaLevel;
		Take(Ground, Shape.Ground);
		Take(TemperatureOffset, Shape.TemperatureOffset);
		Take(HumiditySetting, Shape.HumiditySetting);
		// Its own rain, not that of this seed. A model older than the rain keeps its climate.
		Rainfall.Reset();
		Take(Rainfall, Shape.Rainfall);
		Take(Fertility, Shape.Fertility);
		for (const FEvoModelLayer& Layer : Shape.Factors)
		{
			const int32 F = FindFactor(Layer.Id);
			if (F != INDEX_NONE) { Take(FactorOffsets[F], Layer.Values); }
		}
		// Its levers too: the sky and calendar it was shaped with, its sheltered valleys, wet coasts and painted grounds.
		// Without the shifts: the sun and the year of a new game begin at their beginning.
		FEvoSkyLevers Sky;
		Sky.SeasonTilt = Shape.SeasonTilt;
		Sky.DaySeconds = Shape.DaySeconds;
		Sky.YearSeconds = Shape.YearSeconds;
		Calendar.RestoreLevers(Sky);
		CellLevers.Restore(GetGroundKinds(), Shape.Levers, Grid->Num());
		Setup.ModelPrint = Shape.Print();
	}
	StartModel = MoveTemp(Shape);

	SimTime = 0.0;
	StepCount = 0;
	NextStatsTime = 0.0;
	NextHistoryTime = 0.0;
	NextSpeciationTime = Config->SpeciationInterval;
	NextSelectionReportTime = Config->SelectionReportInterval;
	CurrentHistoryInterval = Config->HistoryInterval;
	StartResearch((InLevel && InLevel->bIsBackgroundLevel) || Setup.bFreeEvolution, InLevel && InLevel->Challenge.bEnabled ? InLevel->Challenge.MaxResearchChoices : 0);
	Chronicle = FEvoChronicleState();
	GlobalTemperatureDrift = 0.f;
	EstablishedSpeciesSeconds = 0.0;

	RecomputeWaterInfluence();
	// The climate settles at the temperature of the first day: a drift only starts with the time of the game.
	ClimateDriftRate = 0.f;
	SettleClimate(4);
	ClimateDriftRate = Params.TemperatureDriftPerMinute;
	ClimateDriftMax = Params.MaxTemperatureDrift;
	// Forests stand where the climate allows them (they define the forest biome).
	InitializeTrees();
	ClassifyBiomes();

	for (int32 Cell = 0; Cell < Grid->Num(); ++Cell)
	{
		BiomassCapacity[Cell] = ComputePlantCapacity(Cell);
		Biomass[Cell] = BiomassCapacity[Cell] * Params.InitialPlantFraction;
	}
	ClassifyBiomes();
	// Leaves, insects and seeds start at what the cells hold.
	FillProducedFoods();
	// Fields of the world at step 0: no scent nor call yet.
	StartFields();

	bool bLand = false;
	for (int32 Cell = 0; Cell < Grid->Num() && !bLand; ++Cell) { bLand = IsWalkable(Cell); }
	if (InLevel && Setup.bWithLife && bLand)
	{
		// The first species come from the level: their introduction events say so.
		BeginEventCause(EEvoEventCauseKind::Level, InLevel->GetFName(), InLevel->Title, INDEX_NONE);
		for (const FEvoSpeciesSpawn& Spawn : InLevel->InitialSpecies)
		{
			const int32 ArchetypeIndex = FMath::Max(0, FindArchetype(Spawn.Archetype));
			const int32 SpeciesId = CreateSpecies(Spawn.Name, Spawn.Genome, ArchetypeIndex);
			SpawnCreatures(SpeciesId, Spawn.Genome, FindSpawnCell(true), Spawn.Count, Spawn.SpreadRadius);
		}
		EndEventCause();
		// The challenges, where it rains evenly, keep the hour they were balanced on.
		if (!Rainfall.IsEmpty())
		{
			BeginInTheMorning();
		}
	}

	++TerrainVersion;
	++WorldGeneration;
	for (int32& Version : ChunkVersions)
	{
		++Version;
	}

	bRunning = true;
	SpeciationDiagnostics = FEvoSpeciationDiagnostics();
	ConceptionDiagnostics = FEvoConceptionDiagnostics();
	UpdateStatistics(true);

	OnSimulationStarted.Broadcast();
}

void UEvoSimulation::RunFor(float Seconds)
{
	if (!bRunning || !Config) { return; }
	for (int64 Left = FMath::CeilToInt64(Seconds / GetStepDuration()); Left > 0; --Left) { Step(); }
}

void UEvoSimulation::Close()
{
	bRunning = false;
	Creatures.Reset();
	Species.Reset();
	Grid.Reset();
}

namespace EvoStepPrivate
{
	/** Adds the time of one system to the profile, when one runs (Evolution.Performances.Pas). */
	struct FTimer
	{
		FEvoStepProfile* Profile;
		EEvoStepSystem System;
		double Start;
		FTimer(FEvoStepProfile* InProfile, EEvoStepSystem InSystem) : Profile(InProfile), System(InSystem), Start(InProfile ? FPlatformTime::Seconds() : 0.0) {}
		~FTimer() { if (Profile) { Profile->Samples[static_cast<int32>(System)].Add(static_cast<float>((FPlatformTime::Seconds() - Start) * 1000.0)); } }
	};
}

/** One system of a step: an event in Unreal Insights, and a sample of the profile when one runs. */
#define EVO_STEP_SYSTEM(System) \
	TRACE_CPUPROFILER_EVENT_SCOPE(Evo_Step##System); \
	const EvoStepPrivate::FTimer Timer##System(StepProfile, EEvoStepSystem::System)

void UEvoSimulation::Step()
{
	const float Dt = GetStepDuration();
	EVO_STEP_SYSTEM(Total);
	if (StepProfile) { StepProfile->Population.Add(Creatures.Num()); }
	LiveScales = FEvoLiveScales::Read();

	SimTime += Dt;
	++StepCount;
	// Distances between genomes use the scales gathered here until the end of the step.
	GeneScales = GenomeConfig->MakeGeneScales(GeneLocks);
	ON_SCOPE_EXIT { GeneScales.Reset(); };

	// Fields of the world: timed apart, one sample per step.
	double FieldMs = 0.0;
	auto TimeFields = [this, &FieldMs](auto&& Update)
	{
		TRACE_CPUPROFILER_EVENT_SCOPE(Evo_Fields);
		const double Start = StepProfile ? FPlatformTime::Seconds() : 0.0;
		Update();
		if (StepProfile) { FieldMs += (FPlatformTime::Seconds() - Start) * 1000.0; }
	};
	TimeFields([this] { UpdateFieldsBeforeClimate(); });

	const int32 ClimateInterval = FMath::Max(1, Config->ClimateUpdateInterval);
	if (StepCount % ClimateInterval == 0)
	{
		EVO_STEP_SYSTEM(Climate);
		UpdateClimate(Dt * ClimateInterval);
	}
	if (StepCount % 2 == 0)
	{
		EVO_STEP_SYSTEM(Plants);
		UpdatePlants(Dt * 2.f);
	}
	if (StepCount % 2 == 0)
	{
		EVO_STEP_SYSTEM(Foods);
		UpdateFoods(Dt * 2.f);
	}
	// Trees change slowly: their own, slower update (fixed steps, so still deterministic).
	const int32 TreeInterval = FMath::Max(1, Config->TreeUpdateInterval);
	if (StepCount % TreeInterval == 0)
	{
		EVO_STEP_SYSTEM(Trees);
		UpdateTrees(Dt * TreeInterval);
	}

	TimeFields([this] { UpdateFieldsAfterClimate(); });

	UpdateCapacityFactor();
	TimeFields([this, Dt] { UpdateFieldsBeforeDecisions(Dt); });
	if (StepProfile) { StepProfile->Samples[static_cast<int32>(EEvoStepSystem::Fields)].Add(static_cast<float>(FieldMs)); }
	{
		EVO_STEP_SYSTEM(Creatures);
		UpdateCreatures(Dt);
		RemoveDeadCreatures();
	}
	{
		EVO_STEP_SYSTEM(Experiments);
		UpdateExperiments(Dt);
	}

	if (SimTime >= NextStatsTime)
	{
		EVO_STEP_SYSTEM(Statistics);
		const bool bHistory = SimTime >= NextHistoryTime;
		// What they have lived since the last look, or since the first step.
		EstablishedSpeciesSeconds += GetLivingSpeciesCount(Config->EstablishedPopulation) * (SimTime - FMath::Max(0.0, NextStatsTime - Config->StatsInterval));
		UpdateStatistics(bHistory);
		DetectClimateEvent();
		UpdateResearch(Config->StatsInterval);
		UpdateChronicle();
		NextStatsTime = SimTime + Config->StatsInterval;
	}
	if (SimTime >= NextSpeciationTime)
	{
		EVO_STEP_SYSTEM(Speciation);
		UpdateSpeciation();
		NextSpeciationTime = SimTime + Config->SpeciationInterval;
	}
	if (SimTime >= NextSelectionReportTime)
	{
		EVO_STEP_SYSTEM(Reports);
		UpdateSelectionReports();
		NextSelectionReportTime = SimTime + Config->SelectionReportInterval;
	}
}

#undef EVO_STEP_SYSTEM

float UEvoSimulation::GetStepDuration() const
{
	return Config ? Config->GetStepDuration() : 0.1f;
}

FEvoGenome UEvoSimulation::MakeFounderGenome(int32 ArchetypeIndex)
{
	const UEvoSpeciesArchetype* Archetype = GetArchetype(ArchetypeIndex);
	if (!Archetype || !GenomeConfig)
	{
		return GenomeConfig ? GenomeConfig->MakeDefaultGenome() : FEvoGenome();
	}
	const float Hue = FMath::Frac(Rng.FRandRange(Archetype->HueRange.X, Archetype->HueRange.Y) + 1.f);
	return GenomeConfig->MakeGenome(Archetype->FounderGenes, Archetype->FounderLegPairs, Hue);
}

void UEvoSimulation::RecordAction(const FEvoCreature& C, EEvoCreatureAction Action, int32 OtherId)
{
	// Pure observation: copies a few fields, never touches the model or the random stream.
	FEvoActionRecord& Record = PendingActions.AddDefaulted_GetRef();
	Record.CreatureId = C.Id;
	Record.OtherId = OtherId;
	Record.Cell = C.Cell;
	Record.Layer = C.Layer;
	Record.Action = Action;
	// The call is heard at the next step (noise field): observation of the acts, never a draw.
	DepositCall(C, Action);
	if (PendingActions.Num() > 2048)
	{
		PendingActions.RemoveAt(0, PendingActions.Num() - 1024);
	}
}

void UEvoSimulation::RefreshLands()
{
	bLandsDirty = false;
	Lands = FindLands(Altitude);
}

FEvoRegions UEvoSimulation::FindLands(const TArray<float>& Altitudes) const
{
	return FEvoRegions::Find(*Grid, [&Altitudes](int32 Cell) { return Altitudes[Cell] >= 0.f; });
}

bool UEvoSimulation::IsWalkable(int32 Cell) const
{
	return Altitude.IsValidIndex(Cell) && Altitude[Cell] >= 0.f && Altitude[Cell] < RawConfig->RidgeAltitude;
}

int32 UEvoSimulation::FindSpawnCell(bool bPreferCoast)
{
	int32 BestCell = 0;
	float BestScore = -MAX_flt;
	// The challenges, where it rains evenly, keep the place they were balanced on.
	const bool bUneven = !Rainfall.IsEmpty();
	TArray<int32> Around;
	TArray<float> Weights;
	auto Judge = [&](int32 Cell)
	{
		if (!IsWalkable(Cell) || (bUneven && HasCanopy(Cell)))
		{
			return;
		}
		float Score = 0.f;
		if (bUneven)
		{
			// In the open, in the middle of the greenest land: the first generations of a herd walk that far, and live on what grows there. Neither a shore nor the grass at its
			// feet saves the one born in an oasis.
			constexpr float LandRadius = 9.f;
			Grid->GatherCellsInRadius(Cell, LandRadius, Around, Weights);
			for (const int32 Near : Around)
			{
				Score += BiomassCapacity[Near] / Around.Num();
			}
		}
		else
		{
			Score = BiomassCapacity[Cell] - FMath::Abs(Temperature[Cell] - 18.f) * 1.5f;
			if (bPreferCoast && NextToWater[Cell])
			{
				Score += 25.f;
			}
		}
		if (Score > BestScore)
		{
			BestScore = Score;
			BestCell = Cell;
		}
	};
	for (int32 Sample = 0; Sample < 400; ++Sample)
	{
		Judge(Rng.RandRange(0, Grid->Num() - 1));
	}
	// Small islands in a great ocean: chance may miss them all.
	if (BestScore == -MAX_flt)
	{
		for (int32 Cell = 0; Cell < Grid->Num(); ++Cell) { Judge(Cell); }
	}
	return BestCell;
}
