// Evolution — world subsystem owning the simulation state (grid layers, creatures, species, time).

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Core/EvoTypes.h"
#include "Simulation/EvoSimulationTypes.h"
#include "Simulation/EvoWorldEditTypes.h"
#include "Simulation/EvoWorldFields.h"
#include "Objectives/EvoLevelDefinition.h"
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
class UEvoLandFeature;
class UEvoSpeciesArchetype;
struct FEvoFoodDriver;
struct FEvoFoodAccess;
struct FEvoResearchNode;
struct FEvoResearchMilestone;
class UEvoResearchTree;
class UEvoChronicleDefinition;
struct FEvoWorldRule;
enum class EEvoWorldMeasure : uint8;
enum class EEvoSpeciesMeasure : uint8;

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
 * What becomes of the genomes drawn for a litter before a young lives: a litter too heavy for its parent is drawn again, smaller; a body may not develop, find
 * no place, or meet the ceiling of the planet (dev diagnostics: transient, observation only, no draw of its own).
 */
struct FEvoConceptionDiagnostics
{
	/** Genomes drawn, then set aside with a litter their parent could not pay, and those of the litters paid for. */
	int32 SetAside = 0, Conceived = 0;
	/** Conceived, but: the body does not develop, no room around, ceiling of the planet reached. */
	int32 NotViable = 0, NoRoom = 0, OverCeiling = 0;
	int32 Born = 0;
	/** Sums of the body size trait (0 to 1) of both lots: a filter that favours a size shows here. */
	double SizeSetAside = 0.0, SizeConceived = 0.0;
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

/** Systems timed by a step profile (UEvoSimulationSubsystem::StartStepProfile). */
enum class EEvoStepSystem : uint8 { Climate, Plants, Foods, Trees, Creatures, Experiments, Statistics, Speciation, Reports, Fields, Total, Count };

/** Parts of the creature system told apart by a profile (the rest is the loop itself: metabolism, moves, meals, tallies). */
enum class EEvoCreaturePart : uint8 { Lists, Ecology, Moves, Meals, Hunting, Breeding, Thinking, Tallies, Removal, Count };

/** Milliseconds of every step and system while a profile runs: one array per system, one entry per step that ran it. */
struct FEvoStepProfile
{
	TArray<float> Samples[static_cast<int32>(EEvoStepSystem::Count)];
	/** Times the parts of the creature system too: the clock is read several times per animal, which costs as much as some parts. */
	bool bParts = false;
	/** Processor cycles and runs of the parts of the creature system, over the whole profile. */
	uint64 PartCycles[static_cast<int32>(EEvoCreaturePart::Count)] = {};
	int64 PartRuns[static_cast<int32>(EEvoCreaturePart::Count)] = {};
	/** Living creatures at each step. */
	TArray<int32> Population;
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

	/** A world shaped apart, only to be looked at (UEvoPlanetPreview): it never ticks. */
	void SetPreview() { bPreview = true; }
	/** A planet behind a menu: it lives, but nothing of it is ever kept nor written in the records, whatever level it comes from. */
	void SetBackdrop(bool bInBackdrop) { bBackdrop = bInBackdrop; }
	/** Frames per second to leave room for (below 0: those of the config). Pace only: the steps are the same. */
	void SetFrameGoal(float Frames) { FrameGoal = Frames; }
	bool IsBackdrop() const { return bBackdrop; }
	/** Same with the choices of the player: world, life, free evolution, and a shaped planet to start from. */
	void StartGame(UEvoLevelDefinition* InLevel, const FEvoGameSetup& InSetup, const FEvoPlanetModel* Model = nullptr);
	const FEvoGameSetup& GetSetup() const { return Setup; }
	const FEvoPlanetModel& GetStartModel() const { return StartModel; }
	/** Parameters of the planet being played (those of the chosen world). */
	const FEvoPlanetGenParams& GetPlanetParams() const { return PlanetParams; }
	/** The planet as it is shaped now, without its life. */
	void CapturePlanet(FEvoPlanetModel& Out) const;
	/** The challenge is decided: kept with the game, changes nothing in the world. */
	void SetOutcome(EEvoGameOutcome Outcome, EEvoLossReason Reason);
	/** Living descendants of the first species of the planet, itself included. */
	int32 CountFirstLineage() const;

	/** Restores a saved state (the level gives configs, powers and objectives). */
	bool RestoreSnapshot(UEvoLevelDefinition* InLevel, const FEvoSimulationSnapshot& Snapshot);

	void CaptureSnapshot(FEvoSimulationSnapshot& OutSnapshot) const;

	/** Test bench: advances the simulation by Seconds without rendering (blocks the game thread). */
	void RunHeadless(float Seconds);

	/** Hash of the simulated state (time, random stream, layers, creatures, species): equal seeds must give equal values. */
	uint32 ComputeStateChecksum() const;

	/** Hash of the fields of the world (phase 7E), apart from the biological checksum: fields without a reader leave a game unchanged. */
	uint32 ComputeFieldChecksum() const;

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
	const FEvoConceptionDiagnostics& GetConceptionDiagnostics() const { return ConceptionDiagnostics; }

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

	/** Costs of the last rendered frame: steps run, milliseconds spent running them, simulated seconds asked for and given
	 *  up because the frame budget was too short (0: the chosen speed is really reached). Observation only. */
	int32 GetLastTickSteps() const { return LastTickSteps; }
	double GetLastTickMs() const { return LastTickMs; }
	double GetDroppedSeconds() const { return DroppedSeconds; }

	/** Measures (dev tools only): times each system of every step into Profile until it is stopped (null). Changes no state. */
	void SetStepProfile(FEvoStepProfile* Profile) { StepProfile = Profile; }

	/** Reference paths of the bench (the simulation never reads them). */
	const class UEvoPathCatalog* GetPaths() const;

	/** Set while a test plays with copies of the world (path bench...): journal, records and museum must ignore what happens. */
	void SetExperiment(bool bOn) { bExperiment = bOn; }
	bool IsExperiment() const { return bExperiment; }
	/** Experiments (dev tools only): gives a living creature another genome, phenotype and abilities recomputed; it becomes a
	 *  young adult of that body, fed and healthy. */
	bool DevSetGenome(int32 CreatureId, const FEvoGenome& Genome);
	/** Experiments (dev tools only): starts a move of a living creature to a cell (its own or a neighbour) and a layer, as its
	 *  decisions would (the podium's sequences between layers); a move under way is dropped. */
	bool DevStartMove(int32 CreatureId, int32 Cell, uint8 Layer);

