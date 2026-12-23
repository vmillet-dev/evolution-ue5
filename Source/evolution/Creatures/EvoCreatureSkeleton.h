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

/**
 * Contacts of one animal kept from frame to frame (phase 7C): the sole of a planted foot stays where it touched the support, in planet
 * coordinates, until it lifts (the ankle turns over it as the body tilts); the swing starts from where the foot really was. Kept by the renderer per creature Id, reset
 * on a jump, a reload, a change of detail or of the number of legs. Without it (probes, far bodies) feet follow the cycle.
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
	};
	FFoot Feet[16];
	/** Legs drawn when the anchors were set: another count resets them. */
	int32 Legs = -1;
	/** Quick steps taken because an anchor went out of reach (turns too tight, jumps). */
	int32 Releases = 0;
	/** Cycle of the previous frame (quick steps progress with it). */
	float LastCycle = 0.f;
	bool bHasCycle = false;
	/** Feet are only written once Legs is set: anchors never used (far bodies) cost nothing to reset every frame. */
	void Reset() { if (Legs < 0) { return; } for (FFoot& F : Feet) { F = FFoot(); } Legs = -1; }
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
	/** Powered flight (0..1): wings of the body graph beat instead of holding still (phase 7D). */
	float FlyAmount = 0.f;
	/** Legs stretched fore and aft in a leap between crowns (0..1). */
	float LeapAmount = 0.f;
	/** Half width the feet may spread on a narrow support (a trunk); 0: free. */
	float Grip = 0.f;
	/**
	 * Free limbs at work (phase 7D-2), 0..1: the hand reaches out to a stock (ReachHigh +1 up to the tips of the branches, -1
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
	/** A skin on bones is drawn along the spine (EvoSkin): no beads there, the spine is given in the pose. */
	bool bSkin = false;
};

/**
 * Where one limb stands this frame (phase 7C), in the local frame of the body: the landmarks later parts attach to (claws,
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
};

/** A point of the spine, from the tip of the tail to the head. */
struct FEvoSpinePoint
{
	FVector Position;
	float Radius;
	/** Section height over width. */
	float Depth;
	float Shade;
};

struct FEvoSkeletonPose
{
	TArray<FEvoSkeletonBead, TInlineAllocator<64>> Beads;
	TArray<FEvoLimbMark, TInlineAllocator<16>> Marks;
	/** The spine itself, only when a skin is to be drawn on it (FEvoSkeletonInput::bSkin): its beads are then left out. */
	TArray<FEvoSpinePoint, TInlineAllocator<48>> Spine;
	FEvoSkeletonFrame Trunk;
	FEvoSkeletonFrame Head;
	FEvoSkeletonFrame Tail;
	/** Where the holding hand closes (phase 7D-2): a young carried is drawn there. Only when bHeld. */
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
