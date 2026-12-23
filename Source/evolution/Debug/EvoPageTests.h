// Evolution — checks of the full pages of the interface (sheets, book, menus, great moments), run through evo.CheckUI.

#pragma once

#include "CoreMinimal.h"

class UEvoHUDWidget;

#if !UE_BUILD_SHIPPING
namespace EvoPageTests
{
	/** Runs one check by name (first argument). False if the name is not one of them. OutWhy: what is wrong (empty: passed). */
	bool Run(const TArray<FString>& Args, UEvoHUDWidget& Hud, FString& OutWhy);
	/** Those of the comparison (EvoCompareTests.cpp). */
	bool RunCompare(const TArray<FString>& Args, UEvoHUDWidget& Hud, FString& OutWhy);
	/** Those of the book (EvoBookTests.cpp). */
	bool RunBook(const TArray<FString>& Args, UEvoHUDWidget& Hud, FString& OutWhy);
}
#endif
