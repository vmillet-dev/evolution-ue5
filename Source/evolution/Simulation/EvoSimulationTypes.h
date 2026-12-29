// Evolution — simulation data: creatures (compact structs), species, save snapshot.

#pragma once

#include "CoreMinimal.h"
#include "Core/EvoTypes.h"
#include "Genetics/EvoGenome.h"
#include "Research/EvoResearchTypes.h"
#include "Simulation/EvoChronicleTypes.h"
#include "Simulation/EvoLifeTypes.h"
#include "Simulation/EvoGameSetup.h"
#include "Simulation/EvoWorldFields.h"
#include "EvoSimulationTypes.generated.h"

UENUM(BlueprintType)
enum class EEvoCreatureState : uint8
{
	Idle,
	Walking,
	Eating,
	Gliding
};

/** Saved contact timers, transported seeds and the current migration window. */
USTRUCT()
struct FEvoEcologyState
{
	GENERATED_BODY()

	UPROPERTY() float Fever = 0.f;
	UPROPERTY() float Immunity = 0.f;
	UPROPERTY() int32 ParasiteHost = INDEX_NONE;
	UPROPERTY() float Parasite = 0.f;
	UPROPERTY() int32 SeedOrigin = INDEX_NONE;
	UPROPERTY() float SeedLife = 0.f;
	UPROPERTY() TArray<int32> Trail;
	/** Land mass (connected land cells) where it was born and the last one it stood on (INDEX_NONE = unknown). Counting only. */
	UPROPERTY() int32 BirthLand = INDEX_NONE;
	UPROPERTY() int32 HomeLand = INDEX_NONE;
	/** Temperature of its birth cell (very low: unknown). Objectives on natives of a climate. */
	UPROPERTY() float BirthTemperature = -1000.f;
	/** Monitoring only. Follows the parent bearing the litter, even across a speciation. */
	UPROPERTY() int32 Colony = INDEX_NONE;
	UPROPERTY() float BornAt = -1.f;
	UPROPERTY() float MaturityTemperature = -1000.f;
};

USTRUCT()
struct FEvoRoute
{
	GENERATED_BODY()

	UPROPERTY() float Time = 0.f;
	UPROPERTY() int32 Generation = 0;
	UPROPERTY() int32 Group = 0;
	UPROPERTY() TArray<int32> Cells;
};

/** Cumulative observed interactions, never inferred from a species' diet alone. */
USTRUCT()
struct FEvoEcologyRecord
{
	GENERATED_BODY()

	UPROPERTY() int32 Discoveries = 0;
	UPROPERTY() int32 Cases = 0;
	UPROPERTY() int32 Transmissions = 0;
	UPROPERTY() int32 Recoveries = 0;
	UPROPERTY() int32 Infestations = 0;
	UPROPERTY() float Drained = 0.f;
	UPROPERTY() int32 PackHunts = 0;
	UPROPERTY() int32 Watches = 0;
	UPROPERTY() int32 HerdMoves = 0;
	UPROPERTY() int32 Dispersals = 0;
	UPROPERTY() float SharedRemains = 0.f;
	/** Islands: arrivals on another land mass (by swimming, flying or walking a new bridge), matings between natives of
	 *  different land masses and their offspring. */
	UPROPERTY() int32 Crossings = 0;
	UPROPERTY() int32 IslandMatings = 0;
	UPROPERTY() int32 IslandOffspring = 0;
	UPROPERTY() float ContestedEnergy = 0.f;
	UPROPERTY() float LastOutbreak = -1000.f;
	UPROPERTY() TArray<FEvoRoute> Routes;
};

/** Something an animal just did, shown once by the renderer. Observation only: never read by the simulation, not saved. */
enum class EEvoCreatureAction : uint8
{
	Birth,
	/** Attacked a prey (alone or leading a pack). */
	Hunt,
	/** Joined the hunt of a companion. */
	PackHunt,
	/** Caught its prey. */
	Capture,
	/** Received a share of the pack's prey. */
	Share,
	/** Watched over its group during an attack. */
	Watch,
	/** Escaped an attack. */
	Flee,
	/** Hurt or resisted its hunter (horns, shell). */
	Defend,
	/** Caught the fever. */
	Sick,
	/** Dropped the seeds it carried (a tree may grow there). */
	Seeds,
	/** Closed its hand on a piece of food to take it away (phase 7D-2). */
	Grasp,
	/** Let go of what it carried (fled, died, or could not keep it). */
	Drop,
	/** Took up one of its young (OtherId = the young). */
	TakeYoung,
	/** Held its hunter, or its prey, with its free limbs (OtherId = the other one). */
	Wrestle
};

/**
 * What an animal does with its free limbs (phase 7D-2): one load at a time. Saved (FEvoCreatureSave, v16): an animal reloaded
 * in the middle of a grasp keeps what it holds. Food: the stock is debited when the hand closes, the energy credited only when
 * it is eaten. Young: the young (Target, by Id) follows its carrier's cell and layer and makes no move of its own.
 */
enum class EEvoActionKind : uint8
{
	None,
	Food,
	Young
};

enum class EEvoActionPhase : uint8
{
	/** The limb reaches out (the move waits). */
	Approach,
	/** The digits close: at the end of it the stock is debited, or the young taken. */
	Grasp,
	/** Held while moving or standing. */
	Transport,
	/** Eaten from the hand. */
	Consume
};

struct FEvoAction
{
	EEvoActionKind Kind = EEvoActionKind::None;
	EEvoActionPhase Phase = EEvoActionPhase::Approach;
	/** Index of the food carried (Food), -1 otherwise. */
	int8 Food = -1;
	/** Key of the pair that holds it in the body graph (0: unknown). */
	uint8 PairKey = 0;
	/** Steps left in Approach / Grasp; seconds held in Transport and Consume. */
	float Timer = 0.f;
	/** Food units held. */
	float Amount = 0.f;
	/** Young carried (Id), or INDEX_NONE. */
	int32 Target = INDEX_NONE;
	/** Cell the food was taken from (seeds of a fruit are dropped from there). */
	int32 Origin = INDEX_NONE;

	bool IsBusy() const { return Kind != EEvoActionKind::None; }
	bool IsHolding() const { return Kind != EEvoActionKind::None && (Phase == EEvoActionPhase::Transport || Phase == EEvoActionPhase::Consume); }
	/** The limb is still reaching or closing: the animal waits before moving. */
	bool IsReaching() const { return Kind != EEvoActionKind::None && (Phase == EEvoActionPhase::Approach || Phase == EEvoActionPhase::Grasp); }
};

/**
 * Food that went through the hands since the world was created or loaded (observation only, never saved): the balance of the
 * stocks is initial + production = final + still held + eaten from the stock + eaten from the hand + lost, where what was
 * taken leaves the stock at the grasp and what is dropped goes back to it (Deposited) up to its room (the rest is Lost).
 */
struct FEvoCarryLedger
{
	/** Per food (config order). */
	double Taken[EvoMaxFoods] = {};
	double HandEaten[EvoMaxFoods] = {};
	double Deposited[EvoMaxFoods] = {};
	double Lost[EvoMaxFoods] = {};
	/** Eaten directly at a stock (every meal, hands or not). */
	double StockEaten[EvoMaxFoods] = {};
	int32 Grasps = 0;
	int32 Drops = 0;
	int32 YoungTaken = 0;
	int32 YoungReleased = 0;
	int32 Wrestles = 0;
};

