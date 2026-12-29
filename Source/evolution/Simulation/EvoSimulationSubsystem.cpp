// Evolution — simulation subsystem: lifecycle, time, queries and player commands.

#include "Simulation/EvoSimulationSubsystem.h"
#include "Charter/EvoPathCatalog.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Genetics/EvoInnovationDefinition.h"
#include "Simulation/EvoSimulationCVars.h"
#include "Simulation/EvoBiomeSet.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Simulation/EvoLevelDefinition.h"
#include "Simulation/EvoHexGrid.h"
#include "Simulation/EvoPlanetGenerator.h"
#include "Core/EvoSettings.h"
#include "Environment/EvoEnvironmentFactor.h"
#include "Simulation/EvoSpeciesArchetype.h"
#include "Ecology/EvoFoodResource.h"
#include "Engine/World.h"
#include "RenderTimer.h"
#include "DynamicRHI.h"

namespace EvoCVars
{
	TAutoConsoleVariable<float> MutationScale(TEXT("evo.MutationScale"), 1.f, TEXT("Global multiplier on mutation strength."));
	TAutoConsoleVariable<FString> LockGenes(TEXT("evo.LockGenes"), TEXT(""), TEXT("Genes and modules (comma separated Ids) that never mutate in new games without the research tree (control runs)."));
	TAutoConsoleVariable<int32> FreeEvolution(TEXT("evo.FreeEvolution"), -1, TEXT("-1: the game's choice, 1: new games without the research tree (every gene possible), 0: with it."));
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
	RawConfig = Config.Get();
	BiomeSet = Settings.LoadBiomeSet();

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
	SkyLevers = FEvoSkyLevers();
	WindSetting.Reset();
	WeatherSetting.Reset();
	GroundPaint.Reset();
	ZoneNoise.Reset();
	ZoneHeat.Reset();
	ZoneScents.Reset();
	for (FEvoPlanting& Planting : Plantings) { Planting.Cover.Reset(); }
	RefreshFeatureLayers();
	ConsumersStep = -1;
	ZoneTemperature.Init(0.f, N);
	ZoneHumidity.Init(0.f, N);
	ZoneFood.Init(1.f, N);
	ZoneHunting.Init(1.f, N);
	ZoneCompetition.Init(1.f, N);
	ZoneDark.Init(0, N);
	ZoneOfCell.Init(INDEX_NONE, N);
	LandId.Init(INDEX_NONE, N);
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

uint32 FEvoPlanetGenParams::Print() const
{
	const float Numbers[] = { float(GridSubdivisions), OceanCoverage, LandHeight, NoiseFrequency, float(NoiseOctaves), NoisePersistence, RidgeStrength, LandExponent, InitialPlantFraction, BaseFertility,
		GlobalTemperatureOffset, TemperatureDriftPerMinute, MaxTemperatureDrift, HumidityScale };
	return FMath::Max(1u, FCrc::MemCrc32(Numbers, sizeof(Numbers)));
}

uint32 FEvoPlanetModel::Print() const
{
	uint32 Hash = FCrc::MemCrc32(Altitude.GetData(), Altitude.Num() * sizeof(float));
	Hash = FCrc::MemCrc32(TemperatureOffset.GetData(), TemperatureOffset.Num() * sizeof(float), Hash);
	Hash = FCrc::MemCrc32(HumiditySetting.GetData(), HumiditySetting.Num() * sizeof(float), Hash);
	// Levers of the world (phase 7E-3) only once touched: the records of models made before them keep their print.
	if (SeasonTilt >= 0.f || DaySeconds > 0.f || YearSeconds > 0.f)
	{
		const float Sky[3] = { SeasonTilt, DaySeconds, YearSeconds };
		Hash = FCrc::MemCrc32(Sky, sizeof(Sky), Hash);
	}
	for (const FEvoModelLayer& Layer : Levers)
	{
		Hash = FCrc::StrCrc32(*Layer.Id.ToString(), Hash);
		Hash = FCrc::MemCrc32(Layer.Values.GetData(), Layer.Values.Num() * sizeof(float), Hash);
	}
	return FMath::Max(1u, Hash);
}

void UEvoSimulationSubsystem::CapturePlanet(FEvoPlanetModel& Out) const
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
	// Levers of the world (phase 7E-3): lasting, so part of the model; the weather of the moment and the trails are not.
	Out.SeasonTilt = SkyLevers.SeasonTilt;
	Out.DaySeconds = SkyLevers.DaySeconds;
	Out.YearSeconds = SkyLevers.YearSeconds;
	CaptureCellLevers(Out.Levers);
}

void UEvoSimulationSubsystem::ChoosePlanet(FName World)
{
	// Its own numbers first: they act on the climate as long as the game lasts, not only on its first day.
	const FEvoStartWorld* Start = Level ? Level->FindStart(World) : nullptr;
	PlanetParams = Setup.bOwnPlanet ? Setup.Planet : Start ? Start->Planet : Level ? Level->Planet : FEvoPlanetGenParams();
}

void UEvoSimulationSubsystem::SetOutcome(EEvoGameOutcome Outcome, EEvoLossReason Reason)
{
	Setup.Outcome = Outcome;
	Setup.Reason = Reason;
	Setup.EndTime = GetSimTime();
	Setup.EndSpecies = GetLivingSpeciesCount(1);
	Setup.EndIndividuals = GetTotalPopulation();
}

int32 UEvoSimulationSubsystem::CountFirstLineage() const
{
	int32 Count = 0;
	if (Species.IsEmpty()) { return 0; }
	for (const FEvoCreature& C : Creatures) { Count += C.bAlive && Species.IsValidIndex(C.SpeciesId) && Species[C.SpeciesId].LineageId == Species[0].LineageId; }
	return Count;
}

void UEvoSimulationSubsystem::StartNewGame(UEvoLevelDefinition* InLevel, int32 SeedOverride)
{
	FEvoGameSetup Plain;
	Plain.Seed = SeedOverride;
	StartGame(InLevel, Plain);
}

void UEvoSimulationSubsystem::StartGame(UEvoLevelDefinition* InLevel, const FEvoGameSetup& InSetup, const FEvoPlanetModel* Model)
{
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
		Take(Fertility, Shape.Fertility);
		for (const FEvoModelLayer& Layer : Shape.Factors)
		{
			const int32 F = FindFactor(Layer.Id);
			if (F != INDEX_NONE) { Take(FactorOffsets[F], Layer.Values); }
		}
		// Its levers too (phase 7E-3): the sky and calendar it was shaped with, its sheltered valleys, wet coasts and painted grounds.
		SkyLevers.SeasonTilt = Shape.SeasonTilt;
		SkyLevers.DaySeconds = Shape.DaySeconds;
		SkyLevers.YearSeconds = Shape.YearSeconds;
		RestoreCellLevers(Shape.Levers);
		Setup.ModelPrint = Shape.Print();
	}
	StartModel = MoveTemp(Shape);

	SimTime = 0.0;
	StepCount = 0;
	Accumulator = 0.f;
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
	// Fields of the world at step 0: no scent nor call yet (phase 7E).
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
	}

	++TerrainVersion;
	++WorldGeneration;
	for (int32& Version : ChunkVersions)
	{
		++Version;
	}

	bRunning = true;
	SplitSeconds = 0.f;
	SpeciationDiagnostics = FEvoSpeciationDiagnostics();
	ConceptionDiagnostics = FEvoConceptionDiagnostics();
	TimeSpeed = EEvoTimeSpeed::Normal;
	SpeedBeforePause = EEvoTimeSpeed::Normal;
	UpdateStatistics(true);

	if (!bPreview) { UE_LOG(LogEvolution, Log, TEXT("Simulation started: seed %d, %d cells, %d creatures"), Seed, Grid->Num(), Creatures.Num()); }
	OnSimulationStarted.Broadcast();
}

// ------------------------------------------------------------------------------------------------
// Time

