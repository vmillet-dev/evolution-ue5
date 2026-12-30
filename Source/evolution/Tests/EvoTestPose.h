// Evolution — looks at a body without drawing it: the pose the renderer would build, and what is wrong with it.

#pragma once

#include "CoreMinimal.h"
#include "Creatures/EvoCreatureSkeleton.h"

#if WITH_DEV_AUTOMATION_TESTS

class UEvoGenomeConfig;
class UEvoCreatureVisualSet;

namespace EvoProbe
{
	/** What the animal is doing in a tested pose. */
	enum class EAction : uint8 { Rest, Walk, Eat, Alert, Swim, Glide, Slope, Count };
	const TCHAR* GetActionName(EAction Action);

	/** Skeleton input of a body of unit size (one body radius = 1), as the creature renderer fills it. */
	FEvoSkeletonInput MakeInput(const UEvoCreatureVisualSet& Set, const UEvoGenomeConfig& Config, const FEvoGenome& Genome, const FEvoPhenotype& Phenotype, EAction Action, float Cycle, bool bDetail);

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
	void CheckPose(const FEvoSkeletonLook& Look, const FEvoSkeletonInput& In, const FEvoSkeletonPose& Pose, EAction Action, int32 MaxBeads, FPoseReport& Report);

	/** Every action, several phases of the step cycle, near and far. */
	FPoseReport CheckBody(const UEvoCreatureVisualSet& Set, const UEvoGenomeConfig& Config, const FEvoGenome& Genome, const FEvoPhenotype& Phenotype);

}

#endif