/** What a body form was measured at (EvaluateMilestones): its two measures and the pair concerned. */
struct FEvoMilestoneMeasure
{
	float First = 0.f;
	float Second = 0.f;
	/** Pair of the body graph (0: the whole body) and its index in the genome's array (INDEX_NONE: none). */
	uint8 PairKey = 0;
	int32 PairIndex = INDEX_NONE;
	int32 OriginCarrier = INDEX_NONE;
};

/** Body forms whose first appearance, use and transmission the life registry keeps (phase 7D-2, bits of FEvoCreature::Milestones). */
namespace EvoMilestones
{
	enum : uint8
	{
		RegainedLegs = 1 << 0,
		Upright = 1 << 1,
		PrehensileHands = 1 << 2
	};
	inline constexpr int32 Count = 3;
	inline FName Id(int32 Index)
	{
		static const FName Names[Count] = { TEXT("RegainedLegs"), TEXT("Upright"), TEXT("PrehensileHands") };
		return Names[FMath::Clamp(Index, 0, Count - 1)];
	}
	inline int32 IndexOf(FName Name) { for (int32 I = 0; I < Count; ++I) { if (Id(I) == Name) { return I; } } return INDEX_NONE; }
}

struct FEvoActionRecord
{
	int32 CreatureId = INDEX_NONE;
	int32 OtherId = INDEX_NONE;
	int32 Cell = INDEX_NONE;
	uint8 Layer = 0;
	EEvoCreatureAction Action = EEvoCreatureAction::Birth;
};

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
	 * Emissions of the fields while the zone lasts (phase 7E-3, at full falloff weight; older saves: none): ambient noise added,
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

/**
 * One individual. Plain data stored in a contiguous array (no actor per creature).
 * Position is a cell (plus a move towards a neighbour): the simulation never sees 3D coordinates.
 */
struct FEvoCreatureNear
{
	FEvoEcologyState Ecology;
	int32 Abilities = 0;
	/** Unique identifier of the individual (never reused in a game). */
	int32 Id = INDEX_NONE;
	int32 SpeciesId = 0;
	/** 1 for founders introduced by the level or a power, parent generation + 1 otherwise. */
	int32 Generation = 1;
	/** Parent (asexual reproduction: the only one). INDEX_NONE for founders and creatures of older saves. */
	int32 ParentId = INDEX_NONE;
	/** Second parent, absent for parthenogenesis. */
	int32 OtherParentId = INDEX_NONE;
	/** Its own mutations: weighted genetic distance (0..1) from the inherited genome before mutation. */
	float MutationDistance = 0.f;
	/** Index in UEvoSimulationConfig::Archetypes (cached from the species). */
	uint8 Archetype = 0;
	EEvoDiet Diet = EEvoDiet::Herbivore;

	int32 Cell = INDEX_NONE;
	/** Cell of the move in progress (INDEX_NONE: not moving). Equal to Cell while climbing up or down. */
	int32 TargetCell = INDEX_NONE;
	/** Last cell walked towards (rendering keeps facing it while idle). */
	int32 FacingCell = INDEX_NONE;
	float MoveProgress = 0.f;
	/** Habitat layer (EEvoHabitatLayer) it lives in, and the one the move in progress ends in. */
	uint8 Layer = 0;
	uint8 TargetLayer = 0;

	float Energy = 0.f;
	float Health = 1.f;
	float Age = 0.f;
	float ReproCooldown = 0.f;
	float ThinkTimer = 0.f;
	/** Predators: time until the next hunting attempt / end of the meal. */
	float HuntTimer = 0.f;
	float FeedTimer = 0.f;
	/** Individual random lifespan multiplier (applied to Phenotype.Lifespan). */
	float LifespanScale = 1.f;

	EEvoCreatureState State = EEvoCreatureState::Idle;
	bool bAlive = true;
	/** Observation for the renderer (never read by the simulation, not saved): food index eaten this step, -2 meat, -1 nothing. */
	int8 MealFood = -1;
	/** Thermal response of the step (phase 7E-2): set for every animal before the first decision of each step, from the felt
	 *  temperature and the Regulation trait (EvaluateThermal), so never saved. Activity scales speed, meals and the energy of
	 *  the moves; ThermalUpkeep is energy per second added to the burn. */
	float Activity = 1.f;
	float ThermalUpkeep = 0.f;
	/** A jump or pounce can reach this layer only while the animal has a foothold (a young held by its parent has none). */
	bool IsInHuntingReach(uint8 HunterLayer) const
	{
		return bAlive && Layer == HunterLayer && State != EEvoCreatureState::Gliding && CarrierId == INDEX_NONE;
	}
	/** Free limbs (phase 7D-2): what it holds, and the parent holding it (INDEX_NONE: on its own feet). Saved. */
	FEvoAction Action;
	int32 CarrierId = INDEX_NONE;
	/** Body forms it shows (EvoMilestones bits), from its developed body at birth or load. Not saved. */
	uint8 Milestones = 0;
	/** Death cause index (EEvoDeathCause, then environment causes: see EvoDeath). */
	uint8 DeathCause = 0;
	/** The children it had (life sheet; never read by the model, saved). */
	int32 Offspring = 0;
	/** Its last decision (observation, not saved). */
	EEvoIntention Intention = EEvoIntention::None;

	FEvoPhenotype Phenotype;
};

/**
 * An animal. Its state and its body are read at every step; its genome and where it comes from only at births and in the
 * statistics: these stay apart, so that the array holds the animals close together and closing the gap of a dead one moves a
 * third of what it used to. Copied as one value.
 */
struct FEvoCreature : FEvoCreatureNear
{
	FEvoCreature() : Far(MakeUnique<FFar>()), Genome(Far->Genome), Origins(Far->Origins) {}
	FEvoCreature(const FEvoCreature& Other) : FEvoCreatureNear(Other), Far(MakeUnique<FFar>(*Other.Far)), Genome(Far->Genome), Origins(Far->Origins) {}
	FEvoCreature& operator=(const FEvoCreature& Other)
	{
		if (this != &Other)
		{
			FEvoCreatureNear::operator=(Other);
			*Far = *Other.Far;
		}
		return *this;
	}

private:
	struct FFar
	{
		FEvoGenome Genome;
		FEvoGeneOrigins Origins;
	};
	TUniquePtr<FFar> Far;

public:
	FEvoGenome& Genome;
	/** Where its genes come from (life sheet; never read by the model, saved). */
	FEvoGeneOrigins& Origins;
};

/**
 * Performance (vision 2.4): how a phenotype fares in one cell, broken down by environment factor. This is
 * exactly what metabolism, health and movement decisions use, so it can also explain selection.
 */