	// ---------------------------------------------------------------- Free limbs (phase 7D-2, EvoSimulationActions.cpp)
	/** Food that went through the hands since the world was created or loaded (observation, tests). */
	const FEvoCarryLedger& GetCarryLedger() const { return CarryLedger; }
	/** Food held right now by the living. */
	double GetHeldFood() const;
	/** Index of a creature in GetCreatures() (the array is kept sorted by Id), INDEX_NONE if gone. */
	int32 FindCreatureIndex(int32 CreatureId) const;
	/** Food units a full grasp of this body holds (0 without free limbs). */
	float GetCarryCapacity(const FEvoCreature& C) const;
	/** 0..1: how heavy what it holds is for it (slows and costs, CarrySlow / CarryBurn). */
	float GetLoadShare(const FEvoCreature& C) const;
	/** Body forms a body shows (EvoMilestones bits), and what each was measured at. Observation only. */
	uint8 EvaluateMilestones(const FEvoGenome& Genome, const FEvoPhenotype& Phenotype, FEvoMilestoneMeasure OutMeasures[EvoMilestones::Count]) const;
	/** Experiments (dev tools only): starts a grasp as the animal's own decision would (food of its cell, or one of its young). */
	bool DevTakeFood(int32 CreatureId, int32 FoodIndex);
	bool DevTakeYoung(int32 CarrierId, int32 YoungId);
	/** Experiments (dev tools only): the animal flees an attack from its own cell, or dies (a load is dropped on the spot). */
	bool DevFlee(int32 CreatureId);
	bool DevKill(int32 CreatureId, EEvoDeathCause Cause = EEvoDeathCause::Catastrophe);
	/** Experiments (dev tools only): sets the energy of a living animal (0..1 of its maximum). */
	bool DevSetEnergy(int32 CreatureId, float Fraction);
	/** Experiments (dev tools only): runs the creatures alone for some steps (no climate, plants or decay). */
	void DevStepCreatures(int32 Steps);
	/** Experiments (dev tools only): puts a living animal in a cell and layer (the young it holds with it), its move dropped. */
	bool DevPlace(int32 CreatureId, int32 Cell, uint8 Layer);
	/** Experiments (dev tools only): makes an animal the young of another, at this share of its maturity age. */
	bool DevMakeYoung(int32 CreatureId, int32 ParentId, float AgeShare);
	/** Experiments (dev tools only): fed, rested and ready to breed at its next step. */
	bool DevReadyToBreed(int32 CreatureId);

	/** Experiments (dev tools only, phase 7E-2): the fields as they stand, to set a wind, a fog or a ground for a controlled test
	 *  (the test puts them back); DevRemixGround recomputes the effects of the ground from the shares; DevCalendar sets the
	 *  calendar and the sun to those of a step (the test puts back the step of the game). */
	FEvoWorldFields& DevFields() { return WorldFields; }
	void DevRemixGround() { MixSubstrateEffects(); }
	void DevCalendar(int64 Step) { UpdateSun(Step); }
	void DevRefreshHeat() { ComputeFeltTemperature(); }
	/** Whether an animal digests a food well enough to eat it (tests). */
	bool DevFoodDigestion(const FEvoCreature& C, int32 FoodIndex, float& OutScale, float& OutDigestion) const { return GetFoodDigestion(C.Phenotype, C.Archetype, FoodIndex, OutScale, OutDigestion); }
	bool DevCanLandGlide(const FEvoCreature& C, int32 Target, uint8 TargetLayer) const { return CanLandGlide(C, Target, TargetLayer); }

	/** Experiments (dev tools only): shift a gene in every living member of a species (both alleles), phenotypes recomputed. */
	void DevShiftGene(int32 SpeciesId, int32 Gene, float Delta);

	/** Experiments (dev tools only): restart the random stream from the seed and a salt, for replicates of an experiment. */
	void DevReseed(int32 Salt) { Rng.Initialize(Seed * 7919 + Salt * 104729 + 17); }
	/** Experiments (dev tools only): told of each litter paid for: its mother, her mate (null: alone), the young. Must not touch the world. */
	TFunction<void(const FEvoGenome&, const FEvoGenome*, TConstArrayView<FEvoGenome>)> DevOnConception;
	/** Tests (dev tools only): choices given without a milestone; every animal counted as born on the planet. */
	void DevGrantChoices(int32 Count) { Research.Choices += Count; }
	void DevMakeNatives() { for (FEvoCreature& C : Creatures) { C.ParentId = C.ParentId == INDEX_NONE ? 0 : C.ParentId; } }
	float GetStepDuration() const;

	/** Fraction of a step accumulated but not yet simulated (smooth rendering between steps). */
	float GetInterpolationAlpha() const;

	// ---------------------------------------------------------------- Queries

	bool HasWorld() const { return Grid.IsValid(); }
	const FEvoHexGrid& GetGrid() const { return *Grid; }
	/** The same, kept alive by a reader on another thread (a new game may change grids). */
	TSharedPtr<const FEvoHexGrid> ShareGrid() const { return Grid; }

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
	/** Seconds lived by the established species of the planet, added up (UEvoSimulationConfig::EstablishedPopulation). Only grows. */
	double GetEstablishedSpeciesSeconds() const { return EstablishedSpeciesSeconds; }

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
	FEvoHabitatPerformance EvaluatePerformance(const FEvoPhenotype& Phenotype, int32 ArchetypeIndex, int32 Cell, uint8 Layer = 0) const;

	/** An animal as a birth would make it, outside of the world: to ask what it could do somewhere. */
	FEvoCreature MakeSample(const FEvoGenome& Genome, int32 ArchetypeIndex) const;
	/**
	 * Could it live in this cell, in one of the layers it has access to? An estimate for the player: alone, at rest, with what is there to eat now. Crowds,
	 * hunters, illness, seasons and the food that will grow back are not counted.
	 */
	bool CouldLive(const FEvoCreature& Animal, int32 Cell) const;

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
	/** Cells of the connected land a cell belongs to (0 at sea). */
	int32 GetLandSize(int32 Cell) const { const int32 Land = GetLandId(Cell); return LandCells.IsValidIndex(Land) ? LandCells[Land] : 0; }
	int32 GetLandCount() const { return LandCells.Num(); }
	/** Tree cover (0..1) per cell. */
	const TArray<float>& GetTreeCover() const { return TreeCover; }
	float GetSunAngle(bool bInterpolateForDisplay = false) const;
	/** True where the sun is below the horizon (local night of the cell). */
	bool IsCellNight(int32 Cell) const { return IsNight(Cell); }

