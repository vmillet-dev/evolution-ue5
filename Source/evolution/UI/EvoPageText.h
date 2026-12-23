// Evolution — small text helpers shared by the pages of the interface.

#pragma once

#include "CoreMinimal.h"

namespace EvoPageText
{
	/** That many decimals at most, or always. */
	inline FText Rounded(float Value, int32 Digits = 1, bool bAlways = false)
	{
		FNumberFormattingOptions Options;
		Options.MaximumFractionalDigits = Digits;
		if (bAlways) { Options.MinimumFractionalDigits = Digits; }
		return FText::AsNumber(Value, &Options);
	}
	inline FText Lines(const TArray<FText>& Parts) { return FText::Join(FText::FromString(TEXT("\n")), Parts); }
	inline FText Dots(const TArray<FText>& Parts) { return FText::Join(FText::FromString(TEXT(" · ")), Parts); }
	inline FText Commas(const TArray<FText>& Parts) { return FText::Join(NSLOCTEXT("EvoPages", "Comma", ", "), Parts); }
}
