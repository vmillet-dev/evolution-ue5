// Evolution — the body as a heritable graph (phase 7B): what is inherited (FEvoBodyGenome), what develops from it
// (FEvoDevelopedBody) and the settings of that development (FEvoBodyGraphTuning). Pure types and functions: no world, no
// random stream, no rendering. Design: Docs/PLANS_DU_CORPS.md.

#pragma once

#include "CoreMinimal.h"
#include "Core/EvoTypes.h"
#include "EvoBodyGraph.generated.h"

struct FEvoBodyPlanTuning;
struct FEvoGenome;

/** Region of the axis a segment belongs to. Segments are listed from the head to the tail tip. */
UENUM(BlueprintType)
enum class EEvoAxialRegion : uint8
{
	Neck	UMETA(DisplayName = "Neck"),
	Trunk	UMETA(DisplayName = "Trunk"),
	Tail	UMETA(DisplayName = "Tail")
};

/** What a pair of appendages is. None: not expressed (lost, or never grown); its key and ancestral identity remain. */
UENUM(BlueprintType)
enum class EEvoAppendageIdentity : uint8
{
	None	UMETA(DisplayName = "None"),
	Leg		UMETA(DisplayName = "Leg"),
	/** A forelimb that does not walk (phase 7D gives it its uses). */
	Arm		UMETA(DisplayName = "Arm"),
	Wing	UMETA(DisplayName = "Wing"),
	Fin		UMETA(DisplayName = "Fin")
};

/** How a pair came to be where it is: the start of its history (the carrier of the change is kept beside it). */
UENUM(BlueprintType)
enum class EEvoAppendageOrigin : uint8
{
	/** Before the graph existed nothing was recorded. */
	Unknown		UMETA(DisplayName = "Unknown"),
	/** Built from the legacy Legs module of an older genome: a pair the lineage already had. */
	Converted	UMETA(DisplayName = "Converted"),
	/** Appeared by a structural mutation (a bud, a duplication). */
	Mutation	UMETA(DisplayName = "Mutation"),
	/** A dormant pair expressed again (atavism). */
	Reexpressed	UMETA(DisplayName = "Re-expressed"),
	/** Set by a test or a bench (never by the simulation). */
	Test		UMETA(DisplayName = "Test")
};

UENUM(BlueprintType)
enum class EEvoSenseSlotKind : uint8
{
	None	UMETA(DisplayName = "None"),
	Eye		UMETA(DisplayName = "Eye"),
	Ear		UMETA(DisplayName = "Ear"),
	Snout	UMETA(DisplayName = "Snout"),
	Antenna	UMETA(DisplayName = "Antenna")
};

/**
 * Classes of structural mutation of the body graph (phase 7B-2), one bit each in the locks research keeps on them. Every
 * class draws its lot at every birth whether or not a lock or a cap stops it from applying.
 */
UENUM(BlueprintType)
enum class EEvoBodyOperation : uint8
{
	/** A new pair appears at a growth near zero. */
	Bud			UMETA(DisplayName = "Bud"),
	/** Regulation: an expressed pair grows or shrinks a little; at zero it falls dormant. */
	Growth		UMETA(DisplayName = "Growth"),
	Robustness	UMETA(DisplayName = "Robustness"),
	/** The pair moves a little along the trunk. */
	Position	UMETA(DisplayName = "Position"),
	/** An expressed pair is switched off: it keeps its key and its ancestral identity (dormant). */
	Loss		UMETA(DisplayName = "Loss"),
	/** A dormant pair is expressed again, starting near zero (atavism). */
	Wake		UMETA(DisplayName = "Wake"),
	/** A trunk segment splits in two (same length, the pairs stay where they are). */
	Duplication	UMETA(DisplayName = "Duplication"),
	/** A trunk segment merges into its neighbour (never the last one). */
	Deletion	UMETA(DisplayName = "Deletion"),
	/** A pair changes what it is (leg, arm, fin, wing). Its uses come in later phases: off by default. */
	Identity	UMETA(DisplayName = "Identity"),
	/** The tip of a limb (phase 7D): digits one by one, claw, opposition and dexterity by small steps. */
	Terminal	UMETA(DisplayName = "Limb tip"),
	/** A skin surface stretched along the limb (a wing), by small steps. */
	Vane		UMETA(DisplayName = "Wing membrane"),
	/** Webbing between the digits (a paddle, then a fin), by small steps. */
	Webbing		UMETA(DisplayName = "Webbing"),
	Count		UMETA(Hidden)
};

/** OriginCarrier of a pair changed by the mutation of a birth, before the newborn has an Id (the birth writes it). */
static constexpr int32 EvoBodyThisBirth = -2;

