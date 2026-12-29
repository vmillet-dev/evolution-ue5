// Evolution — life of the individuals (phase 6E): family records, origin of the genes, needs, intention, specimens.

#pragma once

#include "CoreMinimal.h"
#include "Genetics/EvoGenome.h"
#include "EvoLifeTypes.generated.h"

/** What an animal is doing and why (observation of its last decision: never read by the simulation, not saved). */
enum class EEvoIntention : uint8
{
	None,
	/** Stays where it is. */
	Stay,
	Explore,
	/** Goes where there is more to eat. */
	Food,
	/** Away from hunters. */
	Safety,
	/** Towards a climate it stands better. */
	Comfort,
	Company,
	Mate,
	/** Goes to, or attacks, a prey. */
	Hunt,
	Flee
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

/**
 * A change of the body graph at a birth (phase 7B): where a bud, a loss or an atavism started, with the whole genome of the
 * one that carried it first (decision 9: the ancestors of an innovation keep their genome).
 */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoBodyChange
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Evolution") int32 CreatureId = INDEX_NONE;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") int32 SpeciesId = INDEX_NONE;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") int32 Generation = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") float Time = 0.f;
	/** Key of the pair in the body graph. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") uint8 Key = 0;
	/** Bud (a new pair), Loss (fell dormant), Wake (expressed again), Identity (changed what it is). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") EEvoBodyOperation Kind = EEvoBodyOperation::Bud;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") float Growth = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") FEvoGenome Genome;
};

/** Stage of a body form in the life of the planet (phase 7D-2, decision 5): each one is dated on its own. */
UENUM(BlueprintType)
enum class EEvoMilestoneStage : uint8
{
	/** First viable newborn showing it. */
	Appearance		UMETA(DisplayName = "Appearance"),
	/** First time an animal showing it uses it with success. */
	FirstUse		UMETA(DisplayName = "First use"),
	/** First viable young that got it from a parent showing it (not by a mutation of its own birth). */
	Transmission	UMETA(DisplayName = "Transmission")
};

