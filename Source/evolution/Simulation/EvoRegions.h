// Evolution — cells of a planet joined into connected regions: its lands, or what can be crossed on foot.

#pragma once

#include "CoreMinimal.h"

struct FEvoHexGrid;

/** Two cells are of the same region when a way of cells that belong leads from one to the other. Numbered in the order of the grid. */
class EVOLUTION_API FEvoRegions
{
public:
	/** Gathers the cells that belong to it. */
	static FEvoRegions Find(const FEvoHexGrid& Grid, TFunctionRef<bool(int32)> Belongs);

	int32 Num() const { return Sizes.Num(); }
	/** Region of a cell (INDEX_NONE: it belongs to none). */
	int32 Of(int32 Cell) const { return Regions.IsValidIndex(Cell) ? Regions[Cell] : INDEX_NONE; }
	/** Cells of a region. */
	int32 GetSize(int32 Region) const { return Sizes.IsValidIndex(Region) ? Sizes[Region] : 0; }
	/** Cells of the region of a cell (0: it belongs to none). */
	int32 GetSizeAround(int32 Cell) const { return GetSize(Of(Cell)); }

private:
	TArray<int32> Regions;
	TArray<int32> Sizes;
};