/** Name of the tip of a developed limb (thresholds in FEvoBodyGraphTuning; the effects themselves are continuous). */
UENUM(BlueprintType)
enum class EEvoLimbTip : uint8
{
	/** Fused digits: walks, holds little. */
	Paw		UMETA(DisplayName = "Paw"),
	/** A marked claw: digs, retains food without a thumb. */
	Claw	UMETA(DisplayName = "Claw"),
	/** Separate digits and an opposed thumb: grasps. */
	Hand	UMETA(DisplayName = "Hand"),
	/** A membrane stretched along the limb carries the body in the air (more than any tip). */
	Wing	UMETA(DisplayName = "Wing"),
	/** Webbing spread into a paddle pushes the water (more than any tip). */
	Fin		UMETA(DisplayName = "Fin")
};

/** What a developed pair does for the body (thresholds in FEvoBodyGraphTuning; the effects themselves are continuous). */
UENUM(BlueprintType)
enum class EEvoLimbRole : uint8
{
	/** Follows the body and pays for its matter. */
	Vestigial	UMETA(DisplayName = "Vestigial"),
	/** Touches the ground and pushes (grip, digging, swimming, rough ground) without carrying the trunk. */
	Auxiliary	UMETA(DisplayName = "Auxiliary"),
	/** Carries its share of the load, strides and takes part in the pose. */
	Principal	UMETA(DisplayName = "Principal")
};

// ------------------------------------------------------------------------------------------------ Inherited

/**
 * Keys are stable identities: a key is never renumbered when another segment or pair appears or disappears. Segment keys
 * carry their region: (region + 1) * 32 + order. Pair keys run from 1; a new pair takes the first free key.
 */
namespace EvoBodyKeys
{
	FORCEINLINE uint8 Segment(EEvoAxialRegion Region, int32 Order) { return static_cast<uint8>((static_cast<int32>(Region) + 1) * 32 + FMath::Clamp(Order, 0, 31)); }
	FORCEINLINE EEvoAxialRegion RegionOf(uint8 SegmentKey) { return static_cast<EEvoAxialRegion>(FMath::Clamp(SegmentKey / 32 - 1, 0, 2)); }
}

USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoBodySegmentGene
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Body graph")
	uint8 Key = 0;

	UPROPERTY(EditAnywhere, Category = "Body graph")
	EEvoAxialRegion Region = EEvoAxialRegion::Trunk;

	/** Share of its region's length (normalised over the segments of the region): splitting a segment keeps the body. */
	UPROPERTY(EditAnywhere, Category = "Body graph", meta = (ClampMin = "0.01"))
	float Weight = 1.f;
};

USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoAppendageGene
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Body graph")
	uint8 Key = 0;

	/** Key of the segment it grows from. */
	UPROPERTY(EditAnywhere, Category = "Body graph")
	uint8 Anchor = 0;

	UPROPERTY(EditAnywhere, Category = "Body graph")
	EEvoAppendageIdentity Identity = EEvoAppendageIdentity::None;

	/** Identity it had before it was lost: what a re-expression gives back (None: never expressed). */
	UPROPERTY(EditAnywhere, Category = "Body graph")
	EEvoAppendageIdentity Ancestral = EEvoAppendageIdentity::None;

	UPROPERTY(EditAnywhere, Category = "Body graph")
	EEvoAppendageOrigin Origin = EEvoAppendageOrigin::Unknown;

	/** Along its anchor segment: 0 at the rear end, 1 at the front end. */
	UPROPERTY(EditAnywhere, Category = "Body graph", meta = (ClampMin = "0", ClampMax = "1"))
	float Position = 0.5f;

	/** 0..1: a bud starts near 0 and grows by regulation; 1 is an adult limb of the length the traits give. */
	UPROPERTY(EditAnywhere, Category = "Body graph", meta = (ClampMin = "0", ClampMax = "1"))
	float Growth = 1.f;

	/** 0..1, 0.5 neutral: thicker bones and muscles (stronger, heavier) or slender ones. */
	UPROPERTY(EditAnywhere, Category = "Body graph", meta = (ClampMin = "0", ClampMax = "1"))
	float Robustness = 0.5f;

	/** Id of the creature in which the pair appeared or was expressed again (INDEX_NONE: unknown). */
	UPROPERTY(EditAnywhere, Category = "Body graph")
	int32 OriginCarrier = INDEX_NONE;

	// --- Tip of the limb (phase 7D). 0 everywhere for a legacy body: a paw with fused digits. ---
	/** Separate digits, 0..5 (UEvoGenomeConfig::Complexity.MaxDigits): grasping saturates with them. */
	UPROPERTY(EditAnywhere, Category = "Body graph|Tip", meta = (ClampMin = "0", ClampMax = "5"))
	uint8 Digits = 0;

	/** 0..1: a curved, hard claw digs and retains food without a thumb. */
	UPROPERTY(EditAnywhere, Category = "Body graph|Tip", meta = (ClampMin = "0", ClampMax = "1"))
	float Claw = 0.f;

	/** 0..1: a digit that closes against the others (a thumb). */
	UPROPERTY(EditAnywhere, Category = "Body graph|Tip", meta = (ClampMin = "0", ClampMax = "1"))
	float Opposition = 0.f;

	/** 0..1: fine control of the limb; its demand for grasping takes a share of the limb from running. Costs coordination. */
	UPROPERTY(EditAnywhere, Category = "Body graph|Tip", meta = (ClampMin = "0", ClampMax = "1"))
	float Dexterity = 0.f;

	// --- Surfaces of the limb (phase 7D): 0 for a legacy body ---
	/** 0..1: a skin surface stretched along the limb (a wing): lift in the air, a share of the limb that no longer runs. */
	UPROPERTY(EditAnywhere, Category = "Body graph|Surface", meta = (ClampMin = "0", ClampMax = "1"))
	float Vane = 0.f;

	/** 0..1: webbing between the digits (a paddle, then a fin): push in the water, a share of the limb that no longer runs. */
	UPROPERTY(EditAnywhere, Category = "Body graph|Surface", meta = (ClampMin = "0", ClampMax = "1"))
	float Webbing = 0.f;

	bool HasPlainTip() const { return Digits == 0 && Claw == 0.f && Opposition == 0.f && Dexterity == 0.f; }
	bool HasSurface() const { return Vane > 0.f || Webbing > 0.f; }
	/** A plain leg: no tip and no surface (every legacy limb). */
	bool IsPlainLimb() const { return HasPlainTip() && !HasSurface(); }

	bool IsExpressed() const { return Identity != EEvoAppendageIdentity::None && Growth > 0.f; }
	bool IsDormant() const { return Identity == EEvoAppendageIdentity::None && Ancestral != EEvoAppendageIdentity::None; }
};

USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoSenseSlotGene
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Body graph")
	uint8 Key = 0;

	UPROPERTY(EditAnywhere, Category = "Body graph")
	EEvoSenseSlotKind Kind = EEvoSenseSlotKind::None;

	/** One organ on each side (eyes, ears) or a single one on the midline (snout). */
	UPROPERTY(EditAnywhere, Category = "Body graph")
	bool bPaired = true;

	/** Along the head: 0 at its back, 1 at the tip. */
	UPROPERTY(EditAnywhere, Category = "Body graph", meta = (ClampMin = "0", ClampMax = "1"))
	float Position = 0.5f;

	/** Around the head: 0 under it, 1 on top. */
	UPROPERTY(EditAnywhere, Category = "Body graph", meta = (ClampMin = "0", ClampMax = "1"))
	float Height = 0.5f;
};

/**
 * The inherited instructions of the body (phase 7B): an ordered axis of segments, pairs of appendages anchored by key and
 * the sense slots of the head. Version 0 means absent: the body is then the one the legacy modules describe, built by
 * UEvoGenomeConfig::ConvertBodyGenome without any random draw (every genome before phase 7B, and every genome no change of
 * structure has touched yet). Fixed capacities, no allocation: copying a genome stays cheap. A saved genome only writes
 * it when present.
 */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoBodyGenome
{
	GENERATED_BODY()

	static constexpr uint8 CurrentVersion = 1;

	/** 0: absent (follow the legacy modules). */
	UPROPERTY(EditAnywhere, Category = "Body graph")
	uint8 Version = 0;

	UPROPERTY(EditAnywhere, Category = "Body graph")
	uint8 NumSegments = 0;

	UPROPERTY(EditAnywhere, Category = "Body graph")
	uint8 NumPairs = 0;

	UPROPERTY(EditAnywhere, Category = "Body graph")
	uint8 NumSenses = 0;

	/** From the head to the tail tip. */
	UPROPERTY(EditAnywhere, Category = "Body graph")
	FEvoBodySegmentGene Segments[16];

	/** In key order of appearance, not in spatial order (Position gives that). Dormant pairs included. */
	UPROPERTY(EditAnywhere, Category = "Body graph")
	FEvoAppendageGene Pairs[8];

	UPROPERTY(EditAnywhere, Category = "Body graph")
	FEvoSenseSlotGene Senses[8];

	bool IsPresent() const { return Version > 0; }
	int32 FindSegment(uint8 Key) const;
	int32 FindPair(uint8 Key) const;
	/** First key no pair uses (0 when every key up to 255 is taken). */
	uint8 FreePairKey() const;
	/** Segments of a region, in axial order. */
	int32 CountRegion(EEvoAxialRegion Region) const;
	bool operator==(const FEvoBodyGenome& Other) const;
};

static_assert(UE_ARRAY_COUNT(((FEvoBodyGenome*)nullptr)->Segments) == EvoCapAxialSegments, "FEvoBodyGenome::Segments must hold EvoCapAxialSegments entries");
static_assert(UE_ARRAY_COUNT(((FEvoBodyGenome*)nullptr)->Pairs) == EvoCapAppendagePairs, "FEvoBodyGenome::Pairs must hold EvoCapAppendagePairs entries");
static_assert(UE_ARRAY_COUNT(((FEvoBodyGenome*)nullptr)->Senses) == EvoCapSenseSlots, "FEvoBodyGenome::Senses must hold EvoCapSenseSlots entries");

