// Evolution — reference paths: each step of a staircase (bud, auxiliary leg, bearing leg...) as an experiment with its control.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Genetics/EvoBodyGraph.h"
#include "EvoPathCatalog.generated.h"

/** What a step is expected to show in an environment. Fixed before the results are read. */
UENUM(BlueprintType)
enum class EEvoPathOutcome : uint8
{
	/** s > 0, lower bound of the interval above 0. */
	Advantage			UMETA(DisplayName = "Advantage"),
	/** s <= 0: within the equivalence margin, or clearly unfavourable. */
	NeutralOrWorse		UMETA(DisplayName = "Neutral or unfavourable"),
	Disadvantage		UMETA(DisplayName = "Disadvantage"),
	/** Within the equivalence margin (calibration: A = B). */
	Neutral				UMETA(DisplayName = "Neutral"),
	/** Observed, not judged. */
	Any					UMETA(DisplayName = "Not judged")
};

/** A pair of appendages added to the body graph of every founder. */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoPathAppendage
{
	GENERATED_BODY()

	/** Along the trunk, in trunk lengths from its middle: +0.34 is the legacy front pair, -0.34 the pelvis. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Appendage", meta = (ClampMin = "-0.5", ClampMax = "0.5"))
	float Position = 0.34f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Appendage")
	EEvoAppendageIdentity Identity = EEvoAppendageIdentity::Leg;

	/** 0..1 of an adult limb. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Appendage", meta = (ClampMin = "0", ClampMax = "1"))
	float Growth = 0.15f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Appendage", meta = (ClampMin = "0", ClampMax = "1"))
	float Robustness = 0.5f;

	/** Changes the pair already standing near Position (identity, growth, robustness and tip) instead of adding one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Appendage")
	bool bChangeExisting = false;

	// Tip of the limb.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Appendage|Tip", meta = (ClampMin = "0", ClampMax = "5"))
	int32 Digits = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Appendage|Tip", meta = (ClampMin = "0", ClampMax = "1"))
	float Claw = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Appendage|Tip", meta = (ClampMin = "0", ClampMax = "1"))
	float Opposition = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Appendage|Tip", meta = (ClampMin = "0", ClampMax = "1"))
	float Dexterity = 0.f;

	/** One number to tell two versions of a pair apart (which arm a descendant carries). */
	float Signature() const { return Growth + Claw + Opposition + Dexterity + Digits / 5.f; }
};

