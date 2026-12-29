// Evolution — global simulation parameters (data asset, tweakable while playing).

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Core/EvoTypes.h"
#include "Simulation/EvoWorldFields.h"
#include "EvoSimulationConfig.generated.h"

class UEvoEnvironmentFactor;
class UEvoFoodResource;
class UEvoLandFeature;
class UEvoSpeciesArchetype;
class UEvoInnovationDefinition;
class UEvoFieldSenseCatalog;
class UEvoPathCatalog;

USTRUCT(BlueprintType)
struct FEvoAdaptationRule
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere) EEvoAdaptation Ability = EEvoAdaptation::None;
	UPROPERTY(EditAnywhere) FText Name;
	UPROPERTY(EditAnywhere) FName Module;
	UPROPERTY(EditAnywhere) FName Trait;
	UPROPERTY(EditAnywhere, Category="Conditions") int32 Level = 1;
	UPROPERTY(EditAnywhere, Category="Conditions") float Minimum = 0.f;
	UPROPERTY(EditAnywhere, Category="Conditions") float MaxMass = 10.f;
	/** Body plan condition: whole-body undulation needed (long legless bodies swim and slip into burrows). 0 = none. */
	UPROPERTY(EditAnywhere, Category="Conditions", meta=(ClampMin="0", ClampMax="1")) float MinUndulation = 0.f;
	/** Body graph condition (phase 7B): push of the limbs that touch the ground without bearing (FEvoBodyPlan::Traction). 0 = none. */
	UPROPERTY(EditAnywhere, Category="Conditions", meta=(ClampMin="0")) float MinTraction = 0.f;
	/** Body graph condition (phase 7D): lift of the winged limbs, in levels of the membrane module (FEvoBodyPlan::Lift). 0 = none. */
	UPROPERTY(EditAnywhere, Category="Conditions", meta=(ClampMin="0")) float MinLift = 0.f;
	/** Body graph condition (phase 7D): push of the webbed limbs in water, in levels of the fins module (FEvoBodyPlan::Paddle). 0 = none. */
	UPROPERTY(EditAnywhere, Category="Conditions", meta=(ClampMin="0")) float MinPaddle = 0.f;
};

USTRUCT(BlueprintType)
struct FEvoHabitat
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere) EEvoHabitatLayer Layer = EEvoHabitatLayer::Ground;
	UPROPERTY(EditAnywhere) FText Name;
	UPROPERTY(EditAnywhere) EEvoAdaptation Requires = EEvoAdaptation::None;
	UPROPERTY(EditAnywhere, Category="Habitat") float MaxMass = 10.f;
	UPROPERTY(EditAnywhere, Category="Habitat") float SpeedScale = 1.f;
	UPROPERTY(EditAnywhere, Category="Habitat") float BurnScale = 1.f;
	UPROPERTY(EditAnywhere, Category="Habitat") float MinGrass = 0.f;
	UPROPERTY(EditAnywhere, Category="Habitat") float MinFertility = 0.f;
	UPROPERTY(EditAnywhere, Category="Habitat") float MaxDepth = 1.f;
};

USTRUCT(BlueprintType)
struct FEvoAffliction
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category="Health") float OutbreakChance = 0.0007f;
	UPROPERTY(EditAnywhere, Category="Health") int32 MinCrowd = 4;
	UPROPERTY(EditAnywhere, Category="Health") float ContactChance = 0.22f;
	UPROPERTY(EditAnywhere, Category="Health") float Duration = 24.f;
	UPROPERTY(EditAnywhere, Category="Health") float Severity = 0.053f;
	UPROPERTY(EditAnywhere, Category="Health") float Recovery = 45.f;
	UPROPERTY(EditAnywhere, Category="Health") float ParasiteChance = 0.00025f;
	UPROPERTY(EditAnywhere, Category="Health") float ParasiteDrain = 0.24f;
	UPROPERTY(EditAnywhere, Category="Health") float ParasiteDuration = 55.f;
};

