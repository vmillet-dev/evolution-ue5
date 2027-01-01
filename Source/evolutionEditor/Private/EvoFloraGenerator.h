// Evolution — procedural flora models (food plants, clouds, spray), generated from the recipes of DA_FloraRecipes.

#pragma once

#include "CoreMinimal.h"
#include "EvoMeshData.h"

struct FEvoFloraRecipe;
struct FEvoFloraVariant;

/**
 * Every species is a small generator driven by a seed: each seed gives a variant of the same plant (lobes, lean,
 * proportions, forks...). Shapes are built from tubes, cones, blades and soft blobs (smooth union of spheres turned
 * into a mesh by marching cubes, then simplified), and baked with ambient occlusion by ray casting, all with the engine's
 * Geometry Processing code: no external tool. Same recipe and seed, same mesh.
 *
 * Conventions: Z up, origin at the foot; plants keep their natural size beside a tree of 100 units
 * (MeshHeight 100 in DA_Flora). Vertex colour (linear):
 *   R = instance colour mask (1: the flora type's colour: leaves, petals, caps),
 *   G = ambient occlusion (1 open, 0 hidden),
 *   B = colour of the parts with R = 0: 0 bark (TrunkColor), 0.5 pale bark (mushroom stems, blossoms),
 *       0.3 dark marks, 1 green stems (StemColor),
 *   A = wind weight (0 rigid, 1 sways fully: tips of blades and fronds, crowns).
 */
namespace EvoFloraGenerator
{
	FEvoMeshData Build(const FEvoFloraRecipe& Recipe, const FEvoFloraVariant& Variant);

	/** Writes a model as an OBJ file with vertex colours (opens in Blender: the archive of the generated models). */
	bool WriteObj(const FEvoMeshData& Mesh, const FString& Name, const FString& FilePath);
}
