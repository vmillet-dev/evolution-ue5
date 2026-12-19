// Evolution — food resources (vision 4.2, 8.4): what creatures can eat, where, and how well each body digests it.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Core/EvoTypes.h"
#include "EvoFoodResource.generated.h"

/** Where the stock of a food resource comes from. */
UENUM(BlueprintType)
enum class EEvoFoodSource : uint8
{
	/** The plant biomass of the cells (grass): grows with the climate and the soil's fertility. */
	Grass		UMETA(DisplayName = "Grass (plant biomass)"),
	/** Fruit of the trees: grows with the tree cover. */
	Fruit		UMETA(DisplayName = "Fruit (tree cover)"),
	/** Remains of dead creatures and leftovers of hunts: decomposers turn what is not eaten into soil nutrients. */
	Carcass		UMETA(DisplayName = "Carcasses")
};

/**
 * One kind of food. Each resource has a stock per cell, is eaten in one habitat layer and gives
 * energy according to a phenotype trait (its digestion efficiency): every body digests every
 * food more or less well, so diets evolve with the genes instead of being fixed by the archetype.
 * Hunting (archetypes that eat meat) stays a separate mechanism.
 *
 * Resources are instanced in UEvoSimulationConfig::FoodResources: add one there (and its digestion
 * trait in the genome config) to give the planet a new food.
 */
UCLASS(EditInlineNew, DefaultToInstanced, Blueprintable, CollapseCategories)
class EVOLUTION_API UEvoFoodResource : public UObject
{
	GENERATED_BODY()

public:
	// ---------------------------------------------------------------- Identity

	/** Stable name (saves store the stocks by Id). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Food")
	FName Id;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Food")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Food", meta = (MultiLine = true))
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Food")
	EEvoFoodSource Source = EEvoFoodSource::Grass;

	/** Habitat layer where it is eaten. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Food")
	EEvoHabitatLayer Layer = EEvoHabitatLayer::Ground;

	// ---------------------------------------------------------------- Eating

	/** Energy of a unit compared with a unit of grass, before digestion (scaled by the archetype's PlantEnergyValue). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Eating", meta = (ClampMin = "0"))
	float EnergyValue = 1.f;

	/** Phenotype trait giving the digestion efficiency (energy multiplier): at 0 or below, the creature does not eat it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Eating")
	FName DigestionTrait;

	/** Efficiency when the genome config has no such trait. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Eating")
	float DefaultDigestion = 0.f;

	/** Plant food: only archetypes that eat plants, at their plant efficiency, and bigger bodies push smaller ones away from it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Eating")
	bool bPlantFood = true;

	/** A cell holding less than this times the archetype's MinGrazeBiomass cannot be eaten from. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Eating", meta = (ClampMin = "0"))
	float MinAmountScale = 1.f;

	// ---------------------------------------------------------------- Carcasses

	/** Food units left by a death per unit of body mass (a hunted prey leaves what its hunter could not eat). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Carcass", meta = (ClampMin = "0", EditCondition = "Source == EEvoFoodSource::Carcass"))
	float AmountPerMass = 15.f;

	/** Seconds for decomposers to recycle half of an uneaten carcass (warm, moist cells recycle faster). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Carcass", meta = (ClampMin = "1", EditCondition = "Source == EEvoFoodSource::Carcass"))
	float DecayHalfLife = 40.f;

	/** How much faster decay is at 30 deg C and full humidity than in cold, dry cells (1 = same everywhere). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Carcass", meta = (ClampMin = "1", EditCondition = "Source == EEvoFoodSource::Carcass"))
	float WarmDecayFactor = 3.f;

	/** Soil fertility released per food unit decomposed (the matter loop: corpses feed the plants through the soil). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Carcass", meta = (ClampMin = "0", EditCondition = "Source == EEvoFoodSource::Carcass"))
	float NutrientsPerUnit = 0.0027f;

	/** Most a cell can hold. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Carcass", meta = (ClampMin = "1", EditCondition = "Source == EEvoFoodSource::Carcass"))
	float MaxAmount = 200.f;

	// ---------------------------------------------------------------- Heatmap

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Heatmap")
	bool bShowHeatmap = false;

	/** Evaluated on the stock of a cell. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Heatmap", meta = (EditCondition = "bShowHeatmap"))
	FEvoColorRamp HeatmapRamp;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Heatmap", meta = (EditCondition = "bShowHeatmap", MultiLine = true))
	FText HeatmapLegend;

	/** Stock shown as "full" by flora that follows the resource (the heatmap maximum). */
	float GetDisplayMax() const { return FMath::Max(HeatmapRamp.Max, 1.f); }
};
