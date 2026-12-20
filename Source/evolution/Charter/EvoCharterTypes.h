// Evolution — charters: the sheets to fill in before a body part, a world field or a sense enters the game.

#pragma once

#include "CoreMinimal.h"
#include "Curves/CurveFloat.h"
#include "Core/EvoTypes.h"
#include "EvoCharterTypes.generated.h"

/** The six mechanisms every body part acts through (roadmap, phase 7): open shapes, closed effects. */
UENUM(BlueprintType)
enum class EEvoBodyMechanism : uint8
{
	Mass			UMETA(DisplayName = "Mass"),
	Locomotion		UMETA(DisplayName = "Locomotion"),
	Stature			UMETA(DisplayName = "Stature"),
	Support			UMETA(DisplayName = "Support"),
	Manipulation	UMETA(DisplayName = "Manipulation"),
	Perception		UMETA(DisplayName = "Perception")
};

UENUM(BlueprintType)
enum class EEvoCharterStatus : uint8
{
	/** An idea being written: the validator lists what is missing without refusing it. The game may not use it. */
	Draft		UMETA(DisplayName = "Draft"),
	/** Complete and measured: every rule of the validator applies. */
	Ready		UMETA(DisplayName = "Ready")
};

/** A result really measured. Leave bMeasured off rather than writing a zero. */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoMeasurement
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Measurement")
	bool bMeasured = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Measurement", meta = (EditCondition = "bMeasured"))
	float Value = 0.f;

	/** Seeds the result comes from ("1000 + 7919 x 0..9"). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Measurement", meta = (EditCondition = "bMeasured"))
	FString Seeds;

	/** Cells, individuals, duration. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Measurement", meta = (EditCondition = "bMeasured"))
	FString Load;

	/** Git revision and build configuration. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Measurement", meta = (EditCondition = "bMeasured"))
	FString Build;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Measurement", meta = (EditCondition = "bMeasured"))
	FString Machine;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Measurement", meta = (EditCondition = "bMeasured"))
	FString Date;

	/** File or command that gives the number again. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Measurement", meta = (EditCondition = "bMeasured"))
	FString Evidence;
};

/** What is aimed at, and what was last measured: never the same field. */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoPerformanceGoal
{
	GENERATED_BODY()

	/** Most the part or the field may cost, in Unit (0: not set yet). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Performance", meta = (ClampMin = "0"))
	float Target = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Performance")
	FString Unit = TEXT("ms/step");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Performance")
	FEvoMeasurement Last;
};

/** The staircase that proves the use of something: a path and one of its steps (UEvoPathCatalog), each with its control. */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoPathReference
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Path")
	FName Path;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Path")
	FName Step;
};

// ------------------------------------------------------------------------------------------------ Body parts

UENUM(BlueprintType)
enum class EEvoPartSymmetry : uint8
{
	/** One copy on the axis of the body. */
	Axial		UMETA(DisplayName = "On the axis"),
	/** A left and a right copy from one heritable slot; cost and drawing count both. */
	Pair		UMETA(DisplayName = "Left and right pair")
};

/** What the procedural animation does with the part. */
UENUM(BlueprintType)
enum class EEvoPoseRole : uint8
{
	None		UMETA(DisplayName = "Not set"),
	/** Follows its bone, trails. */
	Passive		UMETA(DisplayName = "Passive"),
	/** Carries the body, feet planted. */
	Support		UMETA(DisplayName = "Support"),
	Grasp		UMETA(DisplayName = "Grasp"),
	Balance		UMETA(DisplayName = "Balance"),
	Undulate	UMETA(DisplayName = "Undulation"),
	Glide		UMETA(DisplayName = "Glide"),
	Sense		UMETA(DisplayName = "Sense")
};

UENUM(BlueprintType)
enum class EEvoPartDetail : uint8
{
	None		UMETA(DisplayName = "Not set"),
	/** Own pieces, joints, contacts. */
	Full		UMETA(DisplayName = "Full"),
	/** One piece per limb. */
	Simple		UMETA(DisplayName = "Simple"),
	/** Drawn as part of the bone that carries it. */
	Merged		UMETA(DisplayName = "Merged"),
	/** Not drawn at this distance (a part that is never drawn is refused). */
	Hidden		UMETA(DisplayName = "Hidden")
};

