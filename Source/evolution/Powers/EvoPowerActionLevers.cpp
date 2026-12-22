// Evolution — levers of the world (phase 7E-3): sky and seasons for the whole planet, brushes of lasting wind, weather and ground,
// temporary emissions of noise, scent and heat. Each tool changes the milieu the living read (never a lineage), shows before the
// gesture what the cells hold now and what it aims at, and leaves the rest to the systems.

#include "Powers/EvoPowerAction.h"
#include "Powers/EvoPowerDefinition.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Simulation/EvoSimulationConfig.h"

#define LOCTEXT_NAMESPACE "EvoPowers"

namespace EvoLeverActions
{
	static FText Number(float Value, int32 Digits)
	{
		FNumberFormattingOptions Options;
		Options.MinimumFractionalDigits = 0;
		Options.MaximumFractionalDigits = Digits;
		return FText::AsNumber(Value, &Options);
	}
	static FText Signed(float Value, int32 Digits = 0)
	{
		FNumberFormattingOptions Options;
		Options.AlwaysSign = true;
		Options.MaximumFractionalDigits = Digits;
		return FText::AsNumber(Value, &Options);
	}
	static FText Times(float Value) { return FText::Format(LOCTEXT("LeverTimes", "×{0}"), Number(Value, 2)); }
	static FText Minutes(float Seconds) { return Number(Seconds / 60.f, 1); }

	/** Every cell of the planet, weight 1: the zone of a global gesture. */
	static void WholePlanet(const UEvoSimulationSubsystem& Sim, FEvoStakes& Stakes)
	{
		Stakes.Cells.Reset();
		Stakes.Weights.Reset();
		for (int32 Cell = 0; Cell < Sim.GetNumCells(); ++Cell) { Stakes.Cells.Add(Cell); Stakes.Weights.Add(1.f); }
	}

	static const TArray<FEvoSubstrateKind>* GetKinds(const UEvoSimulationSubsystem* Sim)
	{
		return Sim && Sim->GetConfig() ? &Sim->GetConfig()->Fields.Substrate.Kinds : nullptr;
	}

	static const TArray<FEvoScentChannel>* GetChannels(const UEvoSimulationSubsystem* Sim)
	{
		return Sim && Sim->GetConfig() ? &Sim->GetConfig()->Fields.Scent.Channels : nullptr;
	}
}

// ------------------------------------------------------------------------------------------------ Sea level (global tool)

void UEvoAction_SeaLevel::CancelSettings(UEvoPowerSubsystem* Powers)
{
	if (const UEvoSimulationSubsystem* Sim = UEvoSimulationSubsystem::Get(Powers)) { Powers->SetSeaTarget(Sim->GetSeaLevel()); }
}

// ------------------------------------------------------------------------------------------------ Sky and seasons

void UEvoAction_SetSky::GetTargets(const UEvoSimulationSubsystem& Simulation, float& OutTilt, float& OutDaySeconds, float& OutYearSeconds) const
{
	OutTilt = SeasonTilt >= 0.f ? SeasonTilt : Simulation.GetSeasonTilt();
	OutDaySeconds = DayMinutes > 0.f ? DayMinutes * 60.f : Simulation.GetDaySeconds();
	OutYearSeconds = YearMinutes > 0.f ? YearMinutes * 60.f : Simulation.GetYearSeconds();
}

bool UEvoAction_SetSky::CanApply_Implementation(const FEvoPowerContext& Context, FText& OutReason) const
{
	float Tilt, Day, Year;
	GetTargets(*Context.Simulation, Tilt, Day, Year);
	if (FMath::IsNearlyEqual(Tilt, Context.Simulation->GetSeasonTilt()) && FMath::IsNearlyEqual(Day, Context.Simulation->GetDaySeconds())
		&& FMath::IsNearlyEqual(Year, Context.Simulation->GetYearSeconds()))
	{
		OutReason = LOCTEXT("SkyUnchanged", "The sky already turns this way: move a slider first.");
		return false;
	}
	return true;
}

void UEvoAction_SetSky::Apply_Implementation(const FEvoPowerContext& Context) const
{
	float Tilt, Day, Year;
	GetTargets(*Context.Simulation, Tilt, Day, Year);
	Context.Simulation->SetSky(Tilt, Day, Year);
}

