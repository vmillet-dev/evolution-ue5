// Evolution — world subsystem owning the simulation state (grid layers, creatures, species, time).

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Core/EvoTypes.h"
#include "Simulation/EvoSimulationTypes.h"
#include "EvoSimulationSubsystem.generated.h"

struct FEvoHexGrid;
struct FEvoSpeciesSpawn;
struct FEvoCreatureTuning;
class UEvoLevelDefinition;
class UEvoSimulationConfig;
class UEvoGenomeConfig;
class UEvoBiomeSet;
class UEvoEnvironmentFactor;
class UEvoFoodResource;
class UEvoSpeciesArchetype;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FEvoSimulationEvent);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FEvoSpeciesEvent, int32, SpeciesId);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FEvoTimeSpeedEvent, EEvoTimeSpeed, NewSpeed);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FEvoRecordedEvent, const FEvoEvent&, Event);

/** Why the speciation checks of a game did not split a species (dev diagnostics: transient, observation only). */
struct FEvoSpeciationDiagnostics
{
	/** Species large enough to be examined. */
	int32 Checks = 0;
	/** The two genetic clusters were too close or one was too small. */
	int32 Close = 0;
	/** Far enough apart, but no morphological, climatic or canopy difference. */
	int32 NoCriterion = 0;
	/** A living individual has one parent in each group. */
	int32 ParentBridge = 0;
	/** A compatible pair of the two groups shares a layer in the same or neighbouring cells (ground, canopy). */
	int32 GroundBridge = 0;
	int32 CanopyBridge = 0;
	/** Realized hybrids above MaxHybridShare, or too few families to judge (when MaxHybridShare is used). */
	int32 HybridVeto = 0;
	/** Isolated, but neither climate, canopy nor temperament separates the groups. */
	int32 NoKind = 0;
	int32 Splits = 0;
	/** Clusters far enough apart: canopy gap (share in the canopy now) and climber gap (share able to climb). */
	double CanopyGapSum = 0.0, ClimberGapSum = 0.0;
	float MaxCanopyGap = 0.f, MaxClimberGap = 0.f;
	/** Clusters far enough apart whose canopy gap reaches the config's CanopyGap, and what stopped them. */
	int32 Niche = 0, NicheClimatic = 0, NicheBridged = 0;
	/** Niches found by a layer other than the canopy, and by the local diet. */
	int32 LayerNiche = 0, DietNiche = 0;
	/** Clusters far enough apart whose climber gap reaches CanopyGap: the trees would separate them if climbers stayed up. */
	int32 ClimberNiche = 0;
	/** On connected terrain: realized gene flow between the clusters (hybrid share among members with both parents alive). */
	double HybridShareSum = 0.0, RandomHybridShareSum = 0.0, ClimberHybridShareSum = 0.0;
	int32 HybridSamples = 0, ClimberHybridSamples = 0;
	int32 Clustered() const { return Checks - Close; }
};

/**
 * What each habitat layer and each biome gives and costs, for the bench (vision: measure access, consumption and
 * offspring before changing global yields). Observation only: reset with each world, never read by the model.
 */
struct FEvoHabitatMeasures
{
	/** Creature-seconds lived, energy burnt (basal, environment, movement), time spent eating and energy eaten per layer. */
	double LayerSeconds[EvoLayerCount] = {};
	double LayerBurn[EvoLayerCount] = {};
	double LayerMealSeconds[EvoLayerCount] = {};
	double LayerMealEnergy[EvoLayerCount] = {};
	/** Creature-seconds, energy eaten and births per biome. */
	double BiomeSeconds[EvoBiomeCount] = {};
	double BiomeEnergy[EvoBiomeCount] = {};
	int32 BiomeBirths[EvoBiomeCount] = {};

	void Add(const FEvoHabitatMeasures& Other)
	{
		for (int32 L = 0; L < EvoLayerCount; ++L)
		{
			LayerSeconds[L] += Other.LayerSeconds[L]; LayerBurn[L] += Other.LayerBurn[L];
			LayerMealSeconds[L] += Other.LayerMealSeconds[L]; LayerMealEnergy[L] += Other.LayerMealEnergy[L];
		}
		for (int32 B = 0; B < EvoBiomeCount; ++B)
		{
			BiomeSeconds[B] += Other.BiomeSeconds[B]; BiomeEnergy[B] += Other.BiomeEnergy[B]; BiomeBirths[B] += Other.BiomeBirths[B];
		}
	}
};

/**
 * The simulation lives here, independent from rendering: the planet actor, the UI and the save
 * system only read its state. Fixed time step, recorded seed: the same seed replays the same game.
 *
 * Player orders never reach it directly: they go through the Powers subsystem, which calls the
 * command functions below, and the simulation decides the outcome.
 */
