// Evolution — the saves of the versions that knew one planet only.

#pragma once

#include "CoreMinimal.h"
#include "Save/EvoPlanets.h"

class UEvoSaveGame;

/** Their files are read, never written nor removed. Each one is copied once as a moment, byte for byte. */
namespace EvoFormerSlots
{
	/** The one "Resume" would have opened comes last: it is the newest moment of its planet, and the planet played last. */
	TArray<FString> List();
	FString GetPath(const FString& Slot);

	/** What the list needs to know of such a world: its planet and its number are still to be given. */
	FEvoMomentCard MakeCard(const UEvoSaveGame& Save, const FString& Slot, uint32 Print, const FDateTime& WrittenAt);
}
