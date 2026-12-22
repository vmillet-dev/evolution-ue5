// Evolution — levers of the world (phase 7E-3, Docs/PHASE_7_MONDE.md): the sky and the calendar, and per cell a lasting wind,
// a weather tendency and a painted ground. The player changes the milieu the living read, never a lineage. Untouched levers
// leave a game exactly as before them (checksum, bench, print of the models of planets).

#include "Simulation/EvoSimulationSubsystem.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Planet/EvoHexGrid.h"

namespace EvoLeversPrivate
{
	static const FName WindId(TEXT("Wind")), WeatherId(TEXT("Weather"));
	static const FString GroundPrefix(TEXT("Ground."));

	/** Highest lasting wind factor (a corridor where it blows three times as hard). */
	static constexpr float MaxWind = 3.f;

	/** Moves a layer towards a target by Share x weight per cell, snapping the last hundredth. */
	static void MoveTowards(TArray<float>& Layer, TConstArrayView<int32> Cells, TConstArrayView<float> Weights, float Target, float Share)
	{
		for (int32 Index = 0; Index < Cells.Num(); ++Index)
		{
			if (!Layer.IsValidIndex(Cells[Index])) { continue; }
			const float Step = FMath::Clamp(Share * (Weights.IsValidIndex(Index) ? Weights[Index] : 1.f), 0.f, 1.f);
			float& Value = Layer[Cells[Index]];
			Value += (Target - Value) * Step;
			if (FMath::Abs(Value - Target) < 0.01f && Step > 0.f) { Value = Target; }
		}
	}

	/** True when every cell holds the neutral value: the layer is dropped and the world reads untouched again. */
	static bool IsNeutral(const TArray<float>& Layer, float Neutral)
	{
		return !Layer.ContainsByPredicate([Neutral](float V) { return V != Neutral; });
	}
}

// ------------------------------------------------------------------------------------------------ Sky and calendar

float UEvoSimulationSubsystem::GetSeasonTilt() const
{
	return SkyLevers.SeasonTilt >= 0.f ? SkyLevers.SeasonTilt : (Config ? Config->Fields.Calendar.SeasonTilt : 0.f);
}

float UEvoSimulationSubsystem::GetDaySeconds() const
{
	return SkyLevers.DaySeconds > 0.f ? SkyLevers.DaySeconds : (Config ? Config->DaySeconds : 300.f);
}

float UEvoSimulationSubsystem::GetYearSeconds() const
{
	return SkyLevers.YearSeconds > 0.f ? SkyLevers.YearSeconds : (Config ? Config->Fields.Calendar.YearSeconds : 1800.f);
}

int64 UEvoSimulationSubsystem::GetStepAt(float Time) const { return Config ? FMath::RoundToInt64(double(FMath::Max(Time, 0.f)) / Config->GetStepDuration()) : 0; }

double UEvoSimulationSubsystem::GetYears(int64 Step) const
{
	return GetFieldTime(Step) / FMath::Max(60.f, GetYearSeconds()) + SkyLevers.YearShift;
}

float UEvoSimulationSubsystem::GetYearPhase(int64 Step) const
{
	return static_cast<float>(FMath::Frac(GetYears(Step)));
}

float UEvoSimulationSubsystem::GetSeasonGrowth(float Side, float YearPhase, float Tilt) const
{
	if (!Config) { return 1.f; }
	const FEvoCalendarSettings& Calendar = Config->Fields.Calendar;
	return FMath::Max(0.05f, 1.f + Calendar.GrowthSwing * Side * FMath::Sin(2.f * UE_PI * YearPhase) * Tilt / FMath::Max(1.f, Calendar.ReferenceTilt));
}

