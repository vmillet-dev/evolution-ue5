// Evolution — what a planet looks like now, taken from the world on the screen.

#pragma once

#include "CoreMinimal.h"

class UEvoCreatureRendererComponent;
class UEvoSimulation;
struct FEvoPlanetFace;

/** Reads the simulation, the planet that is drawn and the camera. What keeps the planets only stores the result: it knows neither of them. */
namespace EvoFaceMaker
{
	/** Its globe, its life, its story, and where the camera stands. */
	EVOLUTION_API void Take(const UObject* WorldContextObject, const UEvoSimulation& Simulation, FEvoPlanetFace& Out);

	/** All of it but the globe: its most numerous species, five at most, its story, its firsts. Renderer: chooses the animal each portrait shows (null: nobody sees this world). */
	EVOLUTION_API void ReadLife(const UEvoSimulation& Simulation, const UEvoCreatureRendererComponent* Renderer, FEvoPlanetFace& Out);

	/** What the player saw, small enough for a file (a JPEG). Empty: there was nothing to see. Any thread. */
	EVOLUTION_API TArray<uint8> MakePicture(const TArray<FColor>& Pixels, int32 Width, int32 Height);
}
