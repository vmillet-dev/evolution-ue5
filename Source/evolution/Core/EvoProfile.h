// Evolution — whose data this process works on.

#pragma once

#include "CoreMinimal.h"

/**
 * Everything the game keeps (planets, photographs, models, records, options) asks here for its place. The player has no name. A test, or a scripted run,
 * has a profile of its own: it can neither read nor write what belongs to the player.
 */
struct EVOLUTION_API FEvoProfile
{
	/** Empty: the player. */
	static const FString& GetName();
	static bool IsPlayer() { return GetName().IsEmpty(); }

	/** Folder of this profile for one kind of data: Saved/SaveGames/Planets for the player, Saved/SaveGames/<profile>Planets otherwise. */
	static FString GetFolder(const TCHAR* Kind);
	/** Removes a folder given by GetFolder with everything in it. Never one of the player: does nothing on their profile. */
	static void RemoveFolder(const TCHAR* Kind);
	/** Removes every file and folder of this profile among the saves. Does nothing on the profile of the player. */
	static void Forget();

	/**
	 * Another profile as long as this object lives, empty at its start and forgotten at its end. The game instance reads it once, when it starts: open the
	 * scope first, and close the last game before it ends. Two games opened one after the other in the same scope are two launches by the same player.
	 */
	struct EVOLUTION_API FScope
	{
		explicit FScope(const FString& Name);
		~FScope();
		UE_NONCOPYABLE(FScope);

	private:
		FString Before;
	};
};
