// Evolution — the results of the games: which one is better, and which ones are kept.

#include "Save/EvoRecords.h"

bool FEvoGameRecord::IsBetterThan(const FEvoGameRecord& Other) const
{
	const bool bWon = Outcome == EEvoGameOutcome::Won, bOtherWon = Other.Outcome == EEvoGameOutcome::Won;
	if (bWon != bOtherWon)
	{
		return bWon;
	}
	if (bWon)
	{
		return EndMinutes < Other.EndMinutes;
	}
	return BestSpecies != Other.BestSpecies ? BestSpecies > Other.BestSpecies : BestIndividuals > Other.BestIndividuals;
}

void FEvoRecordBook::Trim()
{
	// From the newest to the oldest. The best game of a start is the first one that no other from there beats.
	TArray<bool> Best, Gone;
	Best.Init(true, Games.Num());
	Gone.Init(false, Games.Num());
	int32 Left = Games.Num();
	for (int32 I = Games.Num() - 1; I >= 0; --I)
	{
		int32 Newer = 0;
		for (int32 J = 0; J < Games.Num(); ++J)
		{
			if (J == I || !Games[J].SameStart(Games[I]))
			{
				continue;
			}
			Best[I] &= !Games[J].IsBetterThan(Games[I]) && (J > I || Games[I].IsBetterThan(Games[J]));
			// Those already kept from there, the best one apart: it has a place of its own.
			Newer += J > I && !Gone[J] && !Best[J];
		}
		if (!Best[I] && Newer >= MaxPerStart - 1)
		{
			Gone[I] = true;
			--Left;
		}
	}
	// Too many starts: the oldest games go, the best of each start last.
	for (const bool bBestToo : { false, true })
	{
		for (int32 I = 0; I < Games.Num() && Left > MaxGames; ++I)
		{
			if (!Gone[I] && (bBestToo || !Best[I]))
			{
				Gone[I] = true;
				--Left;
			}
		}
	}
	int32 Index = 0;
	Games.RemoveAll([&Gone, &Index](const FEvoGameRecord&) { return Gone[Index++]; });
}
