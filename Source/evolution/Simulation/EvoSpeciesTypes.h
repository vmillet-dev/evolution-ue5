// Evolution — a species: its lineage, its records and its statistics.

#pragma once

#include "CoreMinimal.h"
#include "Core/EvoTypes.h"
#include "Genetics/EvoGenome.h"
#include "Simulation/EvoLifeTypes.h"
#include "Simulation/EvoSelectionTypes.h"
#include "EvoSpeciesTypes.generated.h"

USTRUCT()
struct FEvoRoute
{
	GENERATED_BODY()

	UPROPERTY() float Time = 0.f;
	UPROPERTY() int32 Generation = 0;
	UPROPERTY() int32 Group = 0;
	UPROPERTY() TArray<int32> Cells;
};

/** Cumulative observed interactions, never inferred from a species' diet alone. */
USTRUCT()
struct FEvoEcologyRecord
{
	GENERATED_BODY()

	UPROPERTY() int32 Discoveries = 0;
	UPROPERTY() int32 Cases = 0;
	UPROPERTY() int32 Transmissions = 0;
	UPROPERTY() int32 Recoveries = 0;
	UPROPERTY() int32 Infestations = 0;
	UPROPERTY() float Drained = 0.f;
	UPROPERTY() int32 PackHunts = 0;
	UPROPERTY() int32 Watches = 0;
	UPROPERTY() int32 HerdMoves = 0;
	UPROPERTY() int32 Dispersals = 0;
	UPROPERTY() float SharedRemains = 0.f;
	/** Islands: arrivals on another land mass (by swimming, flying or walking a new bridge), matings between natives of
	 *  different land masses and their offspring. */
	UPROPERTY() int32 Crossings = 0;
	UPROPERTY() int32 IslandMatings = 0;
	UPROPERTY() int32 IslandOffspring = 0;
	UPROPERTY() float ContestedEnergy = 0.f;
	UPROPERTY() float LastOutbreak = -1000.f;
	UPROPERTY() TArray<FEvoRoute> Routes;
};

/** Kind of key moment in the history of a species. */
UENUM(BlueprintType)
enum class EEvoLineageEventType : uint8
{
	/** Founded by the level or a power. */
	Introduced			UMETA(DisplayName = "Introduced"),
	/** Born by speciation (OtherSpeciesId = parent species). */
	SplitFrom			UMETA(DisplayName = "Split from parent"),
	/** Gave rise to a new species (OtherSpeciesId = daughter species). */
	DaughterSpecies		UMETA(DisplayName = "Daughter species"),
	/** Population reached Value individuals for the first time. */
	PopulationMilestone	UMETA(DisplayName = "Population milestone"),
	/** First individual of the lineage with a new module level (Trait = module, Value = level, CreatureId = that individual). */
	NewTrait			UMETA(DisplayName = "New trait"),
	Extinct				UMETA(DisplayName = "Extinct"),
	Innovation			UMETA(DisplayName = "Innovation")
};

/** One key moment of a species, with the time and the generation it happened at. */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoLineageEvent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	EEvoLineageEventType Type = EEvoLineageEventType::Introduced;

	/** Simulated seconds. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float Time = 0.f;

	/** Highest generation of the species at that moment (0 = unknown, older saves). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 Generation = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 OtherSpeciesId = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 CreatureId = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 Value = 0;

	/** Gene or module concerned (NewTrait: module Id). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	FName Trait;
};

/** Average form of a species at one moment: the ancestor gallery compares these. */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoAncestorForm
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float Time = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 Generation = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 Population = 0;

	/**
	 * Mean genes, rounded mean module levels and mean hue: can be rendered like a creature. Its body graph is the one of a
	 * real member near the centre: a mean of shapes could make a body that never lived.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	FEvoGenome MeanGenome;

	/** The member whose body graph the form shows (INDEX_NONE: the founder's, or older saves). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 RepresentativeId = INDEX_NONE;
};

/** An identified individual kept in the records after its death (first representative of a species...). */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoSpecimen
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 CreatureId = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 ParentId = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 OtherParentId = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 Generation = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float BirthTime = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	FEvoGenome Genome;
};

