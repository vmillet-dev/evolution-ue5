// Evolution — procedural skeleton: the body plan of a creature turned into a posed body (rendering only).

#pragma once

#include "CoreMinimal.h"
#include "Genetics/EvoGenome.h"
#include "Creatures/EvoCreatureVisualSet.h"

/** A bone frame other parts can ride on (eyes on the head, a shell on the trunk...). Half extents in world units. */
struct FEvoSkeletonFrame
{
	FVector Origin = FVector::ZeroVector;
	FQuat Rotation = FQuat::Identity;
	FVector Extent = FVector::OneVector;
};

/** One piece of the body (a bead of the spine, a leg bone, a foot, the head): the box of its mesh, posed. Local space of
 *  the creature (X forward, Y side, Z up). */
struct FEvoSkeletonBead
{
	FVector Center = FVector::ZeroVector;
	FQuat Rotation = FQuat::Identity;
	FVector Extent = FVector::OneVector;
	float Shade = 1.f;
	EEvoSkeletonPiece Piece = EEvoSkeletonPiece::Segment;
	/** Beads of the spine shade as a tube (custom data 4 of M_CreatureSkin): no rings where they overlap. */
	float Tube = 0.f;
	/** Change of radius along the bead's X axis (radius per unit length): tilts the tube normal like the body's taper. */
	float Slope = 0.f;
};

/** A value on a spring. */
struct FEvoSpring
{
	float Value = 0.f;
	float Rate = 0.f;

	void Set(float To) { Value = To; Rate = 0.f; }

	/**
	 * Critically damped, after something that moves. Behind: how far it is from it, now at the end of the frame if it was at its start. Pace: how fast that thing
	 * went during the frame, Rate: how fast this goes. Exact at any frame rate for a thing that goes on at one pace, where a spring drawn to a moving target runs ahead of it.
	 */
	template <typename T>
	static void Chase(T& Behind, T& Rate, const T& Pace, float DeltaTime, float Seconds)
	{
		T Closing = Rate - Pace;
		FMath::CriticallyDampedSmoothing(Behind, Closing, T(0.f), T(0.f), DeltaTime, Seconds);
		Rate = Closing + Pace;
	}
};

/**
 * Contacts of one animal kept from frame to frame: the sole of a planted foot stays where it touched the support, in planet
 * coordinates, until it lifts (the ankle turns over it as the body tilts); the swing starts from where the foot really was. The trunk and the tail ride over
 * the relief, and leave it no faster than they met it. Kept by the renderer per creature Id while it is near the camera. Without it (probes, far bodies) feet
 * follow the cycle and the body follows the ground as it is.
 */
struct FEvoFootAnchors
{
	struct FFoot
	{
		FVector World = FVector::ZeroVector;
		FVector Lift = FVector::ZeroVector;
		bool bPlanted = false;
		bool bValid = false;
		/** 0: none; 0..1: a quick step out of a stance gone out of reach (the foot lifts instead of sliding). */
		float Rescue = 0.f;
		/** That step only puts down a foot left in the air by a body that stopped. */
		bool bSettling = false;
		/** How far into its swing the foot left the ground (late when the animal sets off in the middle of a step), and where its sole was last frame. */
		float LiftU = 0.f;
		FVector Drawn = FVector::ZeroVector;
		bool bDrawn = false;
		/** On a support last frame, and the point of it the foot was going to (planet coordinates). */
		bool bHeld = false;
		FVector Goal = FVector::ZeroVector;
		/** The support gone, or suddenly another one: how far the foot still is from where it goes (local space), on a spring. */
		FVector3f Behind = FVector3f::ZeroVector;
		FVector3f BehindRate = FVector3f::ZeroVector;
	};
	FFoot Feet[16];
	/** Legs drawn when the anchors were set: another count resets them. */
	int32 Legs = -1;
	/** Quick steps taken because an anchor went out of reach (turns too tight, jumps). */
	int32 Releases = 0;
	/** Cycle of the previous frame (quick steps progress with it). */
	float LastCycle = 0.f;
	bool bHasCycle = false;
	/** Height of what is under a part of the body as that part rides over it, and that height itself last frame (local Z). */
	struct FRide
	{
		FEvoSpring Height;
		float Under = 0.f;
		bool bSet = false;
	};
	/** Both ends of a trunk on legs; the points of a body that lies on its belly, from the neck to the tail, as many as last frame. */
	FRide Front, Rear;
	static constexpr int32 MaxBellyPoints = 41;
	FRide Belly[MaxBellyPoints];
	int32 BellyPoints = 0;
	/** How far what is under the tail pushes each of its points (local space): on a spring, and as it is. As many points as the tail had last frame. */
	static constexpr int32 MaxTailPoints = 17;
	FVector3f TailPush[MaxTailPoints];
	FVector3f TailRate[MaxTailPoints];
	FVector3f TailUnder[MaxTailPoints];
	int32 TailPoints = 0;
	/** It was drawn from afar the frame before, on no relief: it settles on it rather than appear there. */
	bool bFromAfar = false;
	/** The body shrinks around a point of the planet: its contacts go with it. */
	void Shrink(const FVector& Around, float Ratio);
};

