// Evolution — the keys of the game: what they do, how they are called, how the player changes them.

#pragma once

#include "CoreMinimal.h"
// The whole class, not its name: the shape of a pointer to a member depends on it.
#include "Core/EvoInputConfig.h"
#include "InputCoreTypes.h"

class UInputAction;
class UInputMappingContext;

/** The one place where a key is read, for the game as for the texts that name it. */
namespace EvoKeys
{
	struct FAction
	{
		FName Id;
		/** "Next herd". */
		FText Does;
		FKey Preset;
		TObjectPtr<UInputAction> UEvoInputConfig::* Bound = nullptr;
	};
	/** Those that can be changed, in the order of the page. */
	EVOLUTION_API const TArray<FAction>& GetAll();
	const FAction* Find(FName Id);

	/** Chosen by the player, or the one of the first day. */
	EVOLUTION_API FKey Get(FName Id);
	/** "Space", "Tab", "H". */
	EVOLUTION_API FText Word(FName Id);
	EVOLUTION_API FText Name(const FKey& Key);
	/** Can it be given to an action? The mouse, the digits, the arrows and Escape keep their place. */
	EVOLUTION_API bool IsFree(const FKey& Key);
	/** Taken by another action, the two change places. Returns what is to be said (empty: nothing). */
	EVOLUTION_API FText Change(FName Id, const FKey& Key);

	/** The keys of the project with those of the player in their place: a copy, the asset is never touched. */
	EVOLUTION_API UInputMappingContext* MakeContext(UObject* Outer, const UEvoInputConfig& Config);
}
