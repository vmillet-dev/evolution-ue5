// Evolution — numbers and short words shared by the tools: settings of the tray, stakes shown before a gesture.

#pragma once

#include "CoreMinimal.h"
#include "Simulation/EvoWorldEditTypes.h"

namespace EvoPowerWords
{
	FText Number(float Value, int32 Digits = 0);
	/** Always with its sign: "+3", "-0.5". */
	FText Signed(float Value, int32 Digits = 0);
	FText Percent(float Value);
	/** "24°", "+12°". */
	FText Degrees(float Value, bool bSigned = false);
	/** "×1.5". */
	FText Times(float Value);
	/** "3 min", from seconds. */
	FText Minutes(float Seconds);
	/** "For 3 min": what a passing effect is first of all. */
	FText For(float Seconds);

	/** A temperature, a moisture (0 to 1), an altitude (-1 to 1) in a word: "mild", "very dry", "hills". */
	FText HeatWord(float Value);
	FText MoistureWord(float Value);
	FText ReliefWord(float Value);

	FEvoStakesChange Change(const FText& Name, const FText& Before, const FText& After);
	/** On the scale from cold to hot (-30 to 45 degrees). */
	FEvoStakesChange Heat(float Before, float After, const FText& Name = FText::GetEmpty());
	/** On the scale from dry to wet (0 to 1). */
	FEvoStakesChange Moisture(float Before, float After);

	/** Mean of a quantity over the cells of a footprint. */
	float Mean(TConstArrayView<int32> Cells, TFunctionRef<float(int32)> Value);
}
