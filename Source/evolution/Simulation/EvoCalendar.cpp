// Evolution — the sky of a planet.

#include "Simulation/EvoCalendar.h"
#include "Simulation/EvoSimulationConfig.h"

namespace
{
	/** Shortest day and shortest year, in seconds: the sun and the seasons stay readable. */
	constexpr float ShortestDay = 10.f;
	constexpr float ShortestYear = 60.f;
	constexpr float SteepestTilt = 40.f;
	/** Where the sun stands when a planet begins, in degrees, before its shift. */
	constexpr float FirstMorning = 35.f;
}

float FEvoCalendar::GetTilt() const
{
	return Levers.SeasonTilt >= 0.f ? Levers.SeasonTilt : Rules ? Rules->Fields.Calendar.SeasonTilt : 0.f;
}

float FEvoCalendar::GetDaySeconds() const
{
	return Levers.DaySeconds > 0.f ? Levers.DaySeconds : Rules ? Rules->DaySeconds : 300.f;
}

float FEvoCalendar::GetYearSeconds() const
{
	return Levers.YearSeconds > 0.f ? Levers.YearSeconds : Rules ? Rules->Fields.Calendar.YearSeconds : 1800.f;
}

double FEvoCalendar::GetTime(int64 Step) const
{
	return static_cast<double>(Step) / FMath::Max(1, Rules ? Rules->StepsPerSecond : 1);
}

int64 FEvoCalendar::GetStepAt(float Time) const
{
	return Rules ? FMath::RoundToInt64(static_cast<double>(FMath::Max(Time, 0.f)) / Rules->GetStepDuration()) : 0;
}

double FEvoCalendar::GetYears(int64 Step) const
{
	return GetTime(Step) / FMath::Max(ShortestYear, GetYearSeconds()) + Levers.YearShift;
}

float FEvoCalendar::GetSunAngle(float Time) const
{
	if (Levers.DayShift != 0.0)
	{
		return static_cast<float>(FMath::Fmod(static_cast<double>(FirstMorning) + 360.0 * Time / FMath::Max(ShortestDay, GetDaySeconds()) + Levers.DayShift, 360.0));
	}
	return FMath::Fmod(FirstMorning + 360.f * Time / FMath::Max(ShortestDay, GetDaySeconds()), 360.f);
}

float FEvoCalendar::GetGrowth(float Side, float YearPhase, float Tilt) const
{
	if (!Rules)
	{
		return 1.f;
	}
	const FEvoCalendarSettings& Seasons = Rules->Fields.Calendar;
	return FMath::Max(0.05f, 1.f + Seasons.GrowthSwing * Side * FMath::Sin(2.f * UE_PI * YearPhase) * Tilt / FMath::Max(1.f, Seasons.ReferenceTilt));
}

void FEvoCalendar::BeginInTheMorning(double Angle)
{
	// The sun shines from the other side of its angle. It rises a quarter of a turn before its highest point.
	constexpr double BeforeNoon = 50.0;
	Levers.DayShift = FMath::Fmod(Angle + 180.0 - BeforeNoon - FirstMorning, 360.0);
}

void FEvoCalendar::SetLevers(float SeasonTilt, float DaySeconds, float YearSeconds, int64 Step, float Time)
{
	if (!Rules)
	{
		return;
	}
	// Angle = first morning + 360 t / day + shift, phase = t / year + shift: the same just before and just after the change of length.
	const double SunTime = Time, YearTime = GetTime(Step);
	const double OldDay = FMath::Max(ShortestDay, GetDaySeconds()), OldYear = FMath::Max(ShortestYear, GetYearSeconds());
	Levers.SeasonTilt = SeasonTilt >= 0.f ? FMath::Min(SeasonTilt, SteepestTilt) : -1.f;
	Levers.DaySeconds = DaySeconds > 0.f ? FMath::Max(ShortestDay, DaySeconds) : 0.f;
	Levers.YearSeconds = YearSeconds > 0.f ? FMath::Max(ShortestYear, YearSeconds) : 0.f;
	// A lever set to the value of the rules is no lever: the game reads as untouched, apart from the shifts already taken.
	if (Levers.SeasonTilt == Rules->Fields.Calendar.SeasonTilt)
	{
		Levers.SeasonTilt = -1.f;
	}
	if (Levers.DaySeconds == Rules->DaySeconds)
	{
		Levers.DaySeconds = 0.f;
	}
	if (Levers.YearSeconds == Rules->Fields.Calendar.YearSeconds)
	{
		Levers.YearSeconds = 0.f;
	}
	const double NewDay = FMath::Max(ShortestDay, GetDaySeconds()), NewYear = FMath::Max(ShortestYear, GetYearSeconds());
	if (NewDay != OldDay)
	{
		Levers.DayShift = FMath::Fmod(Levers.DayShift + 360.0 * SunTime * (1.0 / OldDay - 1.0 / NewDay), 360.0);
	}
	if (NewYear != OldYear)
	{
		// Whole years too: the planet stays in the year it was in.
		Levers.YearShift += YearTime * (1.0 / OldYear - 1.0 / NewYear);
	}
}
