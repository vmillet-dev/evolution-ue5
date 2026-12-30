// Evolution — what the player has set for good, cell by cell.

#include "Simulation/EvoCellLevers.h"
#include "Simulation/EvoGameSetup.h"
#include "Simulation/EvoWorldFields.h"

namespace
{
	const FName WindId(TEXT("Wind")), WeatherId(TEXT("Weather"));
	const FString GroundPrefix(TEXT("Ground."));

	/** Highest lasting wind factor: a corridor where it blows three times as hard. */
	constexpr float MaxWind = 3.f;
	/** Closer than that, the target is reached. */
	constexpr float Close = 0.01f;

	float GetStep(TConstArrayView<float> Weights, int32 Index, float Share)
	{
		return FMath::Clamp(Share * (Weights.IsValidIndex(Index) ? Weights[Index] : 1.f), 0.f, 1.f);
	}

	void MoveTowards(TArray<float>& Layer, TConstArrayView<int32> Cells, TConstArrayView<float> Weights, float Target, float Share)
	{
		for (int32 Index = 0; Index < Cells.Num(); ++Index)
		{
			if (!Layer.IsValidIndex(Cells[Index]))
			{
				continue;
			}
			const float Step = GetStep(Weights, Index, Share);
			float& Value = Layer[Cells[Index]];
			Value += (Target - Value) * Step;
			if (FMath::Abs(Value - Target) < Close && Step > 0.f)
			{
				Value = Target;
			}
		}
	}

	bool IsNeutral(const TArray<float>& Layer, float Neutral)
	{
		return !Layer.ContainsByPredicate([Neutral](float Value) { return Value != Neutral; });
	}

	/** Moves a layer that only exists while it says something. */
	void MoveLayer(TArray<float>& Layer, float Neutral, int32 NumCells, TConstArrayView<int32> Cells, TConstArrayView<float> Weights, float Target, float Share)
	{
		if (Layer.IsEmpty())
		{
			Layer.Init(Neutral, NumCells);
		}
		MoveTowards(Layer, Cells, Weights, Target, Share);
		if (IsNeutral(Layer, Neutral))
		{
			Layer.Reset();
		}
	}
}

void FEvoCellLevers::MoveWind(int32 NumCells, TConstArrayView<int32> Cells, TConstArrayView<float> Weights, float Target, float Share)
{
	MoveLayer(Wind, 1.f, NumCells, Cells, Weights, FMath::Clamp(Target, 0.f, MaxWind), Share);
}

void FEvoCellLevers::MoveWeather(int32 NumCells, TConstArrayView<int32> Cells, TConstArrayView<float> Weights, float Target, float Share)
{
	MoveLayer(Weather, 0.f, NumCells, Cells, Weights, FMath::Clamp(Target, -1.f, 1.f), Share);
}

void FEvoCellLevers::PaintGround(int32 NumCells, int32 NumKinds, TConstArrayView<int32> Cells, TConstArrayView<float> Weights, int32 Kind, float Amount, float Share)
{
	if (Ground.Num() != NumKinds)
	{
		Ground.SetNum(NumKinds);
	}
	if (Kind != INDEX_NONE && Ground[Kind].IsEmpty())
	{
		Ground[Kind].Init(0.f, NumCells);
	}
	const float Target = FMath::Clamp(Amount, 0.f, 1.f);
	for (int32 Index = 0; Index < Cells.Num(); ++Index)
	{
		const int32 Cell = Cells[Index];
		const float Step = GetStep(Weights, Index, Share);
		if (Cell < 0 || Cell >= NumCells || Step <= 0.f)
		{
			continue;
		}
		float Others = 0.f;
		for (int32 Each = 0; Each < NumKinds; ++Each)
		{
			if (Ground[Each].IsEmpty())
			{
				continue;
			}
			// The painted kind moves towards its share, the others give way to it (or to nature, with no kind).
			const float Goal = Each == Kind ? Target : 0.f;
			float& Paint = Ground[Each][Cell];
			Paint = Each == Kind ? Paint + (Target - Paint) * Step : Paint * (1.f - Step);
			if (FMath::Abs(Paint - Goal) < Close)
			{
				Paint = Goal;
			}
			Others += Each != Kind ? Paint : 0.f;
		}
		// Never more than the whole cell: what the painted kind holds comes first.
		const float Room = 1.f - (Kind != INDEX_NONE ? Ground[Kind][Cell] : 0.f);
		for (int32 Each = 0; Each < NumKinds && Others > Room && Others > 0.f; ++Each)
		{
			if (Each != Kind && !Ground[Each].IsEmpty())
			{
				Ground[Each][Cell] *= Room / Others;
			}
		}
	}
	// Kinds given back to nature everywhere are dropped, then the list itself.
	for (TArray<float>& Paint : Ground)
	{
		if (IsNeutral(Paint, 0.f))
		{
			Paint.Reset();
		}
	}
	if (!Ground.ContainsByPredicate([](const TArray<float>& Paint) { return !Paint.IsEmpty(); }))
	{
		Ground.Reset();
	}
}

void FEvoCellLevers::Clear()
{
	Wind.Reset();
	Weather.Reset();
	Ground.Reset();
}

void FEvoCellLevers::Capture(TConstArrayView<FEvoSubstrateKind> Kinds, TArray<FEvoModelLayer>& Out) const
{
	Out.Reset();
	auto Add = [&Out](FName Id, const TArray<float>& Values)
	{
		if (!Values.IsEmpty())
		{
			FEvoModelLayer& Layer = Out.AddDefaulted_GetRef();
			Layer.Id = Id;
			Layer.Values = Values;
		}
	};
	Add(WindId, Wind);
	Add(WeatherId, Weather);
	for (int32 Kind = 0; Kind < FMath::Min(Ground.Num(), Kinds.Num()); ++Kind)
	{
		Add(FName(*(GroundPrefix + Kinds[Kind].Id.ToString())), Ground[Kind]);
	}
}

void FEvoCellLevers::Restore(TConstArrayView<FEvoSubstrateKind> Kinds, TConstArrayView<FEvoModelLayer> In, int32 NumCells)
{
	Clear();
	for (const FEvoModelLayer& Layer : In)
	{
		if (Layer.Values.Num() != NumCells)
		{
			continue;
		}
		if (Layer.Id == WindId)
		{
			Wind = Layer.Values;
		}
		else if (Layer.Id == WeatherId)
		{
			Weather = Layer.Values;
		}
		else if (const FString Id = Layer.Id.ToString(); Id.StartsWith(GroundPrefix))
		{
			const FName Name(*Id.RightChop(GroundPrefix.Len()));
			const int32 Kind = Kinds.IndexOfByPredicate([Name](const FEvoSubstrateKind& One) { return One.Id == Name; });
			if (Kind != INDEX_NONE)
			{
				Ground.SetNum(Kinds.Num());
				Ground[Kind] = Layer.Values;
			}
		}
	}
}