void UEvoAction_SetSky::DescribeStakes_Implementation(const FEvoPowerContext& Context, FEvoStakes& Stakes) const
{
	using namespace EvoLeverActions;
	const UEvoSimulationSubsystem& Sim = *Context.Simulation;
	float Tilt, Day, Year;
	GetTargets(Sim, Tilt, Day, Year);
	WholePlanet(Sim, Stakes);
	const float TiltNow = Sim.GetSeasonTilt(), DayNow = Sim.GetDaySeconds(), YearNow = Sim.GetYearSeconds();
	Stakes.Facts.Add(FText::Format(LOCTEXT("SkyTilt", "seasons {0}° → {1}°"), Number(TiltNow, 0), Number(Tilt, 0)));
	Stakes.Facts.Add(FText::Format(LOCTEXT("SkyDay", "a day {0} → {1} min"), Minutes(DayNow), Minutes(Day)));
	Stakes.Facts.Add(FText::Format(LOCTEXT("SkyYear", "a year {0} → {1} min"), Minutes(YearNow), Minutes(Year)));
	Stakes.Facts.Add(LOCTEXT("SkyLasting", "the whole planet, until you change it; the sun and the year go on from where they are"));
	if (Tilt > TiltNow + 0.5f)
	{
		Stakes.Possible.Add(LOCTEXT("SkyStronger", "Grass and fruit swing harder between summer and winter: herds may follow the food, and breeding waits for the good season."));
	}
	else if (Tilt < TiltNow - 0.5f)
	{
		Stakes.Possible.Add(LOCTEXT("SkyWeaker", "The year evens out: less to wait for in winter, less plenty in summer."));
	}
	if (Day > DayNow + 1.f)
	{
		Stakes.Possible.Add(LOCTEXT("SkyLongDays", "Longer nights keep the cold longer: bodies that do not regulate stay slow for longer, night eyes see more of the day."));
	}
	else if (Day < DayNow - 1.f)
	{
		Stakes.Possible.Add(LOCTEXT("SkyShortDays", "Day and night alternate faster: the cold of the nights has less time to set in."));
	}
	if (!FMath::IsNearlyEqual(Year, YearNow, 1.f))
	{
		Stakes.Possible.Add(Year < YearNow ? LOCTEXT("SkyShortYear", "Seasons come round faster: a lean time is shorter, and so is a plenty.")
			: LOCTEXT("SkyLongYear", "Seasons last longer: a winter may outlast the reserves of a herd."));
	}
}

void UEvoAction_SetSky::GetSettings_Implementation(UEvoPowerSubsystem* Powers, TArray<FEvoToolSetting>& Out) const
{
	using namespace EvoLeverActions;
	const UEvoSimulationSubsystem* Sim = UEvoSimulationSubsystem::Get(Powers);
	if (!Sim || !Sim->GetConfig()) { return; }
	float Tilt, Day, Year;
	GetTargets(*Sim, Tilt, Day, Year);
	Out.Emplace(FText::Format(LOCTEXT("SkyTiltSetting", "Seasons {0}°"), Number(Tilt, 0)), Tilt, 0.f, MaxTilt, 5.f);
	Out.Emplace(FText::Format(LOCTEXT("SkyDaySetting", "Day {0} min"), Minutes(Day)), Day / 60.f, DayRange.X, DayRange.Y, 0.5f);
	Out.Emplace(FText::Format(LOCTEXT("SkyYearSetting", "Year {0} min"), Minutes(Year)), Year / 60.f, YearRange.X, YearRange.Y, 5.f);
}

void UEvoAction_SetSky::ChangeSetting_Implementation(UEvoPowerSubsystem* Powers, int32 Index, float Value)
{
	if (Index == 0) { SeasonTilt = FMath::Clamp(Value, 0.f, MaxTilt); }
	else if (Index == 1) { DayMinutes = FMath::Clamp(Value, DayRange.X, DayRange.Y); }
	else if (Index == 2) { YearMinutes = FMath::Clamp(Value, YearRange.X, YearRange.Y); }
}

void UEvoAction_SetSky::CancelSettings(UEvoPowerSubsystem* Powers)
{
	SeasonTilt = DayMinutes = YearMinutes = -1.f;
}

// ------------------------------------------------------------------------------------------------ Wind

