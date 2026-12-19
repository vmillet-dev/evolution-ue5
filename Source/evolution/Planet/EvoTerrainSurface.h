// Evolution — smooth terrain surface shared by the terrain mesh and everything standing on it.

#pragma once

#include "CoreMinimal.h"

struct FEvoHexGrid;

/** Shape of the rendered relief (rendering only: the simulation keeps one altitude per cell). */
struct FEvoTerrainSurfaceSettings
{
	/** Radius of the smoothing kernel, in mean cell spacings (about 1.3: smooth, still exact at cell centres). */
	float SmoothRadius = 1.35f;
	/** Amplitude of the relief detail noise on land, as a fraction of the relief height. */
	float DetailAmplitude = 0.12f;
	/** Frequency of the detail noise, in features per planet radius. */
	float DetailFrequency = 9.f;
	/** Extra rugged detail on high ground (mountains), as a fraction of the relief height. */
	float MountainDetail = 0.2f;
};

/**
 * Height field of the rendered planet: a radius for every direction. Cell altitudes are blended
 * with a compact smooth kernel (Wendland C2) whose control values are solved so that the surface
 * passes through each cell's own radius at its centre: land and sea cells keep their side of the
 * water line, and coastlines become smooth curves instead of hexagons. A detail noise adds relief
 * on land, faded out near the shore. Pure function of the direction: neighbouring cells and every
 * visual (trees, creatures, brush) agree on the ground height.
 */
class EVOLUTION_API FEvoTerrainSurface
{
public:
	/**
	 * Rebuilds the field. CellRadius gives the target radius of each cell (sea level radius scaled by
	 * altitude); LandRadius and ReliefWorld scale the detail noise; WaterRadius fades it at the shore.
	 */
	void Build(const FEvoHexGrid& Grid, TConstArrayView<float> CellRadius, float PlanetRadius, float LandRadius, float ReliefWorld, float WaterRadius,
		const FEvoTerrainSurfaceSettings& Settings);

	bool IsValid() const { return Controls.Num() > 0; }
	int32 GetVersion() const { return Version; }

	/** Surface radius in a direction (unit vector) lying in or next to Cell. */
	float Evaluate(const FVector3f& Dir, int32 Cell) const;

	/** Radius before the detail noise (the smooth blend of the cells). */
	float EvaluateSmooth(const FVector3f& Dir, int32 Cell) const;

	/** Outward surface normal from finite differences of the field. Step is an angle in radians. */
	FVector3f EvaluateNormal(const FVector3f& Dir, int32 Cell, float Radius, float Step) const;

	/** The three cells weighing most on a direction and their normalized weights (colour blending). */
	void TopWeights(const FVector3f& Dir, int32 Cell, FIntVector& OutCells, FVector3f& OutWeights) const;

	/** Cells whose kernel may touch a point of Cell (the cell and its two rings of neighbours). */
	TConstArrayView<int32> GetSupport(int32 Cell) const
	{
		return TConstArrayView<int32>(SupportCells.GetData() + SupportOffsets[Cell], SupportOffsets[Cell + 1] - SupportOffsets[Cell]);
	}

private:
	float Kernel(float ChordDistance) const;
	float Detail(const FVector3f& Dir, float SmoothRadius) const;

	const FEvoHexGrid* Grid = nullptr;
	FEvoTerrainSurfaceSettings Params;
	TArray<int32> SupportOffsets;
	TArray<int32> SupportCells;
	TArray<FVector3f> Centers;
	TArray<float> Controls;
	float InvKernelRadius = 1.f;
	float KernelRadius = 1.f;
	float PlanetRadius = 1.f;
	float LandRadius = 1.f;
	float ReliefWorld = 1.f;
	float WaterRadius = 1.f;
	int32 GridCells = 0;
	int32 Version = 0;
};
