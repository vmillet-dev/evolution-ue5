// Evolution — a posed body as the bones of its skin, on which the pieces made in Blender hang (Docs/Art/UNIVERS.md, section 4). No rendering here.

#pragma once

#include "CoreMinimal.h"
#include "Matrix3x4.h"

class USkeletalMesh;
struct FEvoBodyPlan;
struct FEvoSkeletonPose;

/** The still body that every piece is modelled on (Tools/Art/Blender/animaux/gabarit.blend), in its own centimetres: X ahead, Y to the right, Z up. */
namespace EvoMannequin
{
	inline constexpr int32 TailBones = 12, TrunkBones = 17, NeckBones = 7, SpineBones = TailBones + TrunkBones + NeckBones;
	/** Places for a limb on each side of the trunk, from the rear: as many as the genome has pairs. And bones of the trunk from one to the next. */
	inline constexpr int32 NumPlaces = 8, BonesPerPlace = 2;
	/** Radius of the trunk, and distance between two of its bones. */
	inline constexpr float BodyRadius = 50.f, Gap = 57.6f;
	/** Size of the head (the unit of evo_look.py) and of a palm. */
	inline constexpr float HeadUnit = 75.f, PalmUnit = 30.f;
	/** What the measures of an animal come to, whatever its size, in the space of the models it wears (FEvoBodyExtent: ahead or behind, on a side, above); and all the room it
	 *  may take there: a neck that reaches out goes a little further than its measure, and the limbs of a swimmer hang below where it stands. */
	inline constexpr float HalfLength = 350.f, HalfWidth = 210.f, Height = 315.f;
	inline FBox GetLimits() { return FBox(FVector(-1.2 * HalfLength, -1.2 * HalfWidth, -0.8 * HalfWidth), FVector(1.2 * HalfLength, 1.2 * HalfWidth, 1.2 * Height)); }
	/**
	 * Gives a piece the limits of a whole animal, in memory only. Unreal stops drawing a model once its limits leave the picture, and takes them from its shape at rest: those
	 * of a head are eleven metres ahead of the animal that wears it. An animal is seen, or not, as a whole.
	 */
	EVOLUTION_API void SetLimits(USkeletalMesh& Piece);
}

/** Where the limbs of a body stand on its trunk: worked out once, as the plan of a body never changes in its life. */
struct FEvoSkinPlan
{
	/** Of each pair, in the order of the limbs of the pose: those that bear from the front, then the others. */
	TArray<int8, TInlineAllocator<EvoMannequin::NumPlaces>> Places;
	/** Where each bone of the trunk stands along it: 0 the rump, 1 the chest. A place in use is as wide as its limb, the empty ones share the rest. */
	float Share[EvoMannequin::TrunkBones] = {};
	/** How much shorter the trunk is than that of the still body, for its thickness: a short one needs fewer locks. */
	float Squeeze = 1.f;

	explicit FEvoSkinPlan(const FEvoBodyPlan& Body);
	bool IsFree(int32 Place) const { return !Places.Contains(static_cast<int8>(Place)); }
	/** It was worked out for a body like this one. Back at an earlier moment, another animal may get the number of one that was dressed. */
	bool Suits(const FEvoBodyPlan& Body) const { return Measures == Measure(Body); }

private:
	/** All that it depends on: how long and how thick the trunk is, then where each pair leaves it, from the rump (0) to the chest (1). */
	using FMeasures = TArray<float, TInlineAllocator<2 + EvoMannequin::NumPlaces>>;
	static FMeasures Measure(const FEvoBodyPlan& Body);
	FMeasures Measures;
};

/** The bones of one body in one frame: for each, what carries the skin of the still body around it to where it is now. */
struct FEvoSkinPose
{
	/** Thigh, shin, cannon and palm; the digits follow the palm. */
	struct FLimb
	{
		FMatrix3x4 Bones[4];
	};
	FMatrix3x4 Spine[EvoMannequin::SpineBones];
	FMatrix3x4 Head;
	/** Two a pair, the right one first, in the order of the plan. */
	TArray<FLimb, TInlineAllocator<4>> Limbs;

	/** Any thread. Girth: size of one girth (world units). ToInstance: from the local space of the pose to that of what draws it. */
	void Build(const FEvoSkeletonPose& Pose, const FEvoBodyPlan& Body, const FEvoSkinPlan& Plan, float Girth, const FTransform& ToInstance);
};

/** The bones of one piece, each told from its name which bone of a body it follows. */
struct FEvoSkinBinding
{
	explicit FEvoSkinBinding(const USkeletalMesh& Piece);
	/** The bones of the piece on a body, in the order of its skeleton. Limb: which one of the pose wears it (INDEX_NONE: none). Place: on the trunk. Seat: on the head, for
	 *  what stands on one of its places for a sense (FindSeat). */
	void Write(const FEvoSkinPose& Pose, int32 Limb, int32 Place, TArrayView<FMatrix3x4> Out, const FMatrix3x4* Seat = nullptr) const;

	/** What carries an ear, modelled on the first place for a sense of the still body, to that place of a head: a head says where its own are (sockets). False: it has none. */
	static EVOLUTION_API bool FindSeat(const USkeletalMesh& Head, const USkeletalMesh& Sense, int32 Place, bool bLeft, FMatrix3x4& Out);

private:
	enum class EPart : uint8 { Still, Spine, Head, Limb };
	struct FBone
	{
		EPart Part = EPart::Still;
		uint8 Index = 0;
		/** Drawn that much smaller around its root (claws). */
		float Size = 1.f;
		FVector3f Root = FVector3f::ZeroVector;
	};
	TArray<FBone> Bones;
};
