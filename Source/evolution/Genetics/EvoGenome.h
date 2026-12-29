// Evolution — genome value type and derived creature statistics.

#pragma once

#include "CoreMinimal.h"
#include "Core/EvoTypes.h"
#include "Genetics/EvoBodyGraph.h"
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

	/**
	 * Body graph (phase 7B): segments, pairs of appendages, sense slots. Absent (version 0) while no change of structure
	 * has touched the lineage: the body is then the one the Legs and Tail modules describe (UEvoGenomeConfig::ResolveBodyGenome).
	 * Present, it is the only authority on the appendages and the Legs module follows it as a projection.
	 */
	UPROPERTY(EditAnywhere, Category = "Genome")
	FEvoBodyGenome BodyGraph;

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

/** Silhouette family of a body plan, from its number of leg pairs (display and animation only). */
UENUM(BlueprintType)
enum class EEvoBodyForm : uint8
{
	/** No legs: crawls by undulating the whole body. */
	Serpentine	UMETA(DisplayName = "Serpentine"),
	/** One pair: stands up, balanced by its tail. */
	Biped		UMETA(DisplayName = "Biped"),
	Quadruped	UMETA(DisplayName = "Quadruped"),
	Hexapod		UMETA(DisplayName = "Hexapod"),
	/** Four pairs or more. */
	Octopod		UMETA(DisplayName = "Octopod")
};