UCLASS()
class EVOLUTION_API UEvoSimulationSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	UEvoSimulationSubsystem();

	/** Convenience accessor (null outside game worlds). */
	static UEvoSimulationSubsystem* Get(const UObject* WorldContextObject);

	// USubsystem / FTickableGameObject
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	// ---------------------------------------------------------------- Lifecycle

	/** Generates the level's planet and initial life, then starts the clock. */
	UFUNCTION(BlueprintCallable, Category = "Evolution|Simulation")
	void StartNewGame(UEvoLevelDefinition* InLevel, int32 SeedOverride = 0);

	/** Restores a saved state (the level gives configs, powers and objectives). */
	bool RestoreSnapshot(UEvoLevelDefinition* InLevel, const FEvoSimulationSnapshot& Snapshot);

	void CaptureSnapshot(FEvoSimulationSnapshot& OutSnapshot) const;

	/** Test bench: advances the simulation by Seconds without rendering (blocks the game thread). */
	void RunHeadless(float Seconds);

	/** Hash of the simulated state (time, random stream, layers, creatures, species): equal seeds must give equal values. */
	uint32 ComputeStateChecksum() const;

	/** Moves every genome of a snapshot (creatures, species records and statistics) to another gene / module layout. */
	static void RemapSnapshot(FEvoSimulationSnapshot& Snapshot, const struct FEvoGenomeRemap& Remap);

	UFUNCTION(BlueprintPure, Category = "Evolution|Simulation")
	bool IsRunning() const { return bRunning; }

	UFUNCTION(BlueprintPure, Category = "Evolution|Simulation")
	UEvoLevelDefinition* GetLevel() const { return Level; }

	UFUNCTION(BlueprintPure, Category = "Evolution|Simulation")
	int32 GetSeed() const { return Seed; }

	// ---------------------------------------------------------------- Time

	UFUNCTION(BlueprintCallable, Category = "Evolution|Time")
	void SetTimeSpeed(EEvoTimeSpeed NewSpeed);
	void PresentSplit(bool bPauseAfter);
	const FEvoSpeciationDiagnostics& GetSpeciationDiagnostics() const { return SpeciationDiagnostics; }

	UFUNCTION(BlueprintPure, Category = "Evolution|Time")
	EEvoTimeSpeed GetTimeSpeed() const { return TimeSpeed; }

	UFUNCTION(BlueprintCallable, Category = "Evolution|Time")
	void TogglePause();

	UFUNCTION(BlueprintCallable, Category = "Evolution|Time")
	void IncreaseSpeed();

	UFUNCTION(BlueprintCallable, Category = "Evolution|Time")
	void DecreaseSpeed();

	UFUNCTION(BlueprintPure, Category = "Evolution|Time")
	bool IsPaused() const { return TimeSpeed == EEvoTimeSpeed::Paused; }

	/** Simulated seconds since the start of the game. */
	UFUNCTION(BlueprintPure, Category = "Evolution|Time")
	float GetSimTime() const { return static_cast<float>(SimTime); }

	/** Current multiplier (0 when paused). */
	UFUNCTION(BlueprintPure, Category = "Evolution|Time")
	float GetTimeScale() const;

	int64 GetStepCount() const { return StepCount; }

	/** Tests: pauses the running game exactly once the step counter reaches Step (0 = never). Changes no state of the model. */
	void PauseAtStep(int64 Step) { PauseStep = Step; }

	/** Experiments (dev tools only): shift a gene in every living member of a species (both alleles), phenotypes recomputed. */
	void DevShiftGene(int32 SpeciesId, int32 Gene, float Delta);

	/** Experiments (dev tools only): restart the random stream from the seed and a salt, for replicates of an experiment. */
	void DevReseed(int32 Salt) { Rng.Initialize(Seed * 7919 + Salt * 104729 + 17); }
	float GetStepDuration() const;

	/** Fraction of a step accumulated but not yet simulated (smooth rendering between steps). */
	float GetInterpolationAlpha() const;

	// ---------------------------------------------------------------- Queries

	bool HasWorld() const { return Grid.IsValid(); }
	const FEvoHexGrid& GetGrid() const { return *Grid; }

	UFUNCTION(BlueprintPure, Category = "Evolution|Planet")
	int32 GetNumCells() const;

	UFUNCTION(BlueprintPure, Category = "Evolution|Planet")
	FEvoCellInfo GetCellInfo(int32 Cell) const;

	UFUNCTION(BlueprintPure, Category = "Evolution|Planet")
	float GetTargetTemperature(int32 Cell) const;

	UFUNCTION(BlueprintPure, Category = "Evolution|Life")
	int32 GetTotalPopulation() const { return Creatures.Num(); }

	/** Living individuals of one diet. */
	UFUNCTION(BlueprintPure, Category = "Evolution|Life")
	int32 GetPopulationByDiet(EEvoDiet Diet) const;

	UFUNCTION(BlueprintPure, Category = "Evolution|Life")
	int32 GetSpeciesPopulation(int32 SpeciesId) const;

	/** Species with at least MinPopulation individuals. */
	UFUNCTION(BlueprintPure, Category = "Evolution|Life")
	int32 GetLivingSpeciesCount(int32 MinPopulation = 1) const;

	UFUNCTION(BlueprintPure, Category = "Evolution|Life")
	TArray<int32> GetSpeciesIds(bool bIncludeExtinct) const;

	UFUNCTION(BlueprintPure, Category = "Evolution|Life")
	bool GetSpecies(int32 SpeciesId, FEvoSpecies& OutSpecies) const;

	UFUNCTION(BlueprintCallable, Category = "Evolution|Life")
	void RenameSpecies(int32 SpeciesId, const FText& NewName);

	/** The species, then its parent species, up to the root of its lineage. */
	UFUNCTION(BlueprintPure, Category = "Evolution|Lineage")
	TArray<int32> GetSpeciesAncestry(int32 SpeciesId) const;

	/** Species that split directly from this one (oldest first). */
	UFUNCTION(BlueprintPure, Category = "Evolution|Lineage")
	TArray<int32> GetDaughterSpecies(int32 SpeciesId) const;

	UFUNCTION(BlueprintPure, Category = "Evolution|Life")
	bool GetCreatureView(int32 CreatureId, FEvoCreatureView& OutView) const;

	/** Best species count of individuals able to live at Temperature. */
	UFUNCTION(BlueprintPure, Category = "Evolution|Life")
	int32 CountTolerantIndividuals(float Temperature, bool bCold, int32& OutSpeciesId) const;

	/** Same for any environment factor: individuals whose comfort range reaches Value. */
	UFUNCTION(BlueprintPure, Category = "Evolution|Life")
	int32 CountFactorTolerantIndividuals(FName FactorId, float Value, bool bLowSide, int32& OutSpeciesId) const;

	/** Display name of a death cause index (fixed causes, then two per environment factor). */
	UFUNCTION(BlueprintPure, Category = "Evolution|Life")
	FText GetDeathCauseName(int32 CauseIndex) const;

	/** Performance of a creature's phenotype in any cell (food, energy balance, damage, stress per factor). */
	UFUNCTION(BlueprintPure, Category = "Evolution|Life")
	FEvoHabitatPerformance EvaluateCreaturePerformance(int32 CreatureId, int32 Cell) const;

	/** Same for any phenotype of an archetype (species average, ancestor forms...). */
	FEvoHabitatPerformance EvaluatePerformance(const FEvoPhenotype& Phenotype, int32 ArchetypeIndex, int32 Cell) const;

	/** Phenotype a genome produces for an archetype. */
	FEvoPhenotype ComputePhenotype(const FEvoGenome& Genome, int32 ArchetypeIndex) const;

	/** Nearest creature to a cell within MaxRings (INDEX_NONE if none). */
	UFUNCTION(BlueprintPure, Category = "Evolution|Life")
	int32 FindCreatureNearCell(int32 Cell, int32 MaxRings = 1) const;

	const FEvoSpecies* FindSpecies(int32 SpeciesId) const;
	const FEvoCreature* FindCreature(int32 CreatureId) const;
	const TArray<FEvoCreature>& GetCreatures() const { return Creatures; }
	const TArray<FEvoSpecies>& GetAllSpecies() const { return Species; }

	/** Hands the renderer the deaths since the last call. */
	void ConsumeDeathRecords(TArray<FEvoDeathRecord>& OutRecords);

	/** Hands the renderer what animals did since the last call (births, hunts, shares, watches, escapes...). */
	void ConsumeActionRecords(TArray<FEvoActionRecord>& OutRecords);

	/** Access, meals, costs and births per layer and biome since the world was created or loaded (bench, evo.Habitats). */
	const FEvoHabitatMeasures& GetHabitatMeasures() const { return HabitatMeasures; }

	// Raw layers for rendering (indexed by cell).
	const TArray<float>& GetAltitudes() const { return Altitude; }
	const TArray<float>& GetTemperatures() const { return Temperature; }
	const TArray<float>& GetHumidities() const { return Humidity; }
	const TArray<float>& GetBiomass() const { return Biomass; }
	const TArray<float>& GetBiomassCapacity() const { return BiomassCapacity; }
	const TArray<uint8>& GetBiomes() const { return Biome; }
	const TArray<uint16>& GetCreatureCounts() const { return CreatureCount; }
	const TArray<uint16>& GetPredatorCounts() const { return PredatorCount; }
	const TArray<float>& GetFertility() const { return Fertility; }
	const TArray<float>& GetMutationBoost() const { return MutationBoost; }
	/** Heat of fires and eruptions that fades by itself (deg C added to the cell). */
	const TArray<float>& GetTransientTemperatures() const { return TransientTemperature; }
	/** Simulated time of the last seed carried into each cell by an animal (very negative: never). Observation only. */
	const TArray<float>& GetSeedingTimes() const { return SeedingTime; }
	/** Land mass of a cell (connected land cells), INDEX_NONE at sea. */
	int32 GetLandId(int32 Cell) const { return LandId.IsValidIndex(Cell) ? LandId[Cell] : INDEX_NONE; }
	/** Tree cover (0..1) and fruit (biomass units) per cell; creatures living in the canopy per cell. */
	const TArray<float>& GetTreeCover() const { return TreeCover; }
	const TArray<float>& GetFruit() const { return Fruit; }
	const TArray<uint16>& GetCanopyCounts() const { return LayerCount[1]; }
	float GetSunAngle() const;
	/** True where the sun is below the horizon (local night of the cell). */
	bool IsCellNight(int32 Cell) const { return IsNight(Cell); }
	/** True if the habitat layer exists in the cell (trees for the canopy, water for swimmers, fertile soil for burrows...). */
	int32 GetLayerCount(int32 Cell, uint8 Layer) const;
	bool IsCellLayerOpen(int32 Cell, uint8 Layer) const { return IsLayerOpen(Cell, Layer); }
	TArray<float> GetEcologyMap(EEvoHeatmapSource Source) const;
	const struct FEvoHabitat* Habitat(uint8 Layer) const;
	bool CanOccupy(const FEvoCreature& C, int32 Cell, uint8 Layer) const;
	int32 AbilitiesOf(const FEvoCreature& C) const;
	/** True if the creature meets one adaptation rule (structure, trait, mass). */
	bool MeetsRule(const FEvoCreature& C, const struct FEvoAdaptationRule& Rule) const;
	static bool HasAbility(const FEvoCreature& C, EEvoAdaptation Ability)
	{
		return Ability == EEvoAdaptation::None || (C.Abilities & (1 << static_cast<int32>(Ability))) != 0;
	}

	/** True if the trees of a cell are dense enough to live in their canopy. */
	UFUNCTION(BlueprintPure, Category = "Evolution|Planet")
	bool HasCanopy(int32 Cell) const;

	/** True if a body climbs well enough to reach the canopy. */
	bool CanClimb(const FEvoPhenotype& Phenotype) const;

	UFUNCTION(BlueprintPure, Category = "Evolution|Innovations")
	FEvoGlidingPotential GetGlidingPotential(int32 SpeciesId) const;

	/** Body and launch site, before choosing a landing. */
	bool CanLaunchGlide(const FEvoCreature& Creature, FEvoGlidingPotential* Counts = nullptr) const;

	/** Progress per second of a creature's move in progress (walking, branch to branch, climbing up or down). */
	float GetCreatureMoveRate(const FEvoCreature& Creature) const;

	// ---------------------------------------------------------------- Environment factors

	int32 GetNumFactors() const { return Factors.Num(); }
	const UEvoEnvironmentFactor* GetFactor(int32 Index) const { return Factors.IsValidIndex(Index) ? Factors[Index].Get() : nullptr; }
	TConstArrayView<TObjectPtr<UEvoEnvironmentFactor>> GetFactors() const { return Factors; }
	const TArray<float>& GetFactorValues(int32 Index) const { return FactorValues[Index]; }

	UFUNCTION(BlueprintPure, Category = "Evolution|Environment")
	int32 FindFactor(FName FactorId) const;

	UFUNCTION(BlueprintPure, Category = "Evolution|Environment")
	float GetFactorValue(int32 FactorIndex, int32 Cell) const;

	/** Heatmaps the planet can show: biomes, one per factor, plants, food resources, density, predators, mutations. */
	UFUNCTION(BlueprintPure, Category = "Evolution|Environment")
	TArray<FEvoHeatmapLayer> GetHeatmapLayers() const;

	// ---------------------------------------------------------------- Food web (EvoSimulationEcology.cpp)

	int32 GetNumFoods() const { return Foods.Num(); }
	const UEvoFoodResource* GetFood(int32 Index) const { return Foods.IsValidIndex(Index) ? Foods[Index].Get() : nullptr; }

	UFUNCTION(BlueprintPure, Category = "Evolution|Food web")
	int32 FindFood(FName FoodId) const;

	/** Stock of a food resource per cell (grass: the plant biomass, fruit: the fruit layer). */
	const TArray<float>& GetFoodStock(int32 FoodIndex) const;

	UFUNCTION(BlueprintPure, Category = "Evolution|Food web")
	float GetFoodAmount(int32 FoodIndex, int32 Cell) const;

	/** Energy a body draws from a unit of a food (0: its diet excludes it or it cannot digest it). */
	float GetFoodValue(const FEvoPhenotype& Phenotype, int32 ArchetypeIndex, int32 FoodIndex) const;

	/** Food resources eaten in a habitat layer (simulation config order). */
	TConstArrayView<int32> GetLayerFoods(uint8 Layer) const { return LayerFoods.IsValidIndex(Layer) ? TConstArrayView<int32>(LayerFoods[Layer]) : TConstArrayView<int32>(); }

	/** First food resource made of carcasses (INDEX_NONE: corpses only fertilise the soil). */
	int32 GetCarcassFood() const { return CarcassFood; }

	/** Stock a cell can hold of a produced food (leaves, insects, seeds) from its drivers; 0 for other sources. */
	UFUNCTION(BlueprintPure, Category = "Evolution|Food web")
	float ComputeFoodCapacity(int32 FoodIndex, int32 Cell) const;

	/** Stock drawn as "full" by visuals: the heatmap maximum, else the capacity of a produced food, of fruit or of grass. */
	UFUNCTION(BlueprintPure, Category = "Evolution|Food web")
	float GetFoodDisplayMax(int32 FoodIndex) const;

	/** Stock the cell could hold (a produced food's capacity; the display maximum for the others). */
	UFUNCTION(BlueprintPure, Category = "Evolution|Food web")
	float GetFoodPotential(int32 FoodIndex, int32 Cell) const;

	// ---------------------------------------------------------------- Archetypes

	int32 GetNumArchetypes() const { return Archetypes.Num(); }
	const UEvoSpeciesArchetype* GetArchetype(int32 Index) const { return Archetypes.IsValidIndex(Index) ? Archetypes[Index].Get() : nullptr; }

	UFUNCTION(BlueprintPure, Category = "Evolution|Life")
	int32 FindArchetype(const UEvoSpeciesArchetype* Archetype) const;

	/** Founder genome for a new species of an archetype (random hue in its range). */
	FEvoGenome MakeFounderGenome(int32 ArchetypeIndex);
	float GetMaxBiomass() const;

	/** Incremented whenever the relief changes; per-chunk versions tell which chunks to rebuild. */
	int32 GetTerrainVersion() const { return TerrainVersion; }

	/** Incremented each time a new world is generated or loaded (renderers rebuild everything). */
	int32 GetWorldGeneration() const { return WorldGeneration; }
	int32 GetChunkVersion(int32 Chunk) const { return ChunkVersions.IsValidIndex(Chunk) ? ChunkVersions[Chunk] : 0; }

	UEvoSimulationConfig* GetConfig() const { return Config; }
	UEvoGenomeConfig* GetGenomeConfig() const { return GenomeConfig; }
	UEvoBiomeSet* GetBiomeSet() const { return BiomeSet; }

	// ---------------------------------------------------------------- Commands (Powers module)

	void ApplyAltitudeDelta(TConstArrayView<int32> Cells, TConstArrayView<float> Weights, float Delta, TArray<float>* OutPreviousAltitudes = nullptr);
	void SetAltitudes(TConstArrayView<int32> Cells, TConstArrayView<float> Altitudes);
	void AddTemperatureOffset(TConstArrayView<int32> Cells, TConstArrayView<float> Weights, float DeltaCelsius, bool bTransient);
	void AddHumidityOffset(TConstArrayView<int32> Cells, TConstArrayView<float> Weights, float Delta);
	void AddBiomass(TConstArrayView<int32> Cells, TConstArrayView<float> Weights, float CapacityFraction);

	void AddFertility(TConstArrayView<int32> Cells, TConstArrayView<float> Weights, float Delta);
	/** Removes a fraction of the plants (fire). */
	void BurnPlants(TConstArrayView<int32> Cells, TConstArrayView<float> Weights, float Fraction);

	/** Dense forest: raises the tree cover of a zone (the climate then keeps it or lets it decline). */
	void GrowTrees(TConstArrayView<int32> Cells, TConstArrayView<float> Weights, float Amount);

	/** Starts a zone of temporary conditions around its centre cell (radius in cells); returns its Id. */
	int32 AddExperimentZone(const FEvoExperimentZone& Zone);

	/** Starts a temporary selection on a lineage (never a mutation). */
	void AddBlessing(const FEvoBlessing& Blessing);

	UFUNCTION(BlueprintPure, Category = "Evolution|Experiments")
	const TArray<FEvoExperimentZone>& GetExperimentZones() const { return Zones; }

	UFUNCTION(BlueprintPure, Category = "Evolution|Experiments")
	const TArray<FEvoBlessing>& GetBlessings() const { return Blessings; }

	/** Blessings granted since the world was created (challenges "without blessing"). */
	int32 GetBlessingsGranted() const { return BlessingsGranted; }

	/** Compares the two largest populations of a species on different lands, or inside and outside a zone (false: one population). */
	bool ComparePopulations(int32 SpeciesId, FEvoPopulationComparison& Out) const;
	bool CanReleasePair(int32 SpeciesId, int32 A, int32 B, int32 Size) const;
	void ReleasePair(int32 SpeciesId, int32 A, int32 B, int32 Size);
	float LayerPotential(int32 Cell, uint8 Layer) const;
	float HuntingOpportunity(int32 Cell) const;

	/** Zone a cell belongs to (the most recent one), nullptr outside every zone. */
	const FEvoExperimentZone* FindZoneAt(int32 Cell) const;
	/** Combined local values after falloff and overlap. */
	FEvoExperimentZone GetLocalEffects(int32 Cell) const;
	int32 GetExperimentVersion() const { return ExperimentVersion; }

	/** Reproduction energy threshold multiplier from the blessings on its lineage (1 without any). */
	float GetBlessingFactor(const FEvoCreature& C) const;
	void AddFactorOffset(int32 FactorIndex, TConstArrayView<int32> Cells, TConstArrayView<float> Weights, float Delta);
	/** Cosmic rays: multiplies the mutation rate of births in the zone for a while (1 = double). */
	void AddMutationBoost(TConstArrayView<int32> Cells, TConstArrayView<float> Weights, float Boost);
	/** Disease: kills more in crowded cells and in genetically uniform species. Returns the victims. */
	int32 ApplyEpidemic(TConstArrayView<int32> Cells, TConstArrayView<float> Weights, float Severity);
	/** Kills a fraction of the creatures in the zone (weight scales the chance). Returns the victims. */
	int32 KillCreaturesInArea(TConstArrayView<int32> Cells, TConstArrayView<float> Weights, float Fraction, EEvoDeathCause Cause, bool bOnlyPredators = false);
	/** Feeds every creature in the zone (fraction of its maximum energy). */
	void FeedCreaturesInArea(TConstArrayView<int32> Cells, TConstArrayView<float> Weights, float EnergyFraction);

	/** Registers a new species; returns its id. Empty name = generated. */
	int32 CreateSpecies(const FText& Name, const FEvoGenome& Founder, int32 ArchetypeIndex = 0, int32 ParentSpeciesId = INDEX_NONE);

	/** Places a group around CenterCell on walkable cells; returns the number spawned. */
	int32 SpawnCreatures(int32 SpeciesId, const FEvoGenome& Genome, int32 CenterCell, int32 Count, float RadiusCells);

	// Blueprint versions of the commands, for power actions written in Blueprint (weights: 0..1 per cell).
	UFUNCTION(BlueprintCallable, Category = "Evolution|Commands")
	void ChangeAltitude(const TArray<int32>& Cells, const TArray<float>& Weights, float Delta) { ApplyAltitudeDelta(Cells, Weights, Delta); }

	UFUNCTION(BlueprintCallable, Category = "Evolution|Commands")
	void ChangeTemperature(const TArray<int32>& Cells, const TArray<float>& Weights, float DeltaCelsius, bool bTransient) { AddTemperatureOffset(Cells, Weights, DeltaCelsius, bTransient); }

	UFUNCTION(BlueprintCallable, Category = "Evolution|Commands")
	void ChangeHumidity(const TArray<int32>& Cells, const TArray<float>& Weights, float Delta) { AddHumidityOffset(Cells, Weights, Delta); }

	UFUNCTION(BlueprintCallable, Category = "Evolution|Commands")
	void ChangePlants(const TArray<int32>& Cells, const TArray<float>& Weights, float CapacityFraction) { AddBiomass(Cells, Weights, CapacityFraction); }

	UFUNCTION(BlueprintCallable, Category = "Evolution|Commands")
	void ChangeFertility(const TArray<int32>& Cells, const TArray<float>& Weights, float Delta) { AddFertility(Cells, Weights, Delta); }

	UFUNCTION(BlueprintCallable, Category = "Evolution|Commands")
	void ChangeFactor(FName FactorId, const TArray<int32>& Cells, const TArray<float>& Weights, float Delta) { AddFactorOffset(FindFactor(FactorId), Cells, Weights, Delta); }

	UFUNCTION(BlueprintCallable, Category = "Evolution|Commands")
	void BoostMutations(const TArray<int32>& Cells, const TArray<float>& Weights, float Boost) { AddMutationBoost(Cells, Weights, Boost); }

	UFUNCTION(BlueprintCallable, Category = "Evolution|Commands")
	int32 SpreadDisease(const TArray<int32>& Cells, const TArray<float>& Weights, float Severity) { return ApplyEpidemic(Cells, Weights, Severity); }

	UFUNCTION(BlueprintCallable, Category = "Evolution|Commands")
	int32 CullCreatures(const TArray<int32>& Cells, const TArray<float>& Weights, float Fraction, EEvoDeathCause Cause, bool bOnlyPredators) { return KillCreaturesInArea(Cells, Weights, Fraction, Cause, bOnlyPredators); }

	UFUNCTION(BlueprintCallable, Category = "Evolution|Commands")
	void FeedCreatures(const TArray<int32>& Cells, const TArray<float>& Weights, float EnergyFraction) { FeedCreaturesInArea(Cells, Weights, EnergyFraction); }

	/** Slow global climate change (deg C per simulated minute), stops at +/- MaxDrift. */
	UFUNCTION(BlueprintCallable, Category = "Evolution|Planet")
	void SetClimateDrift(float DegreesPerMinute, float MaxDrift);

	UFUNCTION(BlueprintPure, Category = "Evolution|Planet")
	float GetGlobalTemperatureDrift() const { return GlobalTemperatureDrift; }

	/** Meteor: crater, fire, transient heat, ash fertility; returns the number of victims. */
	int32 ApplyImpact(int32 CenterCell, float RadiusCells, float CraterDepth);

	// ---------------------------------------------------------------- Structured events (EvoSimulationEvents.cpp)

	/** Event history, oldest first (bounded by UEvoSimulationConfig::MaxEvents, saved). */
	UFUNCTION(BlueprintPure, Category = "Evolution|Events")
	const TArray<FEvoEvent>& GetEvents() const { return Events; }

	UFUNCTION(BlueprintPure, Category = "Evolution|Events")
	bool GetEvent(int32 EventId, FEvoEvent& OutEvent) const;

	const FEvoEvent* FindEvent(int32 EventId) const;

	/** Events involving a species in any role, oldest first. */
	UFUNCTION(BlueprintPure, Category = "Evolution|Events")
	TArray<FEvoEvent> GetSpeciesEvents(int32 SpeciesId) const;

	/** Adds an event from outside the simulation (Blueprint actions, mods). Id and time are set, an empty context is filled. Returns the Id. */
	UFUNCTION(BlueprintCallable, Category = "Evolution|Events")
	int32 RecordEvent(FEvoEvent Event);

	/**
	 * Powers: until EndEventCause, introduced species and deaths are attributed to this source. EndEventCause
	 * turns the victims (and the text of SetEventCauseText) into one DivinePower event.
	 */
	void BeginEventCause(EEvoEventCauseKind Kind, FName Source, const FText& SourceName, int32 Cell);
	void SetEventCauseText(const FText& Text, bool bMajor);
	/** Returns the Id of the event recorded, or INDEX_NONE. */
	int32 EndEventCause();
	bool HasEventCause() const { return EventCause.bActive; }

	/** Fired for every new event (the journal writes them; listeners must not change the simulation). */
	UPROPERTY(BlueprintAssignable, Category = "Evolution|Events")
	FEvoRecordedEvent OnEventRecorded;

	// ---------------------------------------------------------------- Notifications

	UPROPERTY(BlueprintAssignable, Category = "Evolution|Events")
	FEvoSimulationEvent OnSimulationStarted;

	UPROPERTY(BlueprintAssignable, Category = "Evolution|Events")
	FEvoSpeciesEvent OnSpeciesAppeared;

	UPROPERTY(BlueprintAssignable, Category = "Evolution|Events")
	FEvoSpeciesEvent OnSpeciesExtinct;

	/** A population diverged enough to become a new species (parent in FEvoSpecies::ParentSpeciesId). */
	UPROPERTY(BlueprintAssignable, Category = "Evolution|Events")
	FEvoSpeciesEvent OnSpeciation;

	UPROPERTY(BlueprintAssignable, Category = "Evolution|Events")
	FEvoTimeSpeedEvent OnTimeSpeedChanged;

	/** Fired after each statistics refresh (StatsInterval). */
	UPROPERTY(BlueprintAssignable, Category = "Evolution|Events")
	FEvoSimulationEvent OnStatisticsUpdated;

