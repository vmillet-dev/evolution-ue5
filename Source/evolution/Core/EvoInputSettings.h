// Evolution — the keys of the player, kept by Enhanced Input.

#pragma once

#include "CoreMinimal.h"
#include "Core/EvoOptions.h"
#include "InputCoreTypes.h"
#include "UserSettings/EnhancedInputUserSettings.h"
#include "EvoInputSettings.generated.h"

/** What became of a key asked for an action. */
enum class EEvoKeyAnswer : uint8
{
	/** The action answers to it, and the disk knows. */
	Kept,
	/** It already did. */
	Same,
	/** No action of that name can be changed, in the contexts known so far. */
	NoSuchAction,
	/** The key has its use in the game (IsFree). */
	NotFree,
	/** Enhanced Input did not take it: every key is as before. */
	Refused,
	/** The action answers to it until the game closes: the disk did not write it. */
	NotWritten
};

struct FEvoKeyChange
{
	EEvoKeyAnswer Answer = EEvoKeyAnswer::Refused;
	/** For the player (empty: nothing to say). */
	FText Said;
};

/**
 * The keys that can be changed say so on their Input Action (Player Mappable Key Settings): the name written there is how the options, the texts and the tests call them.
 * Their first keys are those of IMC_Planet. DefaultInput.ini gives this class and that context to Enhanced Input, which keeps what the player changes
 * (Saved/SaveGames/EvolutionKeys.sav, a slot of its own for a test profile).
 */
UCLASS()
class EVOLUTION_API UEvoInputSettings : public UEnhancedInputUserSettings
{
	GENERATED_BODY()

public:
	/** Of the player who sees this widget, this controller, this world. Null: nobody holds the keys (tests without a player). */
	static UEvoInputSettings* Get(const UObject* Context);

	/** As the player has it now. Invalid: no such action. */
	FKey GetKey(FName Action) const;
	/** "Next herd". Empty: no such action. */
	FText Does(FName Action) const;
	/** Gives a key to an action. Taken by another one, the two change places. */
	FEvoKeyChange Change(FName Action, const FKey& Key);
	/** The keys of the first day. False: the disk did not write them. */
	bool ResetKeys();
	/** Every action whose key can be changed. */
	TArray<FName> GetActions() const;

#if WITH_EDITOR
	/** The same without a player, from the default mapping contexts of the project (meta GetOptions). */
	UFUNCTION() static TArray<FName> GetActionNames();
#endif

	/** Can it be given to an action? The mouse, the digits, the arrows, Return and Escape keep their place. */
	static bool IsFree(const FKey& Key);
	/** "Space", "Tab", "H". */
	static FText Name(const FKey& Key);
	/** The key of an action, for a text or a tip. */
	static FText Word(const UObject* Context, FName Action);

	/** Keys chosen before Enhanced Input kept them, that no action has taken yet. */
	const TArray<FEvoKeyChoice>& GetFormerKeys() const { return FormerKeys; }

	/** Each context may bring the action an old key waits for. */
	virtual bool RegisterInputMappingContext(const UInputMappingContext* Context) override;
	virtual void SaveSettings() override;

private:
	/** Null: no action of that name can be changed yet. The engine warns about it, and it is an ordinary answer here. */
	const FPlayerKeyMapping* FindMapping(FName Action, EPlayerMappableKeySlot Slot = EPlayerMappableKeySlot::First) const;
	/** One key in one slot. False: Enhanced Input kept another one. */
	bool Give(FName Action, EPlayerMappableKeySlot Slot, const FKey& Key);
	/** Gives the key in memory only: all of the exchange, or nothing. OutSwappedWith: the action that takes the former key. */
	EEvoKeyAnswer Take(FName Action, const FKey& Key, FName& OutSwappedWith);
	/** Writes the keys, then reads the file again. False: the disk holds something else. */
	bool Write();
	/** Written: what the options still hold of the former keys is safe here, they can forget it. */
	bool WriteAndForgetFormer();
	/**
	 * The keys chosen before Enhanced Input kept them stand in the options. They are copied here once, beside the keys, given to their actions as those appear, and leave
	 * the options only when this file has been read again with them. Whatever stops the game in between, the next launch starts over or goes on.
	 */
	void AdoptFormerKeys();

	/** Still waiting for their action, or refused: never dropped without a word. */
	UPROPERTY()
	TArray<FEvoKeyChoice> FormerKeys;

	/** The former keys are here: the options have nothing more to teach. */
	UPROPERTY()
	bool bFormerKeysCopied = false;
};