struct FEvoPerformance
{
	/** How much the creature dislikes the cell (movement decisions). */
	float Avoidance = 0.f;
	/** Extra energy burnt per second because of the environment. */
	float EnvironmentBurn = 0.f;
	/** Health lost per second. */
	float Damage = 0.f;
	/** Death cause of the most damaging factor (INDEX_NONE without damage). */
	int32 WorstCause = INDEX_NONE;
	/** Per environment factor (simulation config order): stress outside the comfort range, energy burn, damage. */
	float FactorStress[EvoMaxFactors] = {};
	float FactorBurn[EvoMaxFactors] = {};
	float FactorDamage[EvoMaxFactors] = {};
};

/** Blueprint-facing performance of a creature in a cell, food included (inspector, maps, selection report). */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoHabitatPerformance
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 Cell = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	EEvoBiome Biome = EEvoBiome::Ocean;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	bool bWalkable = false;

	/** Energy gained per second while eating there alone, the effort of the meal deducted (plant eaters only: prey are not counted). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float FoodIntake = 0.f;

	/** Energy burnt per second at rest there (basal burn plus environment). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float EnergyBurn = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float EnergyBalance = 0.f;

	/** Health lost per second. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float HealthDamage = 0.f;

	/** Walkable, harmless and (for plant eaters) feeding enough to gain energy. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	bool bViable = false;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 WorstCause = INDEX_NONE;

	/** Per environment factor (simulation config order): stress in the factor's unit, energy burnt per second, health lost per second. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	TArray<float> FactorStress;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	TArray<float> FactorBurn;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	TArray<float> FactorDamage;
};

/** Emitted when a creature dies, so the renderer can play a discreet fade. */
struct FEvoDeathRecord
{
	int32 CreatureId = INDEX_NONE;
	int32 SpeciesId = 0;
	uint8 Archetype = 0;
	int32 Cell = INDEX_NONE;
	int32 TargetCell = INDEX_NONE;
	int32 FacingCell = INDEX_NONE;
	float MoveProgress = 0.f;
	float GrowthRatio = 1.f;
	FEvoGenome Genome;
	uint8 Cause = 0;
	bool bGliding = false;
	uint8 Layer = 0;
	uint8 TargetLayer = 0;
};

/** Blueprint-facing view of one creature (inspector, followed creature). */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoCreatureView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 Id = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 SpeciesId = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 Generation = 0;

	/** Parent individual (INDEX_NONE for founders). It may be dead: the id stays a valid reference. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 ParentId = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 OtherParentId = INDEX_NONE;

	/** Simulated time of birth (seconds). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float BirthTime = 0.f;

	/** Its own mutations: weighted genetic distance to its parent at birth. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float MutationDistance = 0.f;

	/** Root species of its lineage (see FEvoSpecies::LineageId). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 LineageId = INDEX_NONE;

	/** Phenotype traits (genome config order). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	TArray<float> Traits;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	EEvoHabitatLayer Layer = EEvoHabitatLayer::Ground;

	/** Ability to climb (0..1); below UEvoSimulationConfig::MinClimbAbility the creature cannot reach the canopy. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float Climbing = 0.f;

	/** Shape of the body and what it changes. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	FEvoBodyPlan Body;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float BodyMass = 0.f;

	/** Speed on open ground (cells per second). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float Speed = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	EEvoDiet Diet = EEvoDiet::Herbivore;

	/** Index in the simulation config archetypes. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 Archetype = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	FEvoGenome Genome;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float EnergyRatio = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float Health = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float Age = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float Lifespan = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float ColdLimit = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float HeatLimit = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 LitterSize = 1;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 Cell = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	EEvoCreatureState State = EEvoCreatureState::Idle;
};

/** Kind of key moment in the history of a species. */
UENUM(BlueprintType)
enum class EEvoLineageEventType : uint8
{
	/** Founded by the level or a power. */
	Introduced			UMETA(DisplayName = "Introduced"),
	/** Born by speciation (OtherSpeciesId = parent species). */
	SplitFrom			UMETA(DisplayName = "Split from parent"),
	/** Gave rise to a new species (OtherSpeciesId = daughter species). */
	DaughterSpecies		UMETA(DisplayName = "Daughter species"),
	/** Population reached Value individuals for the first time. */
	PopulationMilestone	UMETA(DisplayName = "Population milestone"),
	/** First individual of the lineage with a new module level (Trait = module, Value = level, CreatureId = that individual). */
	NewTrait			UMETA(DisplayName = "New trait"),
	Extinct				UMETA(DisplayName = "Extinct"),
	Innovation			UMETA(DisplayName = "Innovation")
};

/** One key moment of a species, with the time and the generation it happened at. */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoLineageEvent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	EEvoLineageEventType Type = EEvoLineageEventType::Introduced;

	/** Simulated seconds. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float Time = 0.f;

	/** Highest generation of the species at that moment (0 = unknown, older saves). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 Generation = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 OtherSpeciesId = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 CreatureId = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 Value = 0;

	/** Gene or module concerned (NewTrait: module Id). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	FName Trait;
};

/** Average form of a species at one moment: the ancestor gallery compares these. */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoAncestorForm
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float Time = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 Generation = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 Population = 0;

	/**
	 * Mean genes, rounded mean module levels and mean hue: can be rendered like a creature. Its body graph is the one of a
	 * real member near the centre (phase 7B): a mean of shapes could make a body that never lived.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	FEvoGenome MeanGenome;

	/** The member whose body graph the form shows (INDEX_NONE: the founder's, or older saves). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 RepresentativeId = INDEX_NONE;
};

/** An identified individual kept in the records after its death (first representative of a species...). */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoSpecimen
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 CreatureId = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 ParentId = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 OtherParentId = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 Generation = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float BirthTime = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	FEvoGenome Genome;
};

/** What a selection report entry is about. */
UENUM(BlueprintType)
enum class EEvoSelectionPressure : uint8
{
	/** One environment factor (FactorIndex): energy burnt outside comfort, deaths from stress. */
	Environment		UMETA(DisplayName = "Environment factor"),
	/** Deaths from starvation. */
	Food			UMETA(DisplayName = "Food"),
	/** Deaths from predators; escapes from attacks. */
	Predation		UMETA(DisplayName = "Predation"),
	/** Food lost or won against other grazers, births prevented by crowding. */
	Competition		UMETA(DisplayName = "Competition"),
	/** Offspring per lifetime. */
	Reproduction	UMETA(DisplayName = "Reproduction"),
	Disease			UMETA(DisplayName = "Disease"),
	/** Catastrophes and divine powers. */
	Catastrophe		UMETA(DisplayName = "Catastrophe"),
	/** Conceptions whose body did not develop (phase 7B): paid by the parent, nobody born. */
	Development		UMETA(DisplayName = "Development")
};

/** Effect of a pressure on survival, as the vision's selection report shows it. */
UENUM(BlueprintType)
enum class EEvoPressureImpact : uint8
{
	Favorable		UMETA(DisplayName = "Favorable"),
	Neutral			UMETA(DisplayName = "Neutral"),
	Unfavorable		UMETA(DisplayName = "Unfavorable"),
	VeryUnfavorable	UMETA(DisplayName = "Very unfavorable")
};

