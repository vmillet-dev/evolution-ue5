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
	Carcass		UMETA(DisplayName = "Carcasses"),
	/** Grown in each cell towards a capacity set by the cell (trees, grass, climate): leaves, insects, seeds... */
	Produced	UMETA(DisplayName = "Produced by the cell")
};

/** How a body reaches a food (EvaluateFoodAccess). */
UENUM(BlueprintType)
enum class EEvoFoodAccessKind : uint8
{
	None		UMETA(DisplayName = "Out of reach"),
	/** Eaten where it is, as before the hands. */
	Direct		UMETA(DisplayName = "Direct"),
	/** Eaten where it is, faster and to the last pieces thanks to grasping limbs. */
	Reach		UMETA(DisplayName = "Reach"),
	/** Pulled out of another layer (tubers from the ground) by limbs that dig or grasp. */
	Extraction	UMETA(DisplayName = "Extraction")
};

/** Why a body does not reach a food (EvaluateFoodAccess). */
UENUM(BlueprintType)
enum class EEvoFoodRefusal : uint8
{
	None		UMETA(DisplayName = "Reached"),
	/** Not eaten in this layer, and no limb can pull it from there. */
	Layer		UMETA(DisplayName = "Not in this layer"),
	/** Its digestion (or its archetype) does not pay for the time spent eating it. */
	Digestion	UMETA(DisplayName = "Not worth eating"),
	/** Limbs without the force to pull it out. */
	Strength	UMETA(DisplayName = "Limbs too weak"),
	/** The soil of the cell does not let it be pulled out. */
	Substrate	UMETA(DisplayName = "Hard ground"),
	/** Below what can still be eaten in the cell. */
	Depleted	UMETA(DisplayName = "Depleted")
};

/** One evaluation shared by the meal, the choice of destination, the value of a food and the explanations. */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoFoodAccess
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Food access")
	int32 Food = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Food access")
	int32 Cell = INDEX_NONE;

	/** Layer that holds the stock. */
	UPROPERTY(BlueprintReadOnly, Category = "Food access")
	EEvoHabitatLayer StockLayer = EEvoHabitatLayer::Ground;

	UPROPERTY(BlueprintReadOnly, Category = "Food access")
	EEvoFoodAccessKind Kind = EEvoFoodAccessKind::None;

	UPROPERTY(BlueprintReadOnly, Category = "Food access")
	EEvoFoodRefusal Refusal = EEvoFoodRefusal::None;

	/** Multiplies the eating rate of the body (1 directly). */
	UPROPERTY(BlueprintReadOnly, Category = "Food access")
	float RateScale = 1.f;

	/** Stock of the cell under which this body cannot take any more (it eats down to half of it). */
	UPROPERTY(BlueprintReadOnly, Category = "Food access")
	float Floor = 0.f;

	/** Energy of a unit eaten (archetype, digestion, extraction). */
	UPROPERTY(BlueprintReadOnly, Category = "Food access")
	float Value = 0.f;

	/** Worth per second compared between foods: diet scale * digestion * energy * rate. */
	UPROPERTY(BlueprintReadOnly, Category = "Food access")
	float Worth = 0.f;

	/** Extra burn while eating it this way, as a share of the basal burn. */
	UPROPERTY(BlueprintReadOnly, Category = "Food access")
	float Handling = 0.f;

	float DietScale = 0.f;
	float Digestion = 0.f;
};

/** A quantity of the cell that a produced food depends on. */
UENUM(BlueprintType)
enum class EEvoCellQuantity : uint8
{
	/** Tree cover, 0 to 1. */
	TreeCover		UMETA(DisplayName = "Tree cover (0-1)"),
	/** Grass standing now, as a share of the config's MaxBiomass (grazing lowers it). */
	Grass			UMETA(DisplayName = "Grass now (share of MaxBiomass)"),
	/** Grass the climate and the soil allow, as a share of the config's MaxBiomass. */
	GrassCapacity	UMETA(DisplayName = "Grass capacity (share of MaxBiomass)"),
	/** Degrees Celsius. */
	Temperature		UMETA(DisplayName = "Temperature (deg C)"),
	/** Humidity, 0 to 1. */
	Humidity		UMETA(DisplayName = "Humidity (0-1)"),
	/** Soil fertility, 0 to 1. */
	Fertility		UMETA(DisplayName = "Soil fertility (0-1)"),
	/** Altitude (0 = sea level). */
	Altitude		UMETA(DisplayName = "Altitude"),
	/** Largest altitude step to a neighbour (substrate). */
	Slope			UMETA(DisplayName = "Slope (largest altitude step to a neighbour)"),
	/** Nearness of water: 1 at the shore, fading inland (and 1 at sea). */
	Shore			UMETA(DisplayName = "Water nearby (1 at the shore)"),
	/** Season of the cell, -1 deep winter to 1 high summer (0 without seasons). */
	Season			UMETA(DisplayName = "Season (-1 winter .. 1 summer)"),
	/** Felt temperature (wind, rain, sun), deg C. */
	FeltTemperature	UMETA(DisplayName = "Felt temperature (deg C)")
};

