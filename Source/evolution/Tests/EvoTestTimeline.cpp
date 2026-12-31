// Evolution — two lives of the same planet compared all along.

#include "Tests/EvoTestTimeline.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Save/EvoSaveGame.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Tests/EvoTestGame.h"

FString FEvoDivergence::ToString() const
{
	const TCHAR* const PartName = Part == EvoTest::EPart::Life ? TEXT("biologie") : Part == EvoTest::EPart::Rules ? TEXT("règles") : TEXT("récit");
	return FString::Printf(TEXT("entre les pas %lld et %lld, %s, %s"), SameAtStep, DifferentAtStep, PartName, *What);
}

bool FEvoTimeline::Look(FEvoTestGame& Game)
{
	FLook& Now = Looks.AddDefaulted_GetRef();
	Now.Step = Game.Simulation().GetStepCount();
	Now.World.Reset(EvoTest::WriteAndRead(Game));
	return Now.World.IsValid();
}

bool FEvoTimeline::Live(FEvoTestGame& Game, int32 Intervals, int64 StepsEach, const FPace& Pace)
{
	check(StepsEach > 0 && Pace.ImagesPerSecond > 0.f);
	// What an image may spend on the planet is measured on the clock: on a busy computer a step waits for the next one, and what goes by the image sees one image more.
	UEvoSimulationConfig& Config = *Game.Simulation().GetConfig();
	const TGuardValue<float> NoFrameRate(Config.TargetFrameRate, 0.f), WholeImage(Config.FrameBudgetMs, 1e6f);
	if (Looks.IsEmpty() && !Look(Game))
	{
		return false;
	}
	for (int32 Index = 0; Index < Intervals; ++Index)
	{
		const int64 Target = Game.Simulation().GetStepCount() + StepsEach;
		Game.Clock().PauseAtStep(Target);
		Game.Clock().SetTimeSpeed(Pace.Speed);
		// At least one step in ten images, or the clock no longer goes.
		for (int64 Images = 0; Game.Simulation().GetStepCount() < Target; ++Images)
		{
			if (Images > 10 * StepsEach + 100)
			{
				return false;
			}
			Game.Frame(1.f / Pace.ImagesPerSecond);
		}
		if (!Look(Game))
		{
			return false;
		}
	}
	return true;
}

FString FEvoTimeline::FindDifferenceAtEnd(const FEvoTimeline& Other) const
{
	if (Looks.IsEmpty() || Other.Looks.IsEmpty())
	{
		return TEXT("une des deux parties n'a pas été regardée");
	}
	for (const EvoTest::EPart Part : { EvoTest::EPart::Life, EvoTest::EPart::Rules, EvoTest::EPart::Story })
	{
		const FString Found = EvoTest::FindDifference(*Looks.Last().World, *Other.Looks.Last().World, Part);
		if (!Found.IsEmpty())
		{
			return Found;
		}
	}
	return FString();
}

TOptional<FEvoDivergence> FEvoTimeline::FindFirstDivergence(const FEvoTimeline& Other) const
{
	int64 SameAtStep = 0;
	for (int32 Index = 0; Index < FMath::Max(Looks.Num(), Other.Looks.Num()); ++Index)
	{
		FEvoDivergence Out;
		Out.SameAtStep = SameAtStep;
		if (!Looks.IsValidIndex(Index) || !Other.Looks.IsValidIndex(Index) || Looks[Index].Step != Other.Looks[Index].Step)
		{
			Out.DifferentAtStep = Looks.IsValidIndex(Index) ? Looks[Index].Step : Other.Looks[Index].Step;
			Out.What = TEXT("les deux parties n'ont pas été regardées aux mêmes pas");
			return Out;
		}
		Out.DifferentAtStep = Looks[Index].Step;
		for (const EvoTest::EPart Part : { EvoTest::EPart::Life, EvoTest::EPart::Rules, EvoTest::EPart::Story })
		{
			Out.Part = Part;
			Out.What = EvoTest::FindDifference(*Looks[Index].World, *Other.Looks[Index].World, Part);
			if (!Out.What.IsEmpty())
			{
				return Out;
			}
		}
		SameAtStep = Looks[Index].Step;
	}
	return {};
}

#endif
