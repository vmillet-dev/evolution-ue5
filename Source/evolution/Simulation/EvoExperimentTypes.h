// Evolution — experiments of the player: zones, blessings, twin colonies and the comparison of two populations.

#pragma once

#include "CoreMinimal.h"
#include "Core/EvoTypes.h"
#include "Genetics/EvoGenome.h"
#include "EvoExperimentTypes.generated.h"

/** The last paired release. Totals include individuals that died or dispersed. */
USTRUCT()
struct FEvoColony
{
	GENERATED_BODY()

	UPROPERTY() int32 SpeciesId = INDEX_NONE;
	UPROPERTY() int32 Cell = INDEX_NONE;
	UPROPERTY() float Start = 0.f;
	UPROPERTY() int32 Founders = 0;
	UPROPERTY() int32 Births = 0;
	UPROPERTY() int32 Deaths = 0;
	UPROPERTY() TMap<FName, float> Meals;
	UPROPERTY() TMap<int32, int32> DeathsByCause;
	UPROPERTY() double Lived = 0.0;
	UPROPERTY() double TemperatureSeconds = 0.0;
	UPROPERTY() double HumiditySeconds = 0.0;
};

/** What sets apart the two populations of a comparison. */
UENUM(BlueprintType)
enum class EEvoComparedBy : uint8
{
	/** Twin colonies the player settled, followed since. */
	Colonies,
	/** Two lands. */
	Lands,
	/** Inside and outside an experiment zone. */
	Zone
};

/** One population of a species in the comparison screen (vision 13.3): where it lives and what it became. */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoPopulationGroup
{
	GENERATED_BODY()

	/** Land mass or experiment zone it was grouped by. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") FText Place;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") int32 Count = 0;
	/** Young (below maturity) per adult: how fast it reproduces now. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") float YoungPerAdult = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") float EnergyRatio = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") float SickShare = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") float MeanAge = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") float Temperature = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") float Humidity = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") EEvoBiome Biome = EEvoBiome::Plain;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") float MeanGeneration = 0.f;
	FEvoGeneVector Genes;
	int32 SurvivingFounders = 0;
	FEvoColony History;
	/** Where it was settled; otherwise where most of it stands. */
	int32 HomeCell = INDEX_NONE;
	/** The cell where most of it stands now, and one of those there (INDEX_NONE: nobody left). */
	int32 CrowdCell = INDEX_NONE;
	int32 Someone = INDEX_NONE;
};

/** Two populations of a species side by side (two lands, or inside and outside an experiment zone). */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoPopulationComparison
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Evolution") FEvoPopulationGroup A;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") FEvoPopulationGroup B;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") EEvoComparedBy By = EEvoComparedBy::Lands;
	/** Genetic distance between the mean genomes of the two groups (the speciation threshold uses the same measure). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") float Divergence = 0.f;
	/** Genes that differ most, largest first. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") TArray<FName> TopGenes;
};

/**
 * A zone whose conditions the player sets for a while (vision 7.2: ecological laboratory, sanctuary, darkness,
 * glaciation). Not a cage: animals come and go, the zone only shifts the conditions inside. Saved (version 11).
 */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoExperimentZone
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Evolution") int32 Id = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") int32 CenterCell = INDEX_NONE;
	/** Derived footprint, rebuilt on load. Multiple zones may cover the same cell. */
	TSet<int32> Cells;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") float RadiusCells = 2.f;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") FText Label;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") FLinearColor Color = FLinearColor::White;
	/** Degrees added to the target temperature, humidity added to the target humidity, while the zone lasts. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") float TemperatureOffset = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") float HumidityOffset = 0.f;
	/** Multiplier of the regrowth of plants and produced foods. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") float FoodGrowth = 1.f;
	/** Multiplier of the success of hunts on prey inside (0 = sanctuary). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") float HuntingFactor = 1.f;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") float Competition = 1.f;
	/** Counts as night for every animal inside (shade: night vision matters). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") bool bDarkness = false;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") float Duration = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") float Remaining = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") float StartTime = 0.f;
	/** Set by the Lab (adjustable experiment), not by a power. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") bool bExperiment = false;
	/** Ice front (above 0): the zone starts at this radius, advances to RadiusCells, holds, then retreats before the end. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") float FrontStart = 0.f;
	/** Fertility left in the ground the front uncovers (moraines): a lasting trace. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") float Moraine = 0.f;
	/**
	 * Emissions of the fields while the zone lasts (at full falloff weight; older saves: none): ambient noise added,
	 * scent laid per second on a channel of the scent field (by Id), degrees added to the felt temperature.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") float NoiseEmission = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") FName ScentChannel;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") float ScentEmission = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") float HeatEmission = 0.f;

	float GetCurrentRadius() const
	{
		if (FrontStart <= 0.f || Duration <= 0.f) { return RadiusCells; }
		const float T = FMath::Clamp(1.f - Remaining / Duration, 0.f, 1.f);
		const float Advance = T < 0.4f ? T / 0.4f : T > 0.6f ? (1.f - T) / 0.4f : 1.f;
		// Whole steps of a quarter of a cell: the layers are only rebuilt when the front really moves.
		return FMath::Max(0.6f, FMath::FloorToFloat(4.f * FMath::Lerp(FrontStart, RadiusCells, Advance)) / 4.f);
	}
};

/**
 * Temporary artificial selection on a lineage (vision 7.3, "favour the fast ones"): members whose gene lies on the
 * favoured side of the species mean reproduce at a lower energy, the others at a higher one. It acts only on the
 * variation already present: never a mutation. Costly, temporary and shown. Saved (version 11).
 */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoBlessing
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Evolution") int32 LineageId = INDEX_NONE;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") FName Gene;
	/** +1 favours high values of the gene, -1 low ones. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") float Direction = 1.f;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") float Strength = 0.3f;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") float Duration = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") float Remaining = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") FText Label;
};
