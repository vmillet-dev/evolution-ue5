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
	float SwimAmount = 0.f;
	float GlideAmount = 0.f;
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
};

struct FEvoSkeletonPose
{
	TArray<FEvoSkeletonBead, TInlineAllocator<64>> Beads;
	FEvoSkeletonFrame Trunk;
	FEvoSkeletonFrame Head;
	FEvoSkeletonFrame Tail;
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
