// Evolution — genome value type and derived creature statistics.

#pragma once

#include "CoreMinimal.h"
#include "Core/EvoTypes.h"
#include "EvoGenome.generated.h"

/**
 * A creature genome, on three levels (vision 2.1):
 * - genes: up to EvoMaxGenes continuous values in [0, 1], fundamental, regulation or behaviour genes;
 * - modules: up to EvoMaxModules discrete body structures, each with a level (0 = absent, legs = pairs...);
 * - the lineage hue.
 * Which gene / module sits at which index is decided by UEvoGenomeConfig (look them up by name with
 * FindGene / FindModule, never hard-code an index). Saves store names, so the lists can change.
 * Small value type, copied freely.
 */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoGenome
{
	GENERATED_BODY()

	FEvoGenome();

	/** Gene values in [0, 1], indexed like UEvoGenomeConfig::Genes. Unused slots are ignored. */
	UPROPERTY(EditAnywhere, Category = "Genome", meta = (ClampMin = "0", ClampMax = "1"))
	float Genes[64];

	/** Unexpressed copy at diploid loci. -1 means identical (founders and pre-v8 saves). */
	UPROPERTY()
	float Latent[64];

	/** Module levels, indexed like UEvoGenomeConfig::Modules (EvoModuleUnset = use the module default). */
	UPROPERTY(EditAnywhere, Category = "Genome")
	uint8 Modules[16];

	/**
	 * Legacy: leg pairs had their own field before the Legs module (save version 4). Still read from older
	 * saves and data assets: UEvoGenomeConfig::Sanitize moves it into the Legs module when that one is unset.
	 */
	UPROPERTY()
	int32 LegPairs = 2;

	/** Lineage colour (hue in [0, 1]); drifts very slowly so a species keeps a recognisable colour. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Genome", meta = (ClampMin = "0", ClampMax = "1"))
	float Hue = 0.33f;

	/** Value of a gene, 0.5 for an index the genome config does not define. */
	FORCEINLINE float Get(int32 Index) const { return (Index >= 0 && Index < EvoMaxGenes) ? Genes[Index] : 0.5f; }
	FORCEINLINE void Set(int32 Index, float Value) { if (Index >= 0 && Index < EvoMaxGenes) { Genes[Index] = FMath::Clamp(Value, 0.f, 1.f); } }

	/** Level of a module, 0 for an index the genome config does not define. */
	FORCEINLINE int32 GetModule(int32 Index) const { return (Index >= 0 && Index < EvoMaxModules && Modules[Index] != EvoModuleUnset) ? Modules[Index] : 0; }
	FORCEINLINE void SetModule(int32 Index, int32 Level) { if (Index >= 0 && Index < EvoMaxModules) { Modules[Index] = static_cast<uint8>(FMath::Clamp(Level, 0, 254)); } }
};

static_assert(UE_ARRAY_COUNT(((FEvoGenome*)nullptr)->Genes) == EvoMaxGenes, "FEvoGenome::Genes must hold EvoMaxGenes values");
static_assert(UE_ARRAY_COUNT(((FEvoGenome*)nullptr)->Modules) == EvoMaxModules, "FEvoGenome::Modules must hold EvoMaxModules values");

/** Fixed-size vector of per-gene values (means, deviations...). */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoGeneVector
{
	GENERATED_BODY()

	FEvoGeneVector() { FMemory::Memzero(Values); }

	UPROPERTY(VisibleAnywhere, Category = "Genome")
	float Values[64];

	FORCEINLINE float Get(int32 Index) const { return (Index >= 0 && Index < EvoMaxGenes) ? Values[Index] : 0.f; }
};

static_assert(UE_ARRAY_COUNT(((FEvoGeneVector*)nullptr)->Values) == EvoMaxGenes, "FEvoGeneVector::Values must hold EvoMaxGenes values");

/** Comfort range of a creature for one environment factor (in the factor's unit). */
struct FEvoToleranceWindow
{
	float Low = -UE_BIG_NUMBER;
	float High = UE_BIG_NUMBER;
};

/**
 * Phenotype: the creature its genotype (FEvoGenome) actually produces, computed once at birth and never
 * saved (recomputed on load). Named traits come first (data: UEvoGenomeConfig::Traits, each a combination
 * of genes and modules), then the physiology the built-in formulas derive from the core traits.
 * How well this body does in a given place is its performance (FEvoPerformance), computed by the simulation.
 * Units: energy points, simulation seconds, cells per second, factor units for tolerances.
 */
struct FEvoPhenotype
{
	/** Opposed traits: equal bodies cancel and each additional gain matters less. */
	static float RelativeAdvantage(float A, float B) { return (A - B) / (0.25f + A + B); }

	/** Trait values, indexed like UEvoGenomeConfig::Traits (unused slots are 0). */
	float Traits[EvoMaxTraits] = {};

	FORCEINLINE float GetTrait(int32 Index, float Missing = 0.f) const { return (Index >= 0 && Index < EvoMaxTraits) ? Traits[Index] : Missing; }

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
	float Sociability = 0.5f;
	float Caution = 0.5f;
	float Aggression = 0.5f;
	float Fins = 0.f;
	float Resistance = 0.f;
	float Perception = 0.f;
	float Climbing = 0.f;		// 0..1, reaching and moving in the canopy (below the config minimum: cannot climb)
	// Digestion of each food is the trait its food resource names (UEvoFoodResource::DigestionTrait).
	/** Comfort range per environment factor (same order as the simulation config). */
	FEvoToleranceWindow Tolerance[EvoMaxFactors];
};
