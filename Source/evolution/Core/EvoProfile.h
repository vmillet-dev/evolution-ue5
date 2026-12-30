// Evolution — whose data this process works on.

#pragma once

#include "CoreMinimal.h"

/**
 * Everything the game keeps (planets, photographs, models, records, options, keys) asks here for its place. The player has no name. A test has a profile of its
 * own (FEvoTestProfile): it can neither read nor write what belongs to the player.
 */
struct EVOLUTION_API FEvoProfile
{
	/** Empty: the player. */
	static const FString& GetName();
	static bool IsPlayer() { return GetName().IsEmpty(); }

	/** Place of this profile for one kind of data: Saved/SaveGames/Planets for the player, Saved/SaveGames/<profile>Planets otherwise. */
	static FString GetFolder(const TCHAR* Kind);

#if WITH_DEV_AUTOMATION_TESTS
	/**
	 * Another profile takes the place of the present one. Only FEvoTestProfile calls it: it also moves what the engine keeps for a player, and gives everything back.
	 * The services of a game read the name once, when the game starts: it is changed before, never during a game.
	 */
	static void SetName(const FString& Name);
#endif
};
