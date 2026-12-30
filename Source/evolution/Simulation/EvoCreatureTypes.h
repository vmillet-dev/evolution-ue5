// Evolution — an animal: what it is, what it does, what a cell does to it.

#pragma once

#include "CoreMinimal.h"
#include "Core/EvoTypes.h"
#include "Genetics/EvoGenome.h"
#include "Simulation/EvoLifeTypes.h"
#include "EvoCreatureTypes.generated.h"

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
	/** Closed its hand on a piece of food to take it away. */
	Grasp,
	/** Let go of what it carried (fled, died, or could not keep it). */
	Drop,
	/** Took up one of its young (OtherId = the young). */
	TakeYoung,
	/** Held its hunter, or its prey, with its free limbs (OtherId = the other one). */
	Wrestle
};

/**
 * What an animal does with its free limbs: one load at a time. Saved (FEvoCreatureSave, v16): an animal reloaded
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

/** Body forms whose first appearance, use and transmission the life registry keeps (bits of FEvoCreature::Milestones). */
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
	/** Thermal response of the step: set for every animal before the first decision of each step, from the felt
	 *  temperature and the Regulation trait (EvaluateThermal), so never saved. Activity scales speed, meals and the energy of
	 *  the moves; ThermalUpkeep is energy per second added to the burn. */
	float Activity = 1.f;
	float ThermalUpkeep = 0.f;
	/** A jump or pounce can reach this layer only while the animal has a foothold (a young held by its parent has none). */
	bool IsInHuntingReach(uint8 HunterLayer) const
	{
		return bAlive && Layer == HunterLayer && State != EEvoCreatureState::Gliding && CarrierId == INDEX_NONE;
	}
	/** Free limbs: what it holds, and the parent holding it (INDEX_NONE: on its own feet). Saved. */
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

	/** Where it would live in that cell. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	EEvoHabitatLayer Layer = EEvoHabitatLayer::Ground;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	bool bWalkable = false;

	/** Energy gained per second until its next decision, from what is left to eat there, the effort of the meal deducted (prey are not counted). */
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

	/** Open, harmless and (for plant eaters) feeding enough to gain energy. */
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