/**
 * Body plan: the shape the phenotype gives the body (segments, legs, stature) and what that shape changes
 * physically. Computed with the phenotype from the body plan traits (UEvoGenomeConfig::BodyPlan); the
 * simulation reads the relative factors, the renderer the geometry, so every shape seen is a shape lived.
 * Lengths are in girths (trunk diameter = 1). Relative factors are 1 for the default genome of the config.
 */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoBodyPlan
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Body plan")
	EEvoBodyForm Form = EEvoBodyForm::Quadruped;

	UPROPERTY(BlueprintReadOnly, Category = "Body plan")
	int32 LegPairs = 2;

	// --- Geometry (girths) ---
	UPROPERTY(BlueprintReadOnly, Category = "Body plan|Geometry")
	float TrunkLength = 1.8f;

	UPROPERTY(BlueprintReadOnly, Category = "Body plan|Geometry")
	float NeckLength = 0.8f;

	/** 0 without a tail. */
	UPROPERTY(BlueprintReadOnly, Category = "Body plan|Geometry")
	float TailLength = 1.4f;

	/** 0 without legs. */
	UPROPERTY(BlueprintReadOnly, Category = "Body plan|Geometry")
	float LegLength = 1.3f;

	UPROPERTY(BlueprintReadOnly, Category = "Body plan|Geometry")
	float HeadLength = 0.7f;

	/** Trunk diameter relative to the default body: long trunks are thinner. */
	UPROPERTY(BlueprintReadOnly, Category = "Body plan|Geometry")
	float Girth = 1.f;

	/** Hip height (0 for a body lying on the ground). */
	UPROPERTY(BlueprintReadOnly, Category = "Body plan|Geometry")
	float HipHeight = 1.3f;

	/** Height of the head when the animal looks around. */
	UPROPERTY(BlueprintReadOnly, Category = "Body plan|Geometry")
	float HeadHeight = 2.3f;

	/** Nose to tail tip. */
	UPROPERTY(BlueprintReadOnly, Category = "Body plan|Geometry")
	float TotalLength = 4.7f;

	// --- What the shape changes (relative to the default body) ---
	/** Body mass factor: the volume of trunk, neck, tail and legs. */
	UPROPERTY(BlueprintReadOnly, Category = "Body plan|Effects")
	float MassScale = 1.f;

	/** Head height: sight over the grass, high leaves within reach, but seen from afar (hidden in the grass below 1). */
	UPROPERTY(BlueprintReadOnly, Category = "Body plan|Effects")
	float Stature = 1.f;

	/** 0..1: how easily the mouth reaches the ground (long legs need a long neck to graze). */
	UPROPERTY(BlueprintReadOnly, Category = "Body plan|Effects")
	float GrazeEase = 1.f;

	/**
	 * 0.5..1: balance of a biped (its tail counterweights trunk and neck); 1 for the other forms. A body of its own graph also
	 * leans with its centre of mass: arms and heavy hands in front of its feet pull it forward (FEvoDevelopedBody::BalanceLever).
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Body plan|Effects")
	float Balance = 1.f;

	/** Speed on open ground: stride, number of legs and room for them, or crawling. */
	UPROPERTY(BlueprintReadOnly, Category = "Body plan|Effects")
	float GroundGait = 1.f;

	/** Speed in burrows: low, long, legless bodies slip through; long legs and necks get stuck. */
	UPROPERTY(BlueprintReadOnly, Category = "Body plan|Effects")
	float BurrowGait = 1.f;

	/** Speed in water: undulation of a long body and tail; long legs drag (fins come on top). */
	UPROPERTY(BlueprintReadOnly, Category = "Body plan|Effects")
	float SwimGait = 1.f;

	/** Hold on trunks and branches: more feet, a tail, or a long body coiling (bipeds hold worse). */
	UPROPERTY(BlueprintReadOnly, Category = "Body plan|Effects")
	float Grip = 1.f;

	/** Energy per unit of movement: long strides and more legs cost more, crawling costs more per step. */
	UPROPERTY(BlueprintReadOnly, Category = "Body plan|Effects")
	float MoveCost = 1.f;

	/** How much heavy armour slows the body down: more legs share the load. */
	UPROPERTY(BlueprintReadOnly, Category = "Body plan|Effects")
	float LoadPenalty = 1.f;

	/** 0..1: whole-body undulation (long, legless bodies), for crawling, burrowing and swimming. */
	UPROPERTY(BlueprintReadOnly, Category = "Body plan|Effects")
	float Undulation = 0.f;

	// --- Body graph (phase 7B): LegPairs above is the rounding of PrincipalPairs ---
	/** Pairs of appendages developed (growth above zero), whatever their role. */
	UPROPERTY(BlueprintReadOnly, Category = "Body plan|Graph")
	int32 ExpressedPairs = 2;

	/** Walking pairs that carry the body, counted continuously: a pair growing into a support counts in part. */
	UPROPERTY(BlueprintReadOnly, Category = "Body plan|Graph")
	float PrincipalPairs = 2.f;

	/** Expressed pairs that do not walk (arms, wings, fins). */
	UPROPERTY(BlueprintReadOnly, Category = "Body plan|Graph")
	int32 FreePairs = 0;

	/** Push of the limbs that touch the ground without bearing: faster in the understory and on slopes, better grip and digging. 0 without them. */
	UPROPERTY(BlueprintReadOnly, Category = "Body plan|Graph")
	float Traction = 0.f;

	/** 0..1: a body on one pair can rear up (its pair at the pelvis); 0 without any bearing pair. */
	UPROPERTY(BlueprintReadOnly, Category = "Body plan|Graph")
	float Uprightness = 1.f;

	/** Centre of mass along the axis, in girths from the middle of the trunk (+ towards the head). */
	UPROPERTY(BlueprintReadOnly, Category = "Body plan|Graph")
	float CenterOfMass = 0.f;

	/** Force of the bearing limbs over the force the load of the body needs (below 1 the trunk sags). */
	UPROPERTY(BlueprintReadOnly, Category = "Body plan|Graph")
	float Support = 1.f;

	// --- Hands (phase 7D): 0 for a legacy body ---
	/** Grasp of the limbs while the body stands still: fruit picked at the tips of the branches, tubers pulled out. */
	UPROPERTY(BlueprintReadOnly, Category = "Body plan|Hands")
	float Grasp = 0.f;

	/** Grasp of the limbs that neither bear nor walk: what the body holds on the move (food, a young; phase 7D-2). */
	UPROPERTY(BlueprintReadOnly, Category = "Body plan|Hands")
	float CarryGrasp = 0.f;

	/** Digging with claws while the body stands still. */
	UPROPERTY(BlueprintReadOnly, Category = "Body plan|Hands")
	float Dig = 0.f;

	/** 0..1: share of the bearing limbs spent on other uses than running (the stride is shorter). */
	UPROPERTY(BlueprintReadOnly, Category = "Body plan|Hands")
	float StrideSpent = 0.f;

	/** Pairs whose tip is a hand (digits and an opposed thumb). */
	UPROPERTY(BlueprintReadOnly, Category = "Body plan|Hands")
	int32 Hands = 0;

	// --- Wings and fins (phase 7D): 0 for a legacy body ---
	/** Lift of the wing membranes on the limbs, in levels of the membrane module (load included): glides and flies like them. */
	UPROPERTY(BlueprintReadOnly, Category = "Body plan|Wings and fins")
	float Lift = 0.f;

	/** Push of the webbed limbs in water, in levels of the fins module (load included). */
	UPROPERTY(BlueprintReadOnly, Category = "Body plan|Wings and fins")
	float Paddle = 0.f;

	/** Pairs that are wings (or fins) more than anything else. */
	UPROPERTY(BlueprintReadOnly, Category = "Body plan|Wings and fins")
	int32 WingPairs = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Body plan|Wings and fins")
	int32 FinPairs = 0;

	// --- Drawn, not reflected: the pairs that do not bear (buds, auxiliary and vestigial limbs), for the renderer ---
	static constexpr int32 MaxStubs = 4;
	int32 NumStubs = 0;
	/** Along the trunk, in trunk lengths from its middle (+ towards the head). */
	float StubPlace[MaxStubs] = {};
	/** Girths. */
	float StubLength[MaxStubs] = {};
	/** Relative to an adult leg. */
	float StubSection[MaxStubs] = {};
	/** 0..1: how much it pushes (moves with the steps) rather than hanging. */
	float StubPush[MaxStubs] = {};
	/** Tip of each stub (phase 7D): separate digits, thumb and claw, drawn at its end. */
	uint8 StubDigits[MaxStubs] = {};
	float StubOpposition[MaxStubs] = {};
	float StubClaw[MaxStubs] = {};
	/** Surfaces of each stub (phase 7D): wing membrane and webbing. */
	float StubVane[MaxStubs] = {};
	float StubWebbing[MaxStubs] = {};

	// --- Drawn, not reflected: the bearing legs where the graph puts them (phase 7C), front to back ---
	/** Set when the body has its own graph: legs stand at LegPlace with their own length. Legacy bodies keep the legacy layout. */
	bool bLegPlaces = false;
	int32 NumLegs = 0;
	/** Along the trunk, in trunk lengths from its middle. */
	float LegPlace[8] = {};
	/** Length of each leg (girths). */
	float LegSpan[8] = {};
	/** Surfaces of each bearing leg (a bat walks on its wings). */
	float LegVane[8] = {};
	float LegWebbing[8] = {};
};