	// --- Fields of the world (phase 7E, EvoSimulationFields.cpp): read only, nothing biological reads them yet ---
	const FEvoWorldFields& GetWorldFields() const { return WorldFields; }
	void DevResetFieldProfile() { for (double& Ms : WorldFields.ProfileMs) { Ms = 0.0; } }
	/** Light reaching a habitat layer of a cell (0..1): daylight under the trees, in the water, none in burrows. */
	float GetLight(int32 Cell, uint8 Layer) const;
	/** Share of the day the cell spends in sunlight (0..1), with the calendar of the step. */
	float GetPhotoperiod(int32 Cell) const;
	FVector3f GetWind(int32 Cell) const { return WorldFields.Wind.IsValidIndex(Cell) ? WorldFields.Wind[Cell] : FVector3f::ZeroVector; }
	/** Wind of a cell along the edge towards a neighbour, cells per second (0 if Target is not a neighbour). */
	float GetWindAlong(int32 Cell, int32 Target) const;
	/** Declination of the sun of the step, degrees (the sky reads it). */
	float GetSunDeclination() const { return WorldFields.Declination; }
	/** Season of a cell, -1 (deep winter) to 1 (high summer): sine of its latitude about the sun's axis x the swing of the step. */
	float GetSeason(int32 Cell) const { return WorldFields.SeasonLatitude.IsValidIndex(Cell) ? WorldFields.SeasonLatitude[Cell] * WorldFields.SeasonSwing : 0.f; }
	/** Growth of the plants at a moment of the year (0..1, from the first day of spring in the north) for a tilt of the seasons, at a distance
	 *  from their equator (sine of the latitude). The rule of UpdatePlants, for a sky that is only being prepared. */
	float GetSeasonGrowth(float Side, float YearPhase, float Tilt) const;
	/** Effects of the ground of a cell (phase 7E-2), mixed by the shares of its substrates: 1 on firm soil. */
	float GetWalkSpeed(int32 Cell) const { return WorldFields.WalkSpeed.IsValidIndex(Cell) ? WorldFields.WalkSpeed[Cell] : 1.f; }
	float GetWalkBurn(int32 Cell) const { return WorldFields.WalkBurn.IsValidIndex(Cell) ? WorldFields.WalkBurn[Cell] : 1.f; }
	float GetDigEase(int32 Cell) const { return WorldFields.DigEase.IsValidIndex(Cell) ? WorldFields.DigEase[Cell] : 1.f; }
	/** Thermal response of a body in a cell and layer (phase 7E-2): one result for the metabolism, moves, meals and stress. */
	FEvoThermalResponse EvaluateThermal(const FEvoPhenotype& Phenotype, int32 Cell, uint8 Layer) const;
	/** The same response for a felt temperature and a shelter (1: none) given by hand (tools, tests, inspector). */
	FEvoThermalResponse EvaluateThermalAt(const FEvoPhenotype& Phenotype, float Felt, float Shelter = 1.f) const;
	/** A fire on a zone, spread downwind (FEvoWindSettings::FireWind): the cells and strengths it burns, as the preview shows. */
	void ComputeFireZone(TConstArrayView<int32> Cells, TConstArrayView<float> Weights, TArray<int32>& OutCells, TArray<float>& OutWeights) const;
	/** Value of a field map (EEvoFieldMap * 16 + channel) in a cell, 0..1 for the colour ramps. */
	float GetFieldMapValue(int32 MapCode, int32 Cell) const;
	/** Reading of a field map in a cell for the hover panel (phase 7E-2): values with their units, what they do to the living,
	 *  the age of the reading; the thermal response of a subject (a followed animal) on the heat maps. Reads only. */
	FText DescribeFieldMap(int32 MapCode, int32 Cell, const FEvoCreature* Subject = nullptr) const;
	/** Steps of the last computation of a field (INDEX_NONE: never since the start or the load). */
	int64 GetFieldStep(EEvoWorldField Field) const { return WorldFields.LastStep[static_cast<int32>(Field)]; }
	/** Value of a quantity of a cell (food drivers, substrate rules). */
	float ReadCellQuantity(EEvoCellQuantity Quantity, int32 Cell) const;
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
	/** Move rate of the body before the cold slows it (phase 7E-2: GetCreatureMoveRate = this x Activity, glides excepted). */
	float GetBodyMoveRate(const FEvoCreature& Creature) const;
	/** Sight weighed in a hunt: perception, the night without night vision, fog and rain (phase 7E-2). */
	float GetHuntSight(const FEvoCreature& Animal) const;
	/** Rings an animal looks over when it chooses where to go: fewer at night and in thick fog (phase 7E-2). */
	int32 GetViewRings(const FEvoCreature& Creature) const;

	// ---------------------------------------------------------------- Environment factors

	int32 GetNumFactors() const { return Factors.Num(); }
	const UEvoEnvironmentFactor* GetFactor(int32 Index) const { return Factors.IsValidIndex(Index) ? Factors[Index].Get() : nullptr; }
	TConstArrayView<TObjectPtr<UEvoEnvironmentFactor>> GetFactors() const { return Factors; }
	const TArray<float>& GetFactorValues(int32 Index) const { return FactorValues[Index]; }

	UFUNCTION(BlueprintPure, Category = "Evolution|Environment")
	int32 FindFactor(FName FactorId) const;
	/** Ids of the factors, in the order of every value kept by position. */
	TArray<FName> MakeFactorLayout() const;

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
	TArray<FName> MakeFoodLayout() const;

	/** Stock of a food resource per cell (grass: the plant biomass, fruit: the fruit layer). */
	const TArray<float>& GetFoodStock(int32 FoodIndex) const;

	UFUNCTION(BlueprintPure, Category = "Evolution|Food web")
	float GetFoodAmount(int32 FoodIndex, int32 Cell) const;

	/** Energy a body draws from a unit of a food (0: its diet excludes it or it cannot digest it). */
	float GetFoodValue(const FEvoPhenotype& Phenotype, int32 ArchetypeIndex, int32 FoodIndex) const;

	/**
	 * Whether a body reaches a food from a layer, how (directly, by reach, by extraction from another layer), at which rate,
	 * down to which stock, at which extra burn, and why not (phase 7D). Cell INDEX_NONE: the body alone (no soil, no stock).
	 * The meal, the choice of destination, the value of a food and the explanations all use it.
	 */
	bool EvaluateFoodAccess(const FEvoPhenotype& Phenotype, int32 ArchetypeIndex, int32 FoodIndex, int32 Cell, uint8 Layer, FEvoFoodAccess& Out) const;

	/** Foods pulled out of another layer from this one by limbs (tubers from the ground). */
	TConstArrayView<int32> GetExtractFoods(uint8 Layer) const { return ExtractFoods.IsValidIndex(Layer) ? TConstArrayView<int32>(ExtractFoods[Layer]) : TConstArrayView<int32>(); }

	/** Food resources eaten in a habitat layer (simulation config order). */
	TConstArrayView<int32> GetLayerFoods(uint8 Layer) const { return LayerFoods.IsValidIndex(Layer) ? TConstArrayView<int32>(LayerFoods[Layer]) : TConstArrayView<int32>(); }

	/** First food resource made of carcasses (INDEX_NONE: corpses only fertilise the soil). */
	int32 GetCarcassFood() const { return CarcassFood; }

	/** Stock a cell can hold of a produced food (leaves, insects, seeds) from its drivers; 0 for other sources. */
	UFUNCTION(BlueprintPure, Category = "Evolution|Food web")
	float ComputeFoodCapacity(int32 FoodIndex, int32 Cell) const;
	/** The same for a range of cells (Cover: the planting of a planted food, looked up once). */
	void ComputeFoodCapacities(int32 FoodIndex, const TArray<float>* Cover, int32 First, int32 Last, float* Out) const;