/** One pressure of a selection report. Only the fields that make sense for its kind are filled. */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoSelectionPressure
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	EEvoSelectionPressure Kind = EEvoSelectionPressure::Environment;

	/** Environment pressures: index of the factor in the simulation config. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 FactorIndex = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	FText DisplayName;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	EEvoPressureImpact Impact = EEvoPressureImpact::Neutral;

	/** Weight against survival on a scale shared by every pressure (compared with the report thresholds). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float Severity = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 Deaths = 0;

	/** Deaths expected from this pressure over a natural lifespan (death rate per individual x mean lifespan). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float LifetimeRisk = 0.f;

	/** Environment: extra energy burnt / basal burn. Competition: food lost (+) or won (-) / food eaten. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float EnergyCost = 0.f;

	/** Predation: share of attacks the individuals escaped (-1 without attacks). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float EscapeRate = -1.f;

	/** Reproduction: offspring an individual has over a natural lifespan. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float LifetimeOffspring = 0.f;

	/** Competition: share of reproductions prevented by crowded cells. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float BlockedBirthShare = 0.f;
	/** Development: share of the conceptions whose body did not develop. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float FailedConceptionShare = 0.f;
};

/**
 * Selection report of a species (vision 16.5): why its individuals survive or die, measured over the
 * last window from what the simulation actually applied to them (no guess from correlations).
 */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoSelectionReport
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float StartTime = 0.f;

	/** Seconds of simulation covered (0 = no report yet). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float WindowSeconds = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float MeanPopulation = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 Births = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 Deaths = 0;

	/** Births and deaths: below a few dozen the report is anecdotal. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 SampleEvents = 0;

	/** Net population change per minute, relative to the mean population. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float GrowthPerMinute = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float MeanLifespan = 0.f;

	/** Share of a lifetime's deaths that are old age (what is left when pressures are weak). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float OldAgeRisk = 0.f;

	/** Energy per individual per second: income, then where it goes. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float FoodEnergy = 0.f;

	/** Part of FoodEnergy eaten as fruit in the canopy. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float FruitEnergy = 0.f;

	/** Hunted prey (scavenged carcasses are a food resource). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float MeatEnergy = 0.f;

	/** Part of FoodEnergy drawn from each food resource (simulation config order): the diet the species actually has. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	TArray<float> FoodSources;

	/** Hunting attempts and catches of the window (hunters), attacks suffered and escapes (prey). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 Hunts = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 Kills = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 AttacksSuffered = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 Escapes = 0;

	/** Per-biome energy observed during this window, for the coexistence bench (last slot = hunting). */
	float LocalDiet[EvoBiomeCount][EvoMaxFoods + 1] = {};

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float BasalBurn = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float MoveBurn = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float EnvironmentBurn = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float ReproductionCost = 0.f;

	/** Environment factors first (config order), then food, predation, competition, reproduction, disease, catastrophes. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	TArray<FEvoSelectionPressure> Pressures;

	/** Index in Pressures of the most severe unfavourable pressure (INDEX_NONE if none). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 MainPressure = INDEX_NONE;
};

/** Sources of a meal: every food resource, then the prey. */
static constexpr int32 EvoMealSources = EvoMaxFoods + 1;
static constexpr int32 EvoLocalDietSize = EvoBiomeCount * EvoMealSources;

/** Running totals of a species for its next selection report. Saved since version 20: a world put back tells the same story as if it had never been left. */
USTRUCT()
struct FEvoSelectionTally
{
	GENERATED_BODY()

	UPROPERTY() double StartTime = 0.0;
	/** Sum of the time lived by every individual, and of their lifespans weighted the same way. */
	UPROPERTY() double CreatureSeconds = 0.0;
	UPROPERTY() double LifespanSeconds = 0.0;
	UPROPERTY() double FoodEnergy = 0.0;
	/** Part of FoodEnergy eaten as fruit in the canopy. */
	UPROPERTY() double FruitEnergy = 0.0;
	UPROPERTY() double MeatEnergy = 0.0;
	/** Part of FoodEnergy drawn from each food resource. */
	UPROPERTY() double FoodSources[EvoMaxFoods] = {};
	UPROPERTY() int32 LastMealCell[EvoMealSources] = {};
	/** Energy drawn from each source in each biome (Diet). */
	UPROPERTY() float LocalDiet[EvoLocalDietSize] = {};
	/** Food won (+) or lost (-) at shared cells because of body size, compared with an even share. */
	UPROPERTY() double CompetitionEnergy = 0.0;
	UPROPERTY() double BasalBurn = 0.0;
	UPROPERTY() double MoveBurn = 0.0;
	/** Upkeep of the regulation of the body's heat, also counted in the burn of the Temperature factor (one post). */
	UPROPERTY() double ThermalBurn = 0.0;
	UPROPERTY() double ReproductionCost = 0.0;
	UPROPERTY() double FactorBurn[EvoMaxFactors] = {};
	UPROPERTY() double FactorDamage[EvoMaxFactors] = {};
	UPROPERTY() int32 Births = 0;
	/** Young conceived and paid for (viable or not): Deaths[EvoDeath::Development()] of them did not develop. */
	UPROPERTY() int32 Conceptions = 0;
	UPROPERTY() int32 Reproductions = 0;
	UPROPERTY() int32 BlockedReproductions = 0;
	UPROPERTY() int32 AttacksSuffered = 0;
	UPROPERTY() int32 Escapes = 0;
	UPROPERTY() int32 Hunts = 0;
	UPROPERTY() int32 Kills = 0;
	/** Deaths per cause (EvoDeath indices). */
	UPROPERTY() TArray<int32> Deaths;
	/** Individuals killed by each predator species (indexed by species Id, grown on demand). */
	UPROPERTY() TArray<int32> KilledBy;

	float& Diet(int32 InBiome, int32 Source) { return LocalDiet[InBiome * EvoMealSources + Source]; }
};

/** Family of an event (vision 10.1). */
UENUM(BlueprintType)
enum class EEvoEventCategory : uint8
{
	/** Mutations, new species. */
	Biological		UMETA(DisplayName = "Biological"),
	/** Population booms and collapses, pressures, food shortages. */
	Ecological		UMETA(DisplayName = "Ecological"),
	/** Colonisations, migrations. */
	Geographic		UMETA(DisplayName = "Geographic"),
	/** Extinctions, diseases, disasters, climate changes. */
	Catastrophic	UMETA(DisplayName = "Catastrophic"),
	/** Moments that happen once in a game. */
	Historic		UMETA(DisplayName = "Historic")
};

UENUM(BlueprintType)
enum class EEvoEventImportance : uint8
{
	/** Kept in the history and the journal. */
	Minor		UMETA(DisplayName = "Minor"),
	/** Worth the player's attention. */
	Notable		UMETA(DisplayName = "Notable"),
	/** Shows a banner and may pause the game. */
	Major		UMETA(DisplayName = "Major")
};

