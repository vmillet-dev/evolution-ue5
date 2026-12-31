// Evolution — procedural relief and rain of a level's starting planet.

#pragma once

#include "CoreMinimal.h"

struct FEvoHexGrid;
struct FEvoPlanetGenParams;

/**
 * Builds the initial altitude layer. Uses 3D noise sampled on the sphere: this is level
 * generation, not simulation, so it is allowed to look at cell positions.
 */
namespace EvoPlanetGenerator
{
	/** Altitudes in [-1, 1], sea level at 0, OceanCoverage of the cells below 0. */
	EVOLUTION_API void GenerateAltitudes(const FEvoHexGrid& Grid, const FEvoPlanetGenParams& Params, int32 Seed, TArray<float>& OutAltitudes);

	/** Humidity each place owes to its rainfall, in [-RainContrast, RainContrast], as much wet as dry. Empty without contrast. */
	EVOLUTION_API void GenerateRainfall(const FEvoHexGrid& Grid, const FEvoPlanetGenParams& Params, int32 Seed, TArray<float>& OutRainfall);
}