// ------------------------------------------------------------------------------------------------ Settings

/**
 * How a body graph develops (UEvoGenomeConfig::BodyGraph). Units: girths for lengths, relative force (an adult pair of the
 * default section at the default muscle power = Power), relative load (the default body = 1). Every effect is a correction
 * that is exactly zero for a body the legacy modules describe (adult pairs at the legacy places): such bodies keep the
 * numbers of the legacy formulas (Docs/PLANS_DU_CORPS.md).
 */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoBodyGraphTuning
{
	GENERATED_BODY()

	// --- Legacy places ---
	/** Pairs converted from the Legs module: from the front pair to the rear one, in trunk lengths from its middle. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Conversion")
	FVector2D PairSpan = FVector2D(0.34f, -0.34f);

	/** A single pair stands at the pelvis. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Conversion")
	float PelvisPosition = -0.34f;

	// --- Limbs ---
	/** Section of a limb: growth * (1 + this * (robustness - 0.5)). Force goes with the section squared, so does volume. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Limbs", meta = (ClampMin = "0", ClampMax = "1.9"))
	float RobustnessSection = 0.6f;

	/**
	 * Limb length (in girths of the trunk) needed to touch the ground from a body lying on its belly: below, partial contact.
	 * At most the shortest adult leg (BodyPlan.LegLength.X, 0.35), or legacy bodies would lose contact.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Limbs", meta = (ClampMin = "0.01"))
	float ContactReach = 0.3f;

	/** Muscle power before any penalty: base + this * locomotion trait. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Limbs", meta = (ClampMin = "0"))
	float PowerBase = 0.7f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Limbs", meta = (ClampMin = "0"))
	float PowerPerLocomotion = 0.6f;

	// --- Load ---
	/** Load of the body: relative mass (clamped like the mass scale) * (1 + this * (size trait - the default size)). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Load", meta = (ClampMin = "0"))
	float SizeLoad = 0.4f;

	/**
	 * Force the bearing limbs must give per unit of load. Calibrated so that every legacy body (1 to 4 adult pairs, heaviest
	 * and weakest included) is carried: PowerBase >= MinSupport * 1.8 * (1 + SizeLoad / 2).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Load", meta = (ClampMin = "0"))
	float MinSupport = 0.3f;

	/** Below this share of the needed force the limbs cannot lift the trunk at all; between it and 1 they lift it in part. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Load", meta = (ClampMin = "0", ClampMax = "0.99"))
	float SagFrom = 0.5f;

	// --- Roles ---
	/** Strength of a pair relative to an adult pair (section squared * contact): from here it starts to bear, at 1 it bears fully. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Roles", meta = (ClampMin = "0", ClampMax = "0.99"))
	float PrincipalFrom = 0.45f;

	/** Push (traction) below which a pair is called vestigial (names only: the effects are continuous). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Roles", meta = (ClampMin = "0"))
	float VestigialBelow = 0.05f;

	// --- Pose ---
	/** A body on one pair rears up only with the pair at the pelvis: shift forward (trunk lengths) where it starts to fail, and fails. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pose")
	FVector2D UprightShift = FVector2D(0.1f, 0.4f);

	/** Ground speed of a body pulled by one pair far from the pelvis, its rear dragging (share of the upright biped's). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pose", meta = (ClampMin = "0", ClampMax = "1"))
	float DraggedRearGait = 0.75f;

	/**
	 * Balance of a body standing on one pair, lost per girth its centre of mass stands further in front of that pair than in
	 * the legacy biped of the same lengths (whose balance the legacy tail formula gives), gained when it stands further back.
	 * 2.4 makes a girth of tail weigh as in the legacy formula at the default biped (0.35 balance for 0.14 girth of lever).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pose", meta = (ClampMin = "0"))
	float BalancePerLever = 2.4f;

	// --- What limbs that do not bear give and cost ---
	/** Push of a pair that touches the ground without bearing: contact * (1 - bearing share) * growth ^ this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Auxiliary limbs", meta = (ClampMin = "0", ClampMax = "2"))
	float TractionExponent = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Auxiliary limbs", meta = (ClampMin = "0"))
	float MaxTraction = 2.f;

	/** Grip on trunks and branches per unit of traction. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Auxiliary limbs", meta = (ClampMin = "0"))
	float TractionGrip = 0.08f;

	/** Burrow speed per unit of traction (digging, pushing). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Auxiliary limbs", meta = (ClampMin = "0"))
	float TractionBurrow = 0.1f;

	/** Swimming speed per unit of traction (paddling). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Auxiliary limbs", meta = (ClampMin = "0"))
	float TractionSwim = 0.03f;

	/** Speed in the understory per unit of traction (pushing through stems). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Auxiliary limbs", meta = (ClampMin = "0"))
	float TractionUnderstory = 0.25f;

	/** Speed up or down a slope per unit of traction, at a slope of SlopeReference or more. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Auxiliary limbs", meta = (ClampMin = "0"))
	float TractionSlope = 0.3f;

	/** Altitude difference between two neighbouring cells below which the ground counts as flat (gentle hills give no grip). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Auxiliary limbs", meta = (ClampMin = "0"))
	float SlopeFrom = 0.03f;

	/** Altitude difference between two neighbouring cells counted as a full slope. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Auxiliary limbs", meta = (ClampMin = "0.001"))
	float SlopeReference = 0.1f;

	/** Movement cost per unit of drag (growth of the pairs that do not bear: stubs catch on the ground). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Auxiliary limbs", meta = (ClampMin = "0"))
	float DragMoveCost = 0.1f;

	/** Undulation lost per unit of drag (limbs stiffen the crawling wave). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Auxiliary limbs", meta = (ClampMin = "0"))
	float DragUndulation = 0.08f;

	// --- Structural mutations (per birth; scaled like the other mutations) ---
	/** A bud appears: chance per birth, growth it starts at, and where on the trunk (trunk lengths from its middle). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mutation", meta = (ClampMin = "0", ClampMax = "1"))
	float BudChance = 0.005f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mutation", meta = (ClampMin = "0.001", ClampMax = "0.2"))
	float BudGrowth = 0.03f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mutation")
	FVector2D BudPlaces = FVector2D(-0.45f, 0.45f);

	/** Regulation of growth: chance per expressed pair, then a normal step of this sigma. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mutation", meta = (ClampMin = "0", ClampMax = "1"))
	float GrowthChance = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mutation", meta = (ClampMin = "0"))
	float GrowthSigma = 0.04f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mutation", meta = (ClampMin = "0", ClampMax = "1"))
	float RobustnessChance = 0.15f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mutation", meta = (ClampMin = "0"))
	float RobustnessSigma = 0.05f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mutation", meta = (ClampMin = "0", ClampMax = "1"))
	float PositionChance = 0.05f;

	/** In trunk lengths. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mutation", meta = (ClampMin = "0"))
	float PositionSigma = 0.03f;

	/** An expressed pair falls dormant (per pair and birth). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mutation", meta = (ClampMin = "0", ClampMax = "1"))
	float LossChance = 0.003f;

	/** A dormant pair is expressed again (per pair and birth), at this growth. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mutation", meta = (ClampMin = "0", ClampMax = "1"))
	float WakeChance = 0.01f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mutation", meta = (ClampMin = "0.001", ClampMax = "0.5"))
	float WakeGrowth = 0.05f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mutation", meta = (ClampMin = "0", ClampMax = "1"))
	float DuplicationChance = 0.002f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mutation", meta = (ClampMin = "0", ClampMax = "1"))
	float DeletionChance = 0.002f;

	/** Per expressed pair; 0 until arms, wings and fins have their uses (phase 7D). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mutation", meta = (ClampMin = "0", ClampMax = "1"))
	float IdentityChance = 0.f;

	// --- Hands (phase 7D): one limb shared between running, grasping and digging ---
	/** Share of its grasp a bearing pair keeps while the body stands still (a fruit held sitting); none on the move. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hands", meta = (ClampMin = "0", ClampMax = "1"))
	float SeatedGrasp = 0.35f;

	/** Demand for digging per unit of claw (running is 1 for a leg, grasping is the dexterity). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hands", meta = (ClampMin = "0"))
	float DigDemand = 0.5f;

	/** Yield of a tip without separate digits; it rises towards 1 at five digits, faster for a smaller DigitScale. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hands", meta = (ClampMin = "0", ClampMax = "1"))
	float PawYield = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hands", meta = (ClampMin = "0.1"))
	float DigitScale = 1.5f;

	/** Hold of a tip: base + claw * ClawHold + opposition * OppositionHold. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hands", meta = (ClampMin = "0"))
	float BaseHold = 0.2f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hands", meta = (ClampMin = "0"))
	float ClawHold = 0.4f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hands", meta = (ClampMin = "0"))
	float OppositionHold = 0.8f;

	/** Reach of a limb: its length in girths of the trunk, at most this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hands", meta = (ClampMin = "0.1"))
	float MaxReach = 1.5f;

	/** Ground speed lost per unit of the bearing limbs' share that does not run (averaged over the bearing pairs). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hands", meta = (ClampMin = "0", ClampMax = "1"))
	float StrideLoss = 0.6f;

	/** Grip on trunks and branches per unit of climbing grasp, divided by the load of the body. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hands", meta = (ClampMin = "0"))
	float GraspGrip = 0.25f;

	/** Coordination of a dextrous limb, in adult legs of upkeep per unit of dexterity times growth (the neural budget of 7F). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hands", meta = (ClampMin = "0"))
	float NeuralUpkeep = 0.6f;

	/** Matter of the tip, as a share of the limb's volume: five digits, a full claw, a full thumb. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hands", meta = (ClampMin = "0"))
	float DigitMatter = 0.12f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hands", meta = (ClampMin = "0"))
	float ClawMatter = 0.08f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hands", meta = (ClampMin = "0"))
	float OppositionMatter = 0.08f;

	/** Names only: a hand has this many digits and this opposition; a claw this claw. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hands", meta = (ClampMin = "0", ClampMax = "5"))
	int32 HandDigits = 3;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hands", meta = (ClampMin = "0", ClampMax = "1"))
	float HandOpposition = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hands", meta = (ClampMin = "0", ClampMax = "1"))
	float ClawFrom = 0.4f;

	/**
	 * Mutation of the tips, per expressed pair and birth: dexterity, opposition and claw each move by a normal step; a digit
	 * separates or fuses. Drawn from a stream derived from the reproduction stream without advancing it.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hands", meta = (ClampMin = "0", ClampMax = "1"))
	float TipChance = 0.08f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hands", meta = (ClampMin = "0"))
	float TipSigma = 0.04f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hands", meta = (ClampMin = "0", ClampMax = "1"))
	float DigitChance = 0.01f;

	// --- Wings and fins (phase 7D): surfaces that take their share of the limb like grasping and digging ---
	/** Demand of a full wing membrane on its limb (running is 1 for a leg): what flies no longer runs. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wings and fins", meta = (ClampMin = "0"))
	float FlyDemand = 1.f;

	/** Demand of full webbing on its limb. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wings and fins", meta = (ClampMin = "0"))
	float SwimDemand = 1.f;

	/**
	 * Lift of the wings, in levels of the membrane module: this times the sum over the pairs of section squared * share of
	 * flight * reach * membrane, divided by the load of the body. A pair of free adult forelimbs fully winged on the default
	 * body gives about 2.6 levels (gliding and flight ask for 2); the same wings on walking forelimbs about 1.3.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wings and fins", meta = (ClampMin = "0"))
	float LiftPerSurface = 2.f;

	/** Push of the paddles in water, in levels of the fins module (same sum with the share of swimming and the webbing). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wings and fins", meta = (ClampMin = "0"))
	float PaddlePerSurface = 1.f;

	/** Speed in water per level of paddle. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wings and fins", meta = (ClampMin = "0"))
	float PaddleSwim = 0.25f;

	/** Matter of a full membrane and of full webbing, as a share of the limb's volume (mass and upkeep). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wings and fins", meta = (ClampMin = "0"))
	float VaneMatter = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wings and fins", meta = (ClampMin = "0"))
	float WebbingMatter = 0.3f;

	/** Names only: a limb is a wing (a fin) from this membrane (webbing), when it outweighs the other surface. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wings and fins", meta = (ClampMin = "0", ClampMax = "1"))
	float WingFrom = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wings and fins", meta = (ClampMin = "0", ClampMax = "1"))
	float FinFrom = 0.5f;

	/**
	 * Mutation of the surfaces, per expressed pair and birth: membrane and webbing each move by a normal step. Drawn from a
	 * stream of their own, derived from the reproduction stream without advancing it (the tips keep their draws).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wings and fins", meta = (ClampMin = "0", ClampMax = "1"))
	float SurfaceChance = 0.06f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wings and fins", meta = (ClampMin = "0"))
	float SurfaceSigma = 0.04f;

	// --- Viability (phase 7B-2) ---
	/**
	 * A newborn whose reserves would not cover this many seconds of its basal burn does not develop: the parent has paid,
	 * nobody is born, no carcass is left, the failure counts under "development". Independent of the place: legless,
	 * intermediate and blind bodies all pass (evo.TestBodyGraph: the lowest legacy body has 7.4 s, keep below it).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Viability", meta = (ClampMin = "0"))
	float MinReserveSeconds = 5.f;

	// --- Upkeep ---
	/** Structural cost of a pair: the Legs module's cost per level times growth ^ this * section factor squared (1 for an adult). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Upkeep", meta = (ClampMin = "1", ClampMax = "4"))
	float GrowthCostExponent = 3.f;
};

// ------------------------------------------------------------------------------------------------ Developed

struct FEvoDevelopedSegment
{
	uint8 Key = 0;
	EEvoAxialRegion Region = EEvoAxialRegion::Trunk;
	/** Rear end along the axis, in girths from the middle of the trunk (+ towards the head). */
	float Start = 0.f;
	float Length = 0.f;
	float Volume = 0.f;
};