/** What happened. Each type fills the cause, context and consequence fields that make sense for it. */
UENUM(BlueprintType)
enum class EEvoEventType : uint8
{
	/** Founders placed by the level or a power (Consequence.Count = individuals). */
	SpeciesIntroduced	UMETA(DisplayName = "Species introduced"),
	/** A new species split from its parent (Trait = gene that differs most, Before = parent group, After = daughter group). */
	Speciation			UMETA(DisplayName = "Speciation"),
	/** First individual of a species with a new module level (Trait = module, Before / After = levels). */
	NewTrait			UMETA(DisplayName = "New trait"),
	/** The mean of a gene moved past the adaptation threshold (Trait = gene, Before / After = means). */
	Adaptation			UMETA(DisplayName = "Adaptation"),
	/** Generation After was born. */
	GenerationMilestone	UMETA(DisplayName = "Generation milestone"),
	/** Population reached After for the first time. */
	PopulationMilestone	UMETA(DisplayName = "Population milestone"),
	/** Population multiplied within one selection report window (Before / After). */
	PopulationBoom		UMETA(DisplayName = "Population boom"),
	/** Population fell from a recent high (Before / After, Duration). */
	PopulationCrash		UMETA(DisplayName = "Population crash"),
	/** Another pressure became the main threat of a species (Before / After = its severity). */
	PressureShift		UMETA(DisplayName = "Pressure shift"),
	/** A species settled in a biome it had never occupied (Context.Biome, Count = individuals there). */
	Colonization		UMETA(DisplayName = "Colonization"),
	/** Last individual died (Before = peak population, Count = living daughter species, Duration = lifetime). */
	Extinction			UMETA(DisplayName = "Extinction"),
	/** A power killed creatures or asked for a journal entry (Count = victims). */
	DivinePower			UMETA(DisplayName = "Divine power"),
	/** The global climate drift moved by one step (Before / After = drift in degrees). */
	ClimateShift		UMETA(DisplayName = "Climate shift"),
	/** Recorded from outside (Blueprint, mods), described by its Text. */
	Custom				UMETA(DisplayName = "Custom"),
	/** First successful use by a species, with the innovation Id in Consequence.Trait. */
	Innovation			UMETA(DisplayName = "Innovation"),
	Migration,
	Outbreak,
	/** A species first drew a real share of its energy from a food (Trait = food Id or Hunting, After = share). */
	NewFood				UMETA(DisplayName = "New food"),
	/** A milestone of the research was held long enough (Cause.Source = milestone, Count = choices earned). */
	ResearchMilestone	UMETA(DisplayName = "Research milestone"),
	/** A node of the tree was acquired (Cause.Source = node, After = capacity of the planet). */
	ResearchNode		UMETA(DisplayName = "Research node"),
	/** A trait opened by research appeared (Count = 1) or spread (Count = living carriers, After = their share). */
	TraitSpread			UMETA(DisplayName = "Trait spread"),
	/** A gesture of the player on the world (Cause.SourceName = tool, Count = cells). */
	Intervention		UMETA(DisplayName = "Intervention"),
	/** A historic first (Cause.Source = its Id). */
	HistoricFirst		UMETA(DisplayName = "Historic first"),
	/** A biological era begins (Cause.Source = its Id). */
	Era					UMETA(DisplayName = "Era"),
	/**
	 * A body form first seen, used or handed down (phase 7D-2): Trait = its Id (RegainedLegs, Upright, PrehensileHands),
	 * Count = stage (0 appearance in a viable newborn, 1 first use, 2 first transmission), Before / After = its two measures.
	 * The proof stays in the life registry (FEvoBodyMilestone) after the event leaves the history.
	 */
	BodyMilestone		UMETA(DisplayName = "Body milestone")
};

/** What brought an event about. */
UENUM(BlueprintType)
enum class EEvoEventCauseKind : uint8
{
	/** Nothing measured explains it (records, genetic drift, chance). */
	None			UMETA(DisplayName = "None"),
	/** The level's starting conditions (Source = level). */
	Level			UMETA(DisplayName = "Level"),
	/** A divine power (Source = power asset). */
	DivinePower		UMETA(DisplayName = "Divine power"),
	/** A mutation in one individual. */
	Mutation		UMETA(DisplayName = "Mutation"),
	/** Two groups of a species drifted apart genetically (Value = distance between them). */
	Divergence		UMETA(DisplayName = "Divergence"),
	/** A selection pressure measured by the species' report (Pressure, FactorIndex; Value: see the event type). */
	Pressure		UMETA(DisplayName = "Pressure"),
	/** The global climate drift (Value = degrees per minute). */
	Climate			UMETA(DisplayName = "Climate"),
	/** Individuals spreading beyond their range (Value = population). */
	Dispersal		UMETA(DisplayName = "Dispersal"),
	/** A structure used in a suitable habitat (Source = module, Value = level). */
	Morphology		UMETA(DisplayName = "Morphology"),
	/** The research tree (Source = milestone or node). */
	Research		UMETA(DisplayName = "Research"),
	/** What the world observes of itself (firsts, eras). */
	Chronicle		UMETA(DisplayName = "Chronicle")
};

/** Part a species plays in an event. */
UENUM(BlueprintType)
enum class EEvoEventRole : uint8
{
	/** The species the event is about. */
	Subject		UMETA(DisplayName = "Subject"),
	/** Species the subject split from. */
	Parent		UMETA(DisplayName = "Parent"),
	/** Species responsible (the predator of a collapse...). */
	Cause		UMETA(DisplayName = "Cause"),
	/** Other species touched (victims of a disaster...). */
	Affected	UMETA(DisplayName = "Affected")
};

USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoEventSpecies
{
	GENERATED_BODY()

	FEvoEventSpecies() = default;
	FEvoEventSpecies(int32 InSpeciesId, EEvoEventRole InRole, int32 InCount) : SpeciesId(InSpeciesId), Role(InRole), Count(InCount) {}

	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	int32 SpeciesId = INDEX_NONE;

	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	EEvoEventRole Role = EEvoEventRole::Subject;

	/** Individuals of that species concerned (victims, members of a new species, prey killed...), 0 if not counted. */
	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	int32 Count = 0;
};

USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoEventCause
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	EEvoEventCauseKind Kind = EEvoEventCauseKind::None;

	/** Kind Pressure: which pressure of the selection report. */
	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	EEvoSelectionPressure Pressure = EEvoSelectionPressure::Environment;

	/** Environment pressures: index of the factor in the simulation config. */
	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	int32 FactorIndex = INDEX_NONE;

	/** Asset or Id behind it (power, level, module...). */
	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	FName Source;

	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	FText SourceName;

	/** Strength of the cause in its own unit (severity, deaths, genetic distance, degrees per minute...). */
	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	float Value = 0.f;

	/** Earlier event this one follows from (INDEX_NONE: none known). Chains of them are the cascades of vision 10.2. */
	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	int32 EventId = INDEX_NONE;
};

/** State of the world and of the subject species when the event happened. */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoEventContext
{
	GENERATED_BODY()

	/** Where it happened (INDEX_NONE: the whole planet). */
	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	int32 Cell = INDEX_NONE;

	/** Biome of that cell (EEvoBiome value, INDEX_NONE without a cell). */
	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	int32 Biome = INDEX_NONE;

	/** Population of the subject species just before the event (0 without subject). */
	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	int32 Population = 0;

	/** Highest generation of the subject species. */
	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	int32 Generation = 0;

	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	int32 TotalPopulation = 0;

	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	int32 LivingSpecies = 0;

	/** Global temperature drift (deg C). */
	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	float TemperatureDrift = 0.f;

	/** Main pressure of the subject species' last selection report, if it had a harmful one. */
	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	bool bHasMainPressure = false;

	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	EEvoSelectionPressure MainPressure = EEvoSelectionPressure::Environment;

	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	int32 MainPressureFactor = INDEX_NONE;

	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	float MainPressureSeverity = 0.f;
};