UENUM(BlueprintType)
enum class EEvoSplitKind : uint8
{
	Unknown, Geographic, Island, Climatic, Ecological, Behavioural
};

/** A species (lineage). Statistics are refreshed periodically by the simulation. */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoSpecies
{
	GENERATED_BODY()

	UPROPERTY() FEvoEcologyRecord Ecology;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 Id = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	FText Name;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	FEvoGenome FounderGenome;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	EEvoSplitKind SplitKind = EEvoSplitKind::Unknown;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float SplitDistance = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float SplitMorphology = 0.f;

	/**
	 * Gap between the bodies of the two groups at the split (save v13): the largest of the differences of mean
	 * bearing pairs (per 4), traction, uprightness and expressed pairs (per 8). Measured only: it does not decide a split
	 * yet (ROADMAP.md, Espèces). 0 in older saves.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float SplitBodyGap = 0.f;

	FText DescribeSplit() const;

	/** Index in the simulation config archetypes (diet, body, look). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 Archetype = 0;

	/** Archetype Id, used to find it again when loading a save. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	FName ArchetypeId;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	EEvoDiet Diet = EEvoDiet::Herbivore;

	/** Species it split from (INDEX_NONE for founders introduced by the player or the level). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 ParentSpeciesId = INDEX_NONE;

	/** Root species of its lineage: every species descending from the same introduced founders shares it. */
	UPROPERTY(BlueprintReadOnly, Category = "Lineage")
	int32 LineageId = INDEX_NONE;

	/** Number of speciations between the root of the lineage and this species. */
	UPROPERTY(BlueprintReadOnly, Category = "Lineage")
	int32 LineageDepth = 0;

	/** Generation reached when the species appeared (1 for introduced species, 0 = unknown, older saves). */
	UPROPERTY(BlueprintReadOnly, Category = "Lineage")
	int32 FoundedGeneration = 1;

	/** First representative: the first founder introduced, or the individual closest to the daughter group at a split. */
	UPROPERTY(BlueprintReadOnly, Category = "Lineage")
	FEvoSpecimen TypeSpecimen;

	/** Remarkable individuals, one per kind (version 12; older saves: from loading on). */
	UPROPERTY(BlueprintReadOnly, Category = "Lineage")
	TArray<FEvoSpecimenRecord> Specimens;

	/** Key moments, oldest first (bounded by UEvoSimulationConfig::MaxLineageEvents). */
	UPROPERTY(BlueprintReadOnly, Category = "Lineage")
	TArray<FEvoLineageEvent> KeyEvents;

	/** Average forms over time, oldest first (bounded: thinned out evenly, the first one is kept). */
	UPROPERTY(BlueprintReadOnly, Category = "Lineage")
	TArray<FEvoAncestorForm> AncestorForms;

	/** Seconds between two ancestor forms (doubles each time the list is thinned out). */
	UPROPERTY(BlueprintReadOnly, Category = "Lineage")
	float AncestorFormInterval = 0.f;

	/** How many of UEvoSimulationConfig::PopulationMilestones were reached. */
	UPROPERTY(BlueprintReadOnly, Category = "Lineage")
	int32 PopulationMilestonesReached = 0;

	/** Per module (config order): bit N set once an individual of the lineage had level N (detects new traits). */
	UPROPERTY(BlueprintReadOnly, Category = "Lineage")
	TArray<int32> SeenModuleLevels;

	/** Legacy (save version 3): leg pairs seen, converted into SeenModuleLevels on load. */
	UPROPERTY()
	int32 SeenLegPairsMask = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	bool bExtinct = false;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float FoundedTime = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float ExtinctTime = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 Population = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 PeakPopulation = 0;

	/** Under this number a species that fell is called in danger: a fifth of its best days, eight animals at least. */
	int32 GetDangerThreshold() const { return FMath::Max(8, PeakPopulation / 5); }

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 MaxGeneration = 1;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 TotalBirths = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	FEvoGeneVector GeneMean;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	FEvoGeneVector GeneMin;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	FEvoGeneVector GeneMax;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	FEvoGeneVector GeneStdDev;

	/** Mean leg pairs (the legs module of ModuleMean, kept for the inspector). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float MeanLegPairs = 2.f;

	/** Mean level of each module (config order). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	TArray<float> ModuleMean;

	/** Mean phenotype traits of the living individuals (genome config order; recomputed, not saved). */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Evolution")
	TArray<float> TraitMean;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float MeanHue = 0.f;

	/** Mean comfort range (deg C). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float MeanColdLimit = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float MeanHeatLimit = 0.f;

	/** Best individuals (deg C). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float BestColdLimit = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float BestHeatLimit = 0.f;

	/** Mean comfort range per environment factor (same order as the simulation config). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	TArray<float> MeanToleranceLow;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	TArray<float> MeanToleranceHigh;

	/** Mean litter size. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float MeanLitterSize = 1.f;

	/** Population curve, one sample every HistoryInterval seconds. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	TArray<float> PopulationHistory;

	/** Mean genes over time (same sampling as PopulationHistory). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	TArray<FEvoGeneVector> GeneHistory;

	/** Deaths by cause since the species appeared. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	TArray<int32> DeathsByCause;

	/** Seconds of simulation between two history samples (may double when history is compacted). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float HistorySampleInterval = 2.f;

	/** Last complete selection report. The next measurement window begins at load. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	FEvoSelectionReport SelectionReport;

	/** Totals of the window in progress. */
	UPROPERTY()
	FEvoSelectionTally SelectionTally;

	// Event detection (version 5). The defaults mean "unknown": older saves get them on load, without events.

	/** One bit per biome (EEvoBiome) where the species has settled (0 = unknown). */
	UPROPERTY(BlueprintReadOnly, Category = "Events")
	int32 ColonizedBiomes = 0;

	/** How many of UEvoSimulationConfig::GenerationMilestones were recorded (INDEX_NONE = unknown). */
	UPROPERTY(BlueprintReadOnly, Category = "Events")
	int32 GenerationMilestonesReached = INDEX_NONE;

	/** Mean genes when the last adaptation was recorded, and when (negative = unknown). */
	UPROPERTY()
	FEvoGeneVector AdaptationReference;

	UPROPERTY()
	float AdaptationReferenceTime = -1.f;

	/** Highest generation when the last adaptation was recorded (negative = unknown). */
	UPROPERTY()
	int32 AdaptationReferenceGeneration = -1;

	/** Foods (bits, last bit = hunting) that already gave it a real share of its energy (-1 = unknown, older saves). */
	UPROPERTY()
	int32 KnownFoods = -1;

	/** Recent high of the population, from which a collapse is measured (0 = unknown), its time and the deaths by cause then. */
	UPROPERTY()
	int32 RecentHighPopulation = 0;

	UPROPERTY()
	float RecentHighTime = 0.f;

	UPROPERTY()
	TArray<int32> RecentHighDeaths;

	/** Biomes reached at the last check but not settled yet (the next check confirms them). */
	int32 PendingBiomes = 0;

	/** The last selection report window already was a population boom. */
	bool bBoomInLastWindow = false;

	/** Cell of the last death (where an extinction happened). */
	int32 LastDeathCell = INDEX_NONE;

	/** Individuals living in the canopy (refreshed with the statistics). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 CanopyPopulation = 0;

	/** One bit per habitat layer (EEvoHabitatLayer) the species has settled in (version 6; 0 = unknown). */
	UPROPERTY(BlueprintReadOnly, Category = "Events")
	int32 ColonizedLayers = 0;

	/** Layers reached at the last check but not settled yet. */
	int32 PendingLayers = 0;

	/** Successful landings, kept even after the first event leaves the bounded history. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 Glides = 0;
};
