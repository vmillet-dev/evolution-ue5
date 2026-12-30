// Evolution — data-driven creature appearance: a list of mesh parts shaped by genes.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Curves/CurveFloat.h"
#include "EvoCreatureVisualSet.generated.h"

class UStaticMesh;
class UMaterialInterface;
class AEvoCreatureActor;

/** How many copies of a part are drawn and where. */
UENUM(BlueprintType)
enum class EEvoPartLayout : uint8
{
	/** One copy at Offset. */
	Single,
	/** Two copies mirrored left / right (eyes, ears, horns). */
	MirroredPair,
	/** One mirrored pair per pair of legs of the genome, spread along the parent's length. */
	LegPairs
};

/** Procedural animation applied to a part. */
UENUM(BlueprintType)
enum class EEvoPartAnimation : uint8
{
	None,
	/** Swings back and forth while walking (alternate gait). */
	LegSwing,
	/** Wags sideways, faster while walking. */
	TailWag,
	/** Closes now and then. */
	Blink,
	/** Breathes slowly (scale pulse, faster metabolism = faster breath). */
	Breathe,
	/** Dips down while eating. */
	Graze,
	/** Unfolds the flanks during a glide. */
	Spread
};

/** Colour sent to the material (per-instance custom data 0..2, fade in 3). */
UENUM(BlueprintType)
enum class EEvoPartColor : uint8
{
	/** Lineage colour of the creature times ColorMultiplier. */
	Body,
	/** FixedColor. */
	Fixed,
	/** No custom data: the material decides (eyes, pupils). */
	Material
};

/** A gene scaling a part: Scale *= lerp(ScaleAtZero, ScaleAtOne, gene). */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoGeneScaleDriver
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Driver", meta = (GetOptions = "/Script/evolution.EvoGeneOptions.GetGenes"))
	FName Gene;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Driver")
	FVector ScaleAtZero = FVector::OneVector;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Driver")
	FVector ScaleAtOne = FVector::OneVector;
};

/**
 * One body part. Parts form a hierarchy: a child's Offset is expressed in its parent's half
 * extents (1 = surface of the parent along that axis), a root part's Offset in creature units
 * (body radius) above the hips. Swap Mesh / Material freely: MeshExtent tells how big the mesh is.
 */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoCreaturePart
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Part")
	FName Name;

	/** Parent part (None = root, attached to the creature's hips). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Part")
	FName Parent;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Part")
	TObjectPtr<UStaticMesh> Mesh;

	/** Optional material override (the material should read per-instance custom data for colours). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Part")
	TObjectPtr<UMaterialInterface> Material;

	/** Half size of the mesh in its own units (a 100 uu sphere is 50, 50, 50; cones and legs: Z is their full length). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Part")
	FVector MeshExtent = FVector(50.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placement")
	EEvoPartLayout Layout = EEvoPartLayout::Single;

	/** Position relative to the parent (see struct comment). For mirrored parts, Y is the right side. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placement")
	FVector Offset = FVector::ZeroVector;

	/** Where the mesh's Z axis points, in parent space (right side; mirrored on the left). Cones point their tip along it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placement")
	FVector Direction = FVector::UpVector;

	/** Half size in creature units, or in parent half extents if bSizeRelativeToParent. LegPairs: Z is replaced by the leg length. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape")
	FVector Size = FVector(0.5f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape")
	bool bSizeRelativeToParent = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape")
	TArray<FEvoGeneScaleDriver> GeneScale;

	/** Optional gene moving the part: Offset becomes lerp(Offset, OffsetAtOne, gene) (a head carried by a longer neck). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placement", meta = (GetOptions = "/Script/evolution.EvoGeneOptions.GetGenes"))
	FName OffsetGene;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placement", meta = (EditCondition = "OffsetGene != NAME_None"))
	FVector OffsetAtOne = FVector::ZeroVector;

	/** Optional structural module. Hidden at level zero, Size at level one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape", meta = (GetOptions = "/Script/evolution.EvoGeneOptions.GetModules"))
	FName Module;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape")
	FVector GrowthPerLevel = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation")
	FVector GlideScale = FVector::OneVector;

	/** The part only grows once this gene passes VisibilityThreshold (horns, hump...). None = always visible. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape", meta = (GetOptions = "/Script/evolution.EvoGeneOptions.GetGenes"))
	FName VisibilityGene;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape", meta = (ClampMin = "0", ClampMax = "1"))
	float VisibilityThreshold = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation")
	EEvoPartAnimation Animation = EEvoPartAnimation::None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Color")
	EEvoPartColor ColorMode = EEvoPartColor::Body;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Color")
	float ColorMultiplier = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Color")
	FLinearColor FixedColor = FLinearColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rendering")
	bool bCastShadow = true;
};

/** What an animal is doing that a behaviour effect shows. */
UENUM(BlueprintType)
enum class EEvoBehaviourCue : uint8
{
	/** Walking on the ground: marks left behind (traces of passage). */
	Footsteps,
	/** Swimming at the surface while moving: wake. */
	Wake,
	/** On the seabed: rising bubbles. */
	Bubbles,
	/** In the burrows, moving or eating: clods of earth. */
	Clods,
	/** Climbing up or down a trunk: bits of bark. */
	Bark,
	/** Powered flight: puffs of the wing beats. */
	Wingbeat,
	/** Eating: crumbs in the colour of the food (FEvoFoodResource::DisplayColor, MeatColor for prey). */
	Bite,
	Birth,
	Hunt,
	PackHunt,
	/** A prey caught (drawn where the prey stood). */
	Capture,
	Share,
	/** A sentinel watching over its group during an attack. */
	Watch,
	Flee,
	/** A prey hurting or resisting its hunter. */
	Defend,
	/** Fever (continuous while sick). */
	Fever,
	/** Parasites (continuous while infested). */
	Parasites,
	/** Seeds carried (continuous) and dropped. */
	Seeds
};