/** What the genetic distance needs of the genes that count in it, side by side: weights, and ranges that make them comparable. */
struct FEvoGeneScales
{
	struct FScale
	{
		int32 Gene;
		float Weight;
		float Range;
	};
	TArray<FScale, TInlineAllocator<EvoMaxGenes>> Scales;
	double Weights = 0.0;
	/** Bits of the genes left out. */
	uint64 Ignored = 0;

	EVOLUTION_API float Distance(const float* A, const float* B) const;
};

/** What a body gets out of a food eaten in that food's own layer (the terms of FEvoFoodAccess the systems of the step use). */
struct FEvoMeal
{
	bool bEaten = false;
	float DietScale = 0.f;
	float Digestion = 0.f;
	float Floor = 0.f;
	float Worth = 0.f;
	float RateScale = 1.f;
	float Handling = 0.f;
};

/**
 * Phenotype: the creature its genotype (FEvoGenome) actually produces, computed once at birth and never
 * saved (recomputed on load). Named traits come first (data: UEvoGenomeConfig::Traits, each a combination
 * of genes and modules), then the physiology the built-in formulas derive from the core traits.
 * How well this body does in a given place is its performance (FEvoPerformance), computed by the simulation.
 * Units: energy points, simulation seconds, cells per second, factor units for tolerances.
 */
