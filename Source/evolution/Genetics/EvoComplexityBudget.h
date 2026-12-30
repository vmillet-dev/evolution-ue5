// Evolution — how much body a genome may hold, and what its complexity costs.

#pragma once

#include "CoreMinimal.h"
#include "EvoComplexityBudget.generated.h"

/**
 * Hard limits of the body graph and upkeep of its complexity (Docs/PLANS_DU_CORPS.md). The limits of the data must
 * stay within the compiled capacities below.
 */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoComplexityBudget
{
	GENERATED_BODY()

	/** Segments along the axis (tail, trunk, neck, head), dormant variants included. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Limits", meta = (ClampMin = "1"))
	int32 MaxAxialSegments = 16;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Limits", meta = (ClampMin = "1"))
	int32 MinTrunkSegments = 1;

	/** Pairs of appendages; a pair is one heritable slot, its cost counts both sides. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Limits", meta = (ClampMin = "0"))
	int32 MaxAppendagePairs = 8;

	/** Long bones per limb (the first inverse kinematics solves two). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Limits", meta = (ClampMin = "1"))
	int32 MaxLimbBones = 2;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Limits", meta = (ClampMin = "0"))
	int32 MaxDigits = 5;

	/** Bilateral places for sense organs on the head. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Limits", meta = (ClampMin = "0"))
	int32 MaxSenseSlots = 8;

	/** Pieces drawn for one body at most, near and far from the camera. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Limits", meta = (ClampMin = "16"))
	int32 MaxBeadsNear = 260;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Limits", meta = (ClampMin = "8"))
	int32 MaxBeadsFar = 64;

	/** Upkeep in energy per second: active tissue (per unit of appendage volume, girths cubed). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Upkeep", meta = (ClampMin = "0"))
	float TissueCost = 0.06f;

	/** Per joint. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Upkeep", meta = (ClampMin = "0"))
	float JointCost = 0.004f;

	/** Per organ (both sides). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Upkeep", meta = (ClampMin = "0"))
	float OrganCost = 0.03f;
};