/** What changed. */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoEventConsequence
{
	GENERATED_BODY()

	/** Gene, module or factor Id concerned. */
	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	FName Trait;

	/** Value before and after (population, gene mean, module level, degrees...): see the event type. */
	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	float Before = 0.f;

	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	float After = 0.f;

	/** Individuals concerned (victims, members of a new species, colonists...). */
	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	int32 Count = 0;

	/** Seconds over which the change happened (0: at once). */
	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	float Duration = 0.f;

	/** Adaptations: how the change compares with chance (EEvoChangeReading; 0 = unknown, older saves). */
	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	uint8 Reading = 0;
};

/** How a change of a gene mean compares with what chance alone produces in a population of that size. */
UENUM(BlueprintType)
enum class EEvoChangeReading : uint8
{
	Unknown,
	/** Within the usual spread of the population. */
	Variation,
	/** Beyond the usual spread, but chance (drift) may explain it: no measured pressure, or a small population. */
	Drift,
	/** Well beyond chance and in line with a pressure the systems measured. */
	Advantage
};

/**
 * Something that happened on the planet, recorded by the systems that caused it (vision 10.1): a cause,
 * a context, a consequence, the species involved and an importance. The journal turns events into
 * sentences; the history keeps them (bounded by UEvoSimulationConfig::MaxEvents, saved).
 */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoEvent
{
	GENERATED_BODY()

	/** Unique, increasing with time. */
	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	int32 Id = INDEX_NONE;

	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	EEvoEventType Type = EEvoEventType::Custom;

	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	EEvoEventCategory Category = EEvoEventCategory::Biological;

	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	EEvoEventImportance Importance = EEvoEventImportance::Minor;

	/** Simulated seconds. */
	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	float Time = 0.f;

	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	TArray<FEvoEventSpecies> Species;

	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	FEvoEventCause Cause;

	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	FEvoEventContext Context;

	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	FEvoEventConsequence Consequence;

	/** Optional sentence (powers, Blueprint events); without it the journal writes one from the fields. */
	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	FText Text;

	/** First species playing Role (INDEX_NONE if none). */
	int32 GetSpecies(EEvoEventRole Role) const
	{
		const FEvoEventSpecies* Found = Species.FindByPredicate([Role](const FEvoEventSpecies& S) { return S.Role == Role; });
		return Found ? Found->SpeciesId : INDEX_NONE;
	}

	bool Involves(int32 SpeciesId) const
	{
		return Species.ContainsByPredicate([SpeciesId](const FEvoEventSpecies& S) { return S.SpeciesId == SpeciesId; });
	}
};

UENUM(BlueprintType)
enum class EEvoSplitKind : uint8
{
	Unknown, Geographic, Island, Climatic, Ecological, Behavioural
};

/** A species (lineage). Statistics are refreshed periodically by the simulation. */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoSpecies
{
	GENERATED_BODY()

	UPROPERTY() FEvoEcologyRecord Ecology;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 Id = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	FText Name;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	FEvoGenome FounderGenome;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	EEvoSplitKind SplitKind = EEvoSplitKind::Unknown;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float SplitDistance = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float SplitMorphology = 0.f;

	/**
	 * Gap between the bodies of the two groups at the split (phase 7B, save v13): the largest of the differences of mean
	 * bearing pairs (per 4), traction, uprightness and expressed pairs (per 8). Measured only: it does not decide a split
	 * yet (instruction 7B, B4.4). 0 in older saves.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float SplitBodyGap = 0.f;

	FText DescribeSplit() const;

	/** Index in the simulation config archetypes (diet, body, look). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 Archetype = 0;

	/** Archetype Id, used to find it again when loading a save. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	FName ArchetypeId;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	EEvoDiet Diet = EEvoDiet::Herbivore;

	/** Species it split from (INDEX_NONE for founders introduced by the player or the level). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 ParentSpeciesId = INDEX_NONE;

	/** Root species of its lineage: every species descending from the same introduced founders shares it. */
	UPROPERTY(BlueprintReadOnly, Category = "Lineage")
	int32 LineageId = INDEX_NONE;

	/** Number of speciations between the root of the lineage and this species. */
	UPROPERTY(BlueprintReadOnly, Category = "Lineage")
	int32 LineageDepth = 0;

	/** Generation reached when the species appeared (1 for introduced species, 0 = unknown, older saves). */
	UPROPERTY(BlueprintReadOnly, Category = "Lineage")
	int32 FoundedGeneration = 1;

	/** First representative: the first founder introduced, or the individual closest to the daughter group at a split. */
	UPROPERTY(BlueprintReadOnly, Category = "Lineage")
	FEvoSpecimen TypeSpecimen;

	/** Remarkable individuals, one per kind (version 12; older saves: from loading on). */
	UPROPERTY(BlueprintReadOnly, Category = "Lineage")
	TArray<FEvoSpecimenRecord> Specimens;

	/** Key moments, oldest first (bounded by UEvoSimulationConfig::MaxLineageEvents). */
	UPROPERTY(BlueprintReadOnly, Category = "Lineage")
	TArray<FEvoLineageEvent> KeyEvents;

	/** Average forms over time, oldest first (bounded: thinned out evenly, the first one is kept). */
	UPROPERTY(BlueprintReadOnly, Category = "Lineage")
	TArray<FEvoAncestorForm> AncestorForms;

	/** Seconds between two ancestor forms (doubles each time the list is thinned out). */
	UPROPERTY(BlueprintReadOnly, Category = "Lineage")
	float AncestorFormInterval = 0.f;

	/** How many of UEvoSimulationConfig::PopulationMilestones were reached. */
	UPROPERTY(BlueprintReadOnly, Category = "Lineage")
	int32 PopulationMilestonesReached = 0;

	/** Per module (config order): bit N set once an individual of the lineage had level N (detects new traits). */
	UPROPERTY(BlueprintReadOnly, Category = "Lineage")
	TArray<int32> SeenModuleLevels;

	/** Legacy (save version 3): leg pairs seen, converted into SeenModuleLevels on load. */
	UPROPERTY()
	int32 SeenLegPairsMask = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	bool bExtinct = false;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float FoundedTime = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float ExtinctTime = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 Population = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 PeakPopulation = 0;

	/** Under this number a species that fell is called in danger: a fifth of its best days, eight animals at least. */
	int32 GetDangerThreshold() const { return FMath::Max(8, PeakPopulation / 5); }

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 MaxGeneration = 1;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 TotalBirths = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	FEvoGeneVector GeneMean;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	FEvoGeneVector GeneMin;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	FEvoGeneVector GeneMax;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	FEvoGeneVector GeneStdDev;

	/** Mean leg pairs (the legs module of ModuleMean, kept for the inspector). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float MeanLegPairs = 2.f;

	/** Mean level of each module (config order). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	TArray<float> ModuleMean;

	/** Mean phenotype traits of the living individuals (genome config order; recomputed, not saved). */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Evolution")
	TArray<float> TraitMean;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float MeanHue = 0.f;

	/** Mean comfort range (deg C). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float MeanColdLimit = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float MeanHeatLimit = 0.f;

	/** Best individuals (deg C). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float BestColdLimit = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float BestHeatLimit = 0.f;

	/** Mean comfort range per environment factor (same order as the simulation config). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	TArray<float> MeanToleranceLow;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	TArray<float> MeanToleranceHigh;

	/** Mean litter size. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float MeanLitterSize = 1.f;

	/** Population curve, one sample every HistoryInterval seconds. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	TArray<float> PopulationHistory;

	/** Mean genes over time (same sampling as PopulationHistory). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	TArray<FEvoGeneVector> GeneHistory;

	/** Deaths by cause since the species appeared. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	TArray<int32> DeathsByCause;

	/** Seconds of simulation between two history samples (may double when history is compacted). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float HistorySampleInterval = 2.f;

	/** Last complete selection report. The next measurement window begins at load. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	FEvoSelectionReport SelectionReport;

	/** Totals of the window in progress. */
	UPROPERTY()
	FEvoSelectionTally SelectionTally;

	// Event detection (version 5). The defaults mean "unknown": older saves get them on load, without events.

	/** One bit per biome (EEvoBiome) where the species has settled (0 = unknown). */
	UPROPERTY(BlueprintReadOnly, Category = "Events")
	int32 ColonizedBiomes = 0;

	/** How many of UEvoSimulationConfig::GenerationMilestones were recorded (INDEX_NONE = unknown). */
	UPROPERTY(BlueprintReadOnly, Category = "Events")
	int32 GenerationMilestonesReached = INDEX_NONE;

	/** Mean genes when the last adaptation was recorded, and when (negative = unknown). */
	UPROPERTY()
	FEvoGeneVector AdaptationReference;

	UPROPERTY()
	float AdaptationReferenceTime = -1.f;

	/** Highest generation when the last adaptation was recorded (negative = unknown). */
	UPROPERTY()
	int32 AdaptationReferenceGeneration = -1;

	/** Foods (bits, last bit = hunting) that already gave it a real share of its energy (-1 = unknown, older saves). */
	UPROPERTY()
	int32 KnownFoods = -1;

	/** Recent high of the population, from which a collapse is measured (0 = unknown), its time and the deaths by cause then. */
	UPROPERTY()
	int32 RecentHighPopulation = 0;

	UPROPERTY()
	float RecentHighTime = 0.f;

	UPROPERTY()
	TArray<int32> RecentHighDeaths;

	/** Biomes reached at the last check but not settled yet (the next check confirms them). */
	int32 PendingBiomes = 0;

	/** The last selection report window already was a population boom. */
	bool bBoomInLastWindow = false;

	/** Cell of the last death (where an extinction happened). */
	int32 LastDeathCell = INDEX_NONE;

	/** Individuals living in the canopy (refreshed with the statistics). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 CanopyPopulation = 0;

	/** One bit per habitat layer (EEvoHabitatLayer) the species has settled in (version 6; 0 = unknown). */
	UPROPERTY(BlueprintReadOnly, Category = "Events")
	int32 ColonizedLayers = 0;

	/** Layers reached at the last check but not settled yet. */
	int32 PendingLayers = 0;

	/** Successful landings, kept even after the first event leaves the bounded history. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 Glides = 0;
};

/** Counts are over living individuals. Ready requires all conditions on one individual. */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoGlidingPotential
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 WithModule = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 WithTrait = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 InHabitat = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 Ready = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 BestLevel = 0;
};