	/** Stock drawn as "full" by visuals: the heatmap maximum, else the capacity of a produced food, of fruit or of grass. */
	UFUNCTION(BlueprintPure, Category = "Evolution|Food web")
	float GetFoodDisplayMax(int32 FoodIndex) const;

	/** Stock the cell could hold (a produced food's capacity; the display maximum for the others). */
	UFUNCTION(BlueprintPure, Category = "Evolution|Food web")
	float GetFoodPotential(int32 FoodIndex, int32 Cell) const;

	// ---------------------------------------------------------------- Research (EvoSimulationResearch.cpp)

	/** The tree of the level (null: none). */
	const UEvoResearchTree* GetResearchTree() const;
	/** False in free evolution and in games saved before the tree: every gene is possible. */
	UFUNCTION(BlueprintPure, Category = "Evolution|Research")
	bool IsResearchActive() const { return Research.bActive; }
	const FEvoResearchState& GetResearch() const { return Research; }
	/** Begins the research of a new game (called when the world is created). MaxChoices: limit of a challenge, 0 = none. */
	void StartResearch(bool bFreeEvolution, int32 MaxChoices = 0);
	/** The living world counted the way the milestones do (last statistics refresh). */
	const FEvoLifeCensus& GetCensus() const { return ResearchCensus; }
	FEvoLifeCensus CountLife() const;
	bool MeetsMilestone(const FEvoResearchMilestone& Milestone, const FEvoLifeCensus& Census) const;
	/** True if the player can spend a choice on this node now; otherwise why not. */
	bool CanChooseNode(FName NodeId, FText* OutReason = nullptr) const;
	UFUNCTION(BlueprintCallable, Category = "Evolution|Research")
	bool ChooseNode(FName NodeId);
	int32 CountTraitCarriers(FName Trait, float Minimum) const;
	/** A gene away from its usual value, a structure at another level, a bud: what the research calls carrying a trait. */
	bool CarriesTrait(const FEvoGenome& Genome, FName Trait) const;
	/** An objective of the level was completed (opens divine nodes). */
	void CompleteResearchObjective();
	/** Individuals the planet can carry: breeding gets harder for everyone as it fills. */
	UFUNCTION(BlueprintPure, Category = "Evolution|Research")
	int32 GetCapacity() const { return PlanetCapacity; }
	/** True if an event concerns this gene, module, food, ability or source. */
	static bool IsAbout(const FEvoEvent& Event, FName Subject);
	/** Tool of the palette still waiting for a node (asset path); OutNode: its name. */
	bool IsToolLocked(const FString& ToolPath, FText* OutNode = nullptr) const;
	bool IsGeneLocked(int32 Gene) const { return Gene >= 0 && Gene < 64 && (GeneLocks >> Gene) & 1; }
	bool IsModuleLocked(int32 Module) const { return Module >= 0 && Module < 32 && (ModuleLocks >> Module) & 1; }

	// ---------------------------------------------------------------- Individuals (EvoSimulationLife.cpp)

	const FEvoLifeRegistry& GetLifeRegistry() const { return Life; }
	FEvoFamily GetFamily(int32 CreatureId) const;

	/**
	 * The line of parents through which a pair of the body graph came to a living creature, from the carrier in which it
	 * appeared (first) down to the creature (last). False when the carrier is unknown or beyond the remembered families.
	 */
	bool TraceBodyPair(int32 CreatureId, uint8 Key, TArray<int32>& OutPath) const;
	TArray<FEvoNeed> GetNeeds(int32 CreatureId) const;
	/** How each environment factor of a cell suits a body: value, comfort range, what it costs. */
	TArray<FEvoFactorFit> GetFactorFit(const FEvoPhenotype& Phenotype, int32 Cell) const;
	FText DescribeIntention(const FEvoCreature& C) const;

	// ---------------------------------------------------------------- Chronicle (EvoSimulationChronicle.cpp)

	const UEvoChronicleDefinition* GetChronicleDefinition() const;
	const FEvoChronicleState& GetChronicle() const { return Chronicle; }
	/** State of a zone and of the planet now. */
	FEvoZoneSample SampleZone(TConstArrayView<int32> Cells) const;
	/** Remembers a gesture of the player (its zone is looked at again later). Returns the Id of its event. */
	int32 RecordIntervention(FEvoIntervention Gesture);
	float MeasureWorld(EEvoWorldMeasure Measure) const;
	float MeasureSpecies(const FEvoSpecies& S, EEvoSpeciesMeasure Measure) const;
	/** Titles held by a species: index in the definition, record. */
	TArray<TPair<int32, float>> GetSpeciesTitles(int32 SpeciesId) const;

	// ---------------------------------------------------------------- Archetypes

	int32 GetNumArchetypes() const { return Archetypes.Num(); }
	const UEvoSpeciesArchetype* GetArchetype(int32 Index) const { return RawArchetypes.IsValidIndex(Index) ? RawArchetypes[Index] : nullptr; }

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

	// Shaping the planet (EvoSimulationTerrain.cpp). Compute* and Describe* change nothing: previews use the code of the gesture.
	/** Altitudes one pass of a sculpting brush gives to Cells. Amount: height, largest step (flatten) or share (smooth). */
	void ComputeSculpt(TConstArrayView<int32> Cells, TConstArrayView<float> Weights, EEvoSculptMode Mode, float Amount, float Reference, TArray<float>& OutAltitudes) const;
	/** Sets altitudes, then moves the animals caught by the water to land within reach. Returns those that drown. */
	int32 ApplyAltitudes(TConstArrayView<int32> Cells, TConstArrayView<float> Altitudes);
	/** Altitudes (relative to the sea) of the whole planet for another sea level. */
	void ComputeSeaLevel(float NewLevel, TArray<float>& OutAltitudes) const;
	/** Moves the sea of the whole planet (0 = level of the start). Lossless: the relief comes back with the old level. Returns the drowned. */
	int32 SetSeaLevel(float NewLevel);

	UFUNCTION(BlueprintPure, Category = "Evolution|Planet")
	float GetSeaLevel() const { return SeaLevel; }

	/** Metres of one unit of altitude (what the interface shows). */
	UFUNCTION(BlueprintPure, Category = "Evolution|Planet")
	float GetMetersPerAltitude() const;

	/** Connected lands of a relief. */
	int32 CountLands(const TArray<float>& Altitudes) const;
	/** Shores, ridges and passages a change of altitudes would move. */
	void DescribeRelief(TConstArrayView<int32> Cells, TConstArrayView<float> NewAltitudes, FEvoStakes& Stakes) const;
	/** Who lives in the cells of the stakes. */
	void DescribeResidents(FEvoStakes& Stakes) const;

