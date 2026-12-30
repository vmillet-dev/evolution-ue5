// Evolution — what the experiment zones do to each cell.

#pragma once

#include "CoreMinimal.h"
#include "Simulation/EvoExperimentTypes.h"

struct FEvoHexGrid;
struct FEvoScentChannel;

/**
 * Effects of the zones, added up cell by cell with their falloff. Worked out again from the list of the zones whenever it changes, and from nothing else: the list is
 * saved, these layers never are. Without any zone every layer is neutral.
 */
struct EVOLUTION_API FEvoZoneLayers
{
	/** Added to the cell. */
	TArray<float> Temperature;
	TArray<float> Humidity;
	/** Multiplied. */
	TArray<float> Food;
	TArray<float> Hunting;
	TArray<float> Competition;
	/** 1: night at any hour. */
	TArray<uint8> Dark;
	/** Id of the zone a cell belongs to, the most recent one (INDEX_NONE: outside every zone). */
	TArray<int32> Owner;

	/** Emissions, felt or heard beyond the cell. Empty while no zone emits any: a game without them reads nothing new. */
	TArray<float> Noise;
	TArray<float> Heat;
	struct FScent
	{
		int32 Cell = INDEX_NONE;
		int32 Channel = INDEX_NONE;
		float Rate = 0.f;
	};
	TArray<FScent> Scents;

	/** The cells each zone covers now are written in it too. Channels: scents of the planet, by name. */
	void Rebuild(const FEvoHexGrid& Grid, TArray<FEvoExperimentZone>& Zones, TConstArrayView<FEvoScentChannel> Channels);

	float GetNoise(int32 Cell) const { return Noise.IsValidIndex(Cell) ? Noise[Cell] : 0.f; }
	float GetHeat(int32 Cell) const { return Heat.IsValidIndex(Cell) ? Heat[Cell] : 0.f; }
	bool IsDark(int32 Cell) const { return Dark.IsValidIndex(Cell) && Dark[Cell] != 0; }
	/** All that a cell undergoes, as the settings of one zone. */
	FEvoExperimentZone Describe(int32 Cell) const;
};