void UEvoSimulationSubsystem::SetSky(float SeasonTilt, float DaySeconds, float YearSeconds)
{
	if (!Config) { return; }
	// The sun and the year stay where they are: angle = 35 + 360 t / day + shift, phase = t / year + shift, the same just
	// before and just after the change of length.
	const double SunTime = GetSimTime();
	const double YearTime = GetFieldTime(StepCount);
	const double OldDay = FMath::Max(10.f, GetDaySeconds());
	const double OldYear = FMath::Max(60.f, GetYearSeconds());
	SkyLevers.SeasonTilt = SeasonTilt >= 0.f ? FMath::Min(SeasonTilt, 40.f) : -1.f;
	SkyLevers.DaySeconds = DaySeconds > 0.f ? FMath::Max(10.f, DaySeconds) : 0.f;
	SkyLevers.YearSeconds = YearSeconds > 0.f ? FMath::Max(60.f, YearSeconds) : 0.f;
	// A lever set to the config's value is no lever: the game reads as untouched (apart from shifts already taken).
	if (SkyLevers.SeasonTilt == Config->Fields.Calendar.SeasonTilt) { SkyLevers.SeasonTilt = -1.f; }
	if (SkyLevers.DaySeconds == Config->DaySeconds) { SkyLevers.DaySeconds = 0.f; }
	if (SkyLevers.YearSeconds == Config->Fields.Calendar.YearSeconds) { SkyLevers.YearSeconds = 0.f; }
	const double NewDay = FMath::Max(10.f, GetDaySeconds());
	const double NewYear = FMath::Max(60.f, GetYearSeconds());
	if (NewDay != OldDay) { SkyLevers.DayShift = FMath::Fmod(SkyLevers.DayShift + 360.0 * SunTime * (1.0 / OldDay - 1.0 / NewDay), 360.0); }
	// Whole years are kept too: the planet stays in the year it was in.
	if (NewYear != OldYear) { SkyLevers.YearShift += YearTime * (1.0 / OldYear - 1.0 / NewYear); }
	++ExperimentVersion;
	if (!WorldFields.IsReady()) { return; }
	// At their own step, like a gesture on the relief: the sun of this step, the wind of its last update, the light.
	UpdateSun(StepCount);
	const int64 WindStep = WorldFields.LastStep[static_cast<int32>(EEvoWorldField::Wind)];
	ComputeWindField(WindStep >= 0 ? WindStep : StepCount);
	ComputeDaylight();
	ComputeAmbientNoise();
}

// ------------------------------------------------------------------------------------------------ Brushes

void UEvoSimulationSubsystem::SetWindTowards(TConstArrayView<int32> Cells, TConstArrayView<float> Weights, float Target, float Share)
{
	using namespace EvoLeversPrivate;
	if (!Grid.IsValid()) { return; }
	if (WindSetting.IsEmpty()) { WindSetting.Init(1.f, Grid->Num()); }
	MoveTowards(WindSetting, Cells, Weights, FMath::Clamp(Target, 0.f, MaxWind), Share);
	if (IsNeutral(WindSetting, 1.f)) { WindSetting.Reset(); }
	++ExperimentVersion;
	if (!WorldFields.IsReady()) { return; }
	// The wind of its last update, through the new setting (nothing advances, even paused).
	const int64 WindStep = WorldFields.LastStep[static_cast<int32>(EEvoWorldField::Wind)];
	ComputeWindField(WindStep >= 0 ? WindStep : StepCount);
	ComputeAmbientNoise();
}

void UEvoSimulationSubsystem::SetWeatherTowards(TConstArrayView<int32> Cells, TConstArrayView<float> Weights, float Target, float Share)
{
	using namespace EvoLeversPrivate;
	if (!Grid.IsValid()) { return; }
	if (WeatherSetting.IsEmpty()) { WeatherSetting.Init(0.f, Grid->Num()); }
	MoveTowards(WeatherSetting, Cells, Weights, FMath::Clamp(Target, -1.f, 1.f), Share);
	if (IsNeutral(WeatherSetting, 0.f)) { WeatherSetting.Reset(); }
	++ExperimentVersion;
	if (!WorldFields.IsReady()) { return; }
	// The weather of this step with its new tendency (the fronts are a pure function of the time).
	ComputeWeatherField();
	ComputeAmbientNoise();
}

int32 UEvoSimulationSubsystem::FindSubstrateKind(FName Id) const
{
	if (!Config || Id.IsNone()) { return INDEX_NONE; }
	const int32 Kind = Config->Fields.Substrate.Kinds.IndexOfByPredicate([Id](const FEvoSubstrateKind& K) { return K.Id == Id; });
	return Kind != INDEX_NONE && Kind < FMath::Min(Config->Fields.Substrate.Kinds.Num(), FEvoWorldFields::MaxSubstrates) ? Kind : INDEX_NONE;
}

