// Evolution — what a place says of itself: a conclusion first, then what to check it with.

#pragma once

#include "CoreMinimal.h"
#include "Core/EvoTypes.h"
#include "Simulation/EvoWorldEditTypes.h"

class UEvoSimulationSubsystem;
struct FEvoCreature;

/** Reading of a cell for the interface. Observation only. */
struct FEvoPlaceReading
{
	/** An environment factor: its value, the same in a word, its place on a scale of colours. */
	struct FGauge
	{
		FText Value;
		FText Word;
		float Place = 0.5f;
		EEvoReadingScale Scale = EEvoReadingScale::None;
		FName Factor;
	};
	struct FFood
	{
		FName Id;
		/** "fruit (canopy)" when it is not lying on the ground. */
		FText Name;
	};

	/** "Too dry for grass". */
	FText Title;
	/** "Desert, and it is warming up". */
	FText Where;
	TArray<FGauge> Gauges;
	/** What the map shown says here (empty: nothing more than the gauges). */
	FText Lens;
	/** Richest first. */
	TArray<FFood> Foods;
	/** "3 animals here, 1 hunter". */
	FText Living;
	/** What the player set for good, what is passing, what the laboratory tests. */
	FText Effects;
};

namespace EvoPlace
{
	/** Map: the one shown. */
	FEvoPlaceReading Read(const UEvoSimulationSubsystem& Simulation, int32 Cell, const FEvoHeatmapLayer* Map = nullptr);

	/** Could an animal live there as it is: a layer open to its body, no harm, and more to eat than it burns (prey, for a hunter). */
	bool CouldLive(const UEvoSimulationSubsystem& Simulation, const FEvoCreature& Animal, int32 Cell);

	/** Every figure of a cell, in lines: development commands and checks. */
	FText Describe(const UEvoSimulationSubsystem& Simulation, int32 Cell);

	/** Lasting settings, passing effects and experiments of a cell, kept apart. */
	FText DescribeEffects(const UEvoSimulationSubsystem& Simulation, int32 Cell);
}
