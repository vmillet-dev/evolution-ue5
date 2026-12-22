// Evolution — checks of the interface refresh, run through evo.CheckUI.

#pragma once

#include "CoreMinimal.h"

class UEvoHUDWidget;

#if !UE_BUILD_SHIPPING
namespace EvoInterfaceTests
{
	/** Runs one check by name (first argument). False if the name is not one of them. */
	bool Run(const TArray<FString>& Args, UEvoHUDWidget& Hud, bool& bPassed);
}
#endif