struct FEvoDevelopedPair
{
	uint8 Key = 0;
	EEvoAppendageIdentity Identity = EEvoAppendageIdentity::None;
	EEvoLimbRole Role = EEvoLimbRole::Vestigial;
	/** Along the axis, in girths from the middle of the trunk. */
	float X = 0.f;
	float Growth = 0.f;
	float Length = 0.f;
	/** Relative to an adult limb of default robustness. */
	float Section = 0.f;
	/** 0..1: reaches the ground. */
	float Contact = 0.f;
	/** Section squared * contact: 1 for an adult limb on the ground. */
	float Strength = 0.f;
	/** 0..1: share of a bearing pair (stride, load, pose). */
	float Bearing = 0.f;
	/** Push without bearing. */
	float Traction = 0.f;
	/** Both sides. */
	float Volume = 0.f;
	/** Structural cost in pairs of adult legs. */
	float Upkeep = 0.f;
	// --- Uses of the limb (phase 7D): shares of its force, 1 = all of it ---
	EEvoLimbTip Tip = EEvoLimbTip::Paw;
	uint8 Digits = 0;
	float Opposition = 0.f;
	float Claw = 0.f;
	/** Share of the limb that runs (1 for a legacy leg). */
	float StrideShare = 1.f;
	/** Grasp of the pair while the body stands still (feeding). */
	float Grasp = 0.f;
	/** Digging with the claws of the pair while the body stands still. */
	float Dig = 0.f;
	float Vane = 0.f;
	float Webbing = 0.f;
	/** Shares of the limb that fly and swim. */
	float FlyShare = 0.f;
	float SwimShare = 0.f;
	/** Raw lift and paddle of the pair (section squared * share * reach * surface), before the load. */
	float Lift = 0.f;
	float Paddle = 0.f;
};

