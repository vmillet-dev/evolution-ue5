// Evolution — a mesh made by code, and the Static Mesh asset written from it.

#pragma once

#include "CoreMinimal.h"

class UMaterialInterface;
class UStaticMesh;

/** Triangles one after the other: three corners each, with their normals and their colours. */
struct FEvoMeshData
{
	TArray<FVector3f> Positions;
	TArray<FVector3f> Normals;
	TArray<FVector2f> UVs;
	TArray<FLinearColor> Colors;

	/** Its front face looks along OutwardHint, whatever the order of the corners. */
	void AddTriangle(const FVector3f& A, const FVector3f& B, const FVector3f& C, const FVector3f& OutwardHint, const FLinearColor& Color, bool bSmooth = false,
		const FVector3f& NormalA = FVector3f::ZeroVector, const FVector3f& NormalB = FVector3f::ZeroVector, const FVector3f& NormalC = FVector3f::ZeroVector);

	/**
	 * Makes the asset, or rewrites the one that is there: what refers to it stays valid. bLODs: two lighter levels, reduced automatically (solid models only,
	 * thin leaves would vanish). Like any other change in the editor, it is left to be saved.
	 */
	UStaticMesh* WriteAsset(const FString& PackagePath, bool bLODs) const;
	/**
	 * The same from a model for each distance, nearest first, then the last one reduced to each of these shares of its triangles. Screens: size on screen
	 * under which each of them but the first one shows. Materials: what each model wears (none: left to whoever shows it). bNanite: Nanite thins out the
	 * first model by itself.
	 */
	static UStaticMesh* WriteAsset(const FString& PackagePath, TConstArrayView<FEvoMeshData> Levels, TConstArrayView<float> Screens, TConstArrayView<float> Reduced,
		TConstArrayView<UMaterialInterface*> Materials = {}, bool bNanite = false);
};