/** How the particles of a behaviour effect move. */
UENUM(BlueprintType)
enum class EEvoCueMotion : uint8
{
	/** Rise and shrink (bubbles, fever). */
	Rise,
	/** Thrown up then falling back (clods, crumbs, bark). */
	Fall,
	/** Burst outwards (birth, capture, defence). */
	Burst,
	/** Stay where they were left and fade (footsteps, wake). */
	Stay,
	/** Circle the animal (parasites, sentinel alert, seeds carried). */
	Orbit
};

/** A small particle effect tied to a behaviour of the animal. Rendering only. */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoBehaviourEffect
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect")
	EEvoBehaviourCue Cue = EEvoBehaviourCue::Footsteps;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect")
	TObjectPtr<UStaticMesh> Mesh;

	/** Must read per-instance custom data 0..2 for its colour (M_Speck does). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect")
	TObjectPtr<UMaterialInterface> Material;

	/** Size of the mesh in its own units. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect")
	float MeshSize = 100.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect")
	EEvoCueMotion Motion = EEvoCueMotion::Rise;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect")
	FLinearColor Color = FLinearColor::White;

	/** Continuous cues: particles per second. Events (birth, hunt, capture...): particles at once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect", meta = (ClampMin = "0"))
	float Amount = 6.f;

	/** Seconds a particle lives. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect", meta = (ClampMin = "0.05"))
	float Lifetime = 0.8f;

	/** Particle size relative to the body radius of the animal. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect")
	float Size = 0.2f;

	/** Speed in body radii per second. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect")
	float Speed = 1.f;

	/** Where particles start, in body radii (forward, side, up) from the body centre on the ground. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect")
	FVector Offset = FVector::ZeroVector;

	/** Random spread around the offset, in body radii. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect")
	float Spread = 0.4f;
};

/** Meshes the skeleton draws (each one instanced mesh per visual set). Pieces fill the box of MeshExtent half size. */
UENUM(BlueprintType)
enum class EEvoSkeletonPiece : uint8
{
	/** Beads of the spine (tail, trunk, neck), haunches and, far away, legs. */
	Segment,
	/** Leg bones, from the joint at -X to the next at +X (radius MeshExtent at the joint, tapering in the mesh). */
	Limb,
	Head,
	/** Feet: toes along +X, sole at -Z. */
	Foot,
	Count UMETA(Hidden)
};

