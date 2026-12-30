// Evolution — the planet behind the main menu.

#include "UI/EvoMenuBackdrop.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"

IEvoMenuBackdrop* IEvoMenuBackdrop::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? Cast<IEvoMenuBackdrop>(World->GetAuthGameMode()) : nullptr;
}
