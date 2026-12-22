// Evolution — geodesic hexagonal grid (dual of a subdivided icosahedron).

#pragma once

#include "CoreMinimal.h"

/**
 * Spherical grid made of hexagons plus 12 pentagons, generated once from an icosahedron
 * subdivided N times on each edge (10 * N^2 + 2 cells).
 *
 * The simulation only uses the topology (neighbours, latitude); positions and corners exist
 * for rendering and picking. Everything is stored in contiguous arrays (CSR layout) so that
 * iterating over a cell's neighbours never allocates.
 */
struct EVOLUTION_API FEvoHexGrid
{
public:
	static constexpr int32 NumChunks = 20;

	/** Builds the grid. Subdivisions = 16 gives 2 562 cells. */
	void Generate(int32 InSubdivisions);

	static int32 ExpectedCellCount(int32 InSubdivisions) { return 10 * InSubdivisions * InSubdivisions + 2; }

	int32 Num() const { return CellCenters.Num(); }
	int32 GetSubdivisions() const { return Subdivisions; }
	bool IsValidCell(int32 Cell) const { return Cell >= 0 && Cell < Num(); }

	/** Neighbours ordered counter-clockwise (seen from outside). Neighbour k lies between corner k and corner k+1. */
	TConstArrayView<int32> GetNeighbors(int32 Cell) const
	{
		return TConstArrayView<int32>(Neighbors.GetData() + Offsets[Cell], Offsets[Cell + 1] - Offsets[Cell]);
	}

	/** Corner indices of the cell polygon, same ordering as GetNeighbors. */
	TConstArrayView<int32> GetCellCorners(int32 Cell) const
	{
		return TConstArrayView<int32>(CellCorners.GetData() + Offsets[Cell], Offsets[Cell + 1] - Offsets[Cell]);
	}

	/** The three cells sharing a corner. */
	const FIntVector& GetCornerCells(int32 Corner) const { return CornerCells[Corner]; }

	const FVector3f& GetCellCenter(int32 Cell) const { return CellCenters[Cell]; }
	const FVector3f& GetCorner(int32 Corner) const { return Corners[Corner]; }
	int32 NumCorners() const { return Corners.Num(); }

	/** Latitude in degrees, -90 (south pole) to 90 (north pole). */
	float GetLatitude(int32 Cell) const { return Latitudes[Cell]; }

	/** Which of the 20 icosahedron faces (render chunks) owns the cell. */
	int32 GetChunk(int32 Cell) const { return CellChunks[Cell]; }
	TConstArrayView<int32> GetChunkCells(int32 Chunk) const { return ChunkCells[Chunk]; }

	/** Mean angle between two neighbouring cell centres, in radians. */
	float GetMeanCellAngle() const { return MeanCellAngle; }

	/** Nearest cell to a direction (unit vector). Uses a greedy walk from Hint when given. */
	int32 FindNearestCell(const FVector3f& Direction, int32 Hint = INDEX_NONE) const;

	/**
	 * Cells whose centre is within AngularRadius (radians) of the centre cell, with a smooth falloff weight.
	 * Breadth-first on the topology, then filtered by angle so the brush stays round.
	 * Softness: share of the radius over which the weight fades (0.5 = full strength in the inner half, 0 = hard edge).
	 */
	void GatherCellsInRadius(int32 CenterCell, float RadiusInCells, TArray<int32>& OutCells, TArray<float>& OutWeights, float Softness = 0.5f) const;

	/** Breadth-first rings around a cell up to MaxRings (ring 0 = the cell). OutFirstStep gives, for each cell, the neighbour to step into to get there. */
	void GatherRings(int32 CenterCell, int32 MaxRings, TArray<int32>& OutCells, TArray<int32>& OutRing, TArray<int32>& OutFirstStep) const;

	/** A cell seen from another one: its ring, and the neighbour to step into to get there. */
	struct FSeenCell
	{
		int32 Cell;
		int32 Ring;
		int32 FirstStep;
	};
	/** The same rings in the same order, kept once computed (game thread; valid until the next call for the same cell). */
	TConstArrayView<FSeenCell> GetRings(int32 CenterCell, int32 MaxRings) const;

private:
	int32 Subdivisions = 0;
	float MeanCellAngle = 0.f;

	TArray<FVector3f> CellCenters;
	TArray<float> Latitudes;
	TArray<uint8> CellChunks;
	TArray<TArray<int32>> ChunkCells;

	TArray<int32> Offsets;		// Num() + 1 entries
	TArray<int32> Neighbors;	// CSR
	TArray<int32> CellCorners;	// CSR, same layout as Neighbors

	TArray<FVector3f> Corners;
	TArray<FIntVector> CornerCells;

	/** Scratch buffers for breadth-first searches (mutable: queries are logically const). */
	mutable TArray<uint32> VisitStamp;
	mutable uint32 CurrentStamp = 0;
	/** Rings already computed around each cell: the list for fewer rings is the start of the list for more. */
	struct FRingCache
	{
		TArray<FSeenCell> Cells;
		/** Number of cells up to each ring. */
		TArray<int32> Ends;
	};
	mutable TArray<FRingCache> RingCaches;
	uint32 NextStamp() const;
};
