// Evolution — small text helpers shared by the pages of the book.

#pragma once

#include "CoreMinimal.h"
#include "Narrative/EvoJournalSubsystem.h"

namespace EvoBookText
{
	inline FText At(float Seconds) { return UEvoJournalSubsystem::FormatSimTime(Seconds); }
	inline FText Joined(const TArray<FText>& Parts) { return FText::Join(FText::FromString(TEXT(" · ")), Parts); }
	/** Identifiers: no thousands separator. */
	inline FText Id(int32 Value) { return FText::AsNumber(Value, &FNumberFormattingOptions::DefaultNoGrouping()); }
	inline FText Rounded(float Value, int32 Decimals = 1)
	{
		FNumberFormattingOptions Options;
		Options.MaximumFractionalDigits = Decimals;
		return FText::AsNumber(Value, &Options);
	}
}