/** The only thing that differs between A and B. */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoPathVariant
{
	GENERATED_BODY()

	/** Genes set in every founder (by Id); the others keep the natural variation of the founders. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Variant", meta = (GetKeyOptions = "/Script/evolution.EvoGeneOptions.GetGenes"))
	TMap<FName, float> Genes;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Variant", meta = (GetKeyOptions = "/Script/evolution.EvoGeneOptions.GetModules"))
	TMap<FName, int32> Modules;

	/**
	 * Pairs added to the body graph, after the modules. When a step uses any, both arms get a body graph (made from their
	 * Legs module), so that A and B follow the same rules of inheritance.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Variant")
	TArray<FEvoPathAppendage> Appendages;

	bool IsEmpty() const { return Genes.IsEmpty() && Modules.IsEmpty() && Appendages.IsEmpty(); }
};

/** One environment of the experiment: a round land cut off from the rest of the planet by the sea. */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoPathEnvironment
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Environment")
	FString Name;

	/** Degrees Celsius aimed at over the land (the climate model still varies around it). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Environment")
	float Temperature = 16.f;

	/** 0..1. Trees need 0.4 and more, a dense forest 0.65. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Environment", meta = (ClampMin = "0", ClampMax = "1"))
	float Humidity = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Environment", meta = (ClampMin = "0", ClampMax = "1"))
	float Fertility = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Environment", meta = (ClampMin = "0.01", ClampMax = "0.7"))
	float Altitude = 0.12f;

	/** Amplitude of the hills over the land (altitude units): 0.02 is nearly flat, 0.12 makes rocky slopes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Environment", meta = (ClampMin = "0", ClampMax = "0.3"))
	float Relief = 0.02f;

	/** One shallow lake every N cells (0: none). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Environment", meta = (ClampMin = "0"))
	int32 LakeEvery = 9;

	/** Hunters of the carnivore archetype released with the founders. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Environment", meta = (ClampMin = "0"))
	int32 Hunters = 0;

	/** Settings of the simulation config or of a food (Food.<Id>.<Property>) changed in both arms of this environment. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Environment")
	TMap<FString, float> Settings;
};

USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoPathStep
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Step")
	FName Id;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Step")
	FString Title;

	/** What the code still lacks for this step (empty: it can be run). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Step")
	FString Waiting;

	/** Common to both arms, before A or B is applied. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Step")
	FEvoPathVariant Background;

	/** The previous state. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Step")
	FEvoPathVariant A;

	/** The same, with the studied trait changed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Step")
	FEvoPathVariant B;

	/** Where the pressure acts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Step")
	FEvoPathEnvironment Target;

	/** The same without the pressure. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Step")
	FEvoPathEnvironment Control;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Step")
	EEvoPathOutcome ExpectedTarget = EEvoPathOutcome::Advantage;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Step")
	EEvoPathOutcome ExpectedControl = EEvoPathOutcome::NeutralOrWorse;

	/** Direct effect read on the bodies (EvoBody::Read), besides the survivors. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Step")
	FName Effect;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Step", meta = (ClampMin = "1"))
	float Minutes = 6.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Step", meta = (ClampMin = "4"))
	int32 Founders = 60;

	/** B draws its own random numbers: shows the noise of the bench when A = B. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Step", AdvancedDisplay)
	bool bSeparateDraws = false;
};

USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoPath
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Path")
	FName Id;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Path")
	FString Title;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Path", meta = (TitleProperty = "Id"))
	TArray<FEvoPathStep> Steps;

	const FEvoPathStep* Find(FName StepId) const { return Steps.FindByPredicate([StepId](const FEvoPathStep& S) { return S.Id == StepId; }); }
};

/** The reference paths, how they are played and how their results are judged (DA_PathCatalog). Each step is a test, Evolution.Experiences.Voies. */
UCLASS(BlueprintType)
class EVOLUTION_API UEvoPathCatalog : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Paths", meta = (TitleProperty = "Id"))
	TArray<FEvoPath> Paths;

	/** Planets each step is played on: this seed, then one every 7919. Change it to confirm a result on planets nobody has looked at. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Experiment")
	int32 FirstSeed = 1000;

	/** Number of planets. Some decisions needed a hundred. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Experiment", meta = (ClampMin = "1"))
	int32 Seeds = 10;

	/** Times both arms are played on each planet, with other draws. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Experiment", meta = (ClampMin = "1"))
	int32 Repeats = 3;

	/** Two arms are equivalent when the whole interval of s is within this margin (decision 11). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Judgement", meta = (ClampMin = "0"))
	float NeutralMargin = 0.02f;

	/** Resamplings of whole seeds behind the 95 % interval. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Judgement", meta = (ClampMin = "200"))
	int32 Resamplings = 4000;

	/** Fewer planets than this: the result is only exploratory. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Judgement", meta = (ClampMin = "2"))
	int32 MinSeeds = 8;

	/** A trial ending above this share of the population cap proves nothing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Judgement", meta = (ClampMin = "0.1", ClampMax = "1"))
	float Saturation = 0.9f;

	const FEvoPath* Find(FName PathId) const { return Paths.FindByPredicate([PathId](const FEvoPath& P) { return P.Id == PathId; }); }
	const FEvoPathStep* Find(FName PathId, FName StepId) const { const FEvoPath* Path = Find(PathId); return Path ? Path->Find(StepId) : nullptr; }
};
