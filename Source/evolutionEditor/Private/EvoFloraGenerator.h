// Evolution — procedural flora models (trees, plants, rocks, clouds), generated from the recipes of DA_FloraRecipes.

#pragma once

#include "CoreMinimal.h"
#include "EvoMeshData.h"

struct FEvoFloraRecipe;
struct FEvoFloraVariant;

/**
 * Every species is a small generator driven by a seed: each seed gives a variant of the same plant (tiers, crown lobes,
 * lean, proportions, forks...). Shapes are built from tubes, cones, blades and soft blobs (smooth union of spheres turned
 * into a mesh by marching cubes, then simplified), and baked with ambient occlusion by ray casting, all with the engine's
 * Geometry Processing code: no external tool. Same recipe and seed, same mesh.
 *
 * Conventions: Z up, origin at the foot; trees are normalised to about 100 units, smaller plants keep their natural size
 * at that scale (MeshHeight 100 in DA_Flora). Vertex colour (linear):
 *   R = instance colour mask (1: the flora type's colour: leaves, petals, caps, moss, rock),
 *   G = ambient occlusion (1 open, 0 hidden),
 *   B = colour of the parts with R = 0: 0 bark (TrunkColor), 0.5 pale bark (birch, mushroom stems, blossoms),
 *       0.42 grey dead wood, 0.3 dark bark marks, 1 green stems (StemColor),
 *   A = wind weight (0 rigid, 1 sways fully: tips of blades and fronds, crowns).
 */
namespace EvoFloraGenerator
{
	FEvoMeshData Build(const FEvoFloraRecipe& Recipe, const FEvoFloraVariant& Variant);

	/**
	 * The same model from close up to far away, for M_Foliage (Docs/Art/UNIVERS.md, section 8). Under solid leaves (Recipe.Leaves), the first ones of an order that
	 * covers the crown evenly, twice fewer and larger, a light volume closes the crown. The last level is the bare model, reduced to PaintedShare of its triangles, on
	 * which the material paints dabs. The first two levels move in the wind, the others do not. A patch of meadow has only two. On leaves, vertex B holds the tone
	 * of each leaf.
	 */
	TArray<FEvoMeshData> BuildLevels(const FEvoFloraRecipe& Recipe, const FEvoFloraVariant& Variant, float PaintedShare);

	/**
	 * The one texture of M_Foliage, painted by code: it wraps around and covers 40 units of a model (see BuildLevels). R tone of each dab, G inside of the dabs (0 on
	 * their outline), B grain of the bark (upright), A strokes of the brush.
	 */
	void PaintTexture(int32 Size, TArray<FColor>& OutPixels);

	/** Writes a model as an OBJ file with vertex colours (opens in Blender: the archive of the generated models). */
	bool WriteObj(const FEvoMeshData& Mesh, const FString& Name, const FString& FilePath);
}
