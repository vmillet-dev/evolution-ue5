// Evolution — moves between habitat layers as they are drawn (phase 7C): up a trunk and into the crown, from branch to
// branch, into a burrow, into the air, under water, into the sea. Rendering only: the simulation decides the move and its
// progress, this only says where the body is along the way, which way it faces and what its feet rest on.

#pragma once

#include "CoreMinimal.h"
#include "Creatures/EvoCreatureVisualSet.h"

/** Kind of a move that changes the habitat layer (or leaps between crowns). */
enum class EEvoLayerMove : uint8
{
	None,
	/** Ground (or understory) to canopy: to the trunk, up the bark, over into the crown. Reversed: head first down. */
	Climb,
	/** Canopy to the canopy of a neighbour: along a branch, a leap, along the next branch. */
	Branch,
	/** Into a burrow, nose down. Reversed: out of it. */
	Dig,
	/** Into the air in a rising turn, wings opening. Reversed: landing. */
	Flight,
	/** From the water surface to the sea floor in a descending turn. Reversed: back to the surface. */
	Dive,
	/** From land into the water: wading on the bottom, then floating. Reversed: out of the water. */
	Shore,
};

/**
 * What the feet of a moving body rest on: the ground at the foot of a tree and the trunk itself. The height under a point of
 * the body is found by casting along the body's -Z (on the bark, the body's -Z points into the trunk).
 */
struct FEvoLayerSupport
{
	bool bPlane = false;
	FVector PlanePoint = FVector::ZeroVector;
	FVector PlaneNormal = FVector::UpVector;
	bool bTrunk = false;
	FVector TrunkBase = FVector::ZeroVector;
	FVector TrunkDir = FVector::UpVector;
	float TrunkRadius = 0.f;
	float TrunkLength = 0.f;

	bool IsSet() const { return bPlane || bTrunk; }
	/** Local Z of the first support met going down the body's -Z from (Local.X, Local.Y, Ceiling); Miss if none. */
	EVOLUTION_API float HeightAt(const FTransform& BodyToWorld, const FVector& Local, float Ceiling, float Miss) const;
	/** Signed distance of a world point outside the supports (negative inside the ground or the trunk). */
	EVOLUTION_API float Clearance(const FVector& World) const;
	/** A world point moved out of the supports until it clears them by Radius (along the ground's normal, away from the
	 *  trunk's axis). */
	EVOLUTION_API FVector PushOut(const FVector& World, float Radius) const;
};

struct FEvoLayerMoveInput
{
	EEvoLayerMove Kind = EEvoLayerMove::None;
	/** Down the trunk, out of the burrow, landing, surfacing, out of the water: the path is run backwards. */
	bool bReverse = false;
	/** Progress of the move (0..1), as the simulation advances it. */
	float Progress = 0.f;
	/** Where the body stands in the departure layer and in the arrival layer. */
	FVector Start = FVector::ZeroVector;
	FVector End = FVector::ZeroVector;
	/** Heading when the move began (tangent to the ground). */
	FVector Heading = FVector::ForwardVector;
	/** A flat world with Z up (the podium) instead of a planet centred on the origin. */
	bool bFlat = false;
	/** Size of the body (world units): turns and leaps scale with it. */
	float BodyLength = 1.f;
	float BodyHeight = 0.5f;
	/** From the hips to the front of the chest and the lifted neck: how far from the bark the body starts to rear up. */
	float FrontReach = 0.f;
	/** The tree of a climb: foot of the trunk on the ground, top of the trunk, radius of the bark. */
	FVector TreeBase = FVector::ZeroVector;
	FVector TreeTop = FVector::ZeroVector;
	float TrunkRadius = 0.f;
	/** Shape of the paths (the visual set's skeleton look). */
	FEvoLayerMoveLook Look;

	FVector UpAt(const FVector& P) const { return bFlat ? FVector::UpVector : P.GetSafeNormal(); }
};

struct FEvoLayerMovePose
{
	FVector Origin = FVector::ZeroVector;
	FVector Forward = FVector::ForwardVector;
	FVector Up = FVector::UpVector;
	/** Feet stepping (0 in the air), floating, wings spread, legs stretched in a leap. */
	float Walk = 1.f;
	float Swim = 0.f;
	float Glide = 0.f;
	float Leap = 0.f;
	/** Half width the feet may spread on a trunk (0: free). */
	float Grip = 0.f;
	/** Feet on the relief under the body (the renderer's ground), on Support, or on nothing (air, water, leap, burrow). */
	bool bRelief = false;
	FEvoLayerSupport Support;
	/** Part of the path (climb: 1 ground, 2 foot of the trunk, 3 bark, 4 over the top, 5 crown). */
	int32 Stage = 0;
	EEvoLayerMove Kind = EEvoLayerMove::None;
	/** The relief under the body is the sea floor (wading, the last strokes of a dive), not the water surface. */
	bool bUnderWater = false;
};

namespace EvoLayerMoves
{
	/** The kind of a move from one layer to another (EEvoHabitatLayer values); None for a plain walk or a glide. */
	EVOLUTION_API EEvoLayerMove Classify(uint8 From, uint8 To, bool bSameCell, bool bGliding, bool& bOutReverse);
	EVOLUTION_API void Solve(const FEvoLayerMoveInput& In, FEvoLayerMovePose& Out);
	EVOLUTION_API const TCHAR* GetName(EEvoLayerMove Kind);
}