double UEvoSimulationSubsystem::ComputeFrameBudget()
{
	const float Goal = FrameGoal >= 0.f ? FrameGoal : Config->TargetFrameRate;
	if (Goal <= 0.f) { return Config->FrameBudgetMs; }
	// The last frame of the game thread without its steps: up at once, down slowly, so a costly frame is not followed by a worse one.
	const double Rest = FMath::Max(0.0, FPlatformTime::ToMilliseconds(GGameThreadTime) - LastTickMs);
	RestOfFrameMs = Rest > RestOfFrameMs ? FMath::Lerp(RestOfFrameMs, Rest, 0.5) : FMath::Lerp(RestOfFrameMs, Rest, 0.05);
	// A frame the render thread or the graphics card holds back anyway leaves its time to the steps: when they do so frame after
	// frame, not after a single late one (the steps would then make a second late frame).
	const double Drawing = FMath::Max<double>(FPlatformTime::ToMilliseconds(GRenderThreadTime), FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles(0)));
	DrawingMs = FMath::Lerp(DrawingMs, Drawing, Drawing > DrawingMs ? 0.05 : 0.5);
	return FMath::Clamp(FMath::Max(1000.0 / Goal, DrawingMs) - RestOfFrameMs, FMath::Min(Config->MinFrameBudgetMs, Config->FrameBudgetMs), Config->FrameBudgetMs);
}

void UEvoSimulationSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	const double BudgetMs = Config ? ComputeFrameBudget() : 0.0;
	LastTickSteps = 0;
	LastTickMs = 0.0;

	if (!bRunning || IsPaused() || !Config)
	{
		return;
	}

	const float StepDt = GetStepDuration();
	if (SplitSeconds > 0.f)
	{
		SplitSeconds -= DeltaTime;
		if (SplitSeconds <= 0.f && bPauseAfterSplit)
		{
			SetTimeSpeed(EEvoTimeSpeed::Paused);
			return;
		}
	}
	Accumulator += DeltaTime * GetTimeScale();

	const double StartSeconds = FPlatformTime::Seconds();
	int32 Steps = 0;
	while (Accumulator >= StepDt && Steps < Config->MaxStepsPerFrame)
	{
		StepSimulation(StepDt);
		++LastTickSteps;
		Accumulator -= StepDt;
		if (PauseStep > 0 && StepCount >= PauseStep)
		{
			PauseStep = 0;
			SetTimeSpeed(EEvoTimeSpeed::Paused);
		}
		if (SplitSeconds > 0.f || IsPaused()) { break; }
		++Steps;
		// Stops before the step that would not fit (as long as the mean of this frame's).
		const double SpentMs = (FPlatformTime::Seconds() - StartSeconds) * 1000.0;
		if (SpentMs + SpentMs / Steps > BudgetMs)
		{
			break;
		}
	}

	// Never accumulate a backlog we cannot catch up with: the simulation slows down instead of freezing the game.
	LastTickMs = (FPlatformTime::Seconds() - StartSeconds) * 1000.0;
	DroppedSeconds += FMath::Max(0.f, Accumulator - StepDt);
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
	// A profile only reads the clock around each system.
	struct FTimer
	{
		FEvoStepProfile* Profile;
		EEvoStepSystem System;
		double Start;
		FTimer(FEvoStepProfile* InProfile, EEvoStepSystem InSystem) : Profile(InProfile), System(InSystem), Start(InProfile ? FPlatformTime::Seconds() : 0.0) {}
		~FTimer() { if (Profile) { Profile->Samples[static_cast<int32>(System)].Add(static_cast<float>((FPlatformTime::Seconds() - Start) * 1000.0)); } }
	};
	const FTimer Total(StepProfile, EEvoStepSystem::Total);
	if (StepProfile) { StepProfile->Population.Add(Creatures.Num()); }

	SimTime += Dt;
	++StepCount;
	// Distances between genomes use the scales gathered here until the end of the step.
	GeneScales = GenomeConfig->MakeGeneScales(GeneLocks);
	ON_SCOPE_EXIT { GeneScales.Reset(); };

	// Fields of the world (phase 7E): timed apart, one sample per step.
	double FieldMs = 0.0;
	auto TimeFields = [this, &FieldMs](auto&& Update)
	{
		const double Start = StepProfile ? FPlatformTime::Seconds() : 0.0;
		Update();
		if (StepProfile) { FieldMs += (FPlatformTime::Seconds() - Start) * 1000.0; }
	};
	TimeFields([this] { UpdateFieldsBeforeClimate(); });

	const int32 ClimateInterval = FMath::Max(1, Config->ClimateUpdateInterval);
	if (StepCount % ClimateInterval == 0)
	{
		const FTimer Timer(StepProfile, EEvoStepSystem::Climate);
		UpdateClimate(Dt * ClimateInterval);
	}
	if (StepCount % 2 == 0)
	{
		const FTimer Timer(StepProfile, EEvoStepSystem::Plants);
		UpdatePlants(Dt * 2.f);
	}
	if (StepCount % 2 == 0)
	{
		const FTimer Timer(StepProfile, EEvoStepSystem::Foods);
		UpdateFoods(Dt * 2.f);
	}
	// Trees change slowly: their own, slower update (fixed steps, so still deterministic).
	const int32 TreeInterval = FMath::Max(1, Config->TreeUpdateInterval);
	if (StepCount % TreeInterval == 0)
	{
		const FTimer Timer(StepProfile, EEvoStepSystem::Trees);
		UpdateTrees(Dt * TreeInterval);
	}

	TimeFields([this] { UpdateFieldsAfterClimate(); });

	UpdateCapacityFactor();
	TimeFields([this, Dt] { UpdateFieldsBeforeDecisions(Dt); });
	if (StepProfile) { StepProfile->Samples[static_cast<int32>(EEvoStepSystem::Fields)].Add(static_cast<float>(FieldMs)); }
	{
		const FTimer Timer(StepProfile, EEvoStepSystem::Creatures);
		UpdateCreatures(Dt);
		RemoveDeadCreatures();
	}
	{
		const FTimer Timer(StepProfile, EEvoStepSystem::Experiments);
		UpdateExperiments(Dt);
	}

	if (SimTime >= NextStatsTime)
	{
		const FTimer Timer(StepProfile, EEvoStepSystem::Statistics);
		const bool bHistory = SimTime >= NextHistoryTime;
		EstablishedSpeciesSeconds += GetLivingSpeciesCount(Config->EstablishedPopulation) * static_cast<double>(Config->StatsInterval);
		UpdateStatistics(bHistory);
		DetectClimateEvent();
		UpdateResearch(Config->StatsInterval);
		UpdateChronicle();
		NextStatsTime = SimTime + Config->StatsInterval;
	}
	if (SimTime >= NextSpeciationTime)
	{
		const FTimer Timer(StepProfile, EEvoStepSystem::Speciation);
		UpdateSpeciation();
		NextSpeciationTime = SimTime + Config->SpeciationInterval;
	}
	if (SimTime >= NextSelectionReportTime)
	{
		const FTimer Timer(StepProfile, EEvoStepSystem::Reports);
		UpdateSelectionReports();
		NextSelectionReportTime = SimTime + Config->SelectionReportInterval;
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
	if (SplitSeconds > 0.f && !IsPaused()) { return Config->SpeciationSlowMotionSpeed; }
	switch (TimeSpeed)
	{
	case EEvoTimeSpeed::Paused:		return 0.f;
	case EEvoTimeSpeed::Normal:		return Config->NormalSpeed;
	case EEvoTimeSpeed::Fast:		return Config->FastSpeed;
	case EEvoTimeSpeed::VeryFast:	return Config->VeryFastSpeed;
	}
	return 1.f;
}

void UEvoSimulationSubsystem::PresentSplit(bool bPauseAfter)
{
	if (IsPaused() || !Config) { return; }
	SplitSeconds = Config->SpeciationSlowMotionSeconds;
	bPauseAfterSplit = bPauseAfter;
	if (SplitSeconds <= 0.f && bPauseAfter) { SetTimeSpeed(EEvoTimeSpeed::Paused); }
}