/** How genes translate into survival numbers. */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoCreatureTuning
{
	GENERATED_BODY()

	// --- Size ---
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Size")
	float MinBodyMass = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Size")
	float MaxBodyMass = 2.0f;

	/** Energy storage per unit of mass. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Size")
	float EnergyPerMass = 60.f;

	/** Basal energy burn per second for a body of mass 1 (scales with mass^0.75). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Size")
	float BaseBurnPerMass = 0.9f;

	/** Fraction of the basal burn that does not depend on size (cost of being alive): gives big bodies an economy of scale. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Size", meta = (ClampMin = "0", ClampMax = "1"))
	float FixedBurnFraction = 0.65f;

	// --- Locomotion ---
	/** Cells per second at Speed gene 0. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Locomotion")
	float MinSpeed = 0.25f;

	/** Cells per second at Speed gene 1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Locomotion")
	float MaxSpeed = 0.9f;

	/** Extra burn while walking, per (cell/s) and per unit of mass. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Locomotion")
	float MoveBurnPerSpeed = 1.1f;

	// --- Senses ---
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Senses", meta = (ClampMin = "1", ClampMax = "6"))
	int32 MinVisionRings = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Senses", meta = (ClampMin = "1", ClampMax = "6"))
	int32 MaxVisionRings = 4;

	// --- Health ---
	/** Health regained per second outside environmental stress. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Health")
	float HealthRegenPerSecond = 0.05f;

	// --- Metabolism ---
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Metabolism")
	float MetabolismSpeedBonus = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Metabolism")
	float MetabolismBurnScale = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Metabolism")
	float MetabolismLifeScale = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Metabolism")
	float MetabolismGrowthScale = 0.6f;

	// --- Life cycle (simulation seconds) ---
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Life cycle")
	float Lifespan = 70.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Life cycle")
	float LifespanJitter = 0.15f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Life cycle")
	float MaturityAge = 14.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Life cycle")
	float ReproCooldown = 9.f;

	/** Energy fraction (of max) needed to give birth. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Life cycle", meta = (ClampMin = "0", ClampMax = "1"))
	float ReproEnergyThreshold = 0.7f;

	/** Energy fraction (of the newborn's max) given to the newborn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Life cycle", meta = (ClampMin = "0", ClampMax = "1"))
	float BirthEnergyFraction = 0.45f;

	/** Fraction of the parent's spent energy that reaches the newborn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Life cycle", meta = (ClampMin = "0.1", ClampMax = "1"))
	float ReproEfficiency = 0.8f;

	// --- Feeding ---
	/** Biomass eaten per second per unit of mass. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Feeding")
	float EatRatePerMass = 4.f;

	/** Energy gained per unit of biomass. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Feeding")
	float PlantEnergyValue = 1.15f;

	/** A cell with less biomass than this cannot be grazed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Feeding")
	float MinGrazeBiomass = 2.f;

	// --- Behaviour ---
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Behaviour")
	float ThinkInterval = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Behaviour", meta = (ClampMin = "0", ClampMax = "1"))
	float WanderChance = 0.15f;

	/** Score penalty per other creature in a candidate cell. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Behaviour")
	float CrowdPenalty = 6.f;

	/** Score penalty per ring of distance. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Behaviour")
	float DistancePenalty = 3.f;

	/** Carrying capacity: no birth in a cell holding this many creatures. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Behaviour")
	int32 MaxCreaturesPerCell = 5;
};

/**
 * All global simulation parameters. One asset is referenced by the project settings; levels can override it.
 */
UCLASS(BlueprintType)
class EVOLUTION_API UEvoSimulationConfig : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category="Habitats") TArray<FEvoHabitat> Habitats;
	UPROPERTY(EditAnywhere, Category="Habitats") TArray<FEvoAdaptationRule> Adaptations;
	/** Rules added by later versions of the game (UpgradeRules), so that an asset made before them gets them without regeneration. */
	UPROPERTY() int32 RulesVersion = 0;
	static constexpr int32 CurrentRulesVersion = 3;
	/** Appends the rules of the versions this asset has not seen yet (owner edits kept, a rule already there is not added twice). */
	void UpgradeRules();
	/** Phase 7D: what grasping and digging limbs get from the built-in fruit and tubers, when the food never had it set. */
	static void UpgradeFood(class UEvoFoodResource& Food);
	virtual void PostLoad() override;
	UPROPERTY(EditAnywhere, Category="Habitats") float DaySeconds = 300.f;
	UPROPERTY(EditAnywhere, Category="Health") FEvoAffliction Health;
	UPROPERTY(EditAnywhere, Category="Social") float HerdAttraction = 1.65f;
	UPROPERTY(EditAnywhere, Category="Social") float PackBonus = 0.45f;
	UPROPERTY(EditAnywhere, Category="Social") float Vigilance = 0.38f;
	/** Body plan on the ground: a body lower than the default (stature below 1) hides in the grass. Share of hunting success lost against a fully hidden prey. */
	UPROPERTY(EditAnywhere, Category="Body plan", meta=(ClampMin="0", ClampMax="1")) float Concealment = 0.6f;
	/** Share of hunting success gained by a low hunter hidden in the grass (ambush). */
	UPROPERTY(EditAnywhere, Category="Body plan", meta=(ClampMin="0")) float Ambush = 0.35f;
	/** Hunting success gained per unit of prey stature above the default (tall bodies are seen from afar), up to 1.5 units. */
	UPROPERTY(EditAnywhere, Category="Body plan", meta=(ClampMin="0")) float Exposure = 0.15f;
	/** Hiding needs this share of the grass of a full cell to be complete. */
	UPROPERTY(EditAnywhere, Category="Body plan", meta=(ClampMin="0.05", ClampMax="1")) float ConcealmentGrass = 0.6f;
	UPROPERTY(EditAnywhere, Category="Social") int32 MigrationSeconds = 40;
	UPROPERTY(EditAnywhere, Category="Social") int32 MigrationGroup = 3;
	UPROPERTY(EditAnywhere, Category="Social") int32 MigrationRings = 3;
	UPROPERTY(EditAnywhere, Category="Food web") float UnassistedTreeSpread = 0.32f;
	UPROPERTY(EditAnywhere, Category="Food web") float SeedBoost = 0.035f;

	// --- Time ---
	/** Fixed simulation step rate (steps per simulated second). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Time", meta = (ClampMin = "1", ClampMax = "60"))
	int32 StepsPerSecond = 10;

	/** Safety cap so x100 never freezes the game. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Time", meta = (ClampMin = "1"))
	int32 MaxStepsPerFrame = 120;

	/** Real-time budget per frame for simulation steps (milliseconds): the most they can take, whatever the frame rate. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Time", meta = (ClampMin = "1"))
	float FrameBudgetMs = 9.f;

	/**
	 * Frame rate the fast speeds keep: the steps of a frame take the time the rest of the frame leaves, between MinFrameBudgetMs
	 * and FrameBudgetMs, so x100 slows the simulation down rather than the display. The games stay the same, step by step.
	 * 0: always FrameBudgetMs (faster simulation, slower display).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Time", meta = (ClampMin = "0"))
	float TargetFrameRate = 144.f;

	/** The least the steps of a frame may take when the rest of the frame leaves less (milliseconds). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Time", meta = (ClampMin = "0.5"))
	float MinFrameBudgetMs = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Time")
	float NormalSpeed = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Time")
	float FastSpeed = 10.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Time")
	float VeryFastSpeed = 100.f;

	// --- Climate ---
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Climate")
	float EquatorTemperature = 32.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Climate")
	float PoleTemperature = -28.f;

	/** Shape of the latitude curve (higher = wider temperate band). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Climate", meta = (ClampMin = "0.5", ClampMax = "4"))
	float LatitudeExponent = 1.5f;

	/** Degrees lost at the highest altitude (altitude 1). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Climate")
	float AltitudeLapse = 26.f;

	/** How much nearby water pulls the temperature towards a mild value (0..1). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Climate", meta = (ClampMin = "0", ClampMax = "1"))
	float WaterModeration = 0.3f;

	/** Water influence decays with distance (in cells). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Climate", meta = (ClampMin = "0.5"))
	float WaterInfluenceRange = 2.5f;

	/** Seconds for the real temperature to cover ~63% of the gap to its target. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Climate", meta = (ClampMin = "0.1"))
	float TemperatureResponseTime = 20.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Climate", meta = (ClampMin = "0", ClampMax = "1"))
	float TemperatureDiffusion = 0.08f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Climate", meta = (ClampMin = "0.1"))
	float HumidityResponseTime = 4.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Climate", meta = (ClampMin = "0", ClampMax = "1"))
	float HumidityDiffusion = 0.12f;

	/** Half-life (seconds) of temporary temperature changes (meteor heat...). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Climate", meta = (ClampMin = "1"))
	float TransientTemperatureHalfLife = 40.f;

	/** Half-life (seconds) of rain / drought humidity changes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Climate", meta = (ClampMin = "1"))
	float HumidityOffsetHalfLife = 90.f;

	/** Climate layers are refreshed every N steps. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Climate", meta = (ClampMin = "1", ClampMax = "20"))
	int32 ClimateUpdateInterval = 3;

	// --- Plants ---
	/** Biomass capacity of a perfect cell. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plants")
	float MaxBiomass = 100.f;

	/** Logistic growth rate (per second). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plants")
	float PlantGrowthRate = 0.04f;

	/** Spontaneous seeding (fraction of capacity per second) for nearly empty cells: lets new land green quickly. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plants")
	float PlantSeedRate = 0.015f;

	/** Spread towards greener neighbours (fraction per second). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plants")
	float PlantSpreadRate = 0.03f;

	/** Decay rate when biomass exceeds capacity (per second). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plants")
	float PlantWitherRate = 0.12f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plants")
	float PlantOptimalTemperature = 14.f;

	/** Width of the temperature bell curve for plant growth. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plants")
	float PlantTemperatureTolerance = 26.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plants")
	float PlantMinHumidity = 0.12f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plants")
	float PlantIdealHumidity = 0.6f;

	/** Fertility drifts back to the base value at this rate (per second). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plants")
	float FertilityRecovery = 0.003f;

	/** Fertility added at once by a corpse when no food resource is made of carcasses (otherwise the carcass rots into the soil). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plants")
	float CorpseFertility = 0.04f;

	// --- Trees and canopy (vision 8.2, 8.3) ---
	/** Trees need moister air than grass: no tree below this humidity, full cover from TreeIdealHumidity. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Canopy", meta = (ClampMin = "0", ClampMax = "1"))
	float TreeMinHumidity = 0.4f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Canopy", meta = (ClampMin = "0", ClampMax = "1"))
	float TreeIdealHumidity = 0.65f;

	/** No tree below this temperature (deg C), full cover from TreeMinTemperature + 8. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Canopy")
	float TreeMinTemperature = -2.f;

	/** Trees grow slowly: fraction of the gap to their capacity covered per second. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Canopy", meta = (ClampMin = "0"))
	float TreeGrowthRate = 0.005f;

	/** Trees beyond their capacity (drier, colder) die back at this rate per second. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Canopy", meta = (ClampMin = "0"))
	float TreeDeclineRate = 0.02f;

	/** Share of the grass a full tree cover shades out (the forest's food is in the canopy). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Canopy", meta = (ClampMin = "0", ClampMax = "1"))
	float TreeShade = 0.4f;

	/** Trees and fruit are updated every N steps (they change slowly). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Canopy", meta = (ClampMin = "1", ClampMax = "100"))
	int32 TreeUpdateInterval = 10;

	/** Tree cover from which a cell has a canopy creatures can live in (forests also start there). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Canopy", meta = (ClampMin = "0.05", ClampMax = "1"))
	float MinCanopyCover = 0.5f;

	/** Fruit (in biomass units) a fully wooded cell holds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Canopy", meta = (ClampMin = "0"))
	float FruitCapacity = 50.f;

	/** Fraction of the missing fruit that grows back per second (the energy of fruit is its food resource's). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Canopy", meta = (ClampMin = "0"))
	float FruitGrowthRate = 0.03f;

	/** Climbing trait needed to reach the canopy at all. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Canopy", meta = (ClampMin = "0", ClampMax = "1"))
	float MinClimbAbility = 0.15f;

	/** Climbing up or down takes 1 / (ClimbRate x climbing) seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Canopy", meta = (ClampMin = "0.05"))
	float ClimbRate = 1.6f;

	/** Speed from branch to branch, as a fraction of the walking speed at climbing 0 and 1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Canopy")
	FVector2D CanopySpeedScale = FVector2D(0.3f, 0.8f);

	/** Score a creature gives up to change layer (in rings of distance). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Canopy", meta = (ClampMin = "0"))
	float LayerChangeRings = 0.5f;

	// --- Shaping the planet (phase 6B) ---
	/** Furthest the sea can be moved from its level at the start, in altitude units (0.5 = 3 000 m). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Edition", meta = (ClampMin = "0", ClampMax = "1"))
	float MaxSeaLevelChange = 0.5f;

	/** Things to plant that shelter, protect or heal (planted foods are in FoodResources, with bPlanted). */
	UPROPERTY(EditAnywhere, Instanced, BlueprintReadOnly, Category = "Edition")
	TArray<TObjectPtr<UEvoLandFeature>> LandFeatures;

	/** Planted cover: share of the gap to what the place allows gained per second once it has taken root. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Edition", meta = (ClampMin = "0"))
	float PlantingGrowthRate = 0.006f;

	/** Cover a cell receives per second from fully planted neighbours. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Edition", meta = (ClampMin = "0"))
	float PlantingSpreadRate = 0.0008f;

	/** Share of the cover lost per second where the place does not suit it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Edition", meta = (ClampMin = "0"))
	float PlantingDeclineRate = 0.02f;

	/** Stock of a freshly planted food, as a share of what the cell can hold: a seedling, not a meal. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Edition", meta = (ClampMin = "0", ClampMax = "1"))
	float SeedlingStock = 0.1f;

	/** Evolution director: simulated seconds between two looks at the world. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Director", meta = (ClampMin = "5"))
	float DirectorInterval = 30.f;

	/** Seconds without adaptation, new structure, speciation, first meal or colonisation before the world is called stable. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Director", meta = (ClampMin = "60"))
	float StagnationSeconds = 480.f;

	/** A species at or under this population, down from at least three times as many, raises an alert. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Director", meta = (ClampMin = "1"))
	int32 NearExtinctionPopulation = 6;

	/** Food energy waiting in an empty habitat layer over the planet before it is pointed out as an opportunity. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Director", meta = (ClampMin = "0"))
	float OpportunityEnergy = 1500.f;

	/** Secondary challenges in progress at once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Director", meta = (ClampMin = "0", ClampMax = "5"))
	int32 MaxActiveChallenges = 2;

	/** Journal: a gene change below this many times what chance produces is variation; above AdvantageSigmas with a measured pressure, a probable advantage; in between, possible drift. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Events")
	float DriftSigmas = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Events")
	float AdvantageSigmas = 3.f;

	/** Fins (trait 0..1): faster in the water and the coastal shallows, slower inland. Speed multipliers at a full trait. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Habitats")
	float FinWaterSpeedBonus = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Habitats")
	float FinCoastSpeedBonus = 0.15f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Habitats")
	float FinLandSpeedPenalty = 0.12f;

	/** Each membrane level above the one gliding needs speeds up glides and powered flight by this share. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Habitats")
	float MembraneSpeedBonus = 0.25f;

	/** Leave unset to disable gliding without changing mutations. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gliding")
	TObjectPtr<UEvoInnovationDefinition> Gliding;

	/** Cells per second during a glide. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gliding", meta = (ClampMin = "0.1"))
	float GlideSpeed = 1.15f;

	/** Extra movement cost relative to walking, paid throughout the glide. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gliding", meta = (ClampMin = "0"))
	float GlideBurnScale = 1.5f;

	/** Maximum rise in normalized terrain height when landing on the ground instead of in a tree. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gliding", meta = (ClampMin = "0"))
	float GlideHeight = 0.12f;

	// --- Environment ---
	/**
	 * Conditions creatures must tolerate (temperature, humidity, altitude...). Each factor fills a
	 * cell layer, gives every genome a comfort range and can be shown as a heatmap (at most 8).
	 */
	UPROPERTY(EditAnywhere, Instanced, BlueprintReadOnly, Category = "Environment")
	TArray<TObjectPtr<UEvoEnvironmentFactor>> EnvironmentFactors;

	// --- Food web (vision 4.2, 8.4) ---
	/**
	 * What creatures can eat (at most 8): each resource has a stock per cell, a habitat layer and a digestion
	 * trait. Empty: grass on the ground and fruit in the canopy, as before the food web existed.
	 */
	UPROPERTY(EditAnywhere, Instanced, BlueprintReadOnly, Category = "Food web")
	TArray<TObjectPtr<UEvoFoodResource>> FoodResources;

	/**
	 * Optimal foraging: a food is only eaten (and sought) if eating it brings at least this multiple of the basal burn.
	 * A body that barely digests carrion does not waste its time on carcasses.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Food web", meta = (ClampMin = "0"))
	float MinFoodIntake = 1.f;

	// --- Creatures ---
	/** Kinds of animals (the first one is the default for levels and powers that name none). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creatures")
	TArray<TObjectPtr<UEvoSpeciesArchetype>> Archetypes;

	/** Hard population cap (performance safety). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creatures", meta = (ClampMin = "10"))
	int32 MaxCreatures = 2000;

	// --- Speciation ---
	/** Impassable ridgelines. Lower mountain slopes remain habitable. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speciation")
	float RidgeAltitude = 0.78f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speciation", meta = (ClampMin = "0", ClampMax = "1"))
	float MateDistance = 0.32f;

	/** Maximum difference in courtship temperament. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speciation", meta = (ClampMin = "0", ClampMax = "1"))
	float MateTemperamentGap = 0.36f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speciation", meta = (ClampMin = "0"))
	float MorphologyGap = 0.15f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speciation", meta = (ClampMin = "0"))
	float ThermalGap = 8.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speciation", meta = (ClampMin = "0", ClampMax = "1"))
	float CanopyGap = 0.65f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speciation", meta = (ClampMin = "1"))
	int32 IslandSize = 100;

	/** Ecological niche over every habitat layer: the canopy gap rule applies to the access of each layer (burrows, water,
	 *  seabed, air, undergrowth...). False: the canopy only (phase 3 behaviour, for control runs). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speciation")
	bool bNicheAllLayers = true;

	/** Local diet niche: two clusters whose diets on the foods within their reach overlap less than this (Pianka) occupy
	 *  different niches. 0 disables the diet criterion. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speciation", meta = (ClampMin = "0", ClampMax = "1"))
	float NicheDietOverlap = 0.6f;

	/** Canopy niche of a group: share of members able to climb that live under a canopy (true), or share in the canopy
	 *  at the moment of the check (false: climbers that are feeding on the ground count as ground dwellers, so the
	 *  niche gap almost never reaches CanopyGap; kept for control runs). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speciation")
	bool bNicheFromAccess = true;

	/** On connected terrain, reproductive isolation is judged on realized gene flow: at most this share of the members
	 *  whose two parents are alive may have one parent in each group. Negative: any compatible pair of the two groups
	 *  sharing a layer in neighbouring cells, or any such hybrid, prevents the split. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speciation", meta = (ClampMax = "0.5"))
	float MaxHybridShare = -1.f;

	/** Members with both parents alive needed to judge gene flow (fewer: no split). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speciation", meta = (ClampMin = "1"))
	int32 MinHybridFamilies = 20;

	/** Seconds of simulation between two checks for diverging populations. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speciation", meta = (ClampMin = "1"))
	float SpeciationInterval = 12.f;

	/** A species must hold this many individuals before it can split. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speciation", meta = (ClampMin = "4"))
	int32 MinSpeciationPopulation = 40;

	/** Each half of a split must hold at least this fraction of the species. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speciation", meta = (ClampMin = "0.05", ClampMax = "0.5"))
	float MinSplitFraction = 0.25f;

	/** Genetic distance (0..1) between the two groups needed to call them two species. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speciation", meta = (ClampMin = "0.01", ClampMax = "1"))
	float SpeciationDistance = 0.135f;

	/** No new species appear beyond this many living species (readability). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speciation", meta = (ClampMin = "1"))
	int32 MaxLivingSpecies = 14;

	/** Hue shift given to a daughter species so it stands out from its parent. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speciation", meta = (ClampMin = "0", ClampMax = "0.5"))
	float DaughterHueShift = 0.14f;

	// --- Lineage records (bounded so long games keep small saves) ---
	/** Seconds between two average forms of a species at the start (the spacing doubles when the list is thinned out). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lineage", meta = (ClampMin = "1"))
	float AncestorFormInterval = 30.f;

	/** Average forms kept per species. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lineage", meta = (ClampMin = "4", ClampMax = "256"))
	int32 MaxAncestorForms = 24;

	/** Births remembered with their parents, dead included (families of the life sheet). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lineage", meta = (ClampMin = "1000", ClampMax = "50000"))
	int32 MaxLifeRecords = 8000;

	/** Changes of the body graph remembered with the genome of their first carrier (the first of each kind always stays). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lineage", meta = (ClampMin = "8", ClampMax = "4096"))
	int32 MaxBodyChanges = 256;

	/** Key moments kept per species (the oldest after the founding are dropped first). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lineage", meta = (ClampMin = "4", ClampMax = "512"))
	int32 MaxLineageEvents = 64;

	/** Population sizes recorded as key moments the first time a species reaches them (ascending). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lineage")
	TArray<int32> PopulationMilestones = { 50, 100, 250, 500, 1000 };

	// --- Selection report (vision 16.5) ---
	/** Seconds of simulation covered by each selection report. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Selection report", meta = (ClampMin = "5"))
	float SelectionReportInterval = 60.f;

	/** Severity at or below which an adaptation is called favourable (comfortable climate, enough food, escaped attacks...). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Selection report", meta = (ClampMin = "0"))
	float FavorableSeverity = 0.03f;

	/** Severity from which a pressure is unfavourable (0.15: about one individual in seven dies of it, or +15 % energy). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Selection report", meta = (ClampMin = "0"))
	float UnfavorableSeverity = 0.15f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Selection report", meta = (ClampMin = "0"))
	float VeryUnfavorableSeverity = 0.5f;

	/** Offspring per lifetime from which reproduction is favourable (below 1, a population cannot replace itself). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Selection report", meta = (ClampMin = "1"))
	float FavorableOffspring = 2.f;

	// --- Events (vision 10.1). Species events are checked with each selection report. ---
	/** Events kept in the history (saved); when full, the oldest of the least important go first. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Events", meta = (ClampMin = "16", ClampMax = "10000"))
	int32 MaxEvents = 500;

	/** Birth of a species (vision 6.2): real seconds of slow motion before the pause (auto-pause on) or the return to the chosen speed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Events", meta = (ClampMin = "0", ClampMax = "15"))
	float SpeciationSlowMotionSeconds = 3.f;

	/** Simulation speed during that slow motion (1 = normal speed), whatever the chosen speed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Events", meta = (ClampMin = "0.05", ClampMax = "1"))
	float SpeciationSlowMotionSpeed = 0.25f;

	/** Below this many individuals, booms, collapses and pressure shifts are not events (too anecdotal). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Events", meta = (ClampMin = "1"))
	int32 MinEventPopulation = 20;

	/** Share of its recent high a population must lose to make a collapse. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Events", meta = (ClampMin = "0.1", ClampMax = "0.95"))
	float CrashFraction = 0.5f;

	/** Growth factor within one report window that makes a population boom. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Events", meta = (ClampMin = "1.1"))
	float BoomFactor = 2.f;

	/** Change of a gene's mean (0..1) since the last adaptation that makes a new one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Events", meta = (ClampMin = "0.01", ClampMax = "1"))
	float AdaptationThreshold = 0.08f;

	/** Births and deaths a selection report needs before a change of its main pressure is an event. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Events", meta = (ClampMin = "0"))
	int32 MinReportSample = 20;

	/** A new main pressure must be this many times as severe as the previous one (no event when two pressures alternate). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Events", meta = (ClampMin = "1"))
	float PressureShiftDominance = 1.5f;

	/** Individuals (and share of the species, 5 %) needed in a biome, at two checks in a row, to call it colonised. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Events", meta = (ClampMin = "1"))
	int32 ColonizationMinIndividuals = 5;

	/** Degrees of global climate drift between two climate events. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Events", meta = (ClampMin = "0.5"))
	float ClimateEventStep = 4.f;

	/** Generations recorded as events when a species first reaches them (ascending). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Events")
	TArray<int32> GenerationMilestones = { 10, 25, 50, 100, 200, 400 };

	// --- Manipulation (phase 7D-2): what free limbs take, carry and hold. Nothing for a body without them. ---
	/** Grasp of the limbs that do not walk (FEvoBodyPlan::CarryGrasp) under which nothing is carried. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Manipulation", meta = (ClampMin = "0"))
	float MinCarryGrasp = 0.02f;

	/** Carry grasp of a full hand: below it, a handful (and the young that can be held) shrinks in proportion. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Manipulation", meta = (ClampMin = "0.01"))
	float CarryGraspFull = 0.15f;

	/** A full handful of food: this many seconds of the body's eating rate. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Manipulation", meta = (ClampMin = "0"))
	float CarrySeconds = 6.f;

	/** Steps the limb reaches out, then the steps the digits close, before the load is held (the move waits). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Manipulation", meta = (ClampMin = "0"))
	int32 ApproachSteps = 2;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Manipulation", meta = (ClampMin = "1"))
	int32 GraspSteps = 2;

	/** Seconds a piece of food is held before it is dropped uneaten. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Manipulation", meta = (ClampMin = "1"))
	float MaxHoldSeconds = 60.f;

	/** Speed lost at full load (a full handful, or a young at the heaviest that can be held). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Manipulation", meta = (ClampMin = "0", ClampMax = "1"))
	float CarrySlow = 0.15f;

	/** Extra burn at full load, as a share of the basal burn (holding is an effort). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Manipulation", meta = (ClampMin = "0"))
	float CarryBurn = 0.1f;

	/** A young is carried while younger than this share of its maturity age. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Manipulation", meta = (ClampMin = "0", ClampMax = "1"))
	float CarryYoungAge = 0.5f;

	/** Heaviest young a full hand holds, as a share of the carrier's body mass. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Manipulation", meta = (ClampMin = "0"))
	float YoungLoad = 0.35f;

	/** Wrestling in a hunt: change of the capture chance per unit of advantage of hold (free grasp times mass), at most WrestleCap either way. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Manipulation", meta = (ClampMin = "0"))
	float WrestleWeight = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Manipulation", meta = (ClampMin = "0", ClampMax = "1"))
	float WrestleCap = 0.3f;

	/** Energy each wrestler spends, in units of its movement burn, won or lost. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Manipulation", meta = (ClampMin = "0"))
	float WrestleBurn = 0.5f;

	// --- Milestones of body forms (phase 7D-2): observation only, never read by a choice ---
	/** Upright: one bearing pair at least this upright, and at least this balance. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Milestones", meta = (ClampMin = "0", ClampMax = "1"))
	float UprightMin = 0.75f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Milestones", meta = (ClampMin = "0", ClampMax = "1"))
	float UprightBalance = 0.85f;

	/** Prehensile hands: a free front pair whose tip is a hand, with at least this grasp. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Milestones", meta = (ClampMin = "0"))
	float HandsMinGrasp = 0.05f;

	/** Regained legs: a re-expressed pair bearing at least this share. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Milestones", meta = (ClampMin = "0", ClampMax = "1"))
	float RegainedBearing = 0.5f;

	// --- Life manipulation ---
	/** Half-life (s) of the mutation boost left by cosmic rays. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Life manipulation", meta = (ClampMin = "1"))
	float MutationBoostHalfLife = 60.f;

	// --- Fields of the world (phase 7E, Docs/MONDE.md) ---
	/** Light, wind, weather, noise, scents, substrate and heat: one value per cell, each at its own whole number of steps. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World fields")
	FEvoWorldFieldSettings Fields;

	/** Inherited regulation of the body's heat, from ectotherm to endotherm (phase 7E-2): reads the felt temperature. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Thermoregulation")
	FEvoThermalSettings Thermal;

	// --- Charters (phase 7): read by the tools only (validator, benches), never by the simulation ---
	/** Sheets of the fields of the world and of the senses. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Charters")
	TSoftObjectPtr<UEvoFieldSenseCatalog> FieldSenseCatalog = TSoftObjectPtr<UEvoFieldSenseCatalog>(FSoftObjectPath(TEXT("/Game/Charters/DA_FieldSenseCharter.DA_FieldSenseCharter")));

	/** Fields and senses in use, by Id: each one needs a ready sheet. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Charters")
	TArray<FName> ActiveFields = { TEXT("Temperature") };

	/** Reference paths and their controls (evo.TestPath). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Charters")
	TSoftObjectPtr<UEvoPathCatalog> PathCatalog = TSoftObjectPtr<UEvoPathCatalog>(FSoftObjectPath(TEXT("/Game/Charters/DA_PathCatalog.DA_PathCatalog")));

	// --- Statistics ---
	/** Seconds of simulation between two statistics refreshes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Statistics")
	float StatsInterval = 0.5f;

	/** Living animals from which a species counts as established: it pays divine energy in the levels that use it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Statistics", meta = (ClampMin = "1"))
	int32 EstablishedPopulation = 10;

	/** Seconds of simulation between two history samples (population curve). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Statistics")
	float HistoryInterval = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Statistics")
	int32 MaxHistorySamples = 300;

	float GetStepDuration() const { return 1.f / FMath::Max(1, StepsPerSecond); }
};