/**
 * Proof of a milestone of a body form (phase 7D-2): the witness, where and when, what was measured and the line of its
 * ancestors, with its whole genome (the gallery redraws it after splits, pruning and reloads). Kept once per form and stage.
 */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoBodyMilestone
{
	GENERATED_BODY()

	/** RegainedLegs, Upright, PrehensileHands. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") FName Id;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") EEvoMilestoneStage Stage = EEvoMilestoneStage::Appearance;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") int32 CreatureId = INDEX_NONE;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") int32 SpeciesId = INDEX_NONE;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") int32 ParentId = INDEX_NONE;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") int32 OtherParentId = INDEX_NONE;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") int32 Generation = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") int32 Cell = INDEX_NONE;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") int64 Step = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") float Time = 0.f;
	/** The two measures of the predicate (bearing share and growth; uprightness and balance; grasp and opposition). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") float First = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") float Second = 0.f;
	/** Pair of the body graph concerned (0: the whole body), and the animal in which it appeared or woke (the chain of 7B). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") uint8 PairKey = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") int32 OriginCarrier = INDEX_NONE;
	/** Mothers, then their mothers, as far as the registry knew them (closest first). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") TArray<int32> Ancestors;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") int32 EventId = INDEX_NONE;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") FEvoGenome Genome;
};

/**
 * Who was born of whom, dead included: parallel arrays sorted by Id (Ids only grow), bounded. Saved, so that the family
 * of an animal survives a reload. Old dead without living descendants are forgotten first.
 */
USTRUCT()
struct EVOLUTION_API FEvoLifeRegistry
{
	GENERATED_BODY()

	UPROPERTY() TArray<int32> Ids;
	UPROPERTY() TArray<int32> Mothers;
	UPROPERTY() TArray<int32> Fathers;
	UPROPERTY() TArray<int32> Species;
	UPROPERTY() TArray<int32> Generations;
	UPROPERTY() TArray<float> Born;
	/** Negative: alive. */
	UPROPERTY() TArray<float> Died;
	UPROPERTY() TArray<uint8> Causes;
	/**
	 * Body graph (phase 7B, save v13): pairs of the newborn's graph handed down by the other parent (bits in array order).
	 * Older saves have none: read through GetPairsFather, never by index.
	 */
	UPROPERTY() TArray<uint8> PairsFather;
	/** Where the changes of structure started, oldest first, bounded (the first of each kind is never dropped). */
	UPROPERTY() TArray<FEvoBodyChange> BodyChanges;
	/** Milestones of body forms (phase 7D-2, save v16): the first of each form and stage, never dropped. */
	UPROPERTY() TArray<FEvoBodyMilestone> Milestones;
	const FEvoBodyMilestone* FindMilestone(FName Id, EEvoMilestoneStage Stage) const
	{
		return Milestones.FindByPredicate([Id, Stage](const FEvoBodyMilestone& M) { return M.Id == Id && M.Stage == Stage; });
	}

	uint8 GetPairsFather(int32 Index) const { return PairsFather.IsValidIndex(Index) ? PairsFather[Index] : 0; }
	void AddBodyChange(const FEvoBodyChange& Change, int32 Keep);

	int32 Num() const { return Ids.Num(); }
	int32 Find(int32 Id) const;
	void Add(int32 Id, int32 Mother, int32 Father, int32 SpeciesId, int32 Generation, float Time);
	/** Keeps the living, three generations of their ancestors, and the most recent dead up to Keep entries. */
	void Prune(int32 Keep);
};

/**
 * Genes of the dead whose young may still live. A hybrid stays one after the death of a parent, and on continuous land a species only splits once none is
 * alive: the group its parent belonged to must still be told, exactly. Forgotten with their last living young. Saved.
 */
USTRUCT()
struct EVOLUTION_API FEvoLostParents
{
	GENERATED_BODY()

	UPROPERTY() TArray<int32> Ids;
	/** The same number of values for each of them, one per gene of the genome config. */
	UPROPERTY() TArray<float> Genes;

	int32 GetStride() const { return Ids.IsEmpty() ? 0 : Genes.Num() / Ids.Num(); }
	void Add(int32 Id, TConstArrayView<float> Values)
	{
		Ids.Add(Id);
		Genes.Append(Values.GetData(), Values.Num());
	}
	/** Forgets those who are not in Wanted. */
	void KeepOnly(const TSet<int32>& Wanted);
	/** Null: not known. */
	const float* Find(int32 Id) const
	{
		const int32 Index = Ids.IndexOfByKey(Id);
		return Index == INDEX_NONE ? nullptr : Genes.GetData() + Index * GetStride();
	}
};

/** The family of an individual, as indices in the registry. */
struct EVOLUTION_API FEvoFamily
{
	int32 Self = INDEX_NONE;
	int32 Mother = INDEX_NONE;
	int32 Father = INDEX_NONE;
	TArray<int32> Grandparents;
	/** Children of the same two parents (or of the same mother alone), then with one parent in common. */
	TArray<int32> Siblings;
	TArray<int32> HalfSiblings;
	TArray<int32> Children;
	int32 Grandchildren = 0;
	int32 LivingDescendants = 0;
};

/** Why an individual is kept in the records of its species. */
UENUM(BlueprintType)
enum class EEvoSpecimenKind : uint8
{
	First		UMETA(DisplayName = "First representative"),
	Last		UMETA(DisplayName = "Last representative"),
	Oldest		UMETA(DisplayName = "Longest life"),
	Largest		UMETA(DisplayName = "Largest body"),
	Fastest		UMETA(DisplayName = "Fastest"),
	Prolific	UMETA(DisplayName = "Most children")
};

/** A remarkable individual: enough to understand its place and to redraw it later (genome and seed, never a mesh). */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoSpecimenRecord
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Evolution") EEvoSpecimenKind Kind = EEvoSpecimenKind::First;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") int32 CreatureId = INDEX_NONE;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") int32 ParentId = INDEX_NONE;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") int32 OtherParentId = INDEX_NONE;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") int32 Generation = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") float BirthTime = 0.f;
	/** When it entered the records, and where. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") float Time = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") int32 Cell = INDEX_NONE;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") int32 Biome = INDEX_NONE;
	/** The record: age in seconds, mass, speed or children. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") float Value = 0.f;
	/** Cause of death (INDEX_NONE: alive when recorded). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") int32 DeathCause = INDEX_NONE;
	/** Phenotype when recorded. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") float Mass = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") float Speed = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") float Lifespan = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") float Age = 0.f;
	/** Seed of its individual variations on screen. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") int32 Seed = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") FEvoGenome Genome;
};

/** One need of an animal: 0 = satisfied, 1 = urgent. */
struct FEvoNeed
{
	/** Icon key: Hunger, Cold, Heat, Thirst, Air, Fear, Fever, Parasite, Wound. */
	FName Id;
	FText Label;
	float Urgency = 0.f;
};

/** How one environment factor suits an animal where it stands. */
struct FEvoFactorFit
{
	int32 Factor = INDEX_NONE;
	float Value = 0.f;
	/** Comfort range (the missing side is infinite). */
	float Low = 0.f, High = 0.f;
	bool bHasLow = false, bHasHigh = false;
	float Stress = 0.f;
	float Burn = 0.f;
	float Damage = 0.f;
};