struct FEvoHeadAnchor
{
	uint8 Key = 0;
	EEvoSenseSlotKind Kind = EEvoSenseSlotKind::None;
	bool bPaired = true;
	/** In girths from the middle of the trunk along the axis, and above the axis. */
	float X = 0.f;
	float Z = 0.f;
};

/**
 * The body a graph develops into, computed with the phenotype (once per birth, load or test edit, never changed during
 * life). The body plan (FEvoBodyPlan) is its summary for the simulation and the renderer; this keeps the details for the
 * tools (inspector, gallery, tests). Not saved.
 */
struct FEvoDevelopedBody
{
	int32 NumSegments = 0;
	int32 NumPairs = 0;
	int32 NumAnchors = 0;
	FEvoDevelopedSegment Segments[EvoCapAxialSegments];
	FEvoDevelopedPair Pairs[EvoCapAppendagePairs];
	FEvoHeadAnchor Anchors[EvoCapSenseSlots];

	/** Built from the legacy modules (no graph in the genome). */
	bool bConverted = true;
	/** Every expressed pair is an adult leg of default robustness that bears fully: the legacy formulas hold exactly. */
	bool bCanonical = true;
	/** Raw volume of the whole body (the unit of the legacy mass scale). */
	float Volume = 0.f;
	/** Volume of the limbs (both sides of every pair). */
	float LimbVolume = 0.f;
	/** Along the axis, girths from the middle of the trunk. */
	float CenterOfMass = 0.f;
	/** Load of the body (1 for the default body). */
	float Load = 1.f;
	/** Force of the bearing pairs over the force the load needs. */
	float Support = 0.f;
	/** Sum of the bearing shares of the walking pairs: the legacy number of leg pairs, counted continuously. */
	float BearingPairs = 0.f;
	/** Bearing-weighted mean growth of the bearing pairs (their length over the adult length), 1 without any. */
	float BearingGrowth = 1.f;
	/** Rearmost bearing pair, girths from the middle of the trunk (0 without any). */
	float Pelvis = 0.f;
	/** 0..1: a body on one pair can rear up (1: the pair is at the pelvis). */
	float Uprightness = 1.f;
	float Traction = 0.f;
	/** Growth of the pairs that do not bear (they catch on the ground). */
	float Drag = 0.f;
	/** Structural cost of all pairs, in adult pairs. */
	float UpkeepPairs = 0.f;
	int32 ExpressedPairs = 0;
	int32 FreePairs = 0;
	/** Dormant pairs kept by the genome (atavism). */
	int32 DormantPairs = 0;
	// --- Uses of the limbs (phase 7D), 0 for a legacy body ---
	/** Grasp of all pairs while the body stands still (feeding at a stock). */
	float Grasp = 0.f;
	/** Grasp of the limbs that neither bear nor touch the ground: what can be carried on the move (phase 7D-2). */
	float CarryGrasp = 0.f;
	/** Grasp of all limbs on a trunk (climbing), before the load. */
	float ClimbGrasp = 0.f;
	/** Digging with claws while the body stands still. */
	float Dig = 0.f;
	/** 0..1: share of the bearing limbs that does not run (slows the stride). */
	float StrideSpent = 0.f;
	/** Coordination of the dextrous limbs, in adult legs of upkeep (included in UpkeepPairs). */
	float NeuralUpkeep = 0.f;
	/** Pairs whose tip is a hand. */
	int32 Hands = 0;
	/** Grip the tips add on trunks beyond the push of the same limbs (raw, before the plan makes it relative). */
	float GraspGrip = 0.f;
	// --- Balance (phase 7B, read by the pose of 7C) ---
	/**
	 * Girths the centre of mass stands further in front of the rearmost bearing pair than in the legacy biped of the same
	 * lengths (one adult pair at the pelvis). Exactly 0 for a body built from the legacy modules.
	 */
	float BalanceLever = 0.f;
	// --- Wings and fins (phase 7D), 0 for a legacy body ---
	/** Lift of the wings, in levels of the membrane module (load of the body included). */
	float Lift = 0.f;
	/** Push of the paddles in water, in levels of the fins module (load included). */
	float Paddle = 0.f;
	int32 Wings = 0;
	int32 Fins = 0;
};