private:
	void LoadConfigs(UEvoLevelDefinition* InLevel);
	void InitializeLayers(int32 Subdivisions);
	void StepSimulation(float Dt);
	void MarkTerrainDirty(TConstArrayView<int32> Cells);

	// Climate and plants (EvoSimulationClimate.cpp)
	void RecomputeWaterInfluence();
	void UpdateClimate(float Dt);
	void UpdatePlants(float Dt);
	/** Tree cover and fruit (every UEvoSimulationConfig::TreeUpdateInterval steps). */
	void UpdateTrees(float Dt);
	void UpdateFactors(float Dt);

	// Food web (EvoSimulationEcology.cpp)
	/** Copies the food resources of the config (grass and fruit when it lists none) and resolves their traits. */
	void LoadFoods();
	/** Carcasses rot into soil nutrients, produced foods grow back towards their capacity (with the plants). */
	void UpdateFoods(float Dt);
	/** Fills the stocks of produced foods to their capacity (new game, or foods a save did not hold: Restored[F] false). */
	void FillProducedFoods(const TArray<bool>* Restored = nullptr);
	TArray<float>& GetFoodLayer(int32 FoodIndex);
	/** Diet scale (archetype plant efficiency) and digestion of a body for a food; false if it does not eat it at all. */
	bool GetFoodDigestion(const FEvoPhenotype& Phenotype, int32 ArchetypeIndex, int32 FoodIndex, float& OutDietScale, float& OutDigestion) const;
	/** Leaves the remains of a dead creature in its cell (Fraction: share of the body not eaten by its hunter). */
	void DepositCarcass(const FEvoCreature& Creature, float Fraction);
	float ComputeBaseTemperature(int32 Cell) const;
	float ComputePlantCapacity(int32 Cell) const;
	float ComputeTreeCapacity(int32 Cell) const;
	/** Trees at their capacity and full of fruit (new worlds, older saves). */
	void InitializeTrees();
	void ClassifyBiomes();
	void SettleClimate(int32 Iterations);

	// Creatures (EvoSimulationCreatures.cpp)
	void RebuildOccupancy();
	void RebuildCellLists();
	void UpdateCreatures(float Dt);
	void ChooseDestination(FEvoCreature& Creature);
	bool Compatible(const FEvoCreature& A, const FEvoCreature& B) const;
	const FEvoCreature* FindMate(const FEvoCreature& Parent) const;
	void TryReproduce(int32 ParentIndex);
	void TryHunt(int32 HunterIndex);
	void Flee(FEvoCreature& Prey, int32 FromCell);
	int32 AddCreature(int32 SpeciesId, const FEvoGenome& Genome, int32 Cell, int32 Generation, float EnergyFraction, int32 ParentId = INDEX_NONE, float MutationDistance = 0.f, uint8 Layer = 0);
	/** Moves a creature to another habitat layer of its cell (keeps the per-cell canopy counts right). */
	void UpdateEcology(float Dt);
	void TrackMove(FEvoCreature& C, int32 Destination);
	void DetectMigrations();
	void ObserveAbility(const FEvoCreature& C, EEvoAdaptation Ability);
	void Infect(FEvoCreature& C, bool bContact);
	bool IsNight(int32 Cell) const;
	void AdjustLayer(const FEvoCreature& C, int32 Delta);
	void SetCreatureLayer(FEvoCreature& Creature, uint8 Layer);
	/** Starts a move: to a neighbour in the same layer, or up / down in the same cell. */
	void StartMove(FEvoCreature& Creature, int32 TargetCell, uint8 TargetLayer);
	bool CanLandGlide(const FEvoCreature& Creature, int32 Target, uint8 TargetLayer) const;
	void RecordGlide(const FEvoCreature& Creature, int32 LaunchCell);
	/** Creatures / predators of one habitat layer of a cell. */
	int32 GetLayerPredators(int32 Cell, uint8 Layer) const;
	/** True if a creature of that layer can stand in the cell (walkable ground, or a canopy). */
	bool IsLayerOpen(int32 Cell, uint8 Layer) const;
	/** CarcassFraction: share of the body left as a carcass (a hunter eats the rest). */
	void KillCreature(FEvoCreature& Creature, int32 Cause, float CarcassFraction = 1.f);
	void KillCreature(FEvoCreature& Creature, EEvoDeathCause Cause, float CarcassFraction = 1.f) { KillCreature(Creature, EvoDeath::Fixed(Cause), CarcassFraction); }
	void RemoveDeadCreatures();
	const FEvoCreatureTuning& GetTuning(int32 ArchetypeIndex) const;
	/** Performance of a phenotype in a cell against the environment factors (what metabolism and decisions use). */
	void EvaluateEnvironment(const FEvoPhenotype& Phenotype, int32 Cell, FEvoPerformance& Out) const;
	bool IsWalkable(int32 Cell) const;
	int32 FindSpawnCell(bool bPreferCoast);

	// Statistics (EvoSimulationStats.cpp)
	void UpdateStatistics(bool bRecordHistory);
	void UpdateSpeciation();
	FText GenerateSpeciesName(int32 ArchetypeIndex);

	// Selection reports (EvoSimulationStats.cpp)
	/** Turns every species' running totals into its selection report and starts a new window. */
	void UpdateSelectionReports();
	FEvoSelectionReport BuildSelectionReport(const FEvoSpecies& S) const;
	void ResetSelectionTally(FEvoSpecies& S) const;

	// Lineage records (EvoSimulationStats.cpp)
	void AddLineageEvent(FEvoSpecies& S, EEvoLineageEventType Type, int32 OtherSpeciesId = INDEX_NONE, int32 CreatureId = INDEX_NONE, int32 Value = 0, FName Trait = NAME_None);
	/** Records the module levels of a genome as seen in the lineage. */
	void MarkSeenModules(FEvoSpecies& S, const FEvoGenome& Genome) const;
	/** Appends the current average form of a species (replaces the last one if taken at the same time). */
	void RecordAncestorForm(FEvoSpecies& S);
	FEvoSpecimen MakeSpecimen(const FEvoCreature& C) const;
	/** Saves older than version 3 have no lineage records: rebuild what the species tree tells. */
	void UpgradeLineageRecords();
	/** Saves older than version 4 tracked leg pairs only: fill the per-module records. */
	void UpgradeModuleRecords();

	// Structured events (EvoSimulationEvents.cpp). Detection only observes: no random draw, no change of state.
	/** Gives the event its Id, time and default category, keeps the history bounded, notifies. Returns the Id. */
	int32 AddEvent(FEvoEvent& Event);
	FEvoEventContext MakeEventContext(int32 SubjectSpeciesId, int32 Cell) const;
	/** Cell holding the most individuals of a species (optionally within one biome), INDEX_NONE if none. */
	int32 FindSpeciesHomeCell(int32 SpeciesId, int32 BiomeFilter = INDEX_NONE) const;
	/** Latest event at or after SinceTime matching Predicate (INDEX_NONE if none). */
	int32 FindLatestEvent(float SinceTime, TFunctionRef<bool(const FEvoEvent&)> Predicate) const;
	/** Pressure matching a death cause (EvoDeath index); false for old age. */
	bool GetDeathCausePressure(int32 Cause, FEvoEventCause& OutCause) const;
	/** Largest death cause other than old age since the species' recent high (INDEX_NONE if none) and its count. */
	int32 FindMainDeathCause(const FEvoSpecies& S, int32& OutDeaths) const;
	/** Predator species that killed the most individuals of S in the current report window. */
	int32 FindMainPredator(const FEvoSpecies& S, int32& OutKills) const;
	/** Earlier event that explains a pressure on S since SinceTime: its pressure shift, a power that hit it, a climate step, its predator's arrival. */
	int32 FindCauseEvent(const FEvoSpecies& S, const FEvoEventCause& Cause, float SinceTime, int32 PredatorId) const;
	/** Fills the detection state a species does not have yet (new species, older saves) without events. */
	void InitializeEventWatch(FEvoSpecies& S);
	/** Species events of a selection report window (adaptation, boom, collapse, pressure shift, colonisation). BiomeCounts: individuals per species and biome. */
	void DetectReportEvents(FEvoSpecies& S, const FEvoSelectionReport& Previous, const TArray<int32>& BiomeCounts);
	/** Generation milestones (population milestones come with the lineage records). */
	void DetectMilestoneEvents(FEvoSpecies& S);
	void RecordMilestoneEvent(const FEvoSpecies& S, EEvoEventType Type, int32 Value);
	void DetectClimateEvent();
	void RecordExtinctionEvent(FEvoSpecies& S);
	void RecordSpeciationEvent(int32 DaughterId, int32 ParentId, int32 ParentPopulation, float Distance, const float* ParentCenter, const float* DaughterCenter);
	void RecordNewTraitEvent(const FEvoSpecies& S, int32 Module, int32 ParentLevel, int32 NewLevel, int32 Cell);
	void RecordIntroductionEvent(const FEvoSpecies& S, int32 Cell, int32 Count);
	/** Saves older than version 5 have no events: rebuild the main ones from the lineage records. */
	void UpgradeEventRecords();

	UPROPERTY(Transient)
	TObjectPtr<UEvoLevelDefinition> Level;

	UPROPERTY(Transient)
	TObjectPtr<UEvoSimulationConfig> Config;

	UPROPERTY(Transient)
	TObjectPtr<UEvoGenomeConfig> GenomeConfig;

	UPROPERTY(Transient)
	TObjectPtr<UEvoBiomeSet> BiomeSet;

	/** Copies of the config lists (stable for the whole game). */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UEvoEnvironmentFactor>> Factors;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UEvoSpeciesArchetype>> Archetypes;

	/** Food resources (config copy, or built-in grass and fruit). */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UEvoFoodResource>> Foods;

	/** Per food: its own stock layer (carcasses; empty for grass and fruit, which use Biomass and Fruit). */
	TArray<TArray<float>> FoodStocks;
	/** Per food: index of its digestion trait in phenotypes (INDEX_NONE: DefaultDigestion). */
	TArray<int32> FoodTraits;
	/** Per habitat layer: the foods eaten there. */
	TArray<TArray<int32>> LayerFoods;
	int32 CarcassFood = INDEX_NONE;

	TSharedPtr<FEvoHexGrid> Grid;
	FRandomStream Rng;
	int32 Seed = 0;

	bool bRunning = false;
	EEvoTimeSpeed TimeSpeed = EEvoTimeSpeed::Normal;
	EEvoTimeSpeed SpeedBeforePause = EEvoTimeSpeed::Normal;
	double SimTime = 0.0;
	int64 StepCount = 0;
	int64 PauseStep = 0;
	float Accumulator = 0.f;
	double NextStatsTime = 0.0;
	double NextHistoryTime = 0.0;
	float SplitSeconds = 0.f;
	bool bPauseAfterSplit = false;
	double NextSpeciationTime = 0.0;
	FEvoSpeciationDiagnostics SpeciationDiagnostics;
	double NextSelectionReportTime = 0.0;
	float CurrentHistoryInterval = 2.f;
	float GlobalTemperatureDrift = 0.f;
	float ClimateDriftRate = 0.f;
	float ClimateDriftMax = 15.f;

	// Cell layers (structure of arrays).
	TArray<float> Altitude;
	TArray<float> BaseTemperature;
	TArray<float> Temperature;
	TArray<float> TemperatureOffset;
	TArray<float> TransientTemperature;
	TArray<float> Humidity;
	TArray<float> HumidityOffset;
	TArray<float> Fertility;
	TArray<float> Biomass;
	TArray<float> BiomassCapacity;
	TArray<float> WaterInfluence;
	TArray<float> ScratchLayer;
	TArray<uint8> Biome;
	TArray<uint8> NextToWater;
	TArray<uint16> CreatureCount;
	TArray<uint16> PredatorCount;
	TArray<float> MutationBoost;
	/** Observation for the visuals (seedlings): never read by the simulation, not saved. */
	TArray<float> SeedingTime;
	/** Experiments in progress and their per-cell effects (rebuilt when zones start or end). */
	TArray<FEvoExperimentZone> Zones;
	TArray<FEvoBlessing> Blessings;
	int32 NextZoneId = 0;
	int32 BlessingsGranted = 0;
	int32 ExperimentVersion = 0;
	TArray<FEvoColony> Colonies;
	TArray<float> ZoneCompetition;
	TArray<float> ZoneTemperature, ZoneHumidity, ZoneFood, ZoneHunting;
	TArray<uint8> ZoneDark;
	TArray<int32> ZoneOfCell;
	void RebuildZoneLayers();
	void UpdateExperiments(float Dt);
	/** Land mass of each land cell (INDEX_NONE at sea), relabelled after the terrain changes. Counting only. */
	TArray<int32> LandId;
	bool bLandsDirty = true;
	void RefreshLands();
	TArray<float> TreeCover;
	TArray<float> Fruit;
	TArray<uint16> LayerCount[EvoLayerCount];
	TArray<uint16> LayerPredators[EvoLayerCount];
	TArray<float> LayerMasses[EvoLayerCount];
	int32 HabitatIndex[EvoLayerCount];
	TArray<float> HuntRemains;
	FVector3f SunDirection = FVector3f::ZeroVector;
	/** Per factor: values and power offsets (indexed by cell). */
	TArray<TArray<float>> FactorValues;
	TArray<TArray<float>> FactorOffsets;
	int32 TemperatureFactor = INDEX_NONE;
	/** Creatures per cell (counting sort, rebuilt each step): CellListStart[Cell]..CellListStart[Cell+1]. */
	TArray<int32> CellListStart;
	TArray<int32> CellListItems;

	int32 TerrainVersion = 0;
	int32 WorldGeneration = 0;
	TArray<int32> ChunkVersions;

	TArray<FEvoCreature> Creatures;
	int32 NextCreatureId = 1;
	TArray<FEvoDeathRecord> PendingDeaths;
	/** Observation for the renderer, bounded (the oldest are dropped when nobody consumes them). */
	TArray<FEvoActionRecord> PendingActions;
	FEvoHabitatMeasures HabitatMeasures;
	void RecordAction(const FEvoCreature& C, EEvoCreatureAction Action, int32 OtherId = INDEX_NONE);
	TArray<FEvoSpecies> Species;

	TArray<FEvoEvent> Events;
	int32 NextEventId = 0;
	/** Climate drift when the last climate event was recorded. */
	float ClimateEventDrift = 0.f;

	/** Cause opened by BeginEventCause. */
	struct FEventCauseScope
	{
		bool bActive = false;
		EEvoEventCauseKind Kind = EEvoEventCauseKind::None;
		FName Source;
		FText SourceName;
		int32 Cell = INDEX_NONE;
		FText Text;
		bool bMajor = false;
		/** Deaths per species since BeginEventCause. */
		TArray<int32> Victims;
	};
	FEventCauseScope EventCause;

	// Scratch buffers reused by searches.
	TArray<int32> ScratchCells;
	TArray<int32> ScratchRings;
	TArray<int32> ScratchFirstSteps;
	TArray<float> ScratchWeights;
};
