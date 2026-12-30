// Evolution — the planet behind the main menu, as the pages in front of it know it.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "EvoMenuBackdrop.generated.h"

class UEvoLevelDefinition;
struct FEvoGameSetup;
struct FEvoPlanetModel;

UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class UEvoMenuBackdrop : public UInterface
{
	GENERATED_BODY()
};

/** Kept by the game mode of the menu: the planet the player left, or a young one. The page of a new planet borrows it. */
class EVOLUTION_API IEvoMenuBackdrop
{
	GENERATED_BODY()

public:
	/** Null outside the main menu. */
	static IEvoMenuBackdrop* Get(const UObject* WorldContextObject);

	/** The planet stands there, dressed: it can be shown. */
	virtual bool IsDressed() const = 0;

	/** The planet on the screen becomes this one at once, still, without anybody. Milliseconds it took. */
	virtual float ShowMade(UEvoLevelDefinition* Level, const FEvoGameSetup& Setup, const FEvoPlanetModel& Model) = 0;
	/** Gives it back: the planet left behind the menu, under the night until it is dressed. */
	virtual void ShowLeft() = 0;

	/** The planet comes to the middle of the screen, or goes back beside the menu. Leaving: exactly to the middle, still, as the game will show it. */
	virtual void SetMaking(bool bMaking, bool bLeaving = false) = 0;
};