/** What the traits give the development (lengths in girths, from the legacy formulas). */
struct FEvoBodyDevelopmentInput
{
	float TrunkLength = 1.8f;
	float NeckLength = 0.8f;
	/** 0 without a tail. */
	float TailLength = 1.4f;
	float HeadLength = 0.7f;
	/** Length of an adult leg. */
	float LegLength = 1.3f;
	float Girth = 1.f;
	/** Locomotion trait (0..1), muscle power before any penalty. */
	float Locomotion = 0.5f;
	/** Body size trait minus the one of the default genome. */
	float SizeOffset = 0.f;
	/** Raw volume of the default body. */
	float ReferenceVolume = 1.f;
	/** Clamp of the relative mass (FEvoBodyPlanTuning::MassScaleClamp). */
	FVector2D MassClamp = FVector2D(0.6f, 1.8f);
};

/** Traits of the body graph that research, the chronicle and the census follow by name, like genes and modules. */
namespace EvoBodyTraits
{
	/** A limb that appeared or came back by mutation and is still growing (not yet an adult leg). */
	inline const FName Buds = TEXT("Buds");
	EVOLUTION_API bool HasBud(const FEvoGenome& Genome);
}

namespace EvoBodyGraph
{
	/** Yield of the digits of a tip: PawYield without separate digits, 1 at five. */
	EVOLUTION_API float DigitYield(const FEvoBodyGraphTuning& Tuning, int32 Digits);

