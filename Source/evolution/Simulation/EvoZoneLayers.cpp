// Evolution — what the experiment zones do to each cell.

#include "Simulation/EvoZoneLayers.h"
#include "Simulation/EvoHexGrid.h"
#include "Simulation/EvoWorldFields.h"

namespace
{
	/** Zones laid over one another never multiply an effect beyond this. */
	constexpr float MostTimes = 8.f;
}

void FEvoZoneLayers::Rebuild(const FEvoHexGrid& Grid, TArray<FEvoExperimentZone>& Zones, TConstArrayView<FEvoScentChannel> Channels)
{
	const int32 NumCells = Grid.Num();
	Temperature.Init(0.f, NumCells);
	Humidity.Init(0.f, NumCells);
	Food.Init(1.f, NumCells);
	Hunting.Init(1.f, NumCells);
	Competition.Init(1.f, NumCells);
	Dark.Init(0, NumCells);
	Owner.Init(INDEX_NONE, NumCells);
	Noise.Reset();
	Heat.Reset();
	Scents.Reset();
	if (Zones.ContainsByPredicate([](const FEvoExperimentZone& Zone) { return Zone.NoiseEmission != 0.f; }))
	{
		Noise.Init(0.f, NumCells);
	}
	if (Zones.ContainsByPredicate([](const FEvoExperimentZone& Zone) { return Zone.HeatEmission != 0.f; }))
	{
		Heat.Init(0.f, NumCells);
	}
	TArray<int32> Cells;
	TArray<float> Weights;
	for (FEvoExperimentZone& Zone : Zones)
	{
		Zone.Cells.Reset();
		if (!Grid.IsValidCell(Zone.CenterCell))
		{
			continue;
		}
		Grid.GatherCellsInRadius(Zone.CenterCell, Zone.GetCurrentRadius(), Cells, Weights);
		const int32 Channel = Zone.ScentEmission > 0.f ? Channels.IndexOfByPredicate([&Zone](const FEvoScentChannel& One) { return One.Id == Zone.ScentChannel; }) : INDEX_NONE;
		for (int32 Index = 0; Index < Cells.Num(); ++Index)
		{
			const int32 Cell = Cells[Index];
			const float Weight = Weights.IsValidIndex(Index) ? Weights[Index] : 1.f;
			Zone.Cells.Add(Cell);
			Temperature[Cell] += Zone.TemperatureOffset * Weight;
			Humidity[Cell] += Zone.HumidityOffset * Weight;
			Food[Cell] = FMath::Min(MostTimes, Food[Cell] * FMath::Lerp(1.f, Zone.FoodGrowth, Weight));
			// A refuge is one up to its edge: no hunt at all, whatever the falloff.
			Hunting[Cell] = Zone.HuntingFactor == 0.f ? 0.f : FMath::Min(MostTimes, Hunting[Cell] * FMath::Lerp(1.f, Zone.HuntingFactor, Weight));
			Competition[Cell] = FMath::Min(MostTimes, Competition[Cell] * FMath::Lerp(1.f, Zone.Competition, Weight));
			Dark[Cell] |= Zone.bDarkness ? 1 : 0;
			Owner[Cell] = Zone.Id;
			if (!Noise.IsEmpty())
			{
				Noise[Cell] += Zone.NoiseEmission * Weight;
			}
			if (!Heat.IsEmpty())
			{
				Heat[Cell] += Zone.HeatEmission * Weight;
			}
			if (Channel != INDEX_NONE && Weight > 0.f)
			{
				Scents.Add({ Cell, Channel, Zone.ScentEmission * Weight });
			}
		}
	}
}

FEvoExperimentZone FEvoZoneLayers::Describe(int32 Cell) const
{
	FEvoExperimentZone Out;
	if (Owner.IsValidIndex(Cell))
	{
		Out.TemperatureOffset = Temperature[Cell];
		Out.HumidityOffset = Humidity[Cell];
		Out.FoodGrowth = Food[Cell];
		Out.HuntingFactor = Hunting[Cell];
		Out.Competition = Competition[Cell];
		Out.bDarkness = IsDark(Cell);
		Out.NoiseEmission = GetNoise(Cell);
		Out.HeatEmission = GetHeat(Cell);
	}
	return Out;
}
