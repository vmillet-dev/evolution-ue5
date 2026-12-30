// Evolution — species archetypes: diet, body tuning, founder genome and appearance.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Core/EvoTypes.h"
#include "Genetics/EvoGenome.h"
#include "Genetics/EvoCreatureTuning.h"
#include "EvoSpeciesArchetype.generated.h"

class UEvoCreatureVisualSet;

/**
 * A kind of animal (herbivore, carnivore...). Every species belongs to one archetype, which
 * gives its diet, the numbers turning genes into a body, its default founder genome and its
 * look. Duplicate an archetype asset and list it in the simulation config to add a new kind.
 */
UCLASS(BlueprintType)
class EVOLUTION_API UEvoSpeciesArchetype : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif

	/** Stable name (saves store it). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
	FName Id;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Diet")
	EEvoDiet Diet = EEvoDiet::Herbivore;

	/** Fraction of plant energy actually assimilated (omnivores digest plants worse). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Diet", meta = (ClampMin = "0", ClampMax = "2"))
	float PlantEfficiency = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body")
	FEvoCreatureTuning Tuning;

	// --- Predation (carnivores / omnivores) ---
	/** Energy gained per unit of prey body mass. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Predation")
	float MeatEnergyPerMass = 55.f;

	/** Base probability that a hunt succeeds (before speed, size and defence). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Predation", meta = (ClampMin = "0", ClampMax = "1"))
	float HuntSuccess = 0.35f;

	/** Seconds between two hunting attempts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Predation", meta = (ClampMin = "0.1"))
	float HuntInterval = 1.5f;

	/** Prey heavier than this multiple of the hunter's mass are left alone. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Predation", meta = (ClampMin = "0.1"))
	float MaxPreyMassRatio = 1.5f;

	/** Hunting starts below this energy fraction. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Predation", meta = (ClampMin = "0", ClampMax = "1"))
	float HungerThreshold = 0.8f;

	/** Seconds spent eating a prey (the hunter stays still). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Predation", meta = (ClampMin = "0"))
	float FeedingTime = 3.f;

	/** Attraction of a visible prey when choosing where to go. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Predation")
	float PreyAttraction = 14.f;

	// --- Prey behaviour ---
	/** How much a visible predator repels this archetype when choosing where to go. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Prey")
	float PredatorFear = 16.f;

	// --- New species ---
	/** Genes of the founders of a new species of this archetype (by gene Id; others keep their default). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Founders", meta = (GetKeyOptions = "/Script/evolution.EvoGeneOptions.GetGenes"))
	TMap<FName, float> FounderGenes;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Founders", meta = (ClampMin = "1", ClampMax = "3"))
	int32 FounderLegPairs = 2;

	/** Random lineage colour range of new species (hue 0..1). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Founders")
	FVector2D HueRange = FVector2D(0.f, 1.f);

	/** Syllables used to generate species names (empty = default syllables). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Founders")
	TArray<FString> NameStarts;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Founders")
	TArray<FString> NameEnds;

	// --- Appearance ---
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Appearance")
	TObjectPtr<UEvoCreatureVisualSet> Visuals;

	bool EatsPlants() const { return Diet != EEvoDiet::Carnivore; }
};
