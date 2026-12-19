// Evolution — genome value type and derived creature statistics.

#pragma once

#include "CoreMinimal.h"
#include "Core/EvoTypes.h"
#include "EvoGenome.generated.h"

static_assert(EvoGeneCount == 6, "FEvoGenome::Genes array size must match EEvoGene::Count");

/**
 * A creature genome: six readable genes in [0, 1], plus two structural / visual traits.
 * Small value type, copied freely (simulation stores one per creature).
 */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoGenome
{
	GENERATED_BODY()

	FEvoGenome();

	/** Gene values in [0, 1], indexed by EEvoGene. */
	UPROPERTY(EditAnywhere, Category = "Genome", meta = (ArraySizeEnum = "/Script/evolution.EEvoGene", ClampMin = "0", ClampMax = "1"))
	float Genes[6];

	/** Structural trait: number of leg pairs (rare mutation). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Genome", meta = (ClampMin = "1", ClampMax = "3"))
	int32 LegPairs = 2;

	/** Lineage colour (hue in [0, 1]); drifts very slowly so a species keeps a recognisable colour. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Genome", meta = (ClampMin = "0", ClampMax = "1"))
	float Hue = 0.33f;

	FORCEINLINE float Get(EEvoGene Gene) const { return Genes[EvoGene::Index(Gene)]; }
	FORCEINLINE void Set(EEvoGene Gene, float Value) { Genes[EvoGene::Index(Gene)] = FMath::Clamp(Value, 0.f, 1.f); }
};

/** Fixed-size vector of per-gene values (means, deviations...). */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoGeneVector
{
	GENERATED_BODY()

	FEvoGeneVector() { FMemory::Memzero(Values); }

	UPROPERTY(VisibleAnywhere, Category = "Genome", meta = (ArraySizeEnum = "/Script/evolution.EEvoGene"))
	float Values[6];

	FORCEINLINE float Get(EEvoGene Gene) const { return Values[EvoGene::Index(Gene)]; }
};

/**
 * Statistics derived once from a genome at birth (never stored in saves: recomputed on load).
 * Units: energy points, simulation seconds, cells per second, degrees Celsius.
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
	float ColdLimit = 0.f;		// below this temperature the creature suffers
	float HeatLimit = 30.f;		// above this temperature the creature suffers
	float MaturityAge = 14.f;
	float Lifespan = 70.f;
	float ReproCooldown = 9.f;
};
