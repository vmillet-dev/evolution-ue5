// Evolution — the player a test plays as: never the one who runs it.

#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Core/EvoOptions.h"
#include "HAL/IConsoleManager.h"
#include "Scalability.h"
#include "UObject/StrongObjectPtr.h"

class UEvoGameInstance;

/**
 * What a game changes in the application around it: the options in memory, the levels of the engine, its console variables, the language. A test that plays in the
 * editor, or in a game already open, gives all of it back, whatever way it ends.
 */
class EVOLUTION_API FEvoApplicationState
{
public:
	/** The state of now. */
	FEvoApplicationState();

	/** Puts it back. Nothing is written to the disk. */
	void Restore() const;

	/** The first thing that is not as it was, with both values. Empty: everything is. */
	FString FindDifference() const;

private:
	/** Every value by its name, as text: what is compared, and what a message says. */
	TMap<FString, FString> Describe() const;

	TStrongObjectPtr<UEvoOptions> Options;
	Scalability::FQualityLevels Quality;
	struct FVariable
	{
		FString Value;
		EConsoleVariableFlags Priority;
	};
	TMap<FString, FVariable> Variables;
	float InterfaceScale = 1.f;
	FString Language;
	FString Locale;
	TMap<FString, FString> Taken;
};

/**
 * Another player as long as this object lives, new at its start and forgotten with all its files at its end. Everything the game keeps has a place of its own:
 * planets, records, models, photographs, options and keys. The services of a game choose their places when it starts: open the profile first, close the last game
 * before it ends. Two games opened one after the other in the same profile are two launches by the same player.
 */
class EVOLUTION_API FEvoTestProfile
{
public:
	FEvoTestProfile();
	~FEvoTestProfile();
	UE_NONCOPYABLE(FEvoTestProfile);

	/** The application as it was before this profile. */
	const FEvoApplicationState& GetStateBefore() const { return StateBefore; }

private:
	/** Removes every file and folder of this profile among the saves. */
	static void Forget();

	FEvoApplicationState StateBefore;
	FString NameBefore;
	FString KeySlotBefore;
	bool bPlayerFileShutBefore = false;
};

namespace EvoTest
{
	/** Called at module startup, before the game saves its initial settings. */
	void RememberSettingsAtStartup();

	/**
	 * For what plays in the game that is already open (Evolution.Performances.Images): its services chose their places long ago, a test profile would come too late.
	 * The whole process must have been started on a space of its own, with -UserDir=<empty folder>.
	 * Returns what could be lost otherwise. Empty: everything this game writes stays in that space, and nobody has anything there.
	 */
	EVOLUTION_API FString FindExposedData(const UEvoGameInstance& Game);

	/** The rule itself. UserSpace: the folder given on the command line. Places: where the game writes, by name. */
	EVOLUTION_API FString FindExposedData(const FString& UserSpace, const TMap<FString, FString>& Places);
}

#endif