void UEvoAction_SetWind::Apply_Implementation(const FEvoPowerContext& Context) const
{
	TArray<int32> Cells;
	TArray<float> Weights;
	GetZone(Context, Cells, Weights);
	Context.Simulation->SetWindTowards(Cells, Weights, Factor, Share * Context.Strength);
}

void UEvoAction_SetWind::DescribeStakes_Implementation(const FEvoPowerContext& Context, FEvoStakes& Stakes) const
{
	using namespace EvoLeverActions;
	const UEvoSimulationSubsystem& Sim = *Context.Simulation;
	const int32 Cell = Context.CenterCell;
	const float Setting = Sim.GetWindSetting(Cell);
	const float Speed = Sim.GetWind(Cell).Size();
	const float Belts = Setting > 0.01f ? Speed / Setting : 0.f;
	Stakes.Facts.Add(FText::Format(LOCTEXT("WindNow", "wind {0} cell/s now ({1} of the belts), aim {2}: {3} cell/s"),
		Number(Speed, 2), Times(Setting), Times(Factor), Number(Belts * Factor, 2)));
	const float Chill = Sim.GetConfig() ? Sim.GetConfig()->Fields.Heat.WindChill : 0.f;
	Stakes.Facts.Add(FText::Format(LOCTEXT("WindChillChange", "felt {0} °C"), Signed(-Chill * Belts * (Factor - Setting), 1)));
	Stakes.Facts.Add(LOCTEXT("WindLasting", "lasts until you change it"));
	Stakes.Possible.Add(Factor < Setting
		? LOCTEXT("WindCalmer", "Calm air chills less and lets fog settle; scents linger, glides lose their push, fires spread less.")
		: LOCTEXT("WindStronger", "Strong wind chills the bodies that do not regulate, carries glides and fires farther, and sweeps fog and scents away."));
}

void UEvoAction_SetWind::GetSettings_Implementation(UEvoPowerSubsystem* Powers, TArray<FEvoToolSetting>& Out) const
{
	using namespace EvoLeverActions;
	Out.Emplace(Factor == 0.f ? LOCTEXT("WindShelter", "Wind ×0 (sheltered calm)") : FText::Format(LOCTEXT("WindFactor", "Wind {0}"), Times(Factor)), Factor, 0.f, 3.f, 0.25f);
}

void UEvoAction_SetWind::ChangeSetting_Implementation(UEvoPowerSubsystem* Powers, int32 Index, float Value)
{
	Factor = FMath::Clamp(Value, 0.f, 3.f);
}

// ------------------------------------------------------------------------------------------------ Weather

void UEvoAction_SetWeather::Apply_Implementation(const FEvoPowerContext& Context) const
{
	TArray<int32> Cells;
	TArray<float> Weights;
	GetZone(Context, Cells, Weights);
	Context.Simulation->SetWeatherTowards(Cells, Weights, Tendency, Share * Context.Strength);
}

void UEvoAction_SetWeather::DescribeStakes_Implementation(const FEvoPowerContext& Context, FEvoStakes& Stakes) const
{
	using namespace EvoLeverActions;
	const UEvoSimulationSubsystem& Sim = *Context.Simulation;
	const int32 Cell = Context.CenterCell;
	const FEvoWorldFields& W = Sim.GetWorldFields();
	if (W.Fog.IsValidIndex(Cell))
	{
		Stakes.Facts.Add(FText::Format(LOCTEXT("WeatherNow", "fog {0}, rain {1} now; tendency {2} → {3}"), FText::AsPercent(W.Fog[Cell]), FText::AsPercent(W.Rain[Cell]),
			Signed(Sim.GetWeatherSetting(Cell) * 100.f), Signed(Tendency * 100.f)));
	}
	Stakes.Facts.Add(LOCTEXT("WeatherLasting", "the fronts keep passing; lasts until you change it"));
	if (Tendency > 0.f)
	{
		Stakes.Possible.Add(LOCTEXT("WeatherWet", "Rain chills the felt air and washes trails away; fog veils the hunts and shortens the view of every animal."));
	}
	else if (Tendency < 0.f)
	{
		Stakes.Possible.Add(LOCTEXT("WeatherClear", "Under clear skies hunters see far, trails last longer and no rain chills the bodies."));
	}
}