/** Saved form of a creature (derived stats are recomputed on load). */
USTRUCT()
struct EVOLUTION_API FEvoCreatureSave
{
	GENERATED_BODY()

	UPROPERTY() int32 Id = 0;
	UPROPERTY() int32 SpeciesId = 0;
	UPROPERTY() int32 Generation = 1;
	UPROPERTY() FEvoGenome Genome;
	UPROPERTY() int32 Cell = 0;
	UPROPERTY() float Energy = 0.f;
	UPROPERTY() float Health = 1.f;
	UPROPERTY() float Age = 0.f;
	UPROPERTY() float ReproCooldown = 0.f;
	UPROPERTY() float LifespanScale = 1.f;
	// Version 3: identity (missing in older saves: defaults mean unknown).
	UPROPERTY() int32 ParentId = INDEX_NONE;
	UPROPERTY() int32 OtherParentId = INDEX_NONE;
	UPROPERTY() float MutationDistance = 0.f;
	UPROPERTY() FEvoEcologyState Ecology;
	// Version 6: habitat layer (older saves: on the ground).
	UPROPERTY() uint8 Layer = 0;
	// Version 7: resume movement and decision timers, including glides in progress.
	UPROPERTY() int32 TargetCell = INDEX_NONE;
	UPROPERTY() int32 FacingCell = INDEX_NONE;
	UPROPERTY() uint8 TargetLayer = 0;
	UPROPERTY() float MoveProgress = 0.f;
	UPROPERTY() EEvoCreatureState State = EEvoCreatureState::Idle;
	UPROPERTY() float ThinkTimer = 0.f;
	UPROPERTY() float HuntTimer = 0.f;
	UPROPERTY() float FeedTimer = 0.f;
	// Version 12: life sheet.
	UPROPERTY() FEvoGeneOrigins Origins;
	UPROPERTY() int32 Offspring = 0;
	// Version 16: free limbs (older saves: empty hands, nobody carried). Food by Id: the food list may have changed.
	UPROPERTY() uint8 ActionKind = 0;
	UPROPERTY() uint8 ActionPhase = 0;
	UPROPERTY() float ActionTimer = 0.f;
	UPROPERTY() FName ActionFood;
	UPROPERTY() float ActionAmount = 0.f;
	UPROPERTY() int32 ActionTarget = INDEX_NONE;
	UPROPERTY() int32 ActionOrigin = INDEX_NONE;
	UPROPERTY() uint8 ActionPairKey = 0;
	UPROPERTY() int32 CarrierId = INDEX_NONE;
};

/** Saved offset layer of an environment factor. */
USTRUCT()
struct EVOLUTION_API FEvoFactorLayerSave
{
	GENERATED_BODY()

	UPROPERTY() FName Id;
	UPROPERTY() TArray<float> Offsets;
};

/** Saved stock of a food resource that has its own layer (carcasses; grass and fruit are saved as Biomass and Fruit). */
USTRUCT()
struct EVOLUTION_API FEvoFoodStockSave
{
	GENERATED_BODY()

	UPROPERTY() FName Id;
	UPROPERTY() TArray<float> Amounts;
};

/** Complete simulation state, versioned so old saves stay readable. */
USTRUCT()
struct EVOLUTION_API FEvoSimulationSnapshot
{
	GENERATED_BODY()

