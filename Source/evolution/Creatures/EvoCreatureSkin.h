// Evolution — a skin on bones for the body (prototype): tail, trunk and neck in one piece, moved by the bones of the posed spine.

#pragma once

#include "CoreMinimal.h"
#include "Creatures/EvoCreatureSkeleton.h"

/**
 * One tube for every body, whatever its genes: at rest a straight cylinder along X with a bone every BoneSpacing, posed by setting each bone where the spine
 * goes, stretched along it and swollen to its girth there. The content builder makes the skeletal mesh from BuildMesh and GetBindPose; the renderer
 * fills its bones with PoseBones. Nothing here depends on how the bones reach the screen: near the camera today, for the crowd later.
 */
namespace EvoSkin
{
	/** Bones along the spine, then one for each rounded end (they swell without stretching). */
	static constexpr int32 NumSpineBones = 32;
	static constexpr int32 NumBones = NumSpineBones + 2;
	/** The skin at rest: distance between two bones, radius. */
	static constexpr float BoneSpacing = 25.f;
	static constexpr float Radius = 50.f;

	struct FVertex
	{
		FVector3f Position = FVector3f::ZeroVector;
		FVector3f Normal = FVector3f::ZeroVector;
		FVector2f UV = FVector2f::ZeroVector;
		/** The two bones it follows, and how much it follows the second. */
		int32 Bones[2] = {};
		float SecondWeight = 0.f;
	};

	struct FMesh
	{
		TArray<FVertex> Vertices;
		/** Three vertices each, wound as Unreal draws its front faces: cross(second - first, third - first) looks inward. */
		TArray<int32> Triangles;
	};

	EVOLUTION_API void BuildMesh(FMesh& Out);
	/** A bone at rest, in the space of the skin. */
	EVOLUTION_API FTransform GetBindPose(int32 Bone);
	EVOLUTION_API FName GetBoneName(int32 Bone);

	/** The bones along a posed spine (FEvoSkeletonPose::Spine), in the space of the body: NumBones of them. False without a spine. */
	EVOLUTION_API bool PoseBones(TConstArrayView<FEvoSpinePoint> Spine, TArrayView<FTransform> OutBones);
}
