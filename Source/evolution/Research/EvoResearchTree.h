// Evolution — the research tree: milestones of the living world, nodes that make genes and elements possible.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Genetics/EvoBodyGraph.h"
#include "EvoResearchTree.generated.h"

class UEvoPowerDefinition;
enum class EEvoEventType : uint8;

/** Which of the three trees (vision 11.1) a node belongs to. */
UENUM(BlueprintType)
enum class EEvoResearchBranch : uint8
{
	/** Chosen by the player at each milestone: the main progression. */
	Biological	UMETA(DisplayName = "Biological"),
	/** Places to create, opened by what life discovers. */
	Planetary	UMETA(DisplayName = "Planetary"),
	/** Advanced interventions, opened by objectives and great events. */
	Divine		UMETA(DisplayName = "Divine")
};

/** What a node is about: the nodes open at the same time are of different natures. */
UENUM(BlueprintType)
enum class EEvoResearchNature : uint8
{
	Gene		UMETA(DisplayName = "Gene"),
	Food		UMETA(DisplayName = "Food"),
	Habitat		UMETA(DisplayName = "Habitat"),
	Protection	UMETA(DisplayName = "Protection"),
	Body		UMETA(DisplayName = "Body"),
	Power		UMETA(DisplayName = "Intervention")
};

/** Limb of the drawn tree a node grows on. Display only: the simulation reads Branch and Nature. */
UENUM(BlueprintType)
enum class EEvoResearchLimb : uint8
{
	/** Found from its nature; discoveries stand on the horizon. */
	Auto		UMETA(DisplayName = "Automatic"),
	Feed		UMETA(DisplayName = "Eating"),
	Protect		UMETA(DisplayName = "Staying safe"),
	Explore		UMETA(DisplayName = "Conquering"),
	Shape		UMETA(DisplayName = "Changing body"),
	Horizon		UMETA(DisplayName = "Horizon (discoveries)")
};

/** What is counted on the planet to tell that a node would serve here, today. It counts what is there and foresees nothing. */
UENUM(BlueprintType)
enum class EEvoReasonMeasure : uint8
{
	/** Places (three neighbouring cells at least) where the food of Subject is at half of its usual most. */
	FoodPlaces		UMETA(DisplayName = "Places full of a food"),
	/** Places where the planting of Subject would hold. */
	PlantPlaces		UMETA(DisplayName = "Places fit for a planting"),
	SteepPlaces		UMETA(DisplayName = "Steep places"),
	BurrowPlaces	UMETA(DisplayName = "Places soft enough to burrow"),
	/** Living animals: hunters on the ground, hunters in the dark, with a fever, in the frost, in the trees, on the coast, without legs. */
	Hunters			UMETA(DisplayName = "Hunters on the ground"),
	NightHunters	UMETA(DisplayName = "Hunters in the night"),
	Sick			UMETA(DisplayName = "Sick animals"),
	Frozen			UMETA(DisplayName = "Animals in the frost"),
	InTrees			UMETA(DisplayName = "Animals in the trees"),
	OnShores		UMETA(DisplayName = "Animals on the shores"),
	Legless			UMETA(DisplayName = "Animals without legs"),
	/** Over the last minute. */
	Deaths			UMETA(DisplayName = "Deaths (last minute)"),
	Attacks			UMETA(DisplayName = "Attacks (last minute)"),
	Caught			UMETA(DisplayName = "Animals caught (last minute)")
};