void UEvoSimulationSubsystem::PaintGround(TConstArrayView<int32> Cells, TConstArrayView<float> Weights, int32 Kind, float Amount, float Share)
{
	using namespace EvoLeversPrivate;
	const int32 K = WorldFields.Substrate.Num();
	if (!Grid.IsValid() || K == 0 || Kind >= K) { return; }
	const int32 N = Grid->Num();
	if (GroundPaint.Num() != K) { GroundPaint.SetNum(K); }
	if (Kind != INDEX_NONE && GroundPaint[Kind].IsEmpty()) { GroundPaint[Kind].Init(0.f, N); }
	const float Target = FMath::Clamp(Amount, 0.f, 1.f);
	for (int32 Index = 0; Index < Cells.Num(); ++Index)
	{
		const int32 Cell = Cells[Index];
		const float Step = FMath::Clamp(Share * (Weights.IsValidIndex(Index) ? Weights[Index] : 1.f), 0.f, 1.f);
		if (Cell < 0 || Cell >= N || Step <= 0.f) { continue; }
		float Others = 0.f;
		for (int32 Each = 0; Each < K; ++Each)
		{
			if (GroundPaint[Each].IsEmpty()) { continue; }
			float& Paint = GroundPaint[Each][Cell];
			// The painted kind moves towards its share, the others give way to it (or to nature, with no kind).
			Paint = Each == Kind ? Paint + (Target - Paint) * Step : Paint * (1.f - Step);
			if (FMath::Abs(Paint - (Each == Kind ? Target : 0.f)) < 0.01f) { Paint = Each == Kind ? Target : 0.f; }
			if (Each != Kind) { Others += Paint; }
		}
		// Never more than the whole cell: what the painted kind holds comes first.
		const float Room = 1.f - (Kind != INDEX_NONE ? GroundPaint[Kind][Cell] : 0.f);
		if (Others > Room && Others > 0.f)
		{
			for (int32 Each = 0; Each < K; ++Each)
			{
				if (Each != Kind && !GroundPaint[Each].IsEmpty()) { GroundPaint[Each][Cell] *= Room / Others; }
			}
		}
	}
	// Kinds given back to nature everywhere are dropped.
	bool bAny = false;
	for (TArray<float>& Paint : GroundPaint)
	{
		if (!Paint.IsEmpty() && IsNeutral(Paint, 0.f)) { Paint.Reset(); }
		bAny |= !Paint.IsEmpty();
	}
	if (!bAny) { GroundPaint.Reset(); }
	++ExperimentVersion;
	// The substrate and its effects at once (it also follows every change of relief at once).
	if (WorldFields.IsReady()) { ComputeSubstrate(); }
}

// ------------------------------------------------------------------------------------------------ Saves and models

void UEvoSimulationSubsystem::CaptureCellLevers(TArray<FEvoModelLayer>& Out) const
{
	using namespace EvoLeversPrivate;
	Out.Reset();
	auto Add = [&Out](FName Id, const TArray<float>& Values)
	{
		if (Values.IsEmpty()) { return; }
		FEvoModelLayer& Layer = Out.AddDefaulted_GetRef();
		Layer.Id = Id;
		Layer.Values = Values;
	};
	Add(WindId, WindSetting);
	Add(WeatherId, WeatherSetting);
	if (!Config) { return; }
	const TArray<FEvoSubstrateKind>& Kinds = Config->Fields.Substrate.Kinds;
	for (int32 K = 0; K < FMath::Min(GroundPaint.Num(), Kinds.Num()); ++K) { Add(FName(*(GroundPrefix + Kinds[K].Id.ToString())), GroundPaint[K]); }
}

void UEvoSimulationSubsystem::RestoreCellLevers(const TArray<FEvoModelLayer>& In)
{
	using namespace EvoLeversPrivate;
	WindSetting.Reset();
	WeatherSetting.Reset();
	GroundPaint.Reset();
	if (!Grid.IsValid() || !Config) { return; }
	const int32 N = Grid->Num();
	const int32 Kinds = FMath::Min(Config->Fields.Substrate.Kinds.Num(), FEvoWorldFields::MaxSubstrates);
	for (const FEvoModelLayer& Layer : In)
	{
		if (Layer.Values.Num() != N) { continue; }
		if (Layer.Id == WindId) { WindSetting = Layer.Values; continue; }
		if (Layer.Id == WeatherId) { WeatherSetting = Layer.Values; continue; }
		const FString Id = Layer.Id.ToString();
		// A kind of ground the config no longer has is forgotten (its share goes back to the rules).
		const int32 Kind = Id.StartsWith(GroundPrefix) ? FindSubstrateKind(FName(*Id.RightChop(GroundPrefix.Len()))) : INDEX_NONE;
		if (Kind == INDEX_NONE) { continue; }
		if (GroundPaint.Num() != Kinds) { GroundPaint.SetNum(Kinds); }
		GroundPaint[Kind] = Layer.Values;
	}
}
