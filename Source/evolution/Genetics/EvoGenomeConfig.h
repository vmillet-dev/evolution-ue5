// Evolution — data asset describing every gene (display, mutation range, energy cost).

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Genetics/EvoGenome.h"
#include "Charter/EvoCharterTypes.h"
#include "EvoGenomeConfig.generated.h"

struct FEvoCreatureTuning;
class UEvoEnvironmentFactor;
class UEvoPartCatalog;
class UEvoFormCatalog;

/** The three kinds of genes of the vision (2.1, 5.2): what the organism is, how its traits are expressed, how it tends to behave. */
UENUM(BlueprintType)
enum class EEvoGeneCategory : uint8
{
	/** Basic biology: size, metabolism, senses, tolerances, fertility... */
	Fundamental	UMETA(DisplayName = "Fundamental"),
	/** Regulation: how much a trait or a module is developed (proportions, fur density, pigments...). */
	Regulation	UMETA(DisplayName = "Regulation"),
	/** Behavioural predisposition: sociability, caution, aggressiveness... */
	Behaviour	UMETA(DisplayName = "Behaviour")
};

/** Designer-facing description of one gene. */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoGeneDefinition
{
	GENERATED_BODY()

	/** Stable name used by formulas, environment factors and creature visuals to find the gene. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
	FName Id;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display")
	FText DisplayName;

	/** One sentence: what the gene changes for survival. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display", meta = (MultiLine = true))
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display")
	FLinearColor UIColor = FLinearColor(0.4f, 0.8f, 0.7f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
	EEvoGeneCategory Category = EEvoGeneCategory::Fundamental;

	/** Inherit a second, silent allele. Either copy may be transmitted. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inheritance")
	bool bDiploid = false;

	/** Value of the gene in genomes that do not set it (new genes added to an existing game). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mutation", meta = (ClampMin = "0", ClampMax = "1"))
	float DefaultValue = 0.5f;

	/** Standard deviation of the random variation applied at each birth. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mutation", meta = (ClampMin = "0", ClampMax = "0.5"))
	float MutationSigma = 0.05f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mutation", meta = (ClampMin = "0", ClampMax = "1"))
	float MinValue = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mutation", meta = (ClampMin = "0", ClampMax = "1"))
	float MaxValue = 1.f;

	/** Extra fraction of basal energy burn when the gene is at 1 (the price of the trait). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Energy", meta = (ClampMin = "0"))
	float EnergyCost = 0.25f;

	/** Weight of the gene in the genetic distance used to detect new species. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speciation", meta = (ClampMin = "0"))
	float SpeciationWeight = 1.f;
};

/**
 * A morphological module: a body structure a genome has at some level (legs: number of pairs; a wing
 * or a shell: 0 absent, 1 present...). Levels change by rare structural mutations, one step at a time.
 */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoModuleDefinition
{
	GENERATED_BODY()

	/** Stable name used by formulas, visuals and saves to find the module. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
	FName Id;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display", meta = (MultiLine = true))
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Level", meta = (ClampMin = "0", ClampMax = "254"))
	int32 MinLevel = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Level", meta = (ClampMin = "0", ClampMax = "254"))
	int32 MaxLevel = 1;

	/** Level of genomes that do not set it (new modules added to an existing game, data made before). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Level", meta = (ClampMin = "0", ClampMax = "254"))
	int32 DefaultLevel = 0;

	/** Probability, at each birth, that the level moves one step up or down. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mutation", meta = (ClampMin = "0", ClampMax = "1"))
	float MutationChance = 0.01f;

	/** Extra fraction of basal energy burn for each level above MinLevel (the price of the structure). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Energy", meta = (ClampMin = "0"))
	float EnergyCostPerLevel = 0.05f;
};

/** One input of a phenotype trait: a gene value or a module level, times a weight. */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoTraitTerm
{
	GENERATED_BODY()

	/** Gene read by the term (leave None to read a module). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Trait")
	FName Gene;

	/** Module whose level is read when Gene is None. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Trait")
	FName Module;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Trait")
	float Weight = 1.f;

	/** Only what the gene (or the module level) has above this value counts: a gene drifting below it changes nothing yet (0: all of it). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Trait", meta = (ClampMin = "0"))
	float Threshold = 0.f;
};

/**
 * A phenotype trait: something the body is or can do (size, locomotion, gliding...), computed from the
 * genotype as Base + sum of the terms, clamped. Built-in formulas, innovations and performance read traits
 * rather than genes, so the genotype-to-body mapping is data (vision 2.4).
 */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoTraitDefinition
{
	GENERATED_BODY()

	/** Stable name used by formulas and data to find the trait. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
	FName Id;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display", meta = (MultiLine = true))
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Value")
	float Base = 0.f;

	/** Terms referring to a gene or module the config does not have are ignored. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Value")
	TArray<FEvoTraitTerm> Terms;

	/** When set, the trait only exists if this module is present (level above 0): otherwise it is MinValue. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Value")
	FName RequiredModule;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Value")
	float MinValue = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Value")
	float MaxValue = 1.f;
};

/**
 * How the body plan traits shape the body and what each shape changes (UEvoGenomeConfig::ComputeBodyPlan).
 * Geometry is in girths (trunk diameter = 1). Four mechanisms: mass from the volume of the segments,
 * locomotion per medium (ground, burrow, water, branches), stature (sight, reach, being seen) and support
 * (grip, load of the armour). Relative factors are divided by those of the default genome, so a default
 * animal is unchanged by any tuning here.
 */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoBodyPlanTuning
{
	GENERATED_BODY()

	// --- Traits read (missing trait: the value in brackets of the range below) ---
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Traits")
	FName BodyLengthTrait = TEXT("BodyLength");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Traits")
	FName NeckLengthTrait = TEXT("NeckLength");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Traits")
	FName TailLengthTrait = TEXT("TailLength");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Traits")
	FName LegLengthTrait = TEXT("Proportions");

	/** Module whose presence gives a tail (level 2 and more: longer, stronger tail). None = always a tail. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Traits")
	FName TailModule = TEXT("Tail");

	// --- Geometry: segment lengths for a trait at 0 (X) and 1 (Y) ---
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Geometry")
	FVector2D TrunkLength = FVector2D(1.f, 5.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Geometry")
	FVector2D NeckLength = FVector2D(0.15f, 2.6f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Geometry")
	FVector2D TailLength = FVector2D(0.3f, 3.2f);

	/** Extra tail length per tail module level above 1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Geometry", meta = (ClampMin = "0"))
	float TailGrowthPerLevel = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Geometry")
	FVector2D LegLength = FVector2D(0.35f, 2.2f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Geometry", meta = (ClampMin = "0.1"))
	float HeadLength = 0.7f;

	/** Share of the neck length raised above the shoulders when the animal looks around. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Geometry", meta = (ClampMin = "0", ClampMax = "1"))
	float NeckRaise = 0.7f;

	/** A biped stands half upright: share of its trunk length added to its head height. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Geometry", meta = (ClampMin = "0", ClampMax = "1"))
	float BipedTrunkRaise = 0.3f;

	/** Long trunks get thinner: trunk cross-section varies as length ^ -this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Geometry", meta = (ClampMin = "0", ClampMax = "1"))
	float ElongationThinning = 0.35f;

	// --- Mass: volume per girth of length of each segment ---
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mass", meta = (ClampMin = "0"))
	float TrunkVolume = 0.78f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mass", meta = (ClampMin = "0"))
	float HeadVolume = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mass", meta = (ClampMin = "0"))
	float NeckVolume = 0.16f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mass", meta = (ClampMin = "0"))
	float TailVolume = 0.1f;

	/** Per leg (two per pair). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mass", meta = (ClampMin = "0"))
	float LegVolume = 0.05f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mass")
	FVector2D MassScaleClamp = FVector2D(0.6f, 1.8f);

	// --- Ground: stride, legs, crawling ---
	/** Speed grows as (leg length / middle of its range) ^ this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ground", meta = (ClampMin = "0", ClampMax = "1"))
	float StrideExponent = 0.45f;

	/** Speed lost per leg pair beyond two (coordination). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ground", meta = (ClampMin = "0", ClampMax = "0.3"))
	float ExtraPairSpeedLoss = 0.07f;

	/** Trunk length each pair of legs needs, in leg lengths: crowded legs get in each other's way. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ground", meta = (ClampMin = "0"))
	float LegRoom = 0.55f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ground", meta = (ClampMin = "0"))
	float CrowdingPenalty = 0.6f;

	/** A long trunk on legs sags: speed lost per girth of trunk beyond SagFrom. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ground", meta = (ClampMin = "0"))
	float TrunkSag = 0.06f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ground", meta = (ClampMin = "0"))
	float SagFrom = 2.4f;

	/** Crawling speed of a legless body (relative to a default walker): base, per girth of trunk beyond 1, per girth of tail. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ground", meta = (ClampMin = "0"))
	float CrawlBase = 0.32f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ground", meta = (ClampMin = "0"))
	float CrawlPerLength = 0.08f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ground", meta = (ClampMin = "0"))
	float CrawlPerTail = 0.03f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ground", meta = (ClampMin = "0"))
	float CrawlMax = 0.7f;

	// --- Biped balance: base + tail weight * (tail - neck weight * neck), clamped to [0.5, 1] ---
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Balance")
	float BipedBalanceBase = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Balance")
	float BipedTailBalance = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Balance")
	float BipedNeckWeight = 0.6f;

	/** Share of ground speed and of grip an unbalanced biped loses. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Balance", meta = (ClampMin = "0", ClampMax = "1"))
	float BalanceSpeedWeight = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Balance", meta = (ClampMin = "0", ClampMax = "1"))
	float BalanceGripWeight = 0.4f;

	// --- Burrows ---
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Burrow", meta = (ClampMin = "0"))
	float BurrowLegless = 1.1f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Burrow", meta = (ClampMin = "0"))
	float BurrowPerLength = 0.08f;

	/** Drag per girth of leg (beyond the middle of its range) and of neck (beyond 1). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Burrow", meta = (ClampMin = "0"))
	float BurrowLegDrag = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Burrow", meta = (ClampMin = "0"))
	float BurrowNeckDrag = 0.25f;

	/** More feet dig and push better: per pair beyond two. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Burrow", meta = (ClampMin = "0"))
	float BurrowPerPair = 0.05f;

	// --- Water ---
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Water", meta = (ClampMin = "0"))
	float SwimUndulation = 0.5f;

	/** Drag per leg pair per girth of leg beyond the middle of its range. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Water", meta = (ClampMin = "0"))
	float SwimLegDrag = 0.08f;

	/** Undulation: share of the trunk length, of the tail length, and loss per leg pair. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Water", meta = (ClampMin = "0"))
	float UndulationTrunk = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Water", meta = (ClampMin = "0"))
	float UndulationTail = 0.4f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Water", meta = (ClampMin = "0"))
	float UndulationPerPair = 0.15f;

	// --- Branches ---
	/** Grip of a legless body coiling around trunks: base, per girth of trunk beyond 1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grip", meta = (ClampMin = "0"))
	float CoilBase = 0.55f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grip", meta = (ClampMin = "0"))
	float CoilPerLength = 0.12f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grip", meta = (ClampMin = "0"))
	float BipedGrip = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grip", meta = (ClampMin = "0"))
	float GripPerPair = 0.07f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grip", meta = (ClampMin = "0"))
	float TailGrip = 0.04f;

	// --- Energy of movement ---
	/** Move burn per relative leg length (1 at the middle of its range). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement cost", meta = (ClampMin = "0"))
	float LegMoveCost = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement cost", meta = (ClampMin = "0"))
	float PairMoveCost = 0.06f;

	/** Move burn of a crawling body (it is slow, so it spends little per second anyway). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement cost", meta = (ClampMin = "0"))
	float CrawlMoveCost = 1.2f;

	// --- Stature and grazing ---
	/** Perception gained per unit of stature above the default (lost below), clamped. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stature", meta = (ClampMin = "0"))
	float StaturePerception = 0.12f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stature", meta = (ClampMin = "0"))
	float MaxStaturePerception = 0.15f;

	/** The mouth reaches the ground if neck + this >= hip height; each girth missing divides grazing by 1 + GrazeGapPenalty. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stature", meta = (ClampMin = "0"))
	float GrazeAllowance = 0.85f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stature", meta = (ClampMin = "0"))
	float GrazeGapPenalty = 0.6f;

	/** Armour slows as sqrt(2 / leg pairs) ^ this: more legs share the load (crawlers: as a quadruped). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Support", meta = (ClampMin = "0"))
	float LoadExponent = 1.f;
};

/**
 * Every gene lives here, so genetics can be extended and tuned without recompiling:
 * add an entry to Genes, then reference its Id from an environment factor (tolerance), a
 * creature visual part (shape) or one of the core gene slots below (body formulas).
 */
UCLASS(BlueprintType)
class EVOLUTION_API UEvoGenomeConfig : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UEvoGenomeConfig();

	/**
	 * Gene list (at most 64). The index of a gene is its slot in every genome. Saves find genes by Id, so
	 * genes can be added, removed or reordered; genomes stored in data assets (levels, powers) use slots.
	 */
	UPROPERTY(EditAnywhere, Category = "Genes", meta = (TitleProperty = "Id"))
	TArray<FEvoGeneDefinition> Genes;

	/** Morphological modules (at most 16). Same rules as genes: the index is the slot, saves use the Id. */
	UPROPERTY(EditAnywhere, Category = "Modules", meta = (TitleProperty = "Id"))
	TArray<FEvoModuleDefinition> Modules;

	/** Set once Modules has been filled (configs made before modules get the Legs module on load). */
	UPROPERTY()
	bool bModulesInitialized = false;

	/** Phenotype traits (at most 32): what the genes and modules make of the body. */
	UPROPERTY(EditAnywhere, Category = "Phenotype", meta = (TitleProperty = "Id"))
	TArray<FEvoTraitDefinition> Traits;

	/** Set once Traits has been filled (configs made before traits get the default ones on load). */
	UPROPERTY()
	bool bTraitsInitialized = false;

	/** Version of the built-in genes and traits this config holds (0: made before phase 7E-2). Older configs get the newer
	 *  ones on load, appended when their Id is missing (the owner's edits are kept): 1 = Thermoregulation gene, Regulation trait. */
	UPROPERTY(EditAnywhere, AdvancedDisplay, Category = "Genes")
	int32 DefaultsVersion = 0;

	static constexpr int32 CurrentDefaultsVersion = 1;

	/** Appends the genes and traits of the versions above DefaultsVersion (also called by the content builder). */
	void UpgradeDefaults();

	// --- Core traits: which trait drives each built-in formula (None or missing = neutral value) ---
	/** Body mass, energy reserves, lifespan; slows the creature down (neutral 0.5). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Core traits")
	FName BodySizeTrait = TEXT("BodySize");

	/** Walking speed (neutral 0.5). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Core traits")
	FName LocomotionTrait = TEXT("Locomotion");

	/** Vision range (neutral 0.5). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Core traits")
	FName PerceptionTrait = TEXT("Perception");

	/** Pace of life: burn, growth, ageing (neutral 0.5). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Core traits")
	FName MetabolicRateTrait = TEXT("MetabolicRate");

	/** Litter size, r / K strategy (neutral 0). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Core traits")
	FName FecundityTrait = TEXT("Fecundity");

	/** Defence against predators (neutral 0). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Core traits")
	FName ArmourTrait = TEXT("Armour");

	/** Ability to climb into the canopy and move in it (neutral 0: no climbing). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Core traits")
	FName ClimbingTrait = TEXT("Climbing");

	/** Fruit digestion trait built by BuildDefaultTraits (the fruit food resource names the trait it reads). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Core traits")
	FName FruitDigestionTrait = TEXT("FruitDigestion");

	/** Grass digestion trait built by BuildDefaultTraits (the grass food resource names the trait it reads). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Core traits")
	FName GrassDigestionTrait = TEXT("GrassDigestion");

	// --- Genes the default canopy traits read (BuildDefaultTraits) ---
	UPROPERTY(EditAnywhere, Category = "Default traits")
	FName ClimbingGene = TEXT("Climbing");

	UPROPERTY(EditAnywhere, Category = "Default traits")
	FName FruitDietGene = TEXT("FruitDiet");

	// --- Legacy: genes the built-in formulas read before traits; they only build the default traits ---
	UPROPERTY(EditAnywhere, Category = "Legacy")
	FName SizeGene = TEXT("Size");

	UPROPERTY(EditAnywhere, Category = "Legacy")
	FName SpeedGene = TEXT("Speed");

	UPROPERTY(EditAnywhere, Category = "Legacy")
	FName VisionGene = TEXT("Vision");

	UPROPERTY(EditAnywhere, Category = "Legacy")
	FName MetabolismGene = TEXT("Metabolism");

	UPROPERTY(EditAnywhere, Category = "Legacy")
	FName FertilityGene = TEXT("Fertility");

	UPROPERTY(EditAnywhere, Category = "Legacy")
	FName DefenseGene = TEXT("Defense");

	/** Module counting leg pairs: body plan (0 = legless), leg layout of the visuals (None = always 2 pairs). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Core modules")
	FName LegsModule = TEXT("Legs");

	/** Body plan: how segment lengths and leg pairs shape the body and what each shape changes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body plan")
	FEvoBodyPlanTuning BodyPlan;

	/** Body graph (phase 7B): how inherited segments and pairs develop, bear the body and push; corrections to BodyPlan, zero for legacy bodies. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body plan")
	FEvoBodyGraphTuning BodyGraph;

	/** Module whose presence gives the converted body graph its antennae (sense slots of the head). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Core modules")
	FName AntennaeModule = TEXT("Sensors");

	// --- Charters (phase 7): read by the tools only (validator, gallery, benches), never by the simulation ---
	/** Sheets of the body parts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Charters")
	TSoftObjectPtr<UEvoPartCatalog> PartCatalog = TSoftObjectPtr<UEvoPartCatalog>(FSoftObjectPath(TEXT("/Game/Charters/DA_PartCharter.DA_PartCharter")));

	/** Parts in use, by Id: each one needs a ready sheet. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Charters")
	TArray<FName> ActiveParts = { TEXT("Legs") };

	/** Names given to the forms afterwards. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Charters")
	TSoftObjectPtr<UEvoFormCatalog> FormCatalog = TSoftObjectPtr<UEvoFormCatalog>(FSoftObjectPath(TEXT("/Game/Charters/DA_FormCatalog.DA_FormCatalog")));

	/** Limits of the body graph and upkeep of its complexity (measured in phase 7A, applied with the graph). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Charters")
	FEvoComplexityBudget Complexity;

	// --- Mutation ---
	/** Probability that a given gene mutates at birth. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mutation", meta = (ClampMin = "0", ClampMax = "1"))
	float MutationChancePerGene = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mutation", meta = (ClampMin = "0", ClampMax = "1"))
	float RegulationChance = 0.35f;

	/** OutOrigins: which parent gave each gene (the expressed copy) and module. */
	FEvoGenome Recombine(const FEvoGenome& A, const FEvoGenome& B, FRandomStream& Rng, struct FEvoGeneOrigins* OutOrigins = nullptr) const;
	/** A change at birth counts as a mutation of its own from this many usual steps of the gene (most genes vary a little at every birth). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mutation", meta = (ClampMin = "0"))
	float NotableMutationSteps = 1.5f;
	float GetNotableMutation(int32 Gene) const { return NotableMutationSteps * Genes[Gene].MutationSigma * GlobalMutationScale; }
	/** Marks what a mutation changed between the inherited genome and the child. */
	void MarkMutations(const FEvoGenome& Inherited, const FEvoGenome& Child, struct FEvoGeneOrigins& Origins) const;

	/** Global multiplier on every gene's sigma (tuning knob, also exposed as a console variable). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mutation", meta = (ClampMin = "0"))
	float GlobalMutationScale = 1.f;

	// --- Legacy: settings of the leg pairs before modules; they only build the Legs module of older configs ---
	UPROPERTY(EditAnywhere, Category = "Legacy", meta = (ClampMin = "0", ClampMax = "1"))
	float LegPairMutationChance = 0.01f;

	UPROPERTY(EditAnywhere, Category = "Legacy", meta = (ClampMin = "1", ClampMax = "3"))
	int32 MinLegPairs = 1;

	UPROPERTY(EditAnywhere, Category = "Legacy", meta = (ClampMin = "1", ClampMax = "3"))
	int32 MaxLegPairs = 3;

	UPROPERTY(EditAnywhere, Category = "Legacy", meta = (ClampMin = "0"))
	float LegPairEnergyCost = 0.08f;

	/** Hue drift per birth (lineage colour stays recognisable). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mutation", meta = (ClampMin = "0", ClampMax = "0.1"))
	float HueDrift = 0.004f;

	// --- Linked genes ---
	/** A big body caps the reachable speed (0 = no link, 1 = max size halves speed). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Linked genes", meta = (ClampMin = "0", ClampMax = "1"))
	float SizeSpeedPenalty = 0.25f;

	/** Heavy horns and armour slow the creature down (fraction of speed lost at defense 1). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Linked genes", meta = (ClampMin = "0", ClampMax = "1"))
	float DefenseSpeedPenalty = 0.15f;

	/** Largest litter, reached at fertility 1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Linked genes", meta = (ClampMin = "1", ClampMax = "4"))
	int32 MaxLitterSize = 3;

	/** Legacy: speed bonus per leg pair before the body plan (unused, BodyPlan decides what legs do). */
	UPROPERTY(EditAnywhere, Category = "Legacy", meta = (ClampMin = "0"))
	float LegPairSpeedBonus = 0.12f;

	// --- API ---
	int32 NumGenes() const { return FMath::Min(Genes.Num(), EvoMaxGenes); }
	int32 NumModules() const { return FMath::Min(Modules.Num(), EvoMaxModules); }
	int32 NumTraits() const { return FMath::Min(Traits.Num(), EvoMaxTraits); }

	/** Index of a trait in phenotypes, INDEX_NONE if unknown. */
	UFUNCTION(BlueprintPure, Category = "Evolution|Genetics")
	int32 FindTrait(FName TraitId) const;

	/** Value of a named trait for a genome (0 if the trait does not exist). */
	UFUNCTION(BlueprintPure, Category = "Evolution|Genetics")
	float GetTraitValue(const FEvoGenome& Genome, FName TraitId) const;

	/** Fills Out[0 .. NumTraits) with the trait values of a genome. */
	void ComputeTraits(const FEvoGenome& Genome, float* Out) const;
	float ComputeTrait(const FEvoGenome& Genome, int32 TraitIndex) const;

	/** Body size trait of a genome (0.5 without one): births size their offspring with it. */
	float GetBodySize(const FEvoGenome& Genome) const;

	/**
	 * Replaces Traits with the default ones, one per core trait, each reading its legacy core gene. With the
	 * canopy genes: climbing (hindered by size), fruit and grass digestion (a fruit diet digests grass worse),
	 * and climbers walk a little slower.
	 */
	void BuildDefaultTraits();

	/** Index of a module in genomes, INDEX_NONE if unknown. */
	UFUNCTION(BlueprintPure, Category = "Evolution|Genetics")
	int32 FindModule(FName ModuleId) const;

	/** Level of a named module in a genome (0 if the module does not exist). */
	UFUNCTION(BlueprintPure, Category = "Evolution|Genetics")
	int32 GetModuleLevel(const FEvoGenome& Genome, FName ModuleId) const;

	/** Leg pairs of a genome (2 when the config has no legs module). */
	UFUNCTION(BlueprintPure, Category = "Evolution|Genetics")
	int32 GetLegPairs(const FEvoGenome& Genome) const;

	int32 GetLegsModuleIndex() const { return GetCore().Legs; }

	/**
	 * Makes a genome coming from data (level, power, older save) valid for this config: unset or
	 * out-of-range module levels get their default (the legacy LegPairs field for the legs module).
	 */
	void Sanitize(FEvoGenome& Genome) const;

	/** Gene / module Ids in slot order: what saves store to find them again. */
	TArray<FName> MakeGeneLayout() const;
	TArray<FName> MakeModuleLayout() const;

	/** Gene layout of saves that did not store one (versions 1 to 3). */
	static TArray<FName> GetLegacyGeneLayout(int32 SaveVersion);

	/** Index of a gene in genomes, INDEX_NONE if unknown. */
	UFUNCTION(BlueprintPure, Category = "Evolution|Genetics")
	int32 FindGene(FName GeneId) const;

	/** A genome with every gene at its default value. */
	UFUNCTION(BlueprintPure, Category = "Evolution|Genetics")
	FEvoGenome MakeDefaultGenome() const;

	/** Default genome with some genes overridden by name. */
	FEvoGenome MakeGenome(const TMap<FName, float>& Values, int32 LegPairs = 2, float Hue = 0.33f) const;


	/** Value of a named gene in a genome (0.5 if the gene does not exist). */
	UFUNCTION(BlueprintPure, Category = "Evolution|Genetics")
	float GetGeneValue(const FEvoGenome& Genome, FName GeneId) const;

	/** Returns a mutated copy of Parent. */
	/** Locks: bits of the genes and modules that research has not opened yet (they stay as they are). */
	/** BodyLocks: bits of the structural operations of the body graph research has not opened yet (EEvoBodyOperation). */
	FEvoGenome Mutate(const FEvoGenome& Parent, FRandomStream& Rng, float MutationScale = 1.f, uint64 GeneLocks = 0, uint32 ModuleLocks = 0, uint32 BodyLocks = 0) const;

	/** Whether a newborn's body develops: its reserves cover BodyGraph.MinReserveSeconds of its basal burn (OutSeconds: how many). */
	bool IsViable(const FEvoPhenotype& Phenotype, float* OutSeconds = nullptr) const;
	/** Name of a gene or module found by Id. */
	FText GetTraitLabel(FName Id) const;

	/** Body plan of a genome (traits computed here). */
	UFUNCTION(BlueprintPure, Category = "Evolution|Genetics")
	FEvoBodyPlan ComputeBodyPlan(const FEvoGenome& Genome) const;

	/** Body plan from already computed traits (indexed like Traits). */
	FEvoBodyPlan ComputeBodyPlan(const FEvoGenome& Genome, const float* TraitValues) const;

	/** Body plan from computed traits and the body they developed into (DevelopBody). */
	FEvoBodyPlan ComputeBodyPlan(const FEvoGenome& Genome, const float* TraitValues, const FEvoDevelopedBody& Developed) const;

	/**
	 * The legacy body plan (phase 6 formulas, leg pairs read from the Legs module), relative to the default genome: the oracle
	 * the body graph must reproduce for every legacy body. Tests only.
	 */
	FEvoBodyPlan ComputeOracleBodyPlan(const FEvoGenome& Genome) const;

	/** Body graph a genome without one stands for: built from its Legs, Tail and antennae modules, without any random draw. */
	FEvoBodyGenome ConvertBodyGenome(const FEvoGenome& Genome) const;

	/** The genome's own body graph if present, else its conversion (written into Scratch). */
	const FEvoBodyGenome& ResolveBodyGenome(const FEvoGenome& Genome, FEvoBodyGenome& Scratch) const;

	/** Gives the genome its own body graph (converted) if it has none yet: from then on the graph is the authority. */
	void MaterializeBodyGraph(FEvoGenome& Genome) const;

	/** Develops the body graph of a genome from computed traits (indexed like Traits). */
	void DevelopBody(const FEvoGenome& Genome, const float* TraitValues, FEvoDevelopedBody& Out) const;

	/** With a body graph present: the Legs module becomes its projection (bearing pairs, rounded, within the module's range). */
	void SyncBodyProjection(FEvoGenome& Genome) const;

	/** Genotype to phenotype: traits, then the physiology derived from the core traits (environment factors give the comfort ranges). */
	FEvoPhenotype ComputePhenotype(const FEvoGenome& Genome, const FEvoCreatureTuning& Tuning, TConstArrayView<TObjectPtr<UEvoEnvironmentFactor>> Factors) const;

	/** Weighted genetic distance in [0, 1] (0 = identical). */
	/** Ignored: bits of the genes left out (those research has not opened yet cannot tell two populations apart). */
	float GeneticDistance(const FEvoGenome& A, const FEvoGenome& B, uint64 Ignored = 0) const;
	float GeneticDistance(const float* A, const float* B, uint64 Ignored = 0) const;

	UFUNCTION(BlueprintPure, Category = "Evolution|Genetics")
	FText GetGeneDisplayName(int32 GeneIndex) const { return Genes.IsValidIndex(GeneIndex) ? Genes[GeneIndex].DisplayName : FText::GetEmpty(); }

	UFUNCTION(BlueprintPure, Category = "Evolution|Genetics")
	FText GetGeneDescription(int32 GeneIndex) const { return Genes.IsValidIndex(GeneIndex) ? Genes[GeneIndex].Description : FText::GetEmpty(); }

	UFUNCTION(BlueprintPure, Category = "Evolution|Genetics")
	FLinearColor GetGeneColor(int32 GeneIndex) const { return Genes.IsValidIndex(GeneIndex) ? Genes[GeneIndex].UIColor : FLinearColor::White; }

	const FEvoGeneDefinition* GetGene(int32 GeneIndex) const { return Genes.IsValidIndex(GeneIndex) ? &Genes[GeneIndex] : nullptr; }

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif
	virtual void PostLoad() override;

private:
	struct FResolvedTerm
	{
		int32 Gene = INDEX_NONE;
		int32 Module = INDEX_NONE;
		float Weight = 0.f;
		float Threshold = 0.f;
	};
	struct FResolvedTrait
	{
		TArray<FResolvedTerm> Terms;
		int32 RequiredModule = INDEX_NONE;
	};
	/** Names resolved to slots once (invalidated when the asset loads or is edited). */
	struct FCoreIndices
	{
		int32 BodySize = INDEX_NONE;
		int32 Locomotion = INDEX_NONE;
		int32 Perception = INDEX_NONE;
		int32 MetabolicRate = INDEX_NONE;
		int32 Fecundity = INDEX_NONE;
		int32 Armour = INDEX_NONE;
		int32 Climbing = INDEX_NONE;
		int32 Legs = INDEX_NONE;
		int32 BodyLength = INDEX_NONE;
		int32 NeckLength = INDEX_NONE;
		int32 TailLength = INDEX_NONE;
		int32 LegLength = INDEX_NONE;
		int32 TailModule = INDEX_NONE;
		int32 Antennae = INDEX_NONE;
		TArray<FResolvedTrait> Traits;
		/** Raw body plan of the default genome: relative factors are divided by it. */
		FEvoBodyPlan ReferenceBody;
		/** Body size trait of the default genome (load of a body: relative to it). */
		float ReferenceSize = 0.5f;
		bool bValid = false;
	};
	/** Legacy segment lengths in girths, from the traits: shared by the oracle and the development. */
	struct FAxialLengths
	{
		float Trunk = 1.8f, Neck = 0.8f, Tail = 1.4f, Head = 0.7f, Leg = 1.3f, LegMiddle = 1.3f, Girth = 1.f;
	};
	FAxialLengths ComputeAxialLengths(const FEvoGenome& Genome, const float* TraitValues, const FCoreIndices& C) const;
	/** Legacy body plan with absolute factors for a number of adult leg pairs, their length scaled by LegScale (1 = the traits'). */
	FEvoBodyPlan ComputeLegacyBodyPlan(const FEvoGenome& Genome, const float* TraitValues, const FCoreIndices& C, int32 Pairs, float LegScale = 1.f) const;
	/** Body plan with absolute factors (not divided by the reference) of a developed body. */
	FEvoBodyPlan ComputeRawBodyPlan(const FEvoGenome& Genome, const float* TraitValues, const FCoreIndices& C, const FEvoDevelopedBody& Developed) const;
	/** Divides the relative factors by those of the reference body. */
	void MakeRelative(FEvoBodyPlan& Body, const FCoreIndices& C) const;
	/** Structural mutations of the body graph (every class draws its lot; a lock or a cap only stops it from applying). */
	void MutateBody(FEvoGenome& Child, FRandomStream& Rng, float Scale, uint32 BodyLocks) const;
	const FCoreIndices& GetCore() const;

	mutable FCoreIndices Core;

	/** Configs made before modules: builds the Legs module from the legacy settings. */
	void UpgradeModules();
	/** Configs made before traits: builds the default traits from the legacy core genes. */
	void UpgradeTraits();
};

/**
 * Moves genome values from one layout of gene / module Ids to another (a save made with another
 * gene list). Target slots missing from the source get GeneFill / ModuleFill.
 */
struct EVOLUTION_API FEvoGenomeRemap
{
	/** Per target slot: slot in the source layout, INDEX_NONE when the source does not have it. */
	TArray<int32> GeneSource;
	TArray<int32> ModuleSource;
	TArray<float> GeneFill;
	TArray<uint8> ModuleFill;
	bool bIdentity = true;

	/** Fills default to 0.5 for genes and EvoModuleUnset for modules (Sanitize then gives the default level). */
	static FEvoGenomeRemap Make(TConstArrayView<FName> SourceGenes, TConstArrayView<FName> SourceModules, TConstArrayView<FName> TargetGenes, TConstArrayView<FName> TargetModules);

	void Apply(FEvoGenome& Genome) const;
	/** Gene statistics: missing genes get GeneFill, or 0 for deviations. */
	void Apply(FEvoGeneVector& Vector, bool bDeviation) const;
};