struct FEvoPhenotypeNear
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
	float Speed = 0.5f;			// cells / s on open ground (BaseSpeed times the ground gait of the body plan)
	float BaseSpeed = 0.5f;		// cells / s from muscles, size, armour and metabolism, before the body plan's gait in each medium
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
	/** Comfort range per environment factor (same order as the simulation config). */
	FEvoToleranceWindow Tolerance[EvoMaxFactors];
	/** BodyMass to the power 0.75 (heat given off), and the mass it was computed for: kept by the simulation, derived. */
	float HeatMass = 0.f;
	float HeatMassOf = -1.f;
	/** Shape of the body and what it changes (mass, gaits, stature, grip...). */
	FEvoBodyPlan Body;
	/** Meals of this body per food, worked out once and kept by the simulation as long as the rules of the foods stay the same
	 *  (UEvoSimulationSubsystem::GetMeals). Digestion of each food is the trait it names (UEvoFoodResource::DigestionTrait). */
	FEvoMeal Meals[EvoMaxFoods];
	uint32 MealRules = 0;
};

/**
 * The phenotype with the details of its developed body. Every step reads the near part of every animal; the details, larger
 * and seldom read, stay apart so that the animals follow each other closely in memory. Copied as one value.
 */
struct FEvoPhenotype : FEvoPhenotypeNear
{
	FEvoPhenotype() : Far(MakeUnique<FEvoDevelopedBody>()), Developed(*Far) {}
	FEvoPhenotype(const FEvoPhenotype& Other) : FEvoPhenotypeNear(Other), Far(MakeUnique<FEvoDevelopedBody>(Other.Developed)), Developed(*Far) {}
	FEvoPhenotype& operator=(const FEvoPhenotype& Other)
	{
		if (this != &Other)
		{
			FEvoPhenotypeNear::operator=(Other);
			Developed = Other.Developed;
		}
		return *this;
	}

private:
	TUniquePtr<FEvoDevelopedBody> Far;

public:
	/** The body graph as developed: segments, pairs and their roles, head anchors (details behind Body). */
	FEvoDevelopedBody& Developed;
};

/** Where each gene of an individual comes from: one bit per slot (neither bit: the parent that bore it). */
USTRUCT()
struct EVOLUTION_API FEvoGeneOrigins
{
	GENERATED_BODY()

	/** False for founders and animals of older saves: nothing is known. */
	UPROPERTY() bool bKnown = false;
	/** Handed down by the other parent. */
	UPROPERTY() int64 Father = 0;
	/** Changed at its birth: in neither parent. */
	UPROPERTY() int64 Mutated = 0;
	UPROPERTY() int32 ModulesFather = 0;
	UPROPERTY() int32 ModulesMutated = 0;
	/** Body graph (phase 7B), one bit per pair of the newborn's graph (array order): handed down by the other parent,
	 *  changed at its birth (a bud, a growth, a loss), expressed again at its birth after lying dormant (atavism). */
	UPROPERTY() uint8 PairsFather = 0;
	UPROPERTY() uint8 PairsMutated = 0;
	UPROPERTY() uint8 PairsReexpressed = 0;

	bool IsFather(int32 Gene) const { return (static_cast<uint64>(Father) >> Gene) & 1; }
	bool IsMutated(int32 Gene) const { return (static_cast<uint64>(Mutated) >> Gene) & 1; }
	bool IsModuleFather(int32 Module) const { return (static_cast<uint32>(ModulesFather) >> Module) & 1; }
	bool IsModuleMutated(int32 Module) const { return (static_cast<uint32>(ModulesMutated) >> Module) & 1; }
};
