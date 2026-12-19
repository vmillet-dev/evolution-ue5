// Evolution — genome value type and derived creature statistics.

#pragma once

#include "CoreMinimal.h"
#include "Core/EvoTypes.h"
#include "EvoGenome.generated.h"

/**
 * A creature genome: up to EvoMaxGenes values in [0, 1], plus two structural / visual traits.
 * Which gene sits at which index is decided by UEvoGenomeConfig::Genes (look genes up by name
 * with UEvoGenomeConfig::FindGene). Small value type, copied freely.
 */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoGenome
{
	GENERATED_BODY()

	FEvoGenome();

	/** Gene values in [0, 1], indexed like UEvoGenomeConfig::Genes. Unused slots are ignored. */
	UPROPERTY(EditAnywhere, Category = "Genome", meta = (ClampMin = "0", ClampMax = "1"))
	float Genes[16];

	/** Structural trait: number of leg pairs (rare mutation). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Genome", meta = (ClampMin = "1", ClampMax = "3"))
	int32 LegPairs = 2;

	/** Lineage colour (hue in [0, 1]); drifts very slowly so a species keeps a recognisable colour. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Genome", meta = (ClampMin = "0", ClampMax = "1"))
	float Hue = 0.33f;

	/** Value of a gene, 0.5 for an index the genome config does not define. */
	FORCEINLINE float Get(int32 Index) const { return (Index >= 0 && Index < EvoMaxGenes) ? Genes[Index] : 0.5f; }
	FORCEINLINE void Set(int32 Index, float Value) { if (Index >= 0 && Index < EvoMaxGenes) { Genes[Index] = FMath::Clamp(Value, 0.f, 1.f); } }
};

static_assert(UE_ARRAY_COUNT(((FEvoGenome*)nullptr)->Genes) == EvoMaxGenes, "FEvoGenome::Genes must hold EvoMaxGenes values");

/** Fixed-size vector of per-gene values (means, deviations...). */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoGeneVector
{
	GENERATED_BODY()

	FEvoGeneVector() { FMemory::Memzero(Values); }

	UPROPERTY(VisibleAnywhere, Category = "Genome")
	float Values[16];

	FORCEINLINE float Get(int32 Index) const { return (Index >= 0 && Index < EvoMaxGenes) ? Values[Index] : 0.f; }
};

/** Comfort range of a creature for one environment factor (in the factor's unit). */
struct FEvoToleranceWindow
{
	float Low = -UE_BIG_NUMBER;
	float High = UE_BIG_NUMBER;
};

/**
 * Statistics derived once from a genome at birth (never stored in saves: recomputed on load).
 * Units: energy points, simulation seconds, cells per second, factor units for tolerances.
 */
struct FEvoCreatureStats
{
	float BodyMass = 1.f;
	float MaxEnergy = 60.f;
	float BaseBurn = 1.f;		// energy / s at rest
	float MoveBurn = 0.5f;		// extra energy / s while walking
	float Speed = 0.5f;			// cells / s
	float EatRate = 4.f;		// biomass / s
	int32 VisionRings = 2;
	float MaturityAge = 14.f;
	float Lifespan = 70.f;
	float ReproCooldown = 9.f;
	int32 LitterSize = 1;		// offspring per birth
	float Defense = 0.f;		// 0..1, lowers the success of predators
	/** Comfort range per environment factor (same order as the simulation config). */
	FEvoToleranceWindow Tolerance[EvoMaxFactors];
};