	/** Section factor of a robustness (1 at 0.5). */
	EVOLUTION_API float RobustnessFactor(const FEvoBodyGraphTuning& Tuning, float Robustness);

	/**
	 * Body graph of a legacy body: one neck, one trunk and (with a tail) one tail segment; Pairs adult legs at the legacy
	 * places (one at the pelvis); eyes, ears and snout on the head, antennae with Antennae. No random draw, no invented
	 * history: a legless body gets no dormant pair.
	 */
	EVOLUTION_API FEvoBodyGenome MakeLegacy(const FEvoBodyGraphTuning& Tuning, int32 Pairs, bool bTail, bool bAntennae);

	/** Places a pair at a position measured in trunk lengths from the middle of the trunk (-0.5 rear end, +0.5 front end). */
	EVOLUTION_API void PlaceOnTrunk(const FEvoBodyGenome& Body, FEvoAppendageGene& Pair, float FromMiddle);
	/** Position of a pair in trunk lengths from the middle of the trunk (pairs anchored elsewhere: beyond the ends). */
	EVOLUTION_API float TrunkPosition(const FEvoBodyGenome& Body, const FEvoAppendageGene& Pair);

	/** Index (in Segments) of the Nth trunk segment from the front, INDEX_NONE beyond. */
	EVOLUTION_API int32 TrunkSegment(const FEvoBodyGenome& Body, int32 Nth);

	/** Splits a trunk segment in two halves (new key: first free order of the trunk); every pair keeps its place. */
	EVOLUTION_API bool SplitTrunkSegment(FEvoBodyGenome& Body, int32 SegmentIndex);

	/** Merges a trunk segment into its trunk neighbour (never the last one); every pair keeps its place. */
	EVOLUTION_API bool MergeTrunkSegment(FEvoBodyGenome& Body, int32 SegmentIndex);

	/** Gives the pairs changed by this birth's mutation (OriginCarrier == EvoBodyThisBirth) their carrier. */
	EVOLUTION_API void StampCarrier(FEvoBodyGenome& Body, int32 CarrierId);

	/** Clamps every value, drops what cannot be anchored, keeps keys unique. True if something changed. */
	EVOLUTION_API bool Sanitize(FEvoBodyGenome& Body, int32 MaxSegments, int32 MaxPairs, int32 MaxSenses);

	/** Volumes, centre of mass, contact, force against load, bearing shares, traction and upkeep of every pair. */
	EVOLUTION_API void Develop(const FEvoBodyGenome& Body, const FEvoBodyDevelopmentInput& In, const FEvoBodyPlanTuning& Plan, const FEvoBodyGraphTuning& Tuning, FEvoDevelopedBody& Out);
}