	// Editing the living world (EvoSimulationEdition.cpp).
	/** Moves the lasting climate of the cells towards a temperature and / or a humidity (Share of the gap per pass). */
	void SetClimateTowards(TConstArrayView<int32> Cells, TConstArrayView<float> Weights, const float* TargetTemperature, const float* TargetHumidity, float Share);
	/** Temperature and humidity a cell tends to once rain, fires and experiments are over. */
	float GetSettledTemperature(int32 Cell) const;
	float GetSettledHumidity(int32 Cell) const;
	FEvoCellSettings GetCellSettings(int32 Cell) const;
	/** Plants a food (bPlanted) or a land feature: cover added, where the place suits it. Negative: uproots. */
	void Plant(FName Id, TConstArrayView<int32> Cells, TConstArrayView<float> Weights, float Amount);
	const TArray<FEvoPlanting>& GetPlantings() const { return Plantings; }
	const FEvoPlanting* FindPlanting(FName Id) const;
	float GetPlantingCover(FName Id, int32 Cell) const;
	FText GetPlantingName(const FEvoPlanting& P) const;
	/** 0..1: what the place allows for a planting. */
	float GetPlantingSuitability(const FEvoPlanting& P, int32 Cell) const;
	/** Tree cover the climate of a cell keeps. */
	float GetTreeCapacity(int32 Cell) const { return ComputeTreeCapacity(Cell); }
	const UEvoLandFeature* GetFeature(int32 Index) const { return Features.IsValidIndex(Index) ? Features[Index].Get() : nullptr; }
	/** True if at least one living animal can feed on this food (observation, never read by the model). */
	bool HasConsumer(int32 FoodIndex) const;

	// --- Levers of the world (phase 7E-3, EvoSimulationLevers.cpp): the player changes the milieu, never a lineage ---
	/** Sky and calendar in force: the player's levers, or the config's values. */
	float GetSeasonTilt() const;
	float GetDaySeconds() const;
	float GetYearSeconds() const;
	/** Share of the year at a step (0..1), with the length and the shift the levers set. */
	float GetYearPhase(int64 Step) const;
	/** Year the planet is in (1: the first), without a jump when the levers change its length. */
	int32 GetYear() const { return GetYearAt(StepCount); }
	int32 GetYearAt(int64 Step) const { return 1 + FMath::Max(0, FMath::FloorToInt32(GetYears(Step))); }
	/** Step nearest to a time of the simulation, in seconds. */
	int64 GetStepAt(float Time) const;
	/** Month of its year where a place stands: 0 early spring, 1 mid spring... 11 late winter (INDEX_NONE: no season there). */
	int32 GetSeason(int32 Cell, float YearPhase) const;
	/** Season of a place in words ("late summer"), its longest day in the heart of the summer. Empty without tilt, and close to the
	 *  equator of the sun where the year hardly shows. */
	FText DescribeSeason(int32 Cell) const { return DescribeSeason(Cell, WorldFields.YearPhase); }
	/** The same at another moment of the year (GetYearPhase). */
	FText DescribeSeason(int32 Cell, float YearPhase) const;
	const FEvoSkyLevers& GetSkyLevers() const { return SkyLevers; }
	/** Sets the sky and the calendar (a value at 0 or below: the config's). The sun and the year stay where they are (the shifts
	 *  absorb the change of length); sun, light and wind are computed again at their own step. */
	void SetSky(float SeasonTilt, float DaySeconds, float YearSeconds);
	/** Lasting wind factor (1: as the belts blow), weather tendency (-1 clear skies to +1 wet) and painted share of a ground kind. */
	float GetWindSetting(int32 Cell) const { return WindSetting.IsValidIndex(Cell) ? WindSetting[Cell] : 1.f; }
	float GetWeatherSetting(int32 Cell) const { return WeatherSetting.IsValidIndex(Cell) ? WeatherSetting[Cell] : 0.f; }
	float GetGroundPaint(int32 Kind, int32 Cell) const { return GroundPaint.IsValidIndex(Kind) && GroundPaint[Kind].IsValidIndex(Cell) ? GroundPaint[Kind][Cell] : 0.f; }
	/** Moves the lasting wind factor or weather tendency of the cells towards a target: Share of the gap per pass, times the weight.
	 *  The field follows at once, at its own step (even paused). */
	void SetWindTowards(TConstArrayView<int32> Cells, TConstArrayView<float> Weights, float Target, float Share);
	void SetWeatherTowards(TConstArrayView<int32> Cells, TConstArrayView<float> Weights, float Target, float Share);
	/** Paints a ground kind (index in the substrate settings; INDEX_NONE gives the ground back to its rules): its share moves towards
	 *  Amount, the other painted kinds give way. The substrate and its effects follow at once. */
	void PaintGround(TConstArrayView<int32> Cells, TConstArrayView<float> Weights, int32 Kind, float Amount, float Share);
	int32 FindSubstrateKind(FName Id) const;
	/** Emissions of the experiment zones in a cell (rebuilt with the zones): ambient noise and degrees added to the felt temperature. */
	float GetZoneNoise(int32 Cell) const { return ZoneNoise.IsValidIndex(Cell) ? ZoneNoise[Cell] : 0.f; }
	float GetZoneHeat(int32 Cell) const { return ZoneHeat.IsValidIndex(Cell) ? ZoneHeat[Cell] : 0.f; }
	/** Per cell levers by Id ("Wind", "Weather", "Ground.<kind>"), only those touched (saves and models of planets). */
	void CaptureCellLevers(TArray<FEvoModelLayer>& Out) const;
	void RestoreCellLevers(const TArray<FEvoModelLayer>& In);

	void AddTemperatureOffset(TConstArrayView<int32> Cells, TConstArrayView<float> Weights, float DeltaCelsius, bool bTransient);
	void AddHumidityOffset(TConstArrayView<int32> Cells, TConstArrayView<float> Weights, float Delta);
	/** MaxFraction: density sown (share of the maximum biomass) the cells are never filled beyond. */
	void AddBiomass(TConstArrayView<int32> Cells, TConstArrayView<float> Weights, float CapacityFraction, float MaxFraction = 1.f);

	void AddFertility(TConstArrayView<int32> Cells, TConstArrayView<float> Weights, float Delta);
	/** Removes a fraction of the plants (fire). */
	void BurnPlants(TConstArrayView<int32> Cells, TConstArrayView<float> Weights, float Fraction);

	/** Dense forest: raises the tree cover of a zone (the climate then keeps it or lets it decline). */
	void GrowTrees(TConstArrayView<int32> Cells, TConstArrayView<float> Weights, float Amount, float MaxCover = 1.f);

	/** Starts a zone of temporary conditions around its centre cell (radius in cells); returns its Id. */
	int32 AddExperimentZone(const FEvoExperimentZone& Zone);

	/** Starts a temporary selection on a lineage (never a mutation). */
	void AddBlessing(const FEvoBlessing& Blessing);

	UFUNCTION(BlueprintPure, Category = "Evolution|Experiments")
	const TArray<FEvoExperimentZone>& GetExperimentZones() const { return Zones; }
	/** The twin colonies the player settled last (none, or two). */
	const TArray<FEvoColony>& GetColonies() const { return Colonies; }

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

