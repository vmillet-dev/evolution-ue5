// Evolution — two lives of the same planet compared all along, not only at their end.

#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Tests/EvoTestCompare.h"
#include "UObject/StrongObjectPtr.h"

class FEvoTestGame;
class UEvoSaveGame;
enum class EEvoTimeSpeed : uint8;

/** Where two lives part: between which steps, in what part of the game, and which value of whom. */
struct FEvoDivergence
{
	/** The last step at which they were the same, and the first at which they were seen to differ. */
	int64 SameAtStep = 0;
	int64 DifferentAtStep = 0;
	EvoTest::EPart Part = EvoTest::EPart::Life;
	/** "Simulation.Creatures[12, Id 41].ThinkTimer : attendu 0.300000, obtenu 0.400000". */
	FString What;

	FString ToString() const;
};

/**
 * A game looked at every so many steps, each time as a file would keep it. A difference that comes and goes before the end is found, with the interval in which it came.
 * Time goes by as it does for a player: image after image, whatever their length, with everything of the world that lives on images (the director, the goals, the powers).
 */
class FEvoTimeline
{
public:
	struct FPace
	{
		EEvoTimeSpeed Speed;
		float ImagesPerSecond;
	};

	/**
	 * Lives that many intervals of StepsEach steps. The first look of all is that of the world as it is given; called again, it goes on after the last one.
	 * False: the clock of the game stopped, or its world cannot be written.
	 */
	bool Live(FEvoTestGame& Game, int32 Intervals, int64 StepsEach, const FPace& Pace);

	/** Not set: the two lives are the same at each look, in the three parts. */
	TOptional<FEvoDivergence> FindFirstDivergence(const FEvoTimeline& Other) const;
	/** What a comparison of the two last worlds alone would say. Empty: they are the same. */
	FString FindDifferenceAtEnd(const FEvoTimeline& Other) const;

	int32 Num() const { return Looks.Num(); }

private:
	struct FLook
	{
		int64 Step = 0;
		TStrongObjectPtr<UEvoSaveGame> World;
	};

	bool Look(FEvoTestGame& Game);

	TArray<FLook> Looks;
};

#endif