void UEvoAction_SetWeather::GetSettings_Implementation(UEvoPowerSubsystem* Powers, TArray<FEvoToolSetting>& Out) const
{
	const FText Label = Tendency > 0.f ? FText::Format(LOCTEXT("WeatherWetter", "Wetter skies {0}"), FText::AsPercent(Tendency))
		: Tendency < 0.f ? FText::Format(LOCTEXT("WeatherClearer", "Clearer skies {0}"), FText::AsPercent(-Tendency)) : LOCTEXT("WeatherNatural", "Natural weather");
	Out.Emplace(Label, Tendency, -1.f, 1.f, 0.25f);
}

void UEvoAction_SetWeather::ChangeSetting_Implementation(UEvoPowerSubsystem* Powers, int32 Index, float Value)
{
	Tendency = FMath::Clamp(Value, -1.f, 1.f);
}

// ------------------------------------------------------------------------------------------------ Ground

bool UEvoAction_PaintGround::CanApply_Implementation(const FEvoPowerContext& Context, FText& OutReason) const
{
	if (!Kind.IsNone() && Context.Simulation->FindSubstrateKind(Kind) == INDEX_NONE)
	{
		OutReason = LOCTEXT("GroundUnknown", "This planet does not know this ground.");
		return false;
	}
	return true;
}

void UEvoAction_PaintGround::Apply_Implementation(const FEvoPowerContext& Context) const
{
	TArray<int32> Cells;
	TArray<float> Weights;
	GetZone(Context, Cells, Weights);
	Context.Simulation->PaintGround(Cells, Weights, Context.Simulation->FindSubstrateKind(Kind), Amount, Share * Context.Strength);
}

void UEvoAction_PaintGround::DescribeStakes_Implementation(const FEvoPowerContext& Context, FEvoStakes& Stakes) const
{
	using namespace EvoLeverActions;
	const UEvoSimulationSubsystem& Sim = *Context.Simulation;
	const TArray<FEvoSubstrateKind>* Kinds = GetKinds(&Sim);
	const FEvoWorldFields& W = Sim.GetWorldFields();
	const int32 Cell = Context.CenterCell;
	if (!Kinds || W.Substrate.IsEmpty() || !W.Substrate[0].IsValidIndex(Cell)) { return; }
	// The two largest grounds of the centre now.
	TArray<TPair<float, int32>> Shares;
	for (int32 K = 0; K < FMath::Min(W.Substrate.Num(), Kinds->Num()); ++K) { Shares.Emplace(W.Substrate[K][Cell], K); }
	Shares.Sort([](const TPair<float, int32>& A, const TPair<float, int32>& B) { return A.Key > B.Key; });
	TArray<FText> Now;
	for (int32 I = 0; I < FMath::Min(2, Shares.Num()); ++I)
	{
		if (Shares[I].Key >= 0.05f) { Now.Add(FText::Format(LOCTEXT("GroundShare", "{0} {1}"), (*Kinds)[Shares[I].Value].DisplayName, FText::AsPercent(Shares[I].Key))); }
	}
	Stakes.Facts.Add(FText::Format(LOCTEXT("GroundNow", "ground now: {0}"), FText::Join(FText::FromString(TEXT(", ")), Now)));
	const int32 Target = Sim.FindSubstrateKind(Kind);
	if (Target == INDEX_NONE)
	{
		Stakes.Facts.Add(LOCTEXT("GroundNature", "aim: the ground the rules of nature give"));
		return;
	}
	const FEvoSubstrateKind& K = (*Kinds)[Target];
	Stakes.Facts.Add(FText::Format(LOCTEXT("GroundAim", "aim: {0} {1} (walk {2}, effort {3}, digging {4}, trails {5})"), K.DisplayName, FText::AsPercent(Amount),
		Times(K.WalkSpeed), Times(K.WalkBurn), Times(K.DigEase), Times(K.TrackKeep)));
	Stakes.Facts.Add(LOCTEXT("GroundLasting", "lasts until you change it"));
	Stakes.Possible.Add(LOCTEXT("GroundPossible", "The animals of the zone walk, dig and leave trails as the new ground allows; grass and climate keep their own rules."));
}