/** What a body keeps of its own motion (EvoMotion), added to its posture: radians. Nothing for a still, a probe or the far crowd. */
struct FEvoBodySway
{
	/** Trunk: nose up as it sets off and down as it stops, back leaning into a turn (+ to the right). */
	float Pitch = 0.f;
	float Roll = 0.f;
	/** The head turns before the body, the tail after it (yaw at their tip, + to the right). */
	float Head = 0.f;
	float Tail = 0.f;
};

/** What drives the pose this frame. */
struct FEvoSkeletonInput
{
	FEvoBodyPlan Body;
	/** World units of one body radius (the creature's size scale, growth and fade included). */
	float Scale = 1.f;
	/** Step cycles done so far (fraction = where each foot is in its step; legless bodies: undulation waves). */
	float Cycle = 0.f;
	float WalkAmount = 0.f;
	float EatAmount = 0.f;
	float AlertAmount = 0.f;
	/** Floating (0..1): feet blend from the ground to paddling as the water deepens. */
	float SwimAmount = 0.f;
	float GlideAmount = 0.f;
	/** Powered flight (0..1): wings of the body graph beat instead of holding still. */
	float FlyAmount = 0.f;
	/** Legs stretched fore and aft in a leap between crowns (0..1). */
	float LeapAmount = 0.f;
	/** Half width the feet may spread on a narrow support (a trunk); 0: free. How much of the hold is taken (0..1): hands and feet close in on it, then let go. */
	float Grip = 0.f;
	float ClimbAmount = 1.f;
	/**
	 * Free limbs at work, 0..1: the hand reaches out to a stock (ReachHigh +1 up to the tips of the branches, -1
	 * down to the ground), the digits close on it, the load is held in front of the chest (HeldSize: its radius in body radii,
	 * 0 for a young drawn by itself), or both arms push forward in a wrestle.
	 */
	float ReachAmount = 0.f;
	float ReachHigh = -1.f;
	float GraspClose = 0.f;
	float HoldAmount = 0.f;
	float HeldSize = 0.f;
	float WrestleAmount = 0.f;
	float Fade = 1.f;
	float Time = 0.f;
	float IdHash = 0.f;
	/** Breathing scale of the trunk (1 = rest). */
	float Breath = 1.f;
	float SwimSink = 0.55f;
	/** Trunk / head scales from genes (fur, chest, long head...). */
	FVector TrunkScale = FVector::OneVector;
	FVector HeadScale = FVector::OneVector;
	/** Near the camera: close beads, feet and spine set on the relief through GroundHeight. */
	bool bDetail = false;
	/** Distance between two points of the spine, in girths; 0: that of the beads, near or far. */
	float SpineStep = 0.f;
	/** Height of the rendered ground at a local point (X, Y used), in local Z. Only called when bDetail. */
	TFunction<float(const FVector&)> GroundHeight;
	/** Contacts kept from the previous frames (near the camera only), and where the body stands in the planet. */
	FEvoFootAnchors* Anchors = nullptr;
	FTransform BodyToWorld = FTransform::Identity;
	/** Optional: a local point of the given radius pushed out of the support along its real normal (the tail lying on the
	 *  ground below a body standing on a trunk). Without it the tail only rises above GroundHeight. */
	TFunction<FVector(const FVector&, float)> PushOut;
	/** Heading change per step cycle (radians, + to the right): feet land ahead on the arc of the turn. */
	float TurnPerCycle = 0.f;
	/** Seconds of animation since the last frame (0: a still, a probe, a paused game): a foot in the air when the body stops is put down in that time. */
	float DeltaTime = 0.f;
	FEvoBodySway Sway;
};

