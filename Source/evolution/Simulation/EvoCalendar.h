// Evolution — the sky of a planet: its days, its years, its seasons, and where it stands in them at any step.

#pragma once

#include "CoreMinimal.h"
#include "Simulation/EvoWorldFields.h"

class UEvoSimulationConfig;

/**
 * Lengths and tilt come from the rules of the game, or from the levers of the player once they have touched them. A pure function of the step: the same answer
 * whoever asks and whenever, so that a tale can date what happened an hour ago and a tool can show a year that nobody has lived yet.
 */
class EVOLUTION_API FEvoCalendar
{
public:
	/** Rules it falls back on. Kept alive by whoever owns the calendar; null: the values below. */
	void Follow(const UEvoSimulationConfig* InRules) { Rules = InRules; }

	/** Degrees the sun swings over a year (0: no seasons). */
	float GetTilt() const;
	float GetDaySeconds() const;
	float GetYearSeconds() const;

	/** Seconds at a step, from the count of the steps and never from a sum: the same step always gives the same moment. */
	double GetTime(int64 Step) const;
	/** Step nearest to a time in seconds. */
	int64 GetStepAt(float Time) const;
	/** Years gone at a step. */
	double GetYears(int64 Step) const;
	/** Share of its year at a step (0..1, from the first day of spring in the north). */
	float GetYearPhase(int64 Step) const { return static_cast<float>(FMath::Frac(GetYears(Step))); }
	/** Year it is in at a step (1: the first). */
	int32 GetYear(int64 Step) const { return 1 + FMath::Max(0, FMath::FloorToInt32(GetYears(Step))); }
	/** Angle of the sun around the axis, in degrees. */
	float GetSunAngle(float Time) const;
	/** Growth of the plants at a moment of the year for a tilt of the seasons (1: as without them), at a distance from their equator (sine of the latitude). */
	float GetGrowth(float Side, float YearPhase, float Tilt) const;

	/**
	 * The player sets the sky (a value at 0 or below, for the tilt below 0: that of the rules). The sun and the year stay where they are, and the planet in the year
	 * it was in: the shifts absorb the change of length.
	 */
	void SetLevers(float SeasonTilt, float DaySeconds, float YearSeconds, int64 Step, float Time);
	/** A planet begins in the middle of the morning of a place, known by its angle around the axis of the sun, in degrees. */
	void BeginInTheMorning(double Angle);
	/** As they were saved. */
	void RestoreLevers(const FEvoSkyLevers& Saved) { Levers = Saved; }
	const FEvoSkyLevers& GetLevers() const { return Levers; }
	/** Has the player chosen a tilt or a length? */
	bool IsChosen() const { return Levers.SeasonTilt >= 0.f || Levers.DaySeconds > 0.f || Levers.YearSeconds > 0.f; }

private:
	const UEvoSimulationConfig* Rules = nullptr;
	FEvoSkyLevers Levers;
};
