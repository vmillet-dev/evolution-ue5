// Evolution — looks at a body without drawing it: the pose the renderer would build, and what is wrong with it.

#pragma once

#include "CoreMinimal.h"
#include "Creatures/EvoCreatureSkeleton.h"

class UEvoGenomeConfig;
class UEvoCreatureVisualSet;

namespace EvoProbe
{
	/** What the animal is doing in a tested pose. */
	enum class EAction : uint8 { Rest, Walk, Eat, Alert, Swim, Glide, Slope, Count };
	EVOLUTION_API const TCHAR* GetActionName(EAction Action);

	/** Skeleton input of a body of unit size (one body radius = 1), as the creature renderer fills it. */
	EVOLUTION_API FEvoSkeletonInput MakeInput(const UEvoCreatureVisualSet& Set, const UEvoGenomeConfig& Config, const FEvoGenome& Genome, const FEvoPhenotype& Phenotype, EAction Action, float Cycle, bool bDetail);

	struct FPoseReport
	{
		TArray<FString> Errors;
		int32 Beads = 0;
		/** Largest gap between a foot meant to be planted and the ground, and deepest foot under it, in leg lengths. */
		float FootGap = 0.f;
		float FootDepth = 0.f;
	};

	/** Finite numbers, unit rotations, positive sizes, limbs tied to the trunk, head tied to the neck, feet and bones counted
	 *  (LegPairs on both sides), left and right alike at rest, pieces within MaxBeads. Adds to Report. */
	EVOLUTION_API void CheckPose(const FEvoSkeletonLook& Look, const FEvoSkeletonInput& In, const FEvoSkeletonPose& Pose, EAction Action, int32 MaxBeads, FPoseReport& Report);

	/** Every action, several phases of the step cycle, near and far. */
	EVOLUTION_API FPoseReport CheckBody(const UEvoCreatureVisualSet& Set, const UEvoGenomeConfig& Config, const FEvoGenome& Genome, const FEvoPhenotype& Phenotype);

	/** Minimal JSON string escaping for the manifests. */
	EVOLUTION_API FString Json(const FString& Text);
}