	/** What an impact would dig, without touching anything: cells, their new altitudes, and how far each stands from the centre (1: edge of
	 *  the crater, nothing survives under it). */
	/** Heat at the heart of an impact (degrees, passing), and how far it burns, in radii of the crater. */
	static constexpr float ImpactHeat = 30.f;
	static constexpr float ImpactSpread = 1.6f;
	void ComputeImpact(int32 CenterCell, float RadiusCells, float CraterDepth, TArray<int32>& OutCells, TArray<float>& OutAltitudes, TArray<float>& OutReach) const;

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
	/** Same without writing an event: the caller keeps the victims per species (strokes of the editor, told once). */
	void TakeEventCause(TArray<int32>& OutVictims);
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
	void RefreshTerrain(TConstArrayView<int32> Cells);
	int32 ResolveFlooded(TConstArrayView<int32> Cells);

	// Climate and plants (EvoSimulationClimate.cpp)
	void RecomputeWaterInfluence();
	void UpdateClimate(float Dt);
	void UpdatePlants(float Dt);
	/** Tree cover and fruit (every UEvoSimulationConfig::TreeUpdateInterval steps). */
	void UpdateTrees(float Dt);
	void UpdateFactors(float Dt);

	// Fields of the world (EvoSimulationFields.cpp, phase 7E)
	void AllocateFields();
	/** Every field computed at the current step (new game). */
	void StartFields();
	void SaveFields(TArray<FEvoFieldSave>& Out) const;
	/** Saved channels found again by Id; pure fields rebuilt at their last step; nothing emitted, carried or drawn. */
	void RestoreFields(const TArray<FEvoFieldSave>& Saved);
	/** Calendar, wind and weather when their period comes (before the climate). */
	void UpdateFieldsBeforeClimate();
	/** Substrate, felt temperature and ambient noise (after the climate, plants and trees). */
	void UpdateFieldsAfterClimate();
	/** Sun and light, noise and heat of the living at the start of the step, scents laid and carried: what every decision reads. */
	void UpdateFieldsBeforeDecisions(float Dt);
	/** The relief changed (gesture, sea level, even paused): fields that depend on it again, at their own step. */
	void InvalidateTerrainFields();
	void UpdateSun(int64 Step);
	void RefreshSlope();
	void ComputeWindField(int64 Step);
	void ComputeWeatherField();
	void ComputeDaylight();
	void ComputeSubstrate();
	void MixSubstrateEffects();
	void ComputeFeltTemperature();
	void ComputeAmbientNoise();
	/** A call or a cry: noise in its cell and layer for the next step. */
	void DepositCall(const FEvoCreature& C, EEvoCreatureAction Action);
	double GetFieldTime(int64 Step) const;
	/** Years gone at a step, with the length and the shift the levers set. */
	double GetYears(int64 Step) const;
	FEvoWorldFields WorldFields;
	bool bAmbientDirty = false;

	// Food web (EvoSimulationEcology.cpp)
	/** Copies the food resources of the config (grass and fruit when it lists none) and resolves their traits. */
	void LoadFoods();
	/** Carcasses rot into soil nutrients, produced foods grow back towards their capacity (with the plants). */
	void UpdateFoods(float Dt);
	/** Fills the stocks of produced foods to their capacity (new game, or foods a save did not hold: Restored[F] false). */
	void FillProducedFoods(const TArray<bool>* Restored = nullptr);
	TArray<float>& GetFoodLayer(int32 FoodIndex);
	/** Diet scale (archetype plant efficiency) and digestion of a body for a food; false if it does not eat it at all. */
	bool GetFoodDigestion(const FEvoPhenotype& Phenotype, int32 ArchetypeIndex, int32 FoodIndex, float& OutDietScale, float& OutDigestion, float ExtraDigestion = 0.f) const;
	/** Leaves the remains of a dead creature in its cell (Fraction: share of the body not eaten by its hunter). */
	void DepositCarcass(const FEvoCreature& Creature, float Fraction);
	float ComputeNaturalHumidity(int32 Cell) const;
	/** Plantings of the config (planted foods, then land features), without any cover. */
	void LoadPlantings();
	void UpdatePlantings(float Dt);
	/** Combined effect of the land features per cell (empty arrays without any feature planted: no cost, no change). */
	void RefreshFeatureLayers();
	float EvaluateDrivers(const TArray<FEvoFoodDriver>& Drivers, int32 Cell) const;
	float ComputeBaseTemperature(int32 Cell) const;
	float ComputePlantCapacity(int32 Cell) const;
	float ComputeTreeCapacity(int32 Cell) const;
	/** Trees at their capacity and full of fruit (new worlds, older saves). */
	void InitializeTrees();
	void ClassifyBiomes();
	void ClassifyBiomes(int32 First, int32 Last);
	void SettleClimate(int32 Iterations);

	bool bPreview = false;
	bool bBackdrop = false;
	float FrameGoal = -1.f;
	FEvoGameSetup Setup;
	FEvoPlanetModel StartModel;
	FEvoPlanetGenParams PlanetParams;
	void ChoosePlanet(FName World);

	// Individuals (EvoSimulationLife.cpp)
	FEvoSpecimenRecord MakeSpecimenRecord(const FEvoCreature& C, EEvoSpecimenKind Kind, float Value) const;
	void OfferSpecimen(FEvoSpecies& S, const FEvoCreature& C, EEvoSpecimenKind Kind, float Value, bool bAlways);
	void RememberBirth(const FEvoCreature& C);
	void RememberDeath(const FEvoCreature& C);
	/** Records where the changes of structure of a newborn's body graph start (observation only). */
	void RecordBodyChanges(const FEvoCreature& C);
	FEvoLifeRegistry Life;

	// Chronicle (EvoSimulationChronicle.cpp)
	void UpdateChronicle();
	void DescribeDirectEffects(FEvoIntervention& Gesture) const;
	void LookBack(FEvoIntervention& Gesture);
	const FEvoEvent* FindRuleEvent(const FEvoWorldRule& Rule, int32 SinceEventId) const;
	bool MeetsWorldRule(const FEvoWorldRule& Rule, int32 SinceEventId, int32& OutEventId, float& OutValue) const;
	FEvoEvent* FindMutableEvent(int32 EventId);
	FEvoChronicleState Chronicle;

	// Research (EvoSimulationResearch.cpp)
	void RefreshResearch();
	void UpdateCapacityFactor();
	void UpdateResearch(float Seconds);
	void AcquireNode(const FEvoResearchNode& Node);
	/** Genetic distance over the genes that can vary on this planet. */
	float GenomeDistance(const float* A, const float* B) const;
	float GenomeDistance(const FEvoGenome& A, const FEvoGenome& B) const { return GenomeDistance(A.Genes, B.Genes); }
	void TrackBirth(const FEvoCreature& Child, const TBitArray<>& ParentCarries);
	void RecordTraitEvent(const FEvoTraitSpread& Spread, int32 Cell, int32 Count);
	FEvoResearchState Research;
	FEvoLifeCensus ResearchCensus;
	/** Bits of the genes and modules no mutation touches yet. */
	uint64 GeneLocks = 0;
	uint32 ModuleLocks = 0;
	/** Structural operations of the body graph research has not opened yet (bits of EEvoBodyOperation). */
	uint32 BodyLocks = 0;
	int32 PlanetCapacity = 2000;
	float CapacityFactor = 1.f;

