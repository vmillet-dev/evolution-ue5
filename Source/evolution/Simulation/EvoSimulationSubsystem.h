// Evolution — world subsystem owning the simulation state (grid layers, creatures, species, time).

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Core/EvoTypes.h"
#include "Simulation/EvoSimulationTypes.h"
#include "EvoSimulationSubsystem.generated.h"

struct FEvoHexGrid;
struct FEvoSpeciesSpawn;
class UEvoLevelDefinition;
class UEvoSimulationConfig;
class UEvoGenomeConfig;
class UEvoBiomeSet;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FEvoSimulationEvent);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FEvoSpeciesEvent, int32, SpeciesId);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FEvoTimeSpeedEvent, EEvoTimeSpeed, NewSpeed);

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

	UFUNCTION(BlueprintPure, Category = "Evolution|Simulation")
	bool IsRunning() const { return bRunning; }

	UFUNCTION(BlueprintPure, Category = "Evolution|Simulation")
	UEvoLevelDefinition* GetLevel() const { return Level; }

	UFUNCTION(BlueprintPure, Category = "Evolution|Simulation")
	int32 GetSeed() const { return Seed; }

	// ---------------------------------------------------------------- Time

	UFUNCTION(BlueprintCallable, Category = "Evolution|Time")
	void SetTimeSpeed(EEvoTimeSpeed NewSpeed);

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

	UFUNCTION(BlueprintPure, Category = "Evolution|Life")
	bool GetCreatureView(int32 CreatureId, FEvoCreatureView& OutView) const;

	/** Best species count of individuals able to live at Temperature. */
	UFUNCTION(BlueprintPure, Category = "Evolution|Life")
	int32 CountTolerantIndividuals(float Temperature, bool bCold, int32& OutSpeciesId) const;

	/** Nearest creature to a cell within MaxRings (INDEX_NONE if none). */
	UFUNCTION(BlueprintPure, Category = "Evolution|Life")
	int32 FindCreatureNearCell(int32 Cell, int32 MaxRings = 1) const;

	const FEvoSpecies* FindSpecies(int32 SpeciesId) const;
	const FEvoCreature* FindCreature(int32 CreatureId) const;
	const TArray<FEvoCreature>& GetCreatures() const { return Creatures; }
	const TArray<FEvoSpecies>& GetAllSpecies() const { return Species; }

	/** Hands the renderer the deaths since the last call. */
	void ConsumeDeathRecords(TArray<FEvoDeathRecord>& OutRecords);

	// Raw layers for rendering (indexed by cell).
	const TArray<float>& GetAltitudes() const { return Altitude; }
	const TArray<float>& GetTemperatures() const { return Temperature; }
	const TArray<float>& GetHumidities() const { return Humidity; }
	const TArray<float>& GetBiomass() const { return Biomass; }
	const TArray<float>& GetBiomassCapacity() const { return BiomassCapacity; }
	const TArray<uint8>& GetBiomes() const { return Biome; }
	const TArray<uint16>& GetCreatureCounts() const { return CreatureCount; }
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

	/** Registers a new species; returns its id. Empty name = generated. */
	int32 CreateSpecies(const FText& Name, const FEvoGenome& Founder);

	/** Places a group around CenterCell on walkable cells; returns the number spawned. */
	int32 SpawnCreatures(int32 SpeciesId, const FEvoGenome& Genome, int32 CenterCell, int32 Count, float RadiusCells);

	/** Slow global climate change (deg C per simulated minute), stops at +/- MaxDrift. */
	UFUNCTION(BlueprintCallable, Category = "Evolution|Planet")
	void SetClimateDrift(float DegreesPerMinute, float MaxDrift);

	UFUNCTION(BlueprintPure, Category = "Evolution|Planet")
	float GetGlobalTemperatureDrift() const { return GlobalTemperatureDrift; }

	/** Meteor: crater, fire, transient heat, ash fertility; returns the number of victims. */
	int32 ApplyImpact(int32 CenterCell, float RadiusCells, float CraterDepth);

	// ---------------------------------------------------------------- Events

	UPROPERTY(BlueprintAssignable, Category = "Evolution|Events")
	FEvoSimulationEvent OnSimulationStarted;

	UPROPERTY(BlueprintAssignable, Category = "Evolution|Events")
	FEvoSpeciesEvent OnSpeciesAppeared;

	UPROPERTY(BlueprintAssignable, Category = "Evolution|Events")
	FEvoSpeciesEvent OnSpeciesExtinct;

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
	float ComputeBaseTemperature(int32 Cell) const;
	float ComputePlantCapacity(int32 Cell) const;
	void ClassifyBiomes();
	void SettleClimate(int32 Iterations);

	// Creatures (EvoSimulationCreatures.cpp)
	void RebuildOccupancy();
	void UpdateCreatures(float Dt);
	void ChooseDestination(FEvoCreature& Creature);
	void TryReproduce(int32 ParentIndex);
	int32 AddCreature(int32 SpeciesId, const FEvoGenome& Genome, int32 Cell, int32 Generation, float EnergyFraction);
	void KillCreature(FEvoCreature& Creature, EEvoDeathCause Cause);
	void RemoveDeadCreatures();
	float ComputeThermalStress(const FEvoCreatureStats& Stats, float CellTemperature) const;
	/** Squared distance to the comfort centre, in half-widths (0 = ideal, 1 = edge of the range). */
	float ComputeComfortOffset(const FEvoCreatureStats& Stats, float CellTemperature) const;
	bool IsWalkable(int32 Cell) const;
	int32 FindSpawnCell(bool bPreferCoast);

	// Statistics (EvoSimulationStats.cpp)
	void UpdateStatistics(bool bRecordHistory);
	FText GenerateSpeciesName();

	UPROPERTY(Transient)
	TObjectPtr<UEvoLevelDefinition> Level;

	UPROPERTY(Transient)
	TObjectPtr<UEvoSimulationConfig> Config;

	UPROPERTY(Transient)
	TObjectPtr<UEvoGenomeConfig> GenomeConfig;

	UPROPERTY(Transient)
	TObjectPtr<UEvoBiomeSet> BiomeSet;

	TSharedPtr<FEvoHexGrid> Grid;
	FRandomStream Rng;
	int32 Seed = 0;

	bool bRunning = false;
	EEvoTimeSpeed TimeSpeed = EEvoTimeSpeed::Normal;
	EEvoTimeSpeed SpeedBeforePause = EEvoTimeSpeed::Normal;
	double SimTime = 0.0;
	int64 StepCount = 0;
	float Accumulator = 0.f;
	double NextStatsTime = 0.0;
	double NextHistoryTime = 0.0;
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
	/** Total body mass per cell, rebuilt each step (food competition). */
	TArray<float> CellMass;

	int32 TerrainVersion = 0;
	int32 WorldGeneration = 0;
	TArray<int32> ChunkVersions;

	TArray<FEvoCreature> Creatures;
	int32 NextCreatureId = 1;
	TArray<FEvoDeathRecord> PendingDeaths;
	TArray<FEvoSpecies> Species;

	// Scratch buffers reused by searches.
	TArray<int32> ScratchCells;
	TArray<int32> ScratchRings;
	TArray<int32> ScratchFirstSteps;
	TArray<float> ScratchWeights;
};
