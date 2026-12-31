// Evolution — the wind of the planet, where the plants feel it.

#pragma once

#include "CoreMinimal.h"

class UEvoSimulation;
class UTextureRenderTarget2D;

/**
 * The wind of each cell as its plants feel it: the one of the simulation, at the strength its map draws it, which takes about a second to turn or to rise. Their
 * materials read it in a small texture, one point per cell (MF_PlantWind): when the wind turns, nothing is sent plant by plant. Only reads the simulation.
 */
class EVOLUTION_API FEvoPlantWind
{
public:
	/** One frame. FullSpeed: cells per second that blow with full force. bAtOnce: a world just opened. True: it has changed. */
	bool Follow(const UEvoSimulation& Simulation, float FullSpeed, float DeltaTime, bool bAtOnce);

	/** Per cell: where it blows, along the ground (space of the planet), as long as its force from 0 to 1. */
	TConstArrayView<FVector3f> Get() const { return Cells; }

	/** Cell C is the point (C % width, C / width) of the texture, in the space of the world. */
	void Write(UTextureRenderTarget2D& Texture, const FTransform& PlanetToWorld) const;

private:
	TArray<FVector3f> Cells;
};