	// Creatures (EvoSimulationCreatures.cpp)
	void RebuildOccupancy();
	void RebuildCellLists();
	void UpdateCreatures(float Dt);
	/** What one animal carries from one part of its step to the next. */
	struct FLivingStep
	{
		int32 Index;
		float Dt;
		const FEvoCreatureTuning& Tuning;
		const UEvoSpeciesArchetype* Archetype;
		/** Setting of the session on every energy spent. */
		float BurnScale;
		/** What the world does to it where it stands: worked out ahead, or here if something moved it since. */
		const FEvoPerformance* Here = nullptr;
		FEvoPerformance Moved;
		/** Energy per second: at rest, in all, and the part spent on movement and effort. */
		float Basal = 0.f;
		float Burn = 0.f;
		float MovementBurn = 0.f;
		/** Weight held in the free limbs, as a share of the body. */
		float Load = 0.f;
		/** Food eaten during the step. */
		int32 Food = INDEX_NONE;
	};
	/** The parts of an animal's step, in this order (UpdateCreatures). Those that return a bool answer false when it died. */
	void AgeCreature(FEvoCreature& C, float Dt);
	bool KeepInHabitat(FEvoCreature& C);
	bool FeelEnvironment(FEvoCreature& C, FLivingStep& Step);
	void UseLimbs(FEvoCreature& C, FLivingStep& Step);
	void AdvanceMove(FEvoCreature& C, FLivingStep& Step);
	void EatInCell(FEvoCreature& C, FLivingStep& Step);
	void HuntIfHungry(const FLivingStep& Step);
	void BreedIfReady(const FLivingStep& Step);
	void ThinkIfDue(const FLivingStep& Step);
	void SettleStep(const FLivingStep& Step);
	/** Food of its cell its body makes the most of, among those left there (INDEX_NONE: nothing worth eating). */
	int32 ChooseMeal(FEvoCreature& C, FEvoMeal& OutMeal) const;
	/** Energy under which a hunter looks for prey. */
	static float GetHungerLevel(const FEvoCreature& C, const UEvoSpeciesArchetype& Archetype);
	void ChooseDestination(FEvoCreature& Creature);
	bool Compatible(const FEvoCreature& A, const FEvoCreature& B) const;
	const FEvoCreature* FindMate(const FEvoCreature& Parent) const;
	void TryReproduce(int32 ParentIndex);
	void TryHunt(int32 HunterIndex);
	void Flee(FEvoCreature& Prey, int32 FromCell);
	int32 AddCreature(int32 SpeciesId, const FEvoGenome& Genome, int32 Cell, int32 Generation, float EnergyFraction, int32 ParentId = INDEX_NONE, float MutationDistance = 0.f, uint8 Layer = 0, const FEvoPhenotype* Developed = nullptr);
	/** Moves a creature to another habitat layer of its cell (keeps the per-cell canopy counts right). */
	void UpdateEcology(float Dt);
	void TrackMove(FEvoCreature& C, int32 Destination);
	void DetectMigrations();
	void ObserveAbility(const FEvoCreature& C, EEvoAdaptation Ability);
	void Infect(FEvoCreature& C, bool bContact);
	bool IsNight(int32 Cell) const;
	/** Success of hunts in a cell: experiment zones and planted cover. */
	float HuntingAt(int32 Cell) const { return ZoneHunting[Cell] * (FeatureHunting.IsValidIndex(Cell) ? FeatureHunting[Cell] : 1.f); }
	void AdjustLayer(const FEvoCreature& C, int32 Delta);
	void SetCreatureLayer(FEvoCreature& Creature, uint8 Layer);
	/** Starts a move: to a neighbour in the same layer, or up / down in the same cell. */
	void StartMove(FEvoCreature& Creature, int32 TargetCell, uint8 TargetLayer);
	bool CanLandGlide(const FEvoCreature& Creature, int32 Target, uint8 TargetLayer) const;
	void RecordGlide(const FEvoCreature& Creature, int32 LaunchCell);
	/** Creatures / predators of one habitat layer of a cell. */
	int32 GetLayerPredators(int32 Cell, uint8 Layer) const { return LayerPredators[Layer][Cell]; }
	/** True if a creature of that layer can stand in the cell (walkable ground, or a canopy). */
	bool IsLayerOpen(int32 Cell, uint8 Layer) const;
	// Free limbs (EvoSimulationActions.cpp)
	/** The one path that moves an animal to another cell or layer: counts, crowding and the young it holds go together. */
	void RelocateCreature(FEvoCreature& C, int32 NewCell, uint8 Layer);
	/** Phases of what the limbs do: reaching, closing (the stock is debited, the young taken), holding; releases. */
	void UpdateAction(FEvoCreature& C, float Dt);
	/** Eats from the hand when hungry; true if it ate (no other meal this step). */
	bool EatFromHand(FEvoCreature& C, float Dt);
	/** After a decision to leave: takes one of its young, or a handful of the food it was eating. */
	void ConsiderTaking(FEvoCreature& C, int32 MealFood);
	bool StartTakeFood(FEvoCreature& C, int32 FoodIndex);
	bool StartTakeYoung(FEvoCreature& C, int32 YoungIndex);
	bool CanTakeYoung(const FEvoCreature& Carrier, const FEvoCreature& Young) const;
	/** Lets go of what it holds: food back to its stock up to its room (the rest is lost), a young put down. */
	void DropLoad(FEvoCreature& C);
	void ReleaseYoung(FEvoCreature& Carrier);
	/** Room left in the stock of a food in a cell. */
	float GetFoodRoom(int32 FoodIndex, int32 Cell) const;
	/** Pair of the body graph holding a load (the free pair with the best grasp; 0: unknown). */
	uint8 GetHoldingPair(const FEvoCreature& C) const;
	/** Milestones of body forms (observation only): at a viable birth, on a first use. */
	void ObserveBirthMilestones(const FEvoCreature& Child, uint8 ParentForms);
	void ObserveMilestoneUse(const FEvoCreature& C, uint8 Form);
	void RecordMilestone(const FEvoCreature& C, int32 Form, EEvoMilestoneStage Stage, const FEvoMilestoneMeasure& Measure);
	void RebuildMilestoneSeen();
	FEvoCarryLedger CarryLedger;
	/** Forms and stages recorded already (bit Form * 3 + Stage), from Life.Milestones. */
	uint16 MilestoneSeen = 0;