/**
 * How a produced food responds to one quantity of the cell: none below ZeroBelow, rising smoothly to
 * full at FullFrom, full until FullUntil, falling smoothly to none at ZeroAbove. The capacity of a cell
 * is the product of all the responses.
 */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoFoodDriver
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Driver")
	EEvoCellQuantity Quantity = EEvoCellQuantity::GrassCapacity;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Driver")
	float ZeroBelow = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Driver")
	float FullFrom = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Driver")
	float FullUntil = 1.0e6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Driver")
	float ZeroAbove = 2.0e6f;

	/** Rises, stays full, then falls: in any other order it gives nothing, or the wrong thing. */
	bool IsOrdered() const { return ZeroBelow <= FullFrom && FullFrom <= FullUntil && FullUntil <= ZeroAbove && ZeroBelow < ZeroAbove; }

	float Evaluate(float Value) const
	{
		if (Value <= ZeroBelow || Value >= ZeroAbove)
		{
			return 0.f;
		}
		const float Rise = Value >= FullFrom ? 1.f : FMath::SmoothStep(ZeroBelow, FullFrom, Value);
		const float Fall = Value <= FullUntil ? 1.f : 1.f - FMath::SmoothStep(FullUntil, ZeroAbove, Value);
		return Rise * Fall;
	}
};

/**
 * One kind of food. Each resource has a stock per cell, is eaten in one habitat layer and gives
 * energy according to a phenotype trait (its digestion efficiency): every body digests every
 * food more or less well, so diets evolve with the genes instead of being fixed by the archetype.
 * Hunting (archetypes that eat meat) stays a separate mechanism.
 *
 * Resources are instanced in UEvoSimulationConfig::FoodResources: add one there (and its digestion
 * trait in the genome config) to give the planet a new food. A produced food (leaves, insects, seeds)
 * needs no code: its capacity per cell comes from the drivers.
 */
UCLASS(EditInlineNew, DefaultToInstanced, Blueprintable, CollapseCategories)
class EVOLUTION_API UEvoFoodResource : public UObject
{
	GENERATED_BODY()

public:
#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif

	// ---------------------------------------------------------------- Identity

	/** Stable name (saves store the stocks by Id). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Food")
	FName Id;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Food")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Food", meta = (MultiLine = true))
	FText Description;

	/** Colour of the bites drawn when an animal eats it (rendering only). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Food")
	FLinearColor DisplayColor = FLinearColor(0.35f, 0.55f, 0.18f);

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
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Eating", meta = (GetOptions = "/Script/evolution.EvoGeneOptions.GetTraits"))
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

	/** Food lying on the ground: 1 = the intake follows the body plan's GrazeEase (long legs need a long neck), 0 = any body reaches it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Eating|Reach", meta = (ClampMin = "0", ClampMax = "1"))
	float GroundReach = 0.f;

	/** Food high above the ground: intake times 1 + this * (stature - 1) (tall bodies and long necks reach more, crawlers less). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Eating|Reach", meta = (ClampMin = "0"))
	float HighReach = 0.f;

	// ---------------------------------------------------------------- Hands

	/** Grasp of the body (FEvoBodyPlan::Grasp) at which grasping reaches this food fully. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Eating|Hands", meta = (ClampMin = "0.01"))
	float ReachGrasp = 0.15f;

	/** Eating rate gained at full reach (fruit picked with the hands rather than bitten off the branch). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Eating|Hands", meta = (ClampMin = "0"))
	float ReachRate = 0.f;

	/** Share of the minimum stock a full reach still takes (the last pieces, at the tips of the branches). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Eating|Hands", meta = (ClampMin = "0", ClampMax = "1"))
	float ReachFloor = 0.f;

	/** Limbs that dig or grasp pull it out of its layer from ExtractLayer (tubers from the ground), where its layer is open. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Eating|Hands")
	bool bLimbExtraction = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Eating|Hands", meta = (EditCondition = "bLimbExtraction"))
	EEvoHabitatLayer ExtractLayer = EEvoHabitatLayer::Ground;

	/** Extraction force (FEvoBodyPlan::Dig + GraspExtraction * Grasp) for a full extraction. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Eating|Hands", meta = (ClampMin = "0.01"))
	float ExtractDifficulty = 0.4f;

	/** What grasping adds to the extraction force, per unit of grasp (claws dig, hands pull). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Eating|Hands", meta = (ClampMin = "0"))
	float GraspExtraction = 0.5f;

	/** Eating rate of a full extraction from ExtractLayer (a share of the body's rate). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Eating|Hands", meta = (ClampMin = "0", EditCondition = "bLimbExtraction"))
	float ExtractRate = 0.5f;

	/** Digestion added by a full extraction, wherever it is eaten (what a level of digging claws gives). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Eating|Hands", meta = (ClampMin = "0"))
	float ExtractDigestion = 0.f;

	/** Extra burn while grasping or pulling it out, as a share of the basal burn at full use. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Eating|Hands", meta = (ClampMin = "0"))
	float HandlingBurn = 0.1f;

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

	// ---------------------------------------------------------------- Produced

	/** Stock of a land cell where every driver is full (water cells produce nothing). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Produced", meta = (ClampMin = "0", EditCondition = "Source == EEvoFoodSource::Produced"))
	float Capacity = 40.f;

	/** Share of the gap to the capacity filled per second (above the capacity, the stock declines at the same rate). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Produced", meta = (ClampMin = "0", EditCondition = "Source == EEvoFoodSource::Produced"))
	float GrowthRate = 0.02f;

	/** Absent from the planet until someone plants it: the capacity also follows the planted cover of the cell, which takes root and
	 *  spreads only where the drivers suit it. Same stock, growth and regrowth rules as the foods that grow by themselves. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Produced", meta = (EditCondition = "Source == EEvoFoodSource::Produced"))
	bool bPlanted = false;

	/** Quantities of the cell the capacity depends on (multiplied together). None: the capacity everywhere on land. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Produced", meta = (EditCondition = "Source == EEvoFoodSource::Produced"))
	TArray<FEvoFoodDriver> Drivers;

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
