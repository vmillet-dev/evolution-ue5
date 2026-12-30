// Evolution — connected regions of a planet.

#include "Simulation/EvoRegions.h"
#include "Simulation/EvoHexGrid.h"

FEvoRegions FEvoRegions::Find(const FEvoHexGrid& Grid, TFunctionRef<bool(int32)> Belongs)
{
	FEvoRegions Out;
	Out.Regions.Init(INDEX_NONE, Grid.Num());
	TArray<int32> Ahead;
	auto Visit = [&Out, &Ahead, &Belongs](int32 Cell)
	{
		if (Out.Regions[Cell] == INDEX_NONE && Belongs(Cell))
		{
			Out.Regions[Cell] = Out.Sizes.Num();
			Ahead.Add(Cell);
		}
	};
	for (int32 Start = 0; Start < Grid.Num(); ++Start)
	{
		Visit(Start);
		if (Ahead.IsEmpty())
		{
			continue;
		}
		int32 Size = 0;
		while (!Ahead.IsEmpty())
		{
			++Size;
			for (const int32 Neighbor : Grid.GetNeighbors(Ahead.Pop(EAllowShrinking::No)))
			{
				Visit(Neighbor);
			}
		}
		Out.Sizes.Add(Size);
	}
	return Out;
}
