// Evolution — how the player likes to read the pages.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "EvoReadingHabits.generated.h"

class UEvoPageWidget;

/**
 * The pages the player reads in numbers rather than in words. Remembered from one planet to the next until the game closes, like where one left a book: it is
 * neither an option nor a part of the game played.
 */
UCLASS()
class EVOLUTION_API UEvoReadingHabits : public ULocalPlayerSubsystem
{
	GENERATED_BODY()

public:
	/** Of the player in front of this page. Null: nobody is. */
	static UEvoReadingHabits* Get(const UEvoPageWidget& Page);

	bool ReadsNumbers(const UEvoPageWidget& Page) const;
	void KeepNumbers(const UEvoPageWidget& Page, bool bNumbers);

private:
	/** Classes of these pages. */
	TSet<FName> InNumbers;
};
