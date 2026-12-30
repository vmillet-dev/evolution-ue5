// Evolution — the keys of the player, kept by Enhanced Input.

#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "UserSettings/EnhancedInputUserSettings.h"
#include "EvoInputSettings.generated.h"

/**
 * The keys that can be changed say so on their Input Action (Player Mappable Key Settings): the name written there is how the options, the texts and the tests call them.
 * Their first keys are those of IMC_Planet. DefaultInput.ini gives this class and that context to Enhanced Input, which writes what the player changes
 * (Saved/SaveGames/EvolutionKeys.sav).
 */
UCLASS()
class EVOLUTION_API UEvoInputSettings : public UEnhancedInputUserSettings
{
	GENERATED_BODY()

public:
	/** Of the player who sees this widget, this controller, this world. Null: nobody holds the keys (tests without a screen). */
	static UEvoInputSettings* Get(const UObject* Context);

	/** As the player has it now. Invalid: no such action. */
	FKey GetKey(FName Action) const;
	/** "Next herd". Empty: no such action. */
	FText Does(FName Action) const;
	/** Gives a key to an action. Taken by another one, the two change places. Returns what is to be said (empty: nothing). */
	FText Change(FName Action, const FKey& Key);
	void ResetKeys();
	/** Every action whose key can be changed. */
	TArray<FName> GetActions() const;

	/** Can it be given to an action? The mouse, the digits, the arrows, Return and Escape keep their place. */
	static bool IsFree(const FKey& Key);
	/** "Space", "Tab", "H". */
	static FText Name(const FKey& Key);
	/** The key of an action, for a text or a tip. */
	static FText Word(const UObject* Context, FName Action);

	virtual bool RegisterInputMappingContext(const UInputMappingContext* Context) override;
	/** Nothing is written by a run that is not the player's. */
	virtual void SaveSettings() override;
	virtual void AsyncSaveSettings() override;

private:
	void Give(FName Action, EPlayerMappableKeySlot Slot, const FKey& Key);
};