/**
 * Gait authored outside the code (Blender gait rig, Tools/Art/Blender/creature_export.py, imported by DA_CreatureArt):
 * curves over one step cycle (X from 0 to 1). A curve without keys keeps the built-in motion. FootForward and FootLift
 * follow one foot through its own cycle (the other feet are offset by the gait: trot, tripod, wave, bipeds side by side);
 * the others follow the body. While FootLift is zero the foot must slide back by one stride over StanceRatio of the
 * cycle (FootForward from +0.5 to -0.5), or planted feet slip: the import sets StanceRatio from the curves.
 */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoGaitCurves
{
	GENERATED_BODY()

	/** Where the curves come from (set by the import; information only). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gait")
	FString Source;

	/** Foot position along the body, in strides (+0.5 in front of the hip, -0.5 behind). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gait")
	FRuntimeFloatCurve FootForward;

	/** Foot height above the ground, in leg lengths. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gait")
	FRuntimeFloatCurve FootLift;

	/** Trunk rise over the cycle, in leg lengths. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gait")
	FRuntimeFloatCurve BodyBob;

	/** Trunk roll in degrees (positive: back to the right). Bipeds roll more when their tail balances them badly. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gait")
	FRuntimeFloatCurve BodyRoll;

	/** Head nod in degrees (positive: up). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gait")
	FRuntimeFloatCurve HeadPitch;

	/** Tail swing in units of TailSwing (positive: to the right). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gait")
	FRuntimeFloatCurve TailYaw;
};

/**
 * How a body is drawn while it changes habitat layer (Creatures/EvoLayerMoves.h): up a trunk and over into the
 * crown, from crown to crown, into a burrow, into the air, to the sea floor, into the sea. The simulation decides the move
 * and its progress; these only shape the path. Lengths in body lengths (or heights), shares of the move's progress.
 */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoLayerMoveLook
{
	GENERATED_BODY()

	/** Rearing up at the foot of a trunk: how far from the bark it starts, beyond the reach of the chest and neck. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Climb", meta = (ClampMin = "0"))
	float RearUpMargin = 0.1f;

	/** Radius of the turn over the top of the trunk into the crown (at least a little more than the trunk). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Climb", meta = (ClampMin = "0.05"))
	float OverTopRadius = 0.35f;

	/** How far around the bark the feet close in (share of the trunk's radius). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Climb", meta = (ClampMin = "0.1", ClampMax = "1"))
	float BarkGrip = 0.85f;

	/** Height of the leap between two crowns (share of the gap) and the part of the move spent in the air. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Branch", meta = (ClampMin = "0"))
	float LeapArc = 0.18f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Branch")
	FVector2D LeapWindow = FVector2D(0.2f, 0.8f);

	/** Into a burrow: nose down by this angle, the body sinking this many body heights at the middle of the move. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dig")
	float DigPitchDegrees = 34.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dig", meta = (ClampMin = "0"))
	float DigDepth = 1.2f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dig", meta = (ClampMin = "0"))
	float DigReach = 0.4f;

	/** Into the air in a rising turn of this radius, wings open over this first part of the move, slope bounded. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flight", meta = (ClampMin = "0"))
	float FlightTurn = 1.2f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flight", meta = (ClampMin = "0.01", ClampMax = "1"))
	float WingsOpen = 0.25f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flight")
	float FlightPitchDegrees = 29.f;

	/** To the sea floor in a descending turn of this radius; the slope is bounded and levels off before the bottom. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dive", meta = (ClampMin = "0"))
	float DiveTurn = 0.6f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dive")
	float DivePitchDegrees = 52.f;
	/** Body heights kept off the floor while still swimming (the float sink would bury it), last part spent settling. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dive", meta = (ClampMin = "0"))
	float DiveClearance = 2.2f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dive", meta = (ClampMin = "0.01", ClampMax = "1"))
	float DiveSettle = 0.2f;

	/** Bank into the turns of flight and dive. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flight")
	float BankDegrees = 20.f;

	/** Into the sea: the part of the move where the body goes from wading on the bottom to floating. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shore")
	FVector2D WadeWindow = FVector2D(0.35f, 0.75f);
};

/**
 * How a body passes from one thing to the next, and what it keeps of its own motion: in a pose nothing starts or stops at once. The springs are
 * the engine's (FMath::CriticallyDampedSmoothing, FMath::SpringDamper); the renderer keeps their state for every animal (EvoMotion).
 * Times in seconds, 0: at once. Rendering only; evo.EasedPoses 0 shows the animals without any of it.
 */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoMotionLook
{
	GENERATED_BODY()

	// --- From one thing to the next ---
	/** Setting off and stopping. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passing", meta = (ClampMin = "0"))
	float WalkSeconds = 0.2f;

	/** The neck going down to eat and back up. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passing", meta = (ClampMin = "0"))
	float EatSeconds = 0.35f;

	/** The head going up at an alarm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passing", meta = (ClampMin = "0"))
	float AlertSeconds = 0.12f;

	/** Starting to float and standing up again, away from the paths between layers (they have their own). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passing", meta = (ClampMin = "0"))
	float SwimSeconds = 0.3f;

	/** Free limbs reaching, holding, letting go, pushing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passing", meta = (ClampMin = "0"))
	float LimbSeconds = 0.1f;

	/** A foot in the air when the animal stops is put down in this time. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passing", meta = (ClampMin = "0.05"))
	float SettleSeconds = 0.25f;

	// --- Weight ---
	/** The body sets off, rounds a corner and stops with this much inertia: it is drawn that long behind the place the simulation gives it (seconds of its own time). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weight", meta = (ClampMin = "0"))
	float MoveSeconds = 0.2f;

	/** The same for its heading: how long it takes to face another way. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weight", meta = (ClampMin = "0"))
	float TurnSeconds = 0.2f;

	/** Over uneven ground, the trunk rides on its legs and the tail on the relief instead of following every edge: how long they take to rise or fall. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weight", meta = (ClampMin = "0"))
	float ReliefSeconds = 0.15f;

	/** Edges of the ground are rounded this far around them, in girths, for the trunk, the tail and a crawling belly. The feet stand on the real ground. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weight", meta = (ClampMin = "0"))
	float ReliefReach = 0.35f;

	/** Degrees the nose rises while the animal sets off, and dips while it stops. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weight")
	float StartPitch = 4.f;

	/** Degrees the back leans into a turn of one radian per step cycle. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weight")
	float TurnLean = 5.f;

	/** Fastest the body turns, in radians per second (0: as fast as the turn is long): a half-turn is not done in the time of a step aside. It gets there, and slows down again, without a jerk. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weight", meta = (ClampMin = "0"))
	float MaxTurnRate = 5.f;

	/** The head turns before the body: share of the turn still to come it already looks along, and how fast it gets there. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weight", meta = (ClampMin = "0", ClampMax = "1"))
	float HeadLead = 0.5f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weight", meta = (ClampMin = "0"))
	float HeadSeconds = 0.15f;

	/** The tail turns after the body: share of a turn it leaves behind, how many times a second it would swing on its own, how soon that dies out (1: no swing back). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weight", meta = (ClampMin = "0", ClampMax = "1"))
	float TailDrag = 0.8f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weight", meta = (ClampMin = "0"))
	float TailRate = 1.2f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weight", meta = (ClampMin = "0", ClampMax = "2"))
	float TailDamping = 0.4f;

	/** Most the head and the tail bend this way (radians). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weight", meta = (ClampMin = "0", ClampMax = "1.5"))
	float MaxBend = 0.8f;
};

/**
 * The gestures every body has, in numbers: what the neck, the tail and the free limbs do while the animal looks around, eats,
 * watches, takes, holds, climbs or flies. Angles in radians, rates in radians per second of real time. Hands and wings: points
 * in limb lengths from the shoulder, X ahead, Y away from the body, Z up (the other hand mirrors them). Gestures of your own:
 * FEvoSkeletonLook::AddedGestures.
 */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoGestureLook
{
	GENERATED_BODY()

	// --- Neck and head ---
	/** Looking around while it stands: how far the neck turns each way, and how fast. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Neck and head")
	float LookAround = 0.3f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Neck and head")
	float LookAroundRate = 0.6f;

	/** Neck above the line of the trunk when nothing happens, and what a long neck adds to it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Neck and head")
	float NeckRaise = 0.62f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Neck and head")
	float LongNeckRaise = 0.25f;

	/** Tilt of the head when nothing happens (negative: nose down). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Neck and head")
	float HeadTilt = -0.15f;

	/** Alarmed: how much higher the neck and the nose go. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Neck and head")
	float AlertRaise = 0.35f;

	/** Eating from the ground: how far down the neck stays (0 raised, 1 at the ground), how much it nibbles around it, and how fast. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Neck and head", meta = (ClampMin = "0", ClampMax = "1"))
	float GrazeDepth = 0.75f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Neck and head", meta = (ClampMin = "0", ClampMax = "1"))
	float GrazeNibble = 0.25f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Neck and head", meta = (ClampMin = "0"))
	float GrazeRate = 6.5f;
	/** Nose turned down while the neck is at the ground. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Neck and head")
	float GrazeHeadDip = 0.75f;

	/** Front of a crawling body held off the ground, in girths: always, and more when alarmed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Neck and head", meta = (ClampMin = "0"))
	float CrawlRaise = 0.35f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Neck and head", meta = (ClampMin = "0"))
	float CrawlAlertRaise = 0.3f;

	// --- Tail ---
	/** Slope of the tail at its root (X) and how much it comes back up towards its tip (Y); then the same for a biped, which holds it out as a counterweight. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tail")
	FVector2D TailSlope = FVector2D(-0.45f, 0.6f);
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tail")
	FVector2D BipedTailSlope = FVector2D(-0.12f, 0.1f);
	/** Swings per second of a tail while the animal stands (walking, it swings with the steps). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tail", meta = (ClampMin = "0"))
	float TailIdleRate = 0.127f;

	// --- Hands ---
	/** A hand at rest hangs this way. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hands")
	FVector HandRest = FVector(0.45f, 0.35f, -0.75f);
	/** Where a hand goes: to a stock on the ground, to one at the tips of the branches, with a load against the chest, pushing in a wrestle. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hands")
	FVector GraspLow = FVector(0.75f, 0.1f, -0.6f);
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hands")
	FVector GraspHigh = FVector(0.6f, 0.15f, 0.7f);
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hands")
	FVector HoldAt = FVector(0.5f, 0.12f, -0.05f);
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hands")
	FVector PushAt = FVector(0.95f, 0.35f, 0.15f);
	/** Eating by hand: where it picks (then it rises to the mouth, one hand after the other), and how fast. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hands")
	FVector PickAt = FVector(0.6f, 0.25f, -0.6f);
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hands", meta = (ClampMin = "0"))
	float FeedRate = 2.4f;
	/** How far the second hand goes with the first: reaching (X), holding (Y). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hands")
	FVector2D HelpingHand = FVector2D(0.5f, 0.6f);
	/** Hand over hand up a trunk: from the nearest hold (X), how much further the next one is (Y). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hands")
	FVector2D ClimbReach = FVector2D(0.35f, 0.5f);

	// --- Wings and fins ---
	/** A wing folded along the flank, open in the air, and how far it beats up and down in powered flight (rate: WingBeatRate). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wings and fins")
	FVector WingFolded = FVector(-0.9f, 0.35f, -0.25f);
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wings and fins")
	FVector WingOpen = FVector(-0.15f, 1.f, 0.f);
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wings and fins")
	float WingBeat = 0.55f;
	/** Webbed limbs rowing: how far back and forth, and how fast. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wings and fins")
	float RowStroke = 0.6f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wings and fins", meta = (ClampMin = "0"))
	float RowRate = 3.2f;
};

/** What the animal is doing while an added gesture plays. */
UENUM(BlueprintType)
enum class EEvoGestureCue : uint8
{
	/** Standing with nothing to do. */
	Idle,
	Walk,
	Eat,
	/** Head up after an attack on the group. */
	Alert,
	Swim,
	Glide,
	/** Arms locked with a rival. */
	Wrestle,
	Always
};

/**
 * A gesture made of curves, added to the posture while the animal does something: a shake of the head, a tail that chases flies,
 * a stretch. Nothing to compile: add one to a visual set, choose when it plays, draw the curves it needs. Curves run from 0 to 1
 * over the gesture; one without keys moves nothing; start and end them at 0 when the gesture is not a loop. Near the camera only.
 */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoGesture
{
	GENERATED_BODY()

	/** For whoever reads the list. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gesture")
	FName Name;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gesture")
	bool bEnabled = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gesture")
	EEvoGestureCue Cue = EEvoGestureCue::Idle;

	/** How long it lasts, in seconds, and how long from the start of one to the start of the next (shorter than it lasts: in a loop). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gesture", meta = (ClampMin = "0.05"))
	float Seconds = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gesture", meta = (ClampMin = "0"))
	float Every = 0.f;

	/** How much of it is played (1: as drawn). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gesture")
	float Weight = 1.f;

	/** Neck and head, in degrees: up, and to the right. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Curves")
	FRuntimeFloatCurve NeckPitch;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Curves")
	FRuntimeFloatCurve NeckYaw;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Curves")
	FRuntimeFloatCurve HeadPitch;

	/** Trunk: nose up and back leaning to the right, in degrees; raised, in leg lengths (the feet stay where they are). Bodies on legs only. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Curves")
	FRuntimeFloatCurve TrunkPitch;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Curves")
	FRuntimeFloatCurve TrunkRoll;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Curves")
	FRuntimeFloatCurve TrunkLift;

	/** Tail, in degrees at its tip: up (bodies on legs), and to the right. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Curves")
	FRuntimeFloatCurve TailPitch;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Curves")
	FRuntimeFloatCurve TailYaw;
};

/**
 * Body assembled from the phenotype's body plan (FEvoBodyPlan) instead of fixed parts: a continuous spine of
 * overlapping beads (tail, trunk, neck), a head, legs of two segments whose feet are set on the rendered ground
 * (two-bone IK), procedural gaits (diagonal pairs, tripods, waves of legs), whole-body undulation of long bodies,
 * a biped's trunk tilted by its balance. Parts whose Parent is a bone name (Body, Head, Tail) ride on that bone;
 * parts named in ReplacedParts are not drawn (the skeleton draws them). Lengths in girths of the body plan.
 */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoSkeletonLook
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skeleton")
	bool bEnabled = false;

	/** Segment piece: mesh of every bead of the spine (MeshExtent half size), stretched along its bone; also the fallback
	 *  of the other pieces. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skeleton")
	TObjectPtr<UStaticMesh> BeadMesh;

	/** Limb piece: leg bones (empty: BeadMesh). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skeleton")
	TObjectPtr<UStaticMesh> LimbMesh;

	/** Head piece (empty: BeadMesh). Parts hung on Head are placed in its box. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skeleton")
	TObjectPtr<UStaticMesh> HeadMesh;

	/** Foot piece (empty: BeadMesh, a flattened bead). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skeleton")
	TObjectPtr<UStaticMesh> FootMesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skeleton")
	TObjectPtr<UMaterialInterface> Material;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skeleton")
	float MeshExtent = 50.f;

	/** Parts the skeleton replaces (not drawn when it is enabled). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skeleton")
	TArray<FName> ReplacedParts = { TEXT("Body"), TEXT("Head"), TEXT("Neck"), TEXT("Tail"), TEXT("Leg") };

	// --- Proportions ---
	/** World size of one girth, in body radii of the creature (its size gene scale). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Proportions", meta = (ClampMin = "0.1"))
	float GirthScale = 1.4f;

	/** Drawn leg length relative to the body plan (the body plan keeps its numbers). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Proportions", meta = (ClampMin = "0.1"))
	float LegScale = 0.8f;

	/** Half size of the head, in girths. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Proportions")
	FVector HeadSize = FVector(0.42f, 0.42f, 0.38f);

	/** Genes scaling the trunk radius (Y, Z) and length (X): fur, broad chest... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Proportions")
	TArray<FEvoGeneScaleDriver> TrunkScale;

	/** Genes scaling the head (long head of browsers...). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Proportions")
	TArray<FEvoGeneScaleDriver> HeadScale;

	/** Leg radius in girths, before the load per leg (heavy bodies on few legs: thicker legs). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Proportions", meta = (ClampMin = "0.01"))
	float LegThickness = 0.11f;

	/** Neck radius at its base and at the head, tail radius at its root, in trunk radii. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Proportions")
	FVector2D NeckRadius = FVector2D(0.62f, 0.42f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Proportions")
	float TailRadius = 0.55f;

	/** Height of the trunk section over its width (deep chest above 1); legless bodies are flattened by LeglessDepth. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Proportions", meta = (ClampMin = "0.3"))
	float TrunkDepth = 1.1f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Proportions", meta = (ClampMin = "0.3"))
	float LeglessDepth = 0.8f;

	/** Chest swell in front of the middle of the trunk and belly sag (in trunk radii). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Proportions")
	float ChestSwell = 0.14f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Proportions")
	float BellySag = 0.12f;

	/** Thigh and shin radius at the joint, in leg radii (the Limb mesh tapers towards the next joint). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Proportions", meta = (ClampMin = "0.1"))
	float ThighScale = 1.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Proportions", meta = (ClampMin = "0.1"))
	float ShinScale = 1.f;

	/** Haunch and shoulder masses joining the legs to the trunk, in thigh radii (0: none). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Proportions", meta = (ClampMin = "0"))
	float Haunches = 1.2f;

	/** Half size of a foot in leg radii (length, width, height). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Proportions")
	FVector FootSize = FVector(1.7f, 1.35f, 1.2f);

	/** Distance between beads along the spine, in girths (far from the camera: FarBeadSpacing). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Detail", meta = (ClampMin = "0.05"))
	float BeadSpacing = 0.07f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Detail", meta = (ClampMin = "0.05"))
	float FarBeadSpacing = 0.45f;

	/** Within this many cell spacings of the camera: feet on the relief, slopes, beads close together. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Detail", meta = (ClampMin = "0"))
	float DetailDistance = 2.5f;

	// --- Gaits ---
	/** Share of a step cycle a foot stays on the ground. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gait", meta = (ClampMin = "0.2", ClampMax = "0.9"))
	float StanceRatio = 0.6f;

	/** Stride length per cycle, in leg lengths. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gait", meta = (ClampMin = "0.1"))
	float StrideScale = 0.9f;

	/** Foot lift during a step, in leg lengths. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gait", meta = (ClampMin = "0"))
	float StepHeight = 0.22f;

	/** Feet set apart from the hips, in leg lengths (plus a little more per pair beyond two). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gait", meta = (ClampMin = "0"))
	float LegSplay = 0.1f;

	/** Lateral wave of the spine (girths) at full undulation, and its wavelength (girths). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gait", meta = (ClampMin = "0"))
	float UndulationAmplitude = 0.45f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gait", meta = (ClampMin = "0.5"))
	float UndulationWavelength = 2.6f;

	/** Trunk pitch of a balanced biped (degrees up); an unbalanced one leans forward and sways. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gait")
	float BipedPitch = 26.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gait")
	float BipedSway = 14.f;

	/** Tail swing while walking (radians at the tip). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gait")
	float TailSwing = 0.35f;

	/** Toes dipping while a foot swings forward (radians). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gait")
	float FootRoll = 0.45f;

	/** Wing beats of the limbs of the body graph in powered flight (radians per second of real time). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gait", meta = (ClampMin = "0"))
	float WingBeatRate = 11.f;

	/** Head kept level while the trunk pitches on a slope or bobs (0: rigid neck, 1: fully stabilised). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gait", meta = (ClampMin = "0", ClampMax = "1"))
	float HeadStabilisation = 0.7f;

	/** Curves replacing parts of the built-in gait (Blender gait rig). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gait")
	FEvoGaitCurves Gait;

	/** Paths of the moves between habitat layers (climb, leap, burrow, flight, dive, shore). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gait")
	FEvoLayerMoveLook LayerMoves;

	/** How the body passes from one thing to the next (setting off, eating, watching), and what it keeps of its motion (head, tail, lean). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Motion")
	FEvoMotionLook Motion;

	// --- Gestures ---
	/** What the neck, the tail and the free limbs do while the animal looks around, eats, watches, takes, holds, climbs or flies. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gestures")
	FEvoGestureLook Gestures;

	/** Gestures made of curves, added to the ones above. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gestures", meta = (TitleProperty = "Name"))
	TArray<FEvoGesture> AddedGestures;

	// --- Shades (times the lineage colour) ---
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Color")
	float TrunkShade = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Color")
	float HeadShade = 1.06f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Color")
	float LegShade = 0.74f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Color")
	float TailShade = 0.9f;
};

/**
 * What the regulation of heat shows on the body, from the thermal response the simulation computes (FEvoThermalResponse:
 * regulation r, cold and heat felt). Above the founders' regulation (Neutral) a coat thickens and pales; below it, bare dark skin
 * that warms in the sun. A regulating body fluffs up in the cold (girth x cold x r) and flushes its extremities in the heat
 * (limbs, feet and head blend into FlushColor x heat x r). The founders at rest look as before. Rendering only.
 */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoRegulationLook
{
	GENERATED_BODY()

	/** Regulation with no signature (the founders'). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Regulation", meta = (ClampMin = "0", ClampMax = "1"))
	float Neutral = 0.5f;

	/** Coat of a full endotherm: colour blended in, and the girth its insulation adds to the trunk. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Regulation")
	FLinearColor CoatColor = FLinearColor(0.86f, 0.8f, 0.7f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Regulation", meta = (ClampMin = "0", ClampMax = "1"))
	float CoatBlend = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Regulation", meta = (ClampMin = "0", ClampMax = "0.5"))
	float CoatGirth = 0.07f;

	/** Bare skin of a full ectotherm: dark, it takes the warmth of the sun; no insulation (the trunk slims). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Regulation")
	FLinearColor BareColor = FLinearColor(0.2f, 0.17f, 0.13f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Regulation", meta = (ClampMin = "0", ClampMax = "1"))
	float BareBlend = 0.4f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Regulation", meta = (ClampMin = "-0.5", ClampMax = "0"))
	float BareGirth = -0.04f;

	/** Girth added by full cold to a full regulator (the coat raised). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Regulation", meta = (ClampMin = "0", ClampMax = "0.5"))
	float FluffGirth = 0.1f;

	/** Zones that shed heat (limbs, feet, head): colour blended in at full heat by a full regulator. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Regulation")
	FLinearColor FlushColor = FLinearColor(0.95f, 0.36f, 0.3f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Regulation", meta = (ClampMin = "0", ClampMax = "1"))
	float FlushBlend = 0.6f;

	/** The colours of the body and of its extremities, and the girth of the trunk, for a regulation and the cold and heat felt (0..1). */
	void Apply(const FLinearColor& Base, float Regulation, float Cold, float Heat, FLinearColor& OutBody, FLinearColor& OutExtremities, float& OutGirth) const;
};

/**
 * Appearance of an archetype (herbivore, carnivore...). The placeholder look is built from
 * primitive meshes; replace meshes, materials and proportions here, or plug a Blueprint actor
 * (CloseUpActorClass) for close-up creatures with real skeletal meshes and animations.
 */
UCLASS(BlueprintType)
class EVOLUTION_API UEvoCreatureVisualSet : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif

	/** Body radius of an average adult, relative to the cell spacing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Proportions")
	float BodyRadius = 0.068f;

	/** Gene scaling the whole creature. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Proportions", meta = (GetOptions = "/Script/evolution.EvoGeneOptions.GetGenes"))
	FName SizeGene = TEXT("Size");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Proportions")
	FVector2D SizeScaleRange = FVector2D(0.75f, 1.45f);

	/** Gene giving the leg length (relative to the body radius). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Proportions", meta = (GetOptions = "/Script/evolution.EvoGeneOptions.GetGenes"))
	FName LegLengthGene = TEXT("Speed");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Proportions")
	FVector2D LegLengthRange = FVector2D(0.55f, 1.35f);

	/** Hip height of a legless body (it lies on its belly), in body radii. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Proportions")
	float CrawlHeight = 0.42f;

	/** Newborns start at this fraction of their adult size. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Proportions")
	float NewbornScale = 0.45f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Parts", meta = (TitleProperty = "Name"))
	TArray<FEvoCreaturePart> Parts;

	/** Body assembled from the body plan (spine, legs, gaits); the parts above then dress it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skeleton")
	FEvoSkeletonLook Skeleton;

	// --- Colours ---
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Colors", meta = (GetOptions = "/Script/evolution.EvoGeneOptions.GetGenes"))
	FName SaturationGene = TEXT("Metabolism");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Colors")
	FVector2D SaturationRange = FVector2D(0.42f, 0.72f);

	/** Brightness from the size gene (bigger = slightly darker). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Colors")
	FVector2D ValueRange = FVector2D(0.6f, 0.88f);

	/** Gene blending in FurColor (thick pale fur in the cold). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Colors", meta = (GetOptions = "/Script/evolution.EvoGeneOptions.GetGenes"))
	FName FurGene = TEXT("ColdTolerance");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Colors")
	FLinearColor FurColor = FLinearColor(0.92f, 0.94f, 0.97f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Colors")
	float FurBlend = 0.6f;

	/** Signature of the regulation of heat: coat or bare skin, raised in the cold, flushed in the heat. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Colors")
	FEvoRegulationLook Regulation;

	// --- Animation ---
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation")
	float LegSwingDegrees = 32.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation")
	float StridesPerCell = 3.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation")
	float GrazeDipDegrees = 28.f;

	/** Gene setting the breathing rate (a fast metabolism breathes faster). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation", meta = (GetOptions = "/Script/evolution.EvoGeneOptions.GetGenes"))
	FName BreathRateGene = TEXT("Metabolism");

	/** Gene setting the breathing depth (a broad chest heaves more). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation", meta = (GetOptions = "/Script/evolution.EvoGeneOptions.GetGenes"))
	FName BreathDepthGene = TEXT("LungCapacity");

	// --- Close-up actors ---
	/**
	 * Optional Blueprint actor used instead of the instanced parts for creatures near the camera
	 * (skeletal mesh, animation Blueprint...). Receives genes and pose through AEvoCreatureActor events.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Close-up")
	TSoftClassPtr<AEvoCreatureActor> CloseUpActorClass;

	/** Camera distance (world units) under which a creature uses the close-up actor. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Close-up")
	float CloseUpDistance = 1800.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Close-up", meta = (ClampMin = "0", ClampMax = "200"))
	int32 MaxCloseUpActors = 24;

	// --- Behaviours ---
	/** Particles showing what the animals do: gestures of each habitat, bites, births, hunts, watches, sickness... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Behaviours")
	TArray<FEvoBehaviourEffect> BehaviourEffects;

	/** Only animals closer to the camera than this (world units) emit behaviour particles. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Behaviours")
	float BehaviourDistance = 3500.f;

	/** Most behaviour particles alive at once for this look (per effect). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Behaviours", meta = (ClampMin = "0", ClampMax = "4000"))
	int32 MaxBehaviourParticles = 400;

	/** Crumbs of prey eaten by hunters. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Behaviours")
	FLinearColor MeatColor = FLinearColor(0.55f, 0.16f, 0.12f);

	/** Seconds a sentinel keeps its head up after watching over an attack. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Behaviours")
	float AlertSeconds = 2.5f;

	/** How far a swimmer sinks into the water (fraction of its leg length plus body radius). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Behaviours", meta = (ClampMin = "0", ClampMax = "1"))
	float SwimSink = 0.55f;

	/** Ring around the followed creature at night: how far it still perceives (thin ring mesh, material with Color and Opacity parameters). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Behaviours|Perception")
	TObjectPtr<UStaticMesh> PerceptionRingMesh;

	/** Radius of the ring mesh in its own units. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Behaviours|Perception")
	float PerceptionRingMeshRadius = 100.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Behaviours|Perception")
	TObjectPtr<UMaterialInterface> PerceptionRingMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Behaviours|Perception")
	FLinearColor PerceptionRingColor = FLinearColor(0.35f, 0.6f, 1.f);

	/** Markers along the last migration of each species (the path a group really took). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Behaviours|Migrations")
	TObjectPtr<UStaticMesh> RouteMarkerMesh;

	/** Must read per-instance custom data 0..2 for its colour (M_Speck does). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Behaviours|Migrations")
	TObjectPtr<UMaterialInterface> RouteMarkerMaterial;

	/** Size of a marker relative to the cell spacing (mesh 100 units). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Behaviours|Migrations")
	float RouteMarkerSize = 0.035f;

	/** Simulated seconds a migration stays drawn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Behaviours|Migrations")
	float RouteSeconds = 150.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Behaviours|Migrations")
	FLinearColor RouteColor = FLinearColor(0.95f, 0.78f, 0.3f);

	int32 FindPart(FName PartName) const;
};