	/** CarcassFraction: share of the body left as a carcass (a hunter eats the rest). */
	void KillCreature(FEvoCreature& Creature, int32 Cause, float CarcassFraction = 1.f);
	void KillCreature(FEvoCreature& Creature, EEvoDeathCause Cause, float CarcassFraction = 1.f) { KillCreature(Creature, EvoDeath::Fixed(Cause), CarcassFraction); }
	void RemoveDeadCreatures();
	/** An animal died since the last removal (KillCreature is the only way to die). */
	bool bDeadToRemove = false;
	const FEvoCreatureTuning& GetTuning(int32 ArchetypeIndex) const;
	/** Performance of a phenotype in a cell against the environment factors (what metabolism and decisions use). */
	void EvaluateEnvironment(const FEvoPhenotype& Phenotype, int32 Cell, FEvoPerformance& Out) const;
	/** Stress and comfort offset of one factor in a cell: the terms of EvaluateEnvironment and ComputeAvoidance. */
	void EvaluateFactor(const FEvoPhenotype& Phenotype, int32 Factor, int32 Cell, float Shelter, float& OutStress, float& OutComfort, bool& bOutAbove) const;
	/** Avoidance alone (FEvoPerformance::Avoidance), for the many cells a decision compares. */
	float ComputeAvoidance(const FEvoPhenotype& Phenotype, int32 Cell) const;
	/** What the body of this animal gets out of each food (EvaluateFoodAccess in the layer of the food), worked out again only
	 *  when the rules of the foods change. */
	const FEvoMeal* GetMeals(FEvoCreature& C) const;
	/** EvaluateFoodAccess, reduced to what a meal needs. */
	FEvoMeal EvaluateMeal(const FEvoPhenotype& P, int32 ArchetypeIndex, int32 FoodIndex, int32 Cell, uint8 Layer) const;
	/** Fingerprint of every setting GetMeals depends on, taken at the start of each step: settings may change during a game. */
	uint32 ComputeMealRules() const;
	uint32 MealRules = 1;
	/** Environment and heat of every animal where it stands at the start of the step, worked out in parallel. */
	struct FPrepared
	{
		int32 Cell = INDEX_NONE;
		float BodyHeat = 0.f;
		FEvoPerformance Here;
	};
	TArray<FPrepared> Prepared;
	int64 PreparedStep = -1;
	void PrepareCreatures();
	/** Weight and range of the genes that count in distances, gathered at the start of a step and set only during it. */
	TOptional<FEvoGeneScales> GeneScales;
	/** Body mass to the power 0.75, which the heat given off follows. */
	static float ComputeHeatMass(float BodyMass);
	bool IsWalkable(int32 Cell) const;
	int32 FindSpawnCell(bool bPreferCoast);

	// Statistics (EvoSimulationStats.cpp)
	void UpdateStatistics(bool bRecordHistory);
	void UpdateSpeciation();
	FText GenerateSpeciesName(int32 ArchetypeIndex);

public:
	/** Syllables of the names of species. Draw: a number from 0 to the one given, excluded; asked for three times, always in the same order. */
	static FString ComposeSpeciesName(const UEvoSpeciesArchetype* Archetype, TFunctionRef<int32(int32)> Draw);

private:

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

	/** Plain copies of the pointers above for what is read thousands of times per step: in the editor each read of an object
	 *  pointer resolves a handle. The properties above keep the objects alive; set together with them. */
	const UEvoSimulationConfig* RawConfig = nullptr;
	TArray<const UEvoSpeciesArchetype*> RawArchetypes;
	TArray<const UEvoFoodResource*> RawFoods;
	/** Module gliding asks for, found by name when a game starts (checked against the name at each use). */
	int32 GlideModule = INDEX_NONE;
	int32 GetGlideModule(FName Module) const;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UEvoLandFeature>> Features;

	/** Per food: its own stock layer (carcasses; empty for grass and fruit, which use Biomass and Fruit). */
	TArray<TArray<float>> FoodStocks;
	/** Per food: index of its digestion trait in phenotypes (INDEX_NONE: DefaultDigestion). */
	TArray<int32> FoodTraits;
	/** Per habitat layer: the foods eaten there. */
	TArray<TArray<int32>> LayerFoods;
	/** Per habitat layer: the foods limbs pull out of another layer from there. */
	TArray<TArray<int32>> ExtractFoods;
	int32 CarcassFood = INDEX_NONE;
	/** Trait read as the regulation of the body's heat (FEvoThermalSettings::RegulationTrait), INDEX_NONE if the genome lacks it. */
	int32 RegulationTrait = INDEX_NONE;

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
	/** Observation, never read by the model. */
	int32 LastTickSteps = 0;
	double LastTickMs = 0.0;
	/** What the game thread needs per frame besides the steps (milliseconds, smoothed), and the time left to the steps. */
	double RestOfFrameMs = 0.0;
	/** Time the render thread or the graphics card needs for a frame, single late frames smoothed out. */
	double DrawingMs = 0.0;
	double ComputeFrameBudget();
	double DroppedSeconds = 0.0;
	FEvoStepProfile* StepProfile = nullptr;
	bool bExperiment = false;
	double NextStatsTime = 0.0;
	double NextHistoryTime = 0.0;
	float SplitSeconds = 0.f;
	bool bPauseAfterSplit = false;
	double NextSpeciationTime = 0.0;
	FEvoSpeciationDiagnostics SpeciationDiagnostics;
	FEvoConceptionDiagnostics ConceptionDiagnostics;
	double NextSelectionReportTime = 0.0;
	/** Sum, over the time of the planet, of the number of established species: what they were worth, whoever reads it and whenever. */
	double EstablishedSpeciesSeconds = 0.0;
	float CurrentHistoryInterval = 2.f;
	float GlobalTemperatureDrift = 0.f;
	float ClimateDriftRate = 0.f;
	float ClimateDriftMax = 15.f;

	// Cell layers (structure of arrays).
	TArray<float> Altitude;
	/** Sea level chosen by the player (altitude units) and height of the ground from the level of the start (empty while it never moved). */
	float SeaLevel = 0.f;
	TArray<float> Ground;
	TArray<float> BaseTemperature;
	TArray<float> Temperature;
	TArray<float> TemperatureOffset;
	TArray<float> TransientTemperature;
	TArray<float> Humidity;
	TArray<float> HumidityOffset;
	/** Lasting humidity set by the player (empty until then). */
	TArray<float> HumiditySetting;
	/** Levers of the world (phase 7E-3): sky and calendar, lasting wind factor, weather tendency and painted ground per cell (empty
	 *  until touched; GroundPaint: one layer per substrate kind). Saved (version 18), part of the models of planets. */
	FEvoSkyLevers SkyLevers;
	TArray<float> WindSetting;
	TArray<float> WeatherSetting;
	TArray<TArray<float>> GroundPaint;
	/** Emissions of the experiment zones (rebuilt with them): ambient noise and felt degrees per cell, scent laid per second. */
	TArray<float> ZoneNoise, ZoneHeat;
	struct FZoneScent { int32 Cell = INDEX_NONE; int32 Channel = INDEX_NONE; float Rate = 0.f; };
	TArray<FZoneScent> ZoneScents;
	TArray<FEvoPlanting> Plantings;
	TArray<float> FeatureHunting, FeatureDisease, FeatureStress, FeatureGrass;
	mutable TBitArray<> Consumers;
	mutable int64 ConsumersStep = -1;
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
	TArray<int32> LandCells;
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
	TArray<float> ScratchWeights;
};