	/**
	 * 2: data-driven genes, archetypes, factor offsets, mutation layer. 3: individual parents, lineage records.
	 * 4: gene and module layouts (genomes found again by Id), modules (leg pairs became the Legs module).
	 * 5: structured events, event detection state of the species. 6: tree cover, fruit, creature habitat layers.
	 * 7: movement and timers, successful glides per species. 8: latent alleles and split diagnostics.
	 * 9: stocks of the food resources with their own layer (carcasses).
	 * 10: health, habitats, carried seeds, route history, hunting scraps and the last complete report.
	 * 11: experiment zones and blessings in progress.
	 * 12: planet shaped by the player (sea level, ground height).
	 * 13: body graph (phase 7B): genomes carry it once a change of structure touched their lineage (absent: built from
	 *     the modules, older saves need no conversion); provenance of pairs and changes of structure in the life
	 *     registry; body gap of splits; representative of ancestor forms; development failures as cause 21.
	 * 14: tips of the limbs in the body graph (phase 7D: digits, claw, opposition, dexterity); older graphs read plain paws.
	 * 15: surfaces of the limbs in the body graph (phase 7D: wing membrane, webbing); older graphs read bare limbs.
	 * 16: what the free limbs hold (phase 7D-2: food or a young, phase of the grasp) and the milestones of body forms in the
	 *     life registry; older saves: empty hands, no milestone yet.
	 * 17: fields of the world (phase 7E): last step of each field and the channels that cannot be rebuilt (scents and their
	 *     sources, weather, substrate, felt temperature, pending calls); older saves: no scent nor call, the rest computed at loading.
	 * 18: levers of the world (phase 7E-3): sky and calendar set by the player, lasting wind, weather and painted ground per cell,
	 *     emissions of the experiment zones; older saves: the config's sky, nothing painted.
	 * 19: setup of the game (interface, lot 4): the numbers of a planet made with sliders, the species and animals of the day a challenge was
	 *     decided; capacity of the plants and biome of each cell; older saves: the planet of their world, numbers not known, cells worked out again.
	 * 20: running totals of the selection reports and their next date, time lived by the established species (it pays divine energy), genes of the dead
	 *     whose young live (a hybrid bars a split as long as it lives); older saves: a fresh window, counted from the loading, no dead parent known. Outside of the simulation (UEvoSaveGame): impacts on their way, time left to undo a relief.
	 */
	static constexpr int32 CurrentVersion = 20;

	/**
	 * Saves only write the fields that differ from their default value, and saves before version 3 never
	 * wrote this one: the default must stay 2 so they still read as version 2. CaptureSnapshot sets
	 * CurrentVersion, which differs from the default and is therefore always written. Never change it.
	 */
	static constexpr int32 UnwrittenVersion = 2;

	UPROPERTY() double NextStatsTime = 0.0;
	UPROPERTY() double NextHistoryTime = 0.0;
	UPROPERTY() double NextSpeciationTime = 0.0;
	/** Version 20: with the running totals of the species. */
	UPROPERTY() double NextSelectionReportTime = 0.0;
	UPROPERTY() double EstablishedSpeciesSeconds = 0.0;
	UPROPERTY() TArray<FName> FactorLayout;
	UPROPERTY() TArray<FName> FoodLayout;
	UPROPERTY() TArray<float> HuntRemains;
	UPROPERTY() int32 Version = UnwrittenVersion;
	UPROPERTY() int32 Seed = 0;
	UPROPERTY() int32 RandomState = 0;
	UPROPERTY() int32 GridSubdivisions = 16;
	UPROPERTY() double SimTime = 0.0;
	UPROPERTY() int64 StepCount = 0;
	UPROPERTY() int32 NextCreatureId = 0;
	UPROPERTY() float GlobalTemperatureDrift = 0.f;

	/** Version 4: gene / module Ids in the slot order of every genome of this snapshot. */
	UPROPERTY() TArray<FName> GeneLayout;
	UPROPERTY() TArray<FName> ModuleLayout;

	UPROPERTY() TArray<float> Altitude;
	UPROPERTY() TArray<float> Temperature;
	UPROPERTY() TArray<float> TemperatureOffset;
	UPROPERTY() TArray<float> TransientTemperature;
	UPROPERTY() TArray<float> Humidity;
	UPROPERTY() TArray<float> HumidityOffset;
	UPROPERTY() TArray<float> Fertility;
	UPROPERTY() TArray<float> Biomass;
	/** Version 19: what each cell can hold and its biome, as the systems last left them (they are worked out again every few steps, not at each one). A world put back
	 *  goes on exactly as it would have. Older saves: worked out again at loading. */
	UPROPERTY() TArray<float> PlantCapacity;
	UPROPERTY() TArray<uint8> Biome;
	UPROPERTY() TArray<float> MutationBoost;
	UPROPERTY() TArray<FEvoFactorLayerSave> FactorOffsets;
	/** Version 6 (older saves: trees at their capacity, fruit full). */
	UPROPERTY() TArray<float> TreeCover;
	UPROPERTY() TArray<float> Fruit;
	/** Version 9 (older saves: no carcass anywhere). */
	UPROPERTY() TArray<FEvoFoodStockSave> FoodStocks;

	UPROPERTY() TArray<FEvoCreatureSave> Creatures;
	UPROPERTY() TArray<FEvoSpecies> Species;

	/** Version 5: event history (oldest first), next event Id, climate drift of the last climate event. */
	UPROPERTY() TArray<FEvoEvent> Events;
	UPROPERTY() int32 NextEventId = 0;
	UPROPERTY() float ClimateEventDrift = 0.f;

	/** Version 11: experiment zones and blessings in progress (older saves: none). */
	UPROPERTY() TArray<FEvoExperimentZone> Zones;
	UPROPERTY() TArray<FEvoBlessing> Blessings;
	UPROPERTY() int32 NextZoneId = 0;
	UPROPERTY() int32 BlessingsGranted = 0;
	UPROPERTY() TArray<FEvoColony> Colonies;

	/** Version 12: sea level moved by the player and the height of the ground it uncovers (empty: never moved). */
	UPROPERTY() float SeaLevel = 0.f;
	UPROPERTY() TArray<float> Ground;
	/** Version 12: lasting humidity set by the player, cover of the planted foods and land features (Id, cover per cell). */
	UPROPERTY() TArray<float> HumiditySetting;
	UPROPERTY() TArray<FEvoFoodStockSave> Plantings;
	/** Version 12: research of the planet (older saves: every gene possible, no tree). */
	UPROPERTY() FEvoResearchState Research;
	/** Version 12: gestures of the player, firsts and eras (older saves: the chronicle starts at loading). */
	UPROPERTY() FEvoChronicleState Chronicle;
	/** Version 12: who was born of whom (older saves: the animals alive at loading). */
	UPROPERTY() FEvoLifeRegistry Life;
	/** Version 20 (older saves: a dead parent is not known, its young bar no split). */
	UPROPERTY() FEvoLostParents LostParents;
	/** Version 12: how the game was started, and the model of planet it started from (to start again). */
	UPROPERTY() FEvoGameSetup Setup;
	UPROPERTY() FEvoPlanetModel StartModel;
	/** Version 17: fields of the world by Id (older saves: started from the state at loading, without traces). */
	UPROPERTY() TArray<FEvoFieldSave> Fields;
	/** Version 18: levers of the world: the sky, and per cell layers by Id ("Wind", "Weather", "Ground.<kind>"; absent: untouched). */
	UPROPERTY() FEvoSkyLevers Sky;
	UPROPERTY() TArray<FEvoModelLayer> CellLevers;
};
