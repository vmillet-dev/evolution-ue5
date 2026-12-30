// Evolution — the file of one moment of a planet.

#pragma once

#include "CoreMinimal.h"
#include "Save/EvoPlanets.h"
#include "Save/EvoStore.h"

struct FEvoPlanetFace;

/**
 * A head, the card (what a list needs), the face (what the menus draw without opening the world), and the world exactly as the engine writes a save, packed. Each part
 * has its size and its print in the head: a file cut or changed is known for what it is. Bytes in, bytes out: nothing here knows a game. Any thread.
 */
namespace EvoMomentFile
{
	/** World: a save of the engine. Face: packed already, empty if there is none. OutBytes: size of the file. */
	EVOLUTION_API EvoStore::FResult Write(const FString& Root, const FString& Path, const FEvoMomentCard& Card, const TArray<uint8>& Face, const TArray<uint8>& World, int64& OutBytes);

	/** The card, with the size of its file. False: no such file, or its end is missing. */
	EVOLUTION_API bool ReadCard(const FString& Path, FEvoMomentCard& Out);

	/** Read: Out is the world, byte for byte as it was given. */
	EVOLUTION_API EEvoReadResult ReadWorld(const FString& Path, TArray<uint8>& Out);

	/** Null: it has none, or cannot be read. */
	EVOLUTION_API TSharedPtr<FEvoPlanetFace> ReadFace(const FString& Path);
	/** For a file that has no face of its own (copied from a former version): written beside it. */
	EVOLUTION_API EvoStore::FResult WriteFaceBeside(const FString& Root, const FString& Path, const FEvoPlanetFace& Face);

	/** The engine ends a save with the same few bytes, whatever is in it: without them it was cut in the middle, and would be read as half a world. */
	EVOLUTION_API bool IsWholeSave(TConstArrayView<uint8> World);
}