/** How a gene or a module level becomes the expression of the part. */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoPartExpression
{
	GENERATED_BODY()

	/** Gene read (leave None to read a module). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Expression")
	FName Gene;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Expression")
	FName Module;

	/** Expression (Y) for a gene value or a module level (X). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Expression")
	FRuntimeFloatCurve Curve;
};

/** One effect on a mechanism. */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoPartContribution
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contribution")
	EEvoBodyMechanism Mechanism = EEvoBodyMechanism::Locomotion;

	/** Number the formulas really change (EvoBody::Read: a body plan or phenotype field, Trait.X, Module.X, Gene.X, Food.X).
	 *  The validator moves the part from its minimum to its maximum and checks that this number follows. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contribution")
	FName Quantity;

	/** True when the part makes it better, false when this is its price. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contribution")
	bool bBenefit = true;

	/** Unit of the quantity ("energy/s", "x default body"). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contribution")
	FString Unit;

	/** Where or when it matters, in a few words. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contribution")
	FString Where;
};

/** What shows the part on one appearance (DA_Visuals_*). */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoPartSignature
{
	GENERATED_BODY()

	/** Archetype Id whose look draws it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Signature")
	FName Archetype;

	/** Part of the visual set, or a piece of the skeleton (Segment, Limb, Head, Foot). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Signature")
	FName Piece;

	/** What the player sees, moving and at rest. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Signature")
	FString Look;
};

/** Charter of a body part. */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoPartSpec
{
	GENERATED_BODY()

	/** Stable name: the genome config activates parts by this Id. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
	FName Id;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
	EEvoCharterStatus Status = EEvoCharterStatus::Draft;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
	FText DisplayName;

	/** Draft: what is missing before it can be ready. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity", meta = (MultiLine = true))
	FString Notes;

	/** What carries it: another part of this charter, or Trunk, Neck, Head, Tail. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anatomy")
	FName Anchor;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anatomy")
	EEvoPartSymmetry Symmetry = EEvoPartSymmetry::Pair;

	/** Most heritable slots it can fill (a pair fills one). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anatomy", meta = (ClampMin = "1"))
	int32 MaxSlots = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Genetics")
	TArray<FEvoPartExpression> Expression;

	/** Range of the expression. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Genetics")
	FVector2D Range = FVector2D(0.f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects")
	TArray<FEvoPartContribution> Contributions;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Appearance")
	TArray<FEvoPartSignature> Signatures;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Appearance")
	EEvoPoseRole PoseRole = EEvoPoseRole::None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Appearance")
	EEvoPartDetail Near = EEvoPartDetail::None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Appearance")
	EEvoPartDetail Far = EEvoPartDetail::None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Proof")
	FEvoPathReference Path;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Proof")
	FEvoPerformanceGoal Cost;
};

// ------------------------------------------------------------------------------------------------ Fields and senses

UENUM(BlueprintType)
enum class EEvoFieldDomain : uint8
{
	Cell		UMETA(DisplayName = "One value per cell"),
	CellLayer	UMETA(DisplayName = "One value per cell and habitat layer")
};

UENUM(BlueprintType)
enum class EEvoFieldSpread : uint8
{
	/** The value is read where it is. */
	None		UMETA(DisplayName = "Stays in place"),
	/** Moves towards a target, then diffuses between neighbours. */
	Diffuse		UMETA(DisplayName = "Relaxes and diffuses"),
	/** Weakens with distance from its sources. */
	Distance	UMETA(DisplayName = "Weakens with distance"),
	/** Carried by the wind. */
	Wind		UMETA(DisplayName = "Carried by the wind")
};

/** Charter of a world field (a value per cell) or of a sense (an organ reading fields). */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoFieldSenseSpec
{
	GENERATED_BODY()

	/** Stable name: the simulation config activates fields and senses by this Id. An environment factor uses its own Id. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
	FName Id;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
	EEvoCharterStatus Status = EEvoCharterStatus::Draft;

	/** Off: a field of the world. On: a sense. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
	bool bSense = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity", meta = (MultiLine = true))
	FString Notes;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Value")
	EEvoFieldDomain Domain = EEvoFieldDomain::Cell;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Value")
	FString Unit;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Value")
	FVector2D Range = FVector2D(0.f, 1.f);

	/** What feeds the field (a sense: the fields it reads, by Id). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Value")
	TArray<FName> Sources;

	/** Simulation steps between two updates: whole, so a replay falls on the same steps. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Update")
	int32 IntervalSteps = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Update")
	EEvoFieldSpread Spread = EEvoFieldSpread::None;

	/** Share per second (diffusion) or per ring (distance). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Update", meta = (ClampMin = "0"))
	float SpreadRate = 0.f;

	/** Simulated seconds to cover 63 % of the way to its target (0: at once). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Update", meta = (ClampMin = "0"))
	float ResponseTime = 0.f;

	/** What changes for a living being. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect", meta = (MultiLine = true))
	FString Effect;

	/** Systems that read it: a field nobody reads is refused (EvoCharter::KnownConsumers, or the Id of a sense). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect")
	TArray<FName> Consumers;

	/** Map and its legend (empty: the one of the environment factor with the same Id). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Map")
	FText MapName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Map")
	FText Legend;

	/** Sense: parts of the part charter that hold it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sense", meta = (EditCondition = "bSense"))
	TArray<FName> Organs;

	/** Sense: energy per second at full development. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sense", meta = (EditCondition = "bSense", ClampMin = "0"))
	float EnergyCost = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Proof")
	FEvoPathReference Path;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Proof")
	FEvoPerformanceGoal Cost;
};

// ------------------------------------------------------------------------------------------------ Complexity budget

/**
 * Hard limits of the body graph and upkeep of its complexity (roadmap, phase 7, decision 1). The limits of the data must
 * stay within the compiled capacities below. Phase 7A only measures: nothing here changes a living body yet.
 */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoComplexityBudget
{
	GENERATED_BODY()

	/** Segments along the axis (tail, trunk, neck, head), dormant variants included. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Limits", meta = (ClampMin = "1"))
	int32 MaxAxialSegments = 16;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Limits", meta = (ClampMin = "1"))
	int32 MinTrunkSegments = 1;

	/** Pairs of appendages; a pair is one heritable slot, its cost counts both sides. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Limits", meta = (ClampMin = "0"))
	int32 MaxAppendagePairs = 8;

	/** Long bones per limb (the first inverse kinematics solves two). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Limits", meta = (ClampMin = "1"))
	int32 MaxLimbBones = 2;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Limits", meta = (ClampMin = "0"))
	int32 MaxDigits = 5;

	/** Bilateral places for sense organs on the head. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Limits", meta = (ClampMin = "0"))
	int32 MaxSenseSlots = 8;

	/** Pieces drawn for one body at most, near and far from the camera. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Limits", meta = (ClampMin = "16"))
	int32 MaxBeadsNear = 260;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Limits", meta = (ClampMin = "8"))
	int32 MaxBeadsFar = 64;

	/** Upkeep in energy per second: active tissue (per unit of appendage volume, girths cubed). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Upkeep", meta = (ClampMin = "0"))
	float TissueCost = 0.06f;

	/** Per joint. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Upkeep", meta = (ClampMin = "0"))
	float JointCost = 0.004f;

	/** Per organ (both sides). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Upkeep", meta = (ClampMin = "0"))
	float OrganCost = 0.03f;
};

/** What the structure of a body asks for, and the share its modules already pay. Energy per second. */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoUpkeep
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Upkeep") float Tissue = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Upkeep") float Joints = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Upkeep") float Organs = 0.f;
	/** Already in the basal burn through the energy cost of the modules: never counted twice. */
	UPROPERTY(BlueprintReadOnly, Category = "Upkeep") float AlreadyPaid = 0.f;
	float Total() const { return Tissue + Joints + Organs; }
	float Missing() const { return FMath::Max(0.f, Total() - AlreadyPaid); }
};

/** Compiled capacities of the body graph: the data may ask for less, never for more. */
static constexpr int32 EvoCapAxialSegments = 16;
static constexpr int32 EvoCapAppendagePairs = 8;
static constexpr int32 EvoCapLimbBones = 2;
static constexpr int32 EvoCapDigits = 5;
static constexpr int32 EvoCapSenseSlots = 8;