void UEvoAction_PaintGround::GetSettings_Implementation(UEvoPowerSubsystem* Powers, TArray<FEvoToolSetting>& Out) const
{
	using namespace EvoLeverActions;
	const UEvoSimulationSubsystem* Sim = UEvoSimulationSubsystem::Get(Powers);
	const TArray<FEvoSubstrateKind>* Kinds = GetKinds(Sim);
	if (!Kinds || Kinds->IsEmpty()) { return; }
	const int32 Count = FMath::Min(Kinds->Num(), FEvoWorldFields::MaxSubstrates);
	const int32 Index = Sim->FindSubstrateKind(Kind);
	// The last value of the button gives the ground back to nature.
	const float Value = Index == INDEX_NONE ? static_cast<float>(Count) : static_cast<float>(Index);
	Out.Emplace(Index == INDEX_NONE ? LOCTEXT("GroundBack", "Ground: back to nature") : FText::Format(LOCTEXT("GroundKind", "Ground: {0}"), (*Kinds)[Index].DisplayName),
		Value, 0.f, static_cast<float>(Count), 1.f, true);
	Out.Emplace(FText::Format(LOCTEXT("GroundAmount", "Share {0}"), FText::AsPercent(Amount)), Amount, 0.2f, 1.f, 0.1f);
}

void UEvoAction_PaintGround::ChangeSetting_Implementation(UEvoPowerSubsystem* Powers, int32 Index, float Value)
{
	using namespace EvoLeverActions;
	if (Index == 1) { Amount = FMath::Clamp(Value, 0.f, 1.f); return; }
	const TArray<FEvoSubstrateKind>* Kinds = GetKinds(UEvoSimulationSubsystem::Get(Powers));
	const int32 Pick = FMath::RoundToInt(Value);
	Kind = Kinds && Kinds->IsValidIndex(Pick) && Pick < FEvoWorldFields::MaxSubstrates ? (*Kinds)[Pick].Id : NAME_None;
}

// ------------------------------------------------------------------------------------------------ Temporary emissions

bool UEvoAction_FieldEmission::CanApply_Implementation(const FEvoPowerContext& Context, FText& OutReason) const
{
	using namespace EvoLeverActions;
	if (Amount == 0.f || (Kind != EEvoFieldEmission::Heat && Amount < 0.f))
	{
		OutReason = LOCTEXT("EmissionNothing", "Nothing to give off: raise the amount first.");
		return false;
	}
	const TArray<FEvoScentChannel>* Channels = GetChannels(Context.Simulation);
	if (Kind == EEvoFieldEmission::Scent && (!Channels || !Channels->ContainsByPredicate([this](const FEvoScentChannel& C) { return C.Id == ScentChannel; })))
	{
		OutReason = LOCTEXT("EmissionNoScent", "This planet knows no such scent.");
		return false;
	}
	return true;
}

void UEvoAction_FieldEmission::Apply_Implementation(const FEvoPowerContext& Context) const
{
	FEvoExperimentZone Zone;
	Zone.CenterCell = Context.CenterCell;
	Zone.RadiusCells = Context.Power ? FMath::Max(Context.Power->RadiusCells, 0.6f) : 2.f;
	Zone.Label = Context.Power ? Context.Power->DisplayName : FText::GetEmpty();
	Zone.Color = Context.Power ? Context.Power->Color : FLinearColor::White;
	Zone.Duration = Duration;
	switch (Kind)
	{
	case EEvoFieldEmission::Noise: Zone.NoiseEmission = FMath::Max(0.f, Amount); break;
	case EEvoFieldEmission::Scent: Zone.ScentChannel = ScentChannel; Zone.ScentEmission = FMath::Max(0.f, Amount); break;
	case EEvoFieldEmission::Heat: Zone.HeatEmission = Amount; break;
	}
	Context.Simulation->AddExperimentZone(Zone);
}

