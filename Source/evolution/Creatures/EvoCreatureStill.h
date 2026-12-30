// Evolution — one animal standing still in a space of its own, for the pictures of the interface.

#pragma once

#include "CoreMinimal.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Creatures/EvoStillBody.h"

struct FEvoBodyPlan;
struct FEvoCreatureLook;
struct FEvoCreaturePlacement;
struct FEvoGenome;

/**
 * One animal standing still in a space of its own (X ahead, Z up, soles at the origin), as instances of the meshes the planet shows: same assembly, close-up detail,
 * neutral response to heat.
 */
struct EVOLUTION_API FEvoCreatureStill
{
	struct FMesh
	{
		/** The mesh of the planet it is like: geometry, material, number of custom values. */
		TWeakObjectPtr<UInstancedStaticMeshComponent> Like;
		TArray<FInstancedStaticMeshInstanceData> Instances;
		TArray<float> Data;
		/** Head, or something it carries (eyes, ears, horns): what a portrait frames. */
		bool bHead = false;
	};
	TArray<FMesh> Meshes;
	/** Trunk, neck, tail, haunches and limbs, to be melted into one skin (EvoStillBody), with the mesh they are like and their colour. */
	FEvoStillShape Shape;
	TWeakObjectPtr<UInstancedStaticMeshComponent> SkinLike;
	FLinearColor SkinColour = FLinearColor::White;
	FVector Head = FVector::ZeroVector;
	FVector HeadExtent = FVector::OneVector;

	/** The meshes it was read from are those of the world: a new game replaces them all, even while its skin is being made. */
	bool IsLive() const;

	/** Step: 0 stands still, 1 walks (whole bodies are caught in the middle of a small step). bRegulation: its coat shows how it keeps its heat. False: nothing to draw. */
	bool Read(const FEvoCreatureLook& Look, const FEvoGenome& Genome, const FEvoBodyPlan& Body, const FEvoCreaturePlacement& Placement, float Regulation, float Step, bool bRegulation);
};