/** "14 forests full of fruit": why a node would serve here, today. */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoResearchReason
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reason") EEvoReasonMeasure Measure = EEvoReasonMeasure::FoodPlaces;
	/** Food or planting, by Id (places full of a food, places fit for a planting). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reason", meta = (GetOptions = "/Script/evolution.EvoWorldOptions.GetFoodsAndPlantings")) FName Subject;
	/** Told from this number on. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reason", meta = (ClampMin = "1")) int32 Minimum = 3;
	/** With {0}, the number. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reason") FText Sentence;
	/** Pictogram (UEvoUIStyle > Signs). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reason", meta = (GetOptions = "/Script/evolution.EvoUIStyle.GetSignNames")) FName Sign;
};

/** A state of the living world, held for a while, that earns a choice in the tree. Reached once and for all. */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoResearchMilestone
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Milestone") FName Id;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Milestone") FText DisplayName;
	/** Living species that must coexist (0: not asked), each with at least MinMembers of the tree. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Milestone", meta = (ClampMin = "0")) int32 Species = 0;
	/** Living individuals, all species together (0: not asked). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Milestone", meta = (ClampMin = "0")) int32 Individuals = 0;
	/** Among the living species, those born here by speciation (releases do not count). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Milestone", meta = (ClampMin = "0")) int32 EvolvedSpecies = 0;
	/** Simulated seconds all the conditions must hold together, without a break. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Milestone", meta = (ClampMin = "0")) float HoldSeconds = 45.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Milestone", meta = (ClampMin = "0")) int32 Choices = 1;
};

/** A trait that must already live on the planet before a node can be chosen. */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoTraitRequirement
{
	GENERATED_BODY()

	/** Gene or module Id. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Requirement", meta = (GetOptions = "/Script/evolution.EvoGeneOptions.GetGenesAndModules")) FName Trait;
	/** Gene value or module level. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Requirement") float Minimum = 0.15f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Requirement", meta = (ClampMin = "1")) int32 Individuals = 5;
};

/** Planetary and divine nodes: what must happen on the planet to open them. */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoDiscoveryRule
{
	GENERATED_BODY()

	/** An event of this type... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Discovery", meta = (ScriptName = "UseEvent")) bool bEvent = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Discovery", meta = (EditCondition = "bEvent")) EEvoEventType Event = static_cast<EEvoEventType>(0);
	/** ...in this biome (EEvoBiome value, -1: anywhere)... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Discovery", meta = (EditCondition = "bEvent")) int32 Biome = -1;
	/** ...about this gene, module, food, layer or power (None: any). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Discovery", meta = (EditCondition = "bEvent")) FName Subject;
	/** Or objectives of the level completed (0: not asked). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Discovery", meta = (ClampMin = "0")) int32 Objectives = 0;
	/** The condition in one sentence, for the player. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Discovery") FText Sentence;
};

USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoResearchNode
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Node") FName Id;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Node") FText DisplayName;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Node", meta = (MultiLine = true)) FText Description;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Node") EEvoResearchBranch Branch = EEvoResearchBranch::Biological;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Node") EEvoResearchNature Nature = EEvoResearchNature::Gene;

	/** Drawn tree: the limb it grows on, and its place there (steps from the trunk, row of the limb; -1: the first one free). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display") EEvoResearchLimb Limb = EEvoResearchLimb::Auto;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display") FIntPoint Place = FIntPoint(-1, -1);
	/** Pictogram (UEvoUIStyle > Signs). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display", meta = (GetOptions = "/Script/evolution.EvoUIStyle.GetSignNames")) FName Sign;
	/** Under its disc, when the whole name is too long. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display") FText ShortName;
	/** On its card, when the description is too long. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display", meta = (MultiLine = true)) FText Brief;
	/** What it changes, once chosen: "Hands are possible". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display") FText Opened;
	/** What it costs, when no gene of the node says it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display") FText Price;
	/** Why it would serve here, today: the first ones that hold are told. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display", meta = (TitleProperty = "Measure")) TArray<FEvoResearchReason> Reasons;

	/** Nodes to acquire first (all of them). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Conditions") TArray<FName> Requires;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Conditions") TArray<FEvoTraitRequirement> Traits;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Conditions") FEvoDiscoveryRule Discovery;

	/** Genes and modules that become possible in the next births (until then they never mutate). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects", meta = (GetOptions = "/Script/evolution.EvoGeneOptions.GetGenes")) TArray<FName> Genes;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects", meta = (GetOptions = "/Script/evolution.EvoGeneOptions.GetModules")) TArray<FName> Modules;
	/** Structural changes of the body graph that become possible (buds, re-expression...). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects") TArray<EEvoBodyOperation> BodyOperations;
	/** Tools added to the palette of the editor. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects") TArray<TObjectPtr<UEvoPowerDefinition>> Tools;
	/** Individuals added to what the planet can carry. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects", meta = (ClampMin = "0")) int32 Capacity = 0;
	/** The pressure under which the gene is worth something, for the player. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects") FText Pressure;
};

/**
 * The whole tree, in data: add a node here to give the game a new gene to open or a new element to place. The tree never
 * gives a gene to a living animal: it only lets it appear by mutation in the births that follow.
 */
UCLASS(BlueprintType)
class EVOLUTION_API UEvoResearchTree : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tree", meta = (TitleProperty = "Id")) TArray<FEvoResearchMilestone> Milestones;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tree", meta = (TitleProperty = "Id")) TArray<FEvoResearchNode> Nodes;

	/** Individuals the planet carries before any node. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Capacity", meta = (ClampMin = "10")) int32 BaseCapacity = 260;
	/** Near the capacity, breeding asks for more energy: from this share of it... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Capacity", meta = (ClampMin = "0", ClampMax = "1")) float CrowdingFrom = 0.8f;
	/** ...up to this factor on the energy needed, once full (births stop when it asks more than a body holds). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Capacity", meta = (ClampMin = "1", ClampMax = "3")) float CrowdingFactor = 1.5f;

	/** A species counts for a milestone from this many members. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Milestones", meta = (ClampMin = "1")) int32 MinMembers = 8;
	/** Share of the individuals that must be born on the planet: a release alone reaches nothing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Milestones", meta = (ClampMin = "0", ClampMax = "1")) float MinNativeShare = 0.8f;

	/** A gene shows once it differs from its usual value by this much (first appearance, carriers, transmission). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Diffusion", meta = (ClampMin = "0.01", ClampMax = "1")) float ExpressionMargin = 0.1f;

	const FEvoResearchNode* FindNode(FName Id) const { return Nodes.FindByPredicate([Id](const FEvoResearchNode& N) { return N.Id == Id; }); }
	const FEvoResearchMilestone* FindMilestone(FName Id) const { return Milestones.FindByPredicate([Id](const FEvoResearchMilestone& M) { return M.Id == Id; }); }
};