void UEvoAction_FieldEmission::DescribeStakes_Implementation(const FEvoPowerContext& Context, FEvoStakes& Stakes) const
{
	using namespace EvoLeverActions;
	const UEvoSimulationSubsystem& Sim = *Context.Simulation;
	const FEvoWorldFields& W = Sim.GetWorldFields();
	const int32 Cell = Context.CenterCell;
	Stakes.Facts.Add(FText::Format(LOCTEXT("EmissionDuration", "for {0} min, then it fades"), Minutes(Duration)));
	switch (Kind)
	{
	case EEvoFieldEmission::Noise:
		if (W.NoiseAmbient.IsValidIndex(Cell)) { Stakes.Facts.Add(FText::Format(LOCTEXT("EmissionNoise", "ambient noise {0} now, {1} at the centre"), Number(W.NoiseAmbient[Cell], 2), Signed(Amount, 1))); }
		Stakes.Possible.Add(LOCTEXT("EmissionNoisePossible", "It covers the steps and cries of the place. No animal listens for them yet."));
		break;
	case EEvoFieldEmission::Scent:
	{
		const TArray<FEvoScentChannel>* Channels = GetChannels(&Sim);
		const int32 Channel = Channels ? Channels->IndexOfByPredicate([this](const FEvoScentChannel& C) { return C.Id == ScentChannel; }) : INDEX_NONE;
		if (Channel != INDEX_NONE && W.Scent.IsValidIndex(Channel) && W.Scent[Channel].IsValidIndex(Cell))
		{
			Stakes.Facts.Add(FText::Format(LOCTEXT("EmissionScent", "scent of {0} {1} now, {2} per second at the centre, carried downwind"), (*Channels)[Channel].DisplayName,
				Number(W.Scent[Channel][Cell], 1), Signed(Amount, 1)));
		}
		Stakes.Possible.Add(LOCTEXT("EmissionScentPossible", "A trail to follow for the noses to come. No animal follows scents yet."));
		break;
	}
	case EEvoFieldEmission::Heat:
		if (W.FeltTemperature.IsValidIndex(Cell)) { Stakes.Facts.Add(FText::Format(LOCTEXT("EmissionHeat", "felt {0} °C now, {1} °C at the centre"), Number(W.FeltTemperature[Cell], 1), Signed(Amount, 1))); }
		Stakes.Possible.Add(Amount > 0.f
			? LOCTEXT("EmissionWarm", "In the cold, bodies that do not regulate wake up and eat more, warm-blooded ones spend less; in hot lands both suffer more.")
			: LOCTEXT("EmissionCold", "A cold breath: bodies that do not regulate slow down, warm-blooded ones spend more to stay active."));
		break;
	}
}

void UEvoAction_FieldEmission::GetSettings_Implementation(UEvoPowerSubsystem* Powers, TArray<FEvoToolSetting>& Out) const
{
	using namespace EvoLeverActions;
	const FText AmountLabel = Kind == EEvoFieldEmission::Noise ? FText::Format(LOCTEXT("EmissionNoiseSetting", "Rumble {0}"), Number(Amount, 1))
		: Kind == EEvoFieldEmission::Scent ? FText::Format(LOCTEXT("EmissionScentSetting", "Scent {0}/s"), Number(Amount, 0))
		: FText::Format(LOCTEXT("EmissionHeatSetting", "Heat {0} °C"), Signed(Amount));
	Out.Emplace(AmountLabel, Amount, AmountRange.X, AmountRange.Y, AmountStep);
	Out.Emplace(FText::Format(LOCTEXT("EmissionTime", "{0} min"), Minutes(Duration)), Duration, 30.f, 300.f, 30.f);
	const TArray<FEvoScentChannel>* Channels = GetChannels(UEvoSimulationSubsystem::Get(Powers));
	if (Kind == EEvoFieldEmission::Scent && Channels && !Channels->IsEmpty())
	{
		const int32 Index = FMath::Max(0, Channels->IndexOfByPredicate([this](const FEvoScentChannel& C) { return C.Id == ScentChannel; }));
		Out.Emplace(FText::Format(LOCTEXT("EmissionChannel", "Scent of {0}"), (*Channels)[Index].DisplayName), static_cast<float>(Index), 0.f, static_cast<float>(Channels->Num() - 1), 1.f, true);
	}
}

void UEvoAction_FieldEmission::ChangeSetting_Implementation(UEvoPowerSubsystem* Powers, int32 Index, float Value)
{
	using namespace EvoLeverActions;
	if (Index == 0) { Amount = FMath::Clamp(Value, AmountRange.X, AmountRange.Y); return; }
	if (Index == 1) { Duration = FMath::Clamp(Value, 10.f, 600.f); return; }
	const TArray<FEvoScentChannel>* Channels = GetChannels(UEvoSimulationSubsystem::Get(Powers));
	const int32 Pick = FMath::RoundToInt(Value);
	if (Channels && Channels->IsValidIndex(Pick)) { ScentChannel = (*Channels)[Pick].Id; }
}

#undef LOCTEXT_NAMESPACE
