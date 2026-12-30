// Evolution — which moments of a planet stay.

#include "Save/EvoRetention.h"

int32 EvoRetention::GetWeight(EEvoMomentKind Kind)
{
	switch (Kind)
	{
	case EEvoMomentKind::Auto:
		return 0;
	case EEvoMomentKind::Left:
		return 1;
	case EEvoMomentKind::Era:
	case EEvoMomentKind::BeforeCold:
		return 2;
	case EEvoMomentKind::Born:
	case EEvoMomentKind::First:
		return 3;
	case EEvoMomentKind::BeforeChange:
	case EEvoMomentKind::BeforeRestart:
	case EEvoMomentKind::BeforeReturn:
		return 4;
	default:
		return 5;
	}
}

namespace
{
	/** The same world as the new one: time is stopped, or nothing lives any more. */
	bool IsSameKeptWorld(const FEvoMomentCard& Moment, const FEvoMomentCard& New)
	{
		return Moment.Number != New.Number && Moment.Setup.GameId == New.Setup.GameId && (Moment.Seconds == New.Seconds || (Moment.Individuals == 0 && New.Individuals == 0));
	}

	/** The next of those kept by themselves to leave: the world kept again takes the place of the one before, never that of an earlier day. */
	int32 FindTurningMoment(const TArray<FEvoMomentCard>& Moments)
	{
		const FEvoMomentCard& New = Moments.Last();
		if (EvoRetention::KeepsItself(New))
		{
			const int32 Same = Moments.IndexOfByPredicate([&New](const FEvoMomentCard& One) { return EvoRetention::KeepsItself(One) && IsSameKeptWorld(One, New); });
			if (Same != INDEX_NONE)
			{
				return Same;
			}
		}
		return Moments.IndexOfByPredicate(&EvoRetention::KeepsItself);
	}

	/** The lightest, then the one closest in time to a neighbour, then the oldest. INDEX_NONE: none may leave. */
	int32 FindLightestMoment(const TArray<FEvoMomentCard>& Moments)
	{
		const int32 Before = Moments.FindLastByPredicate([](const FEvoMomentCard& One) { return FEvoPlanetEntry::IsBefore(One.Kind); });
		int32 Lightest = INDEX_NONE;
		float LightestGap = 0.f;
		for (int32 Index = 0; Index < Moments.Num() - 1; ++Index)
		{
			if (Index == Before)
			{
				continue;
			}
			float Gap = MAX_flt;
			for (int32 Other = 0; Other < Moments.Num(); ++Other)
			{
				if (Other != Index && Moments[Other].Setup.GameId == Moments[Index].Setup.GameId)
				{
					Gap = FMath::Min(Gap, FMath::Abs(Moments[Other].Seconds - Moments[Index].Seconds));
				}
			}
			const bool bLighter = Lightest == INDEX_NONE || Moments[Index].Weight < Moments[Lightest].Weight || (Moments[Index].Weight == Moments[Lightest].Weight && Gap < LightestGap);
			if (bLighter)
			{
				Lightest = Index;
				LightestGap = Gap;
			}
		}
		return Lightest;
	}
}

TArray<int32> EvoRetention::ChooseLeaving(const FEvoPlanetEntry& Planet)
{
	TArray<int32> Out;
	TArray<FEvoMomentCard> Moments = Planet.Moments;
	auto Leave = [&Out, &Moments](int32 Index)
	{
		Out.Add(Moments[Index].Number);
		Moments.RemoveAt(Index);
	};
	for (int32 Turning = Moments.FilterByPredicate(&KeepsItself).Num(); Turning > MaxTurning; --Turning)
	{
		Leave(FindTurningMoment(Moments));
	}
	while (Moments.Num() > MaxMoments)
	{
		const int32 Lightest = FindLightestMoment(Moments);
		if (Lightest == INDEX_NONE)
		{
			break;
		}
		Leave(Lightest);
	}
	return Out;
}

TArray<EvoRetention::FPlace> EvoRetention::ChooseForRoom(TConstArrayView<FEvoPlanetEntry> Planets, TFunctionRef<bool(int64)> IsEnough)
{
	struct FCandidate
	{
		FPlace Place;
		int64 Bytes;
		FDateTime SavedAt;
	};
	TArray<FCandidate> Candidates;
	for (const FEvoPlanetEntry& Planet : Planets)
	{
		for (int32 Index = 0; Index < Planet.Moments.Num() - 1; ++Index)
		{
			const FEvoMomentCard& Moment = Planet.Moments[Index];
			if (KeepsItself(Moment))
			{
				Candidates.Add({ { Planet.Id, Moment.Number }, Moment.Bytes, Moment.SavedAt });
			}
		}
	}
	Candidates.StableSort([](const FCandidate& A, const FCandidate& B) { return A.SavedAt < B.SavedAt; });

	TArray<FPlace> Out;
	int64 Freed = 0;
	for (const FCandidate& One : Candidates)
	{
		Out.Add(One.Place);
		Freed += One.Bytes;
		if (IsEnough(Freed))
		{
			return Out;
		}
	}
	return {};
}