/**
 * Where one limb stands this frame, in the local frame of the body: the landmarks later parts attach to (claws,
 * digits, membranes) and the contacts the podium measures. Legs first (front to back), then the limbs that do not bear.
 */
struct FEvoLimbMark
{
	/** Drawn order: legs from the front, then stubs. */
	int32 Index = 0;
	/** +1 right, -1 left. */
	float Side = 1.f;
	bool bStub = false;
	/** On the ground carrying its share (stance), not swinging, swimming or gliding. */
	bool bPlanted = false;
	FVector Root = FVector::ZeroVector;
	FVector Joint = FVector::ZeroVector;
	/** Sole of the foot (bottom of the ankle) or tip of the stub. */
	FVector Tip = FVector::ZeroVector;
	/** Both bones (world units). */
	float Length = 0.f;
	/** Which way the foot or the hand lies. */
	FQuat Foot = FQuat::Identity;
	/** Of the fore half of the body: its joint is an elbow. */
	bool bFront = false;
};

struct FEvoSkeletonPose
{
	TArray<FEvoSkeletonBead, TInlineAllocator<64>> Beads;
	/** Beads of the spine, from the tip of the tail to the head: the pictures of the interface join them into one skin (EvoStillBody). */
	int32 SpineFirst = 0;
	int32 SpineNum = 0;
	/** Where the trunk begins and ends along the spine, from 0 (the tip of the tail) to 1 (the head). */
	float TrunkFrom = 0.f;
	float TrunkTo = 1.f;
	TArray<FEvoLimbMark, TInlineAllocator<16>> Marks;
	FEvoSkeletonFrame Trunk;
	FEvoSkeletonFrame Head;
	FEvoSkeletonFrame Tail;
	/** Where the holding hand closes: a young carried is drawn there. Only when bHeld. */
	FVector HeldPoint = FVector::ZeroVector;
	bool bHeld = false;
	/** Where the reaching hand aims this frame (the podium measures how close the tip gets). Only when bReach. */
	FVector ReachTarget = FVector::ZeroVector;
	FVector ReachTip = FVector::ZeroVector;
	bool bReach = false;
};

namespace EvoSkeleton
{
	/**
	 * Builds the posed body. Gaits: each foot spends StanceRatio of its cycle on the ground, sliding back by a
	 * stride while the body moves forward by the same distance (the renderer advances Cycle at speed / stride),
	 * so planted feet do not slip. Pairs alternate diagonally (trot, tripod), four pairs in a wave, bipeds side
	 * by side. Legless bodies send a lateral wave down the spine, one wavelength per cycle. Keyed curves of Look.Gait
	 * replace the matching parts of this motion.
	 */
	EVOLUTION_API void Build(const FEvoSkeletonLook& Look, const FEvoSkeletonInput& In, FEvoSkeletonPose& Out);

	/** World distance covered per step cycle (stride, or one undulation wavelength without legs). */
	EVOLUTION_API float CycleLength(const FEvoSkeletonLook& Look, const FEvoBodyPlan& Body, float Scale);
}