void UEvoSimulationSubsystem::SetTimeSpeed(EEvoTimeSpeed NewSpeed)
{
	SplitSeconds = 0.f;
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

FEvoEvent* UEvoSimulationSubsystem::FindMutableEvent(int32 EventId)
{
	return Events.FindByPredicate([EventId](const FEvoEvent& E) { return E.Id == EventId; });
}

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
	const float GlobalOffset = PlanetParams.GlobalTemperatureOffset + GlobalTemperatureDrift;
	return BaseTemperature[Cell] + GlobalOffset + TemperatureOffset[Cell] + TransientTemperature[Cell] + ZoneTemperature[Cell];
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
	Info.Latitude = Grid->GetLatitude(Cell);
	Info.Temperature = Temperature[Cell];
	Info.Fertility = Fertility[Cell];
	Info.MutationBoost = MutationBoost[Cell];
	Info.PredatorCount = PredatorCount[Cell];
	for (const TArray<float>& Values : FactorValues)
	{
		Info.FactorValues.Add(Values[Cell]);
	}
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

TArray<int32> UEvoSimulationSubsystem::GetSpeciesAncestry(int32 SpeciesId) const
{
	TArray<int32> Ancestry;
	// A parent is always older (smaller id) than its daughters: the walk ends at the root.
	for (int32 Id = SpeciesId; Species.IsValidIndex(Id) && (Ancestry.Num() == 0 || Id < Ancestry.Last()); Id = Species[Id].ParentSpeciesId)
	{
		Ancestry.Add(Id);
	}
	return Ancestry;
}

TArray<int32> UEvoSimulationSubsystem::GetDaughterSpecies(int32 SpeciesId) const
{
	TArray<int32> Daughters;
	for (const FEvoSpecies& S : Species)
	{
		if (S.ParentSpeciesId == SpeciesId && S.Id != SpeciesId)
		{
			Daughters.Add(S.Id);
		}
	}
	return Daughters;
}

const FEvoCreature* UEvoSimulationSubsystem::FindCreature(int32 CreatureId) const
{
	const int32 Index = FindCreatureIndex(CreatureId);
	return Index != INDEX_NONE ? &Creatures[Index] : nullptr;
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
	OutView.ParentId = C->ParentId;
	OutView.OtherParentId = C->OtherParentId;
	OutView.BirthTime = static_cast<float>(SimTime) - C->Age;
	OutView.MutationDistance = C->MutationDistance;
	OutView.LineageId = Species.IsValidIndex(C->SpeciesId) ? Species[C->SpeciesId].LineageId : INDEX_NONE;
	OutView.Traits.Append(C->Phenotype.Traits, GenomeConfig ? GenomeConfig->NumTraits() : 0);
	OutView.Layer = static_cast<EEvoHabitatLayer>(C->Layer);
	OutView.Climbing = C->Phenotype.Climbing;
	OutView.Body = C->Phenotype.Body;
	OutView.BodyMass = C->Phenotype.BodyMass;
	OutView.Speed = C->Phenotype.Speed;
	OutView.Diet = C->Diet;
	OutView.Archetype = C->Archetype;
	OutView.LitterSize = C->Phenotype.LitterSize;
	OutView.Genome = C->Genome;
	OutView.EnergyRatio = C->Energy / FMath::Max(C->Phenotype.MaxEnergy, 1.f);
	OutView.Health = C->Health;
	OutView.Age = C->Age;
	OutView.Lifespan = C->Phenotype.Lifespan;
	if (TemperatureFactor != INDEX_NONE)
	{
		OutView.ColdLimit = C->Phenotype.Tolerance[TemperatureFactor].Low;
		OutView.HeatLimit = C->Phenotype.Tolerance[TemperatureFactor].High;
	}
	OutView.Cell = C->Cell;
	OutView.State = C->State;
	return true;
}

int32 UEvoSimulationSubsystem::CountTolerantIndividuals(float InTemperature, bool bCold, int32& OutSpeciesId) const
{
	return CountFactorTolerantIndividuals(TEXT("Temperature"), InTemperature, bCold, OutSpeciesId);
}

int32 UEvoSimulationSubsystem::CountFactorTolerantIndividuals(FName FactorId, float Value, bool bLowSide, int32& OutSpeciesId) const
{
	OutSpeciesId = INDEX_NONE;
	const int32 FactorIndex = FindFactor(FactorId);
	if (FactorIndex == INDEX_NONE)
	{
		return 0;
	}
	TArray<int32> Counts;
	Counts.Init(0, Species.Num());
	for (const FEvoCreature& C : Creatures)
	{
		const FEvoToleranceWindow& Range = C.Phenotype.Tolerance[FactorIndex];
		const bool bTolerant = bLowSide ? (Range.Low <= Value) : (Range.High >= Value);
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

int32 UEvoSimulationSubsystem::GetPopulationByDiet(EEvoDiet Diet) const
{
	int32 Count = 0;
	for (const FEvoCreature& C : Creatures)
	{
		Count += (C.bAlive && C.Diet == Diet) ? 1 : 0;
	}
	return Count;
}

FText UEvoSimulationSubsystem::GetDeathCauseName(int32 CauseIndex) const
{
	static const FText Fixed[] = {
		NSLOCTEXT("EvoUI", "CauseStarvation", "hunger"), NSLOCTEXT("EvoUI", "CauseOldAge", "old age"), NSLOCTEXT("EvoUI", "CausePredation", "predators"),
		NSLOCTEXT("EvoUI", "CauseCatastrophe", "catastrophes"), NSLOCTEXT("EvoUI", "CauseDisease", "disease") };
	if (CauseIndex >= 0 && CauseIndex < EvoFixedDeathCauses)
	{
		return Fixed[CauseIndex];
	}
	if (CauseIndex == EvoDeath::Development())
	{
		return NSLOCTEXT("EvoUI", "CauseDevelopment", "failed development");
	}
	if (!EvoDeath::IsEnvironment(CauseIndex))
	{
		return FText::GetEmpty();
	}
	const int32 FactorIndex = (CauseIndex - EvoFixedDeathCauses) / 2;
	if (const UEvoEnvironmentFactor* Factor = GetFactor(FactorIndex))
	{
		return ((CauseIndex - EvoFixedDeathCauses) % 2 == 0) ? Factor->LowStressName : Factor->HighStressName;
	}
	return FText::GetEmpty();
}

TArray<FName> UEvoSimulationSubsystem::MakeFactorLayout() const
{
	TArray<FName> Out;
	for (const UEvoEnvironmentFactor* Factor : Factors) { Out.Add(Factor ? Factor->Id : NAME_None); }
	return Out;
}

int32 UEvoSimulationSubsystem::FindFactor(FName FactorId) const
{
	return Factors.IndexOfByPredicate([FactorId](const UEvoEnvironmentFactor* Factor) { return Factor && Factor->Id == FactorId; });
}

float UEvoSimulationSubsystem::GetFactorValue(int32 FactorIndex, int32 Cell) const
{
	return (FactorValues.IsValidIndex(FactorIndex) && FactorValues[FactorIndex].IsValidIndex(Cell)) ? FactorValues[FactorIndex][Cell] : 0.f;
}

TArray<FEvoHeatmapLayer> UEvoSimulationSubsystem::GetHeatmapLayers() const
{
	TArray<FEvoHeatmapLayer> Layers;
	auto Add = [&Layers, this](const FText& Name, const FText& Legend, EEvoHeatmapSource Source, int32 FactorIndex = INDEX_NONE)
	{
		FEvoHeatmapLayer& Layer = Layers.AddDefaulted_GetRef();
		Layer.Name = Name;
		Layer.Legend = Legend;
		Layer.Source = Source;
		Layer.FactorIndex = FactorIndex;
		// What tools and the interface ask for, whatever the order of the list.
		if (Source == EEvoHeatmapSource::Factor) { Layer.Id = Factors[FactorIndex]->Id; }
		else if (Source == EEvoHeatmapSource::FoodResource) { Layer.Id = Foods[FactorIndex]->Id; }
		else if (Source == EEvoHeatmapSource::WorldField)
		{
			const EEvoFieldMap Map = static_cast<EEvoFieldMap>(FactorIndex / 16);
			const FString Field = StaticEnum<EEvoFieldMap>()->GetNameStringByValue(static_cast<int64>(Map));
			Layer.Id = Map == EEvoFieldMap::Scent ? FName(*FString::Printf(TEXT("%s.%s"), *Field, *Config->Fields.Scent.Channels[FactorIndex % 16].Id.ToString())) : FName(*Field);
		}
		else { Layer.Id = FName(*StaticEnum<EEvoHeatmapSource>()->GetNameStringByValue(static_cast<int64>(Source))); }
	};
	Add(NSLOCTEXT("EvoUI", "HeatBiomes", "Biomes"), NSLOCTEXT("EvoUI", "LegendBiomes", "Biomes (H: next map)"), EEvoHeatmapSource::Biomes);
	for (int32 F = 0; F < Factors.Num(); ++F)
	{
		if (Factors[F] && Factors[F]->bShowHeatmap)
		{
			Add(Factors[F]->DisplayName, Factors[F]->HeatmapLegend, EEvoHeatmapSource::Factor, F);
		}
	}
	Add(NSLOCTEXT("EvoUI", "HeatFood", "Plants"), NSLOCTEXT("EvoUI", "LegendFood", "Food: brown none  >  green plenty"), EEvoHeatmapSource::Food);
	Add(NSLOCTEXT("EvoUI", "HeatTrees", "Forests"), NSLOCTEXT("EvoUI", "LegendTrees", "Tree cover: bare  >  dark green canopy (climbers live there)"), EEvoHeatmapSource::Trees);
	Add(NSLOCTEXT("EvoUI", "HeatDensity", "Density"), NSLOCTEXT("EvoUI", "LegendDensity", "Density: dark empty  >  yellow crowded"), EEvoHeatmapSource::Density);
	Add(NSLOCTEXT("EvoUI", "HeatPredators", "Predators"), NSLOCTEXT("EvoUI", "LegendPredators", "Predators: dark none  >  red many"), EEvoHeatmapSource::Predators);
	Add(NSLOCTEXT("EvoUI", "HeatMutation", "Mutations"), NSLOCTEXT("EvoUI", "LegendMutation", "Mutation rate: dark normal  >  violet boosted by cosmic rays"), EEvoHeatmapSource::Mutation);
	// Food resources last: the maps above keep their numbers (scripts use them).
	for (int32 F = 0; F < Foods.Num(); ++F)
	{
		if (Foods[F]->bShowHeatmap && !Foods[F]->bPlanted)
		{
			Add(Foods[F]->DisplayName, Foods[F]->HeatmapLegend, EEvoHeatmapSource::FoodResource, F);
		}
	}
	Add(NSLOCTEXT("EvoUI", "Routes", "Migrations"), NSLOCTEXT("EvoUI", "PathKey", "Latest routes · blue departure to gold arrival"), EEvoHeatmapSource::Migration);
	Add(NSLOCTEXT("EvoUI", "Health", "Health"), NSLOCTEXT("EvoUI", "HealthKey", "Red · fever   Violet · parasites"), EEvoHeatmapSource::Health);
	Add(NSLOCTEXT("EvoUI", "PotentialMap", "Potentials"), NSLOCTEXT("EvoUI", "PotentialKey", "Best open layer · food or prey after crowding and costs · dark low, gold high"), EEvoHeatmapSource::Potential);
	Add(NSLOCTEXT("EvoUI", "Refuges", "Refuges"), NSLOCTEXT("EvoUI", "RefugesKey", "Where prey escape hunters: dark none  >  green trees, burrows, water, sanctuaries"), EEvoHeatmapSource::Refuges);
	Add(NSLOCTEXT("EvoUI", "Famine", "Famine"), NSLOCTEXT("EvoUI", "FamineKey", "For hunters before a release: green prey within reach  >  red famine"), EEvoHeatmapSource::Famine);
	for (int32 F = 0; F < Foods.Num(); ++F)
	{
		if (Foods[F]->bShowHeatmap && Foods[F]->bPlanted)
		{
			Add(Foods[F]->DisplayName, Foods[F]->HeatmapLegend, EEvoHeatmapSource::FoodResource, F);
		}
	}
	// Fields of the world (phase 7E), after every other map: the numbers used by the scripts do not move.
	auto AddField = [&Add](const FText& Name, const FText& Legend, EEvoFieldMap Map, int32 Channel = 0)
	{
		Add(Name, Legend, EEvoHeatmapSource::WorldField, static_cast<int32>(Map) * 16 + Channel);
	};
	AddField(NSLOCTEXT("EvoUI", "FieldDaylight", "Daylight"), NSLOCTEXT("EvoUI", "FieldDaylightKey", "Light of the sky: black night  >  white full sun (clouds dim it)"), EEvoFieldMap::Daylight);
	AddField(NSLOCTEXT("EvoUI", "FieldPhotoperiod", "Day length"), NSLOCTEXT("EvoUI", "FieldPhotoperiodKey", "Share of the day in sunlight: dark long nights  >  bright long days"), EEvoFieldMap::Photoperiod);
	AddField(NSLOCTEXT("EvoUI", "FieldWind", "Wind"), NSLOCTEXT("EvoUI", "FieldWindArrowsKey", "Wind speed: dark calm  >  bright strong; the arrows show where it blows"), EEvoFieldMap::Wind);
	AddField(NSLOCTEXT("EvoUI", "FieldWeather", "Weather"), NSLOCTEXT("EvoUI", "FieldWeatherKey", "Grey fog · blue rain · violet storm"), EEvoFieldMap::Weather);
	AddField(NSLOCTEXT("EvoUI", "FieldNoise", "Animal noise"), NSLOCTEXT("EvoUI", "FieldNoiseKey", "Steps and calls: dark silence  >  bright loud"), EEvoFieldMap::NoiseEmitted);
	AddField(NSLOCTEXT("EvoUI", "FieldAmbient", "Ambient noise"), NSLOCTEXT("EvoUI", "FieldAmbientKey", "Waves, rain and thunder that cover other sounds: dark quiet  >  bright loud"), EEvoFieldMap::NoiseAmbient);
	const TArray<FEvoScentChannel>& Scents = Config->Fields.Scent.Channels;
	for (int32 C = 0; C < FMath::Min(Scents.Num(), FEvoWorldFields::MaxScentChannels); ++C)
	{
		AddField(FText::Format(NSLOCTEXT("EvoUI", "FieldScent", "Scent · {0}"), Scents[C].DisplayName), NSLOCTEXT("EvoUI", "FieldScentKey", "Left by its sources, carried by the wind, washed by rain: dark none  >  bright strong"), EEvoFieldMap::Scent, C);
	}
	TArray<FText> Grounds;
	for (const FEvoSubstrateKind& Kind : Config->Fields.Substrate.Kinds) { Grounds.Add(Kind.DisplayName); }
	AddField(NSLOCTEXT("EvoUI", "FieldGround", "Ground"), FText::Join(FText::FromString(TEXT(" · ")), Grounds), EEvoFieldMap::Substrate);
	AddField(NSLOCTEXT("EvoUI", "FieldFelt", "Felt temperature"), NSLOCTEXT("EvoUI", "FieldFeltKey", "Temperature with wind, rain and sun: blue cold  >  red hot"), EEvoFieldMap::FeltTemperature);
	AddField(NSLOCTEXT("EvoUI", "FieldBodyHeat", "Body heat"), NSLOCTEXT("EvoUI", "FieldBodyHeatKey", "Heat given off by the animals: dark none  >  bright many warm bodies"), EEvoFieldMap::BodyHeat);
	return Layers;
}

int32 UEvoSimulationSubsystem::FindArchetype(const UEvoSpeciesArchetype* Archetype) const
{
	return Archetype ? Archetypes.IndexOfByKey(Archetype) : INDEX_NONE;
}

FEvoGenome UEvoSimulationSubsystem::MakeFounderGenome(int32 ArchetypeIndex)
{
	const UEvoSpeciesArchetype* Archetype = GetArchetype(ArchetypeIndex);
	if (!Archetype || !GenomeConfig)
	{
		return GenomeConfig ? GenomeConfig->MakeDefaultGenome() : FEvoGenome();
	}
	const float Hue = FMath::Frac(Rng.FRandRange(Archetype->HueRange.X, Archetype->HueRange.Y) + 1.f);
	return GenomeConfig->MakeGenome(Archetype->FounderGenes, Archetype->FounderLegPairs, Hue);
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

void UEvoSimulationSubsystem::DevShiftGene(int32 SpeciesId, int32 Gene, float Delta)
{
	if (!GenomeConfig || !GenomeConfig->Genes.IsValidIndex(Gene))
	{
		return;
	}
	const FEvoGeneDefinition& Def = GenomeConfig->Genes[Gene];
	for (FEvoCreature& C : Creatures)
	{
		if (!C.bAlive || C.SpeciesId != SpeciesId)
		{
			continue;
		}
		C.Genome.Genes[Gene] = FMath::Clamp(C.Genome.Genes[Gene] + Delta, Def.MinValue, Def.MaxValue);
		if (C.Genome.Latent[Gene] >= 0.f)
		{
			C.Genome.Latent[Gene] = FMath::Clamp(C.Genome.Latent[Gene] + Delta, Def.MinValue, Def.MaxValue);
		}
		C.Phenotype = ComputePhenotype(C.Genome, C.Archetype);
		C.Phenotype.Lifespan *= C.LifespanScale;
		C.Abilities = AbilitiesOf(C);
	}
}

const UEvoPathCatalog* UEvoSimulationSubsystem::GetPaths() const
{
	return Config ? Config->PathCatalog.LoadSynchronous() : nullptr;
}

bool UEvoSimulationSubsystem::DevSetGenome(int32 CreatureId, const FEvoGenome& Genome)
{
	for (FEvoCreature& C : Creatures)
	{
		if (C.Id != CreatureId || !C.bAlive) { continue; }
		C.Genome = Genome;
		GenomeConfig->Sanitize(C.Genome);
		C.Phenotype = ComputePhenotype(C.Genome, C.Archetype);
		C.Phenotype.Lifespan *= C.LifespanScale;
		C.Energy = 0.9f * C.Phenotype.MaxEnergy;
		C.Health = 1.f;
		C.Age = C.Phenotype.MaturityAge;
		C.ReproCooldown = C.Phenotype.ReproCooldown;
		C.Abilities = AbilitiesOf(C);
		FEvoMilestoneMeasure Measures[EvoMilestones::Count];
		C.Milestones = EvaluateMilestones(C.Genome, C.Phenotype, Measures);
		// A body without free limbs lets go of what it held.
		if (C.Action.IsBusy() && C.Phenotype.Body.CarryGrasp < Config->MinCarryGrasp) { DropLoad(C); }
		return true;
	}
	return false;
}

bool UEvoSimulationSubsystem::DevStartMove(int32 CreatureId, int32 Cell, uint8 Layer)
{
	for (FEvoCreature& C : Creatures)
	{
		if (C.Id != CreatureId || !C.bAlive || !Grid->IsValidCell(Cell) || Layer >= EvoLayerCount) { continue; }
		// A move under way is dropped where it stands (its layer and cell unchanged).
		C.TargetCell = INDEX_NONE;
		C.TargetLayer = C.Layer;
		C.MoveProgress = 0.f;
		C.State = EEvoCreatureState::Idle;
		StartMove(C, Cell, Layer);
		return true;
	}
	return false;
}

void UEvoSimulationSubsystem::ConsumeActionRecords(TArray<FEvoActionRecord>& OutRecords)
{
	OutRecords = MoveTemp(PendingActions);
	PendingActions.Reset();
}

void UEvoSimulationSubsystem::RecordAction(const FEvoCreature& C, EEvoCreatureAction Action, int32 OtherId)
{
	// Pure observation: copies a few fields, never touches the model or the random stream.
	FEvoActionRecord& Record = PendingActions.AddDefaulted_GetRef();
	Record.CreatureId = C.Id;
	Record.OtherId = OtherId;
	Record.Cell = C.Cell;
	Record.Layer = C.Layer;
	Record.Action = Action;
	// The call is heard at the next step (noise field, phase 7E): observation of the acts, never a draw.
	DepositCall(C, Action);
	if (PendingActions.Num() > 2048)
	{
		PendingActions.RemoveAt(0, PendingActions.Num() - 1024);
	}
}

// ------------------------------------------------------------------------------------------------
// Commands

void UEvoSimulationSubsystem::RefreshLands()
{
	bLandsDirty = false;
	LandId.Init(INDEX_NONE, Grid->Num());
	LandCells.Reset();
	int32 Next = 0;
	TArray<int32> Stack;
	for (int32 Start = 0; Start < Grid->Num(); ++Start)
	{
		if (LandId[Start] != INDEX_NONE || Altitude[Start] < 0.f)
		{
			continue;
		}
		LandId[Start] = Next;
		LandCells.Add(0);
		Stack.Reset();
		Stack.Add(Start);
		while (Stack.Num() > 0)
		{
			const int32 Cell = Stack.Pop(EAllowShrinking::No);
			++LandCells[Next];
			for (const int32 Neighbor : Grid->GetNeighbors(Cell))
			{
				if (LandId[Neighbor] == INDEX_NONE && Altitude[Neighbor] >= 0.f)
				{
					LandId[Neighbor] = Next;
					Stack.Add(Neighbor);
				}
			}
		}
		++Next;
	}
}

void UEvoSimulationSubsystem::MarkTerrainDirty(TConstArrayView<int32> Cells)
{
	// The ground below the sea level of the game follows the gesture (empty until the sea level first moves).
	for (const int32 Cell : Cells)
	{
		if (Ground.IsValidIndex(Cell)) { Ground[Cell] = Altitude[Cell] + SeaLevel; }
	}
	RefreshTerrain(Cells);
}

void UEvoSimulationSubsystem::RefreshTerrain(TConstArrayView<int32> Cells)
{
	bLandsDirty = true;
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
			TreeCover[Cell] = 0.f;
			Fruit[Cell] = 0.f;
		}
	}
	// Maps, shores and passages are right at once, even while the game is paused.
	RefreshLands();
	ClassifyBiomes();
	UpdateFactors(0.f);
	InvalidateTerrainFields();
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

void UEvoSimulationSubsystem::AddBiomass(TConstArrayView<int32> Cells, TConstArrayView<float> Weights, float CapacityFraction, float MaxFraction)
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
		Biomass[Cell] = FMath::Max(Biomass[Cell], FMath::Min(Biomass[Cell] + CapacityFraction * MaxB * Weight, MaxB * MaxFraction));
		Fertility[Cell] = FMath::Min(Fertility[Cell] + 0.08f * Weight, 1.f);
	}
}

int32 UEvoSimulationSubsystem::CreateSpecies(const FText& Name, const FEvoGenome& Founder, int32 ArchetypeIndex, int32 ParentSpeciesId)
{
	ArchetypeIndex = Archetypes.IsValidIndex(ArchetypeIndex) ? ArchetypeIndex : 0;
	const UEvoSpeciesArchetype* Archetype = GetArchetype(ArchetypeIndex);
	// Genomes from data (levels, powers) may predate some modules.
	FEvoGenome CleanFounder = Founder;
	GenomeConfig->Sanitize(CleanFounder);

	FEvoSpecies& NewSpecies = Species.AddDefaulted_GetRef();
	NewSpecies.Id = Species.Num() - 1;
	NewSpecies.KnownFoods = 0;
	NewSpecies.Name = Name.IsEmptyOrWhitespace() ? GenerateSpeciesName(ArchetypeIndex) : Name;
	NewSpecies.FounderGenome = CleanFounder;
	NewSpecies.Archetype = ArchetypeIndex;
	NewSpecies.ArchetypeId = Archetype ? Archetype->Id : NAME_None;
	NewSpecies.Diet = Archetype ? Archetype->Diet : EEvoDiet::Herbivore;
	NewSpecies.ParentSpeciesId = ParentSpeciesId;
	NewSpecies.FoundedTime = static_cast<float>(SimTime);
	NewSpecies.MeanHue = Founder.Hue;
	NewSpecies.DeathsByCause.Init(0, EvoDeath::NumCauses());
	NewSpecies.HistorySampleInterval = CurrentHistoryInterval;
	NewSpecies.AncestorFormInterval = Config->AncestorFormInterval;
	// Event detection starts from the founders: the first adaptation is measured from them.
	FMemory::Memcpy(NewSpecies.AdaptationReference.Values, CleanFounder.Genes, sizeof(NewSpecies.AdaptationReference.Values));
	NewSpecies.AdaptationReferenceTime = static_cast<float>(SimTime);
	NewSpecies.AdaptationReferenceGeneration = NewSpecies.MaxGeneration;
	NewSpecies.GenerationMilestonesReached = 0;
	ResetSelectionTally(NewSpecies);
	MarkSeenModules(NewSpecies, CleanFounder);

	const int32 Id = NewSpecies.Id;
	if (Species.IsValidIndex(ParentSpeciesId) && ParentSpeciesId != Id)
	{
		// Born by speciation: same lineage, one level deeper, continues the generation count.
		FEvoSpecies& Parent = Species[ParentSpeciesId];
		FEvoSpecies& Daughter = Species[Id];
		Daughter.LineageId = Parent.LineageId != INDEX_NONE ? Parent.LineageId : Parent.Id;
		Daughter.LineageDepth = Parent.LineageDepth + 1;
		Daughter.KnownFoods = Parent.KnownFoods;
		Daughter.FoundedGeneration = Parent.MaxGeneration;
		Daughter.MaxGeneration = Parent.MaxGeneration;
		// It lives where its parent lived, and inherits the generation count: no milestones already passed.
		Daughter.ColonizedBiomes = Parent.ColonizedBiomes;
		while (Config->GenerationMilestones.IsValidIndex(Daughter.GenerationMilestonesReached) && Daughter.MaxGeneration >= Config->GenerationMilestones[Daughter.GenerationMilestonesReached])
		{
			++Daughter.GenerationMilestonesReached;
		}
		for (int32 Module = 0; Module < Daughter.SeenModuleLevels.Num() && Module < Parent.SeenModuleLevels.Num(); ++Module)
		{
			Daughter.SeenModuleLevels[Module] |= Parent.SeenModuleLevels[Module];
		}
		AddLineageEvent(Daughter, EEvoLineageEventType::SplitFrom, ParentSpeciesId);
		AddLineageEvent(Parent, EEvoLineageEventType::DaughterSpecies, Id);
	}
	else
	{
		Species[Id].LineageId = Id;
		Species[Id].FoundedGeneration = 1;
		AddLineageEvent(Species[Id], EEvoLineageEventType::Introduced);
	}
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

	FEvoGenome Founder = Genome;
	GenomeConfig->Sanitize(Founder);
	const bool bFirstFounders = Species[SpeciesId].TypeSpecimen.CreatureId == INDEX_NONE;
	int32 Spawned = 0;
	for (int32 Index = 0; Index < Count && Creatures.Num() < Config->MaxCreatures; ++Index)
	{
		const int32 Cell = Cells[Rng.RandRange(0, Cells.Num() - 1)];
		const FEvoGenome Variant = GenomeConfig->Mutate(Founder, Rng, 0.5f, GeneLocks, ModuleLocks, BodyLocks);
		const int32 NewIndex = AddCreature(SpeciesId, Variant, Cell, 1, Rng.FRandRange(0.6f, 0.9f));
		FEvoCreature& C = Creatures[NewIndex];
		C.Age = C.Phenotype.MaturityAge * Rng.FRandRange(0.6f, 1.05f);
		C.ReproCooldown = Rng.FRandRange(0.f, C.Phenotype.ReproCooldown);
		RememberBirth(C);
		FEvoSpecies& S = Species[SpeciesId];
		MarkSeenModules(S, C.Genome);
		if (S.TypeSpecimen.CreatureId == INDEX_NONE)
		{
			S.TypeSpecimen = MakeSpecimen(C);
		}
		S.ColonizedBiomes |= Biome.IsValidIndex(Cell) ? 1 << Biome[Cell] : 0;
		++Spawned;
	}
	if (bFirstFounders && Spawned > 0 && !Species.IsValidIndex(Species[SpeciesId].ParentSpeciesId))
	{
		RecordIntroductionEvent(Species[SpeciesId], CenterCell, Spawned);
	}
	return Spawned;
}

void UEvoSimulationSubsystem::AddFertility(TConstArrayView<int32> Cells, TConstArrayView<float> Weights, float Delta)
{
	for (int32 Index = 0; Index < Cells.Num(); ++Index)
	{
		const float Weight = Weights.IsValidIndex(Index) ? Weights[Index] : 1.f;
		Fertility[Cells[Index]] = FMath::Clamp(Fertility[Cells[Index]] + Delta * Weight, 0.f, 1.f);
	}
}

void UEvoSimulationSubsystem::GrowTrees(TConstArrayView<int32> Cells, TConstArrayView<float> Weights, float Amount, float MaxCover)
{
	++ExperimentVersion;
	for (int32 Index = 0; Index < Cells.Num(); ++Index)
	{
		const int32 Cell = Cells[Index];
		if (TreeCover.IsValidIndex(Cell) && Altitude[Cell] >= 0.f)
		{
			const float Weight = Weights.IsValidIndex(Index) ? Weights[Index] : 1.f;
			TreeCover[Cell] = FMath::Max(TreeCover[Cell], FMath::Clamp(TreeCover[Cell] + Amount * Weight, 0.f, MaxCover));
		}
	}
	ClassifyBiomes();
}

int32 UEvoSimulationSubsystem::AddExperimentZone(const FEvoExperimentZone& Zone)
{
	FEvoExperimentZone& Added = Zones.Add_GetRef(Zone);
	Added.Id = NextZoneId++;
	Added.Remaining = Added.Duration;
	Added.StartTime = GetSimTime();
	RebuildZoneLayers();
	return Added.Id;
}

void UEvoSimulationSubsystem::AddBlessing(const FEvoBlessing& Blessing)
{
	Blessings.RemoveAll([&Blessing](const FEvoBlessing& B) { return B.LineageId == Blessing.LineageId && B.Gene == Blessing.Gene; });
	FEvoBlessing& Added = Blessings.Add_GetRef(Blessing);
	Added.Remaining = Added.Duration;
	++BlessingsGranted;
}

const FEvoExperimentZone* UEvoSimulationSubsystem::FindZoneAt(int32 Cell) const
{
	const int32 Id = ZoneOfCell.IsValidIndex(Cell) ? ZoneOfCell[Cell] : INDEX_NONE;
	return Id == INDEX_NONE ? nullptr : Zones.FindByPredicate([Id](const FEvoExperimentZone& Z) { return Z.Id == Id; });
}

FEvoExperimentZone UEvoSimulationSubsystem::GetLocalEffects(int32 Cell) const
{
	FEvoExperimentZone Local;
	if (ZoneOfCell.IsValidIndex(Cell))
	{
		Local.TemperatureOffset = ZoneTemperature[Cell];
		Local.HumidityOffset = ZoneHumidity[Cell];
		Local.FoodGrowth = ZoneFood[Cell];
		Local.HuntingFactor = ZoneHunting[Cell];
		Local.Competition = ZoneCompetition[Cell];
		Local.bDarkness = ZoneDark[Cell] != 0;
		Local.NoiseEmission = GetZoneNoise(Cell);
		Local.HeatEmission = GetZoneHeat(Cell);
	}
	return Local;
}

float UEvoSimulationSubsystem::GetBlessingFactor(const FEvoCreature& C) const
{
	float Factor = 1.f;
	if (Blessings.IsEmpty() || !Species.IsValidIndex(C.SpeciesId) || !GenomeConfig)
	{
		return Factor;
	}
	const FEvoSpecies& S = Species[C.SpeciesId];
	for (const FEvoBlessing& B : Blessings)
	{
		const int32 Gene = B.LineageId == S.LineageId ? GenomeConfig->FindGene(B.Gene) : INDEX_NONE;
		if (Gene == INDEX_NONE)
		{
			continue;
		}
		// How far on the favoured side of the species mean, in standard deviations: those reproduce earlier.
		const float Z = (C.Genome.Genes[Gene] - S.GeneMean.Values[Gene]) / FMath::Max(S.GeneStdDev.Values[Gene], 0.05f) * B.Direction;
		Factor *= FMath::Clamp(1.f - B.Strength * 0.2f * FMath::Clamp(Z, -2.f, 2.f), 0.6f, 1.4f);
	}
	return FMath::Clamp(Factor, 0.6f, 1.4f);
}

void UEvoSimulationSubsystem::RebuildZoneLayers()
{
	++ExperimentVersion;
	const int32 N = Grid->Num();
	ZoneTemperature.Init(0.f, N);
	ZoneHumidity.Init(0.f, N);
	ZoneFood.Init(1.f, N);
	ZoneHunting.Init(1.f, N);
	ZoneCompetition.Init(1.f, N);
	ZoneDark.Init(0, N);
	ZoneOfCell.Init(INDEX_NONE, N);
	// Emissions of the fields (phase 7E-3): only allocated while a zone emits, so a game without them reads nothing new.
	const bool bNoise = Zones.ContainsByPredicate([](const FEvoExperimentZone& Z) { return Z.NoiseEmission != 0.f; });
	const bool bHeat = Zones.ContainsByPredicate([](const FEvoExperimentZone& Z) { return Z.HeatEmission != 0.f; });
	if (bNoise) { ZoneNoise.Init(0.f, N); } else { ZoneNoise.Reset(); }
	const bool bHadHeat = !ZoneHeat.IsEmpty();
	if (bHeat) { ZoneHeat.Init(0.f, N); } else { ZoneHeat.Reset(); }
	ZoneScents.Reset();
	TArray<int32> Cells;
	TArray<float> Weights;
	for (FEvoExperimentZone& Zone : Zones)
	{
		Zone.Cells.Reset();
		if (!Grid->IsValidCell(Zone.CenterCell))
		{
			continue;
		}
		Grid->GatherCellsInRadius(Zone.CenterCell, Zone.GetCurrentRadius(), Cells, Weights);
		int32 ScentChannel = INDEX_NONE;
		if (Zone.ScentEmission > 0.f && Config)
		{
			ScentChannel = Config->Fields.Scent.Channels.IndexOfByPredicate([&Zone](const FEvoScentChannel& C) { return C.Id == Zone.ScentChannel; });
			if (ScentChannel >= WorldFields.ScentSources.Num()) { ScentChannel = INDEX_NONE; }
		}
		for (int32 K = 0; K < Cells.Num(); ++K)
		{
			const int32 Cell = Cells[K];
			const float W = Weights.IsValidIndex(K) ? Weights[K] : 1.f;
			Zone.Cells.Add(Cell);
			ZoneTemperature[Cell] += Zone.TemperatureOffset * W;
			ZoneHumidity[Cell] += Zone.HumidityOffset * W;
			ZoneFood[Cell] = FMath::Min(8.f, ZoneFood[Cell] * FMath::Lerp(1.f, Zone.FoodGrowth, W));
			ZoneHunting[Cell] = Zone.HuntingFactor == 0.f ? 0.f : FMath::Min(8.f, ZoneHunting[Cell] * FMath::Lerp(1.f, Zone.HuntingFactor, W));
			ZoneCompetition[Cell] = FMath::Min(8.f, ZoneCompetition[Cell] * FMath::Lerp(1.f, Zone.Competition, W));
			ZoneDark[Cell] |= Zone.bDarkness ? 1 : 0;
			ZoneOfCell[Cell] = Zone.Id;
			if (bNoise) { ZoneNoise[Cell] += Zone.NoiseEmission * W; }
			if (bHeat) { ZoneHeat[Cell] += Zone.HeatEmission * W; }
			if (ScentChannel != INDEX_NONE && W > 0.f) { ZoneScents.Add({ Cell, ScentChannel, Zone.ScentEmission * W }); }
		}
	}
	// The ambient noise is derived from the wind, the weather and these emissions: drawn again now (nothing advances).
	if (WorldFields.IsReady() && WorldFields.NoiseAmbient.Num() == N && NextToWater.Num() == N) { ComputeAmbientNoise(); }
	// So is the felt temperature: a source of heat is felt at the next decision, and read on the map even while time is stopped.
	if ((bHeat || bHadHeat) && WorldFields.IsReady() && WorldFields.FeltTemperature.Num() == N) { ComputeFeltTemperature(); }
}

void UEvoSimulationSubsystem::UpdateExperiments(float Dt)
{
	if (Zones.IsEmpty() && Blessings.IsEmpty())
	{
		return;
	}
	bool bChanged = false;
	for (int32 Index = Zones.Num() - 1; Index >= 0; --Index)
	{
		FEvoExperimentZone& Zone = Zones[Index];
		const float Radius = Zone.GetCurrentRadius();
		Zone.Remaining -= Dt;
		if (Zone.FrontStart > 0.f && (Zone.Remaining <= 0.f || Zone.GetCurrentRadius() != Radius))
		{
			// The ice gives back the ground it leaves, richer than it found it.
			TArray<int32> Still;
			TArray<float> Weights;
			if (Zone.Remaining > 0.f) { Grid->GatherCellsInRadius(Zone.CenterCell, Zone.GetCurrentRadius(), Still, Weights); }
			const TSet<int32> Covered(Still);
			for (const int32 Cell : Zone.Cells)
			{
				if (!Covered.Contains(Cell)) { Fertility[Cell] = FMath::Min(1.f, Fertility[Cell] + Zone.Moraine); }
			}
			bChanged = true;
		}
		if (Zone.Remaining <= 0.f)
		{
			FEvoEvent Event;
			Event.Type = EEvoEventType::Custom;
			Event.Category = EEvoEventCategory::Ecological;
			Event.Importance = EEvoEventImportance::Minor;
			Event.Context = MakeEventContext(INDEX_NONE, Zone.CenterCell);
			Event.Text = FText::Format(NSLOCTEXT("EvoExperiments", "ZoneEnded", "The zone \"{0}\" ends after {1} s: its conditions return to normal."), Zone.Label, FText::AsNumber(FMath::RoundToInt(Zone.Duration)));
			AddEvent(Event);
			Zones.RemoveAt(Index);
			bChanged = true;
		}
	}
	for (int32 Index = Blessings.Num() - 1; Index >= 0; --Index)
	{
		Blessings[Index].Remaining -= Dt;
		if (Blessings[Index].Remaining <= 0.f)
		{
			Blessings.RemoveAt(Index);
		}
	}
	if (bChanged)
	{
		RebuildZoneLayers();
	}
}

void UEvoSimulationSubsystem::BurnPlants(TConstArrayView<int32> Cells, TConstArrayView<float> Weights, float Fraction)
{
	for (int32 Index = 0; Index < Cells.Num(); ++Index)
	{
		const float Weight = Weights.IsValidIndex(Index) ? Weights[Index] : 1.f;
		const float Kept = FMath::Clamp(1.f - Fraction * Weight, 0.f, 1.f);
		Biomass[Cells[Index]] *= Kept;
		// Fire takes the trees and their fruit too.
		TreeCover[Cells[Index]] *= Kept;
		Fruit[Cells[Index]] *= Kept;
	}
}

void UEvoSimulationSubsystem::AddFactorOffset(int32 FactorIndex, TConstArrayView<int32> Cells, TConstArrayView<float> Weights, float Delta)
{
	if (!FactorOffsets.IsValidIndex(FactorIndex))
	{
		return;
	}
	TArray<float>& Offsets = FactorOffsets[FactorIndex];
	TArray<float>& Values = FactorValues[FactorIndex];
	for (int32 Index = 0; Index < Cells.Num(); ++Index)
	{
		const float Weight = Weights.IsValidIndex(Index) ? Weights[Index] : 1.f;
		Offsets[Cells[Index]] += Delta * Weight;
		Values[Cells[Index]] += Delta * Weight;
	}
}

void UEvoSimulationSubsystem::AddMutationBoost(TConstArrayView<int32> Cells, TConstArrayView<float> Weights, float Boost)
{
	for (int32 Index = 0; Index < Cells.Num(); ++Index)
	{
		const float Weight = Weights.IsValidIndex(Index) ? Weights[Index] : 1.f;
		MutationBoost[Cells[Index]] = FMath::Clamp(MutationBoost[Cells[Index]] + Boost * Weight, 0.f, 8.f);
	}
}

int32 UEvoSimulationSubsystem::ApplyEpidemic(TConstArrayView<int32> Cells, TConstArrayView<float> Weights, float Severity)
{
	TMap<int32, float> CellWeight;
	for (int32 Index = 0; Index < Cells.Num(); ++Index)
	{
		CellWeight.Add(Cells[Index], Weights.IsValidIndex(Index) ? Weights[Index] : 1.f);
	}

	// Genetically uniform species are more vulnerable: one disease fits them all.
	TArray<float> Vulnerability;
	Vulnerability.Init(1.f, Species.Num());
	for (const FEvoSpecies& S : Species)
	{
		float Spread = 0.f;
		const int32 NumGenes = GenomeConfig ? GenomeConfig->NumGenes() : 0;
		for (int32 G = 0; G < NumGenes; ++G)
		{
			Spread += S.GeneStdDev.Values[G];
		}
		const float Diversity = NumGenes > 0 ? FMath::Clamp(Spread / NumGenes * 6.f, 0.f, 1.f) : 0.5f;
		Vulnerability[S.Id] = 1.f - 0.6f * Diversity;
	}

	int32 Victims = 0;
	for (FEvoCreature& C : Creatures)
	{
		const float* Weight = C.bAlive ? CellWeight.Find(C.Cell) : nullptr;
		if (!Weight)
		{
			continue;
		}
		// Crowded cells spread the disease.
		const float Crowding = FMath::Clamp(float(CreatureCount[C.Cell]) / FMath::Max(1, GetTuning(C.Archetype).MaxCreaturesPerCell), 0.25f, 1.f);
		const float Chance = Severity * *Weight * Crowding * (Vulnerability.IsValidIndex(C.SpeciesId) ? Vulnerability[C.SpeciesId] : 1.f);
		if (Rng.FRand() < Chance)
		{
			Infect(C, false);
			C.Health -= Severity * (1.f - C.Phenotype.Resistance);
			if (C.Health > 0.f) { continue; }
			KillCreature(C, EEvoDeathCause::Disease);
			++Victims;
		}
	}
	return Victims;
}

int32 UEvoSimulationSubsystem::KillCreaturesInArea(TConstArrayView<int32> Cells, TConstArrayView<float> Weights, float Fraction, EEvoDeathCause Cause, bool bOnlyPredators)
{
	TMap<int32, float> CellWeight;
	for (int32 Index = 0; Index < Cells.Num(); ++Index)
	{
		CellWeight.Add(Cells[Index], Weights.IsValidIndex(Index) ? Weights[Index] : 1.f);
	}
	int32 Victims = 0;
	for (FEvoCreature& C : Creatures)
	{
		const float* Weight = C.bAlive ? CellWeight.Find(C.Cell) : nullptr;
		if (Weight && (!bOnlyPredators || C.Diet != EEvoDiet::Herbivore) && Rng.FRand() < Fraction * *Weight)
		{
			KillCreature(C, Cause);
			++Victims;
		}
	}
	return Victims;
}

void UEvoSimulationSubsystem::FeedCreaturesInArea(TConstArrayView<int32> Cells, TConstArrayView<float> Weights, float EnergyFraction)
{
	TMap<int32, float> CellWeight;
	for (int32 Index = 0; Index < Cells.Num(); ++Index)
	{
		CellWeight.Add(Cells[Index], Weights.IsValidIndex(Index) ? Weights[Index] : 1.f);
	}
	for (FEvoCreature& C : Creatures)
	{
		if (const float* Weight = C.bAlive ? CellWeight.Find(C.Cell) : nullptr)
		{
			C.Energy = FMath::Min(C.Phenotype.MaxEnergy, C.Energy + C.Phenotype.MaxEnergy * EnergyFraction * *Weight);
		}
	}
}

void UEvoSimulationSubsystem::SetClimateDrift(float DegreesPerMinute, float MaxDrift)
{
	ClimateDriftRate = DegreesPerMinute;
	ClimateDriftMax = FMath::Max(0.f, MaxDrift);
}

void UEvoSimulationSubsystem::ComputeImpact(int32 CenterCell, float RadiusCells, float CraterDepth, TArray<int32>& OutCells, TArray<float>& OutAltitudes, TArray<float>& OutReach) const
{
	OutCells.Reset();
	OutAltitudes.Reset();
	OutReach.Reset();
	if (!Grid.IsValid() || !Grid->IsValidCell(CenterCell)) { return; }
	TArray<float> Weights;
	Grid->GatherCellsInRadius(CenterCell, RadiusCells * ImpactSpread, OutCells, Weights);
	const FVector3f Center = Grid->GetCellCenter(CenterCell);
	const float CraterAngle = RadiusCells * Grid->GetMeanCellAngle();
	for (const int32 Cell : OutCells)
	{
		const float Angle = FMath::Acos(FMath::Clamp(Center | Grid->GetCellCenter(Cell), -1.f, 1.f));
		const float T = Angle / FMath::Max(CraterAngle, KINDA_SMALL_NUMBER);
		// Bowl inside, raised rim around it.
		const float Delta = T < 1.f ? -CraterDepth * (1.f - T * T) : CraterDepth * 0.35f * FMath::Max(0.f, 1.f - FMath::Abs(T - 1.2f) / 0.4f);
		OutAltitudes.Add(FMath::Clamp(Altitude[Cell] + Delta, -1.f, 1.f));
		OutReach.Add(T);
	}
}

int32 UEvoSimulationSubsystem::ApplyImpact(int32 CenterCell, float RadiusCells, float CraterDepth)
{
	TArray<int32> Cells;
	TArray<float> Heights, Reach;
	ComputeImpact(CenterCell, RadiusCells, CraterDepth, Cells, Heights, Reach);
	if (Cells.IsEmpty()) { return 0; }
	TSet<int32> DeadlyCells;

	for (int32 Index = 0; Index < Cells.Num(); ++Index)
	{
		const int32 Cell = Cells[Index];
		const float T = Reach[Index];
		if (T < 1.f) { DeadlyCells.Add(Cell); }
		Altitude[Cell] = Heights[Index];

		const float Heat = FMath::Max(0.f, 1.f - T / ImpactSpread);
		const float Kept = FMath::Clamp(T - 0.6f, 0.f, 1.f);
		Biomass[Cell] *= Kept;
		TreeCover[Cell] *= Kept;
		Fruit[Cell] *= Kept;
		TransientTemperature[Cell] = FMath::Clamp(TransientTemperature[Cell] + ImpactHeat * Heat, -45.f, 45.f);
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
	return Altitude.IsValidIndex(Cell) && Altitude[Cell] >= 0.f && Altitude[Cell] < RawConfig->RidgeAltitude;
}

int32 UEvoSimulationSubsystem::FindSpawnCell(bool bPreferCoast)
{
	int32 BestCell = 0;
	float BestScore = -MAX_flt;
	auto Judge = [&](int32 Cell)
	{
		if (!IsWalkable(Cell))
		{
			return;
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
