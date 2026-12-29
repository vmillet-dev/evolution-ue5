// Evolution — the three sliders of a new planet: water, warmth, relief.

#pragma once

#include "CoreMinimal.h"
#include "Simulation/EvoPlanetGenParams.h"

/**
 * Three positions from 0 to 1 over the parameters of a planet. A slider the player has not touched changes nothing: the world chosen keeps its own numbers, to the last
 * bit, and its records. Moved, it goes through the numbers of that world where it stood: no jump.
 */
struct EVOLUTION_API FEvoPlanetSliders
{
	float Water = 0.5f;
	float Warmth = 0.5f;
	float Relief = 0.5f;

	/** Where they stand for these parameters. */
	static FEvoPlanetSliders Read(const FEvoPlanetGenParams& Params);
	/** The parameters of a world, moved as much as these sliders are from where they stood. False: untouched. */
	bool Apply(const FEvoPlanetGenParams& From, FEvoPlanetGenParams& Out) const;

	/** "seas and lakes", "mild", "hills". */
	static FText GetWaterWord(float Position);
	static FText GetWarmthWord(float Position);
	static FText GetReliefWord(float Position);
};
