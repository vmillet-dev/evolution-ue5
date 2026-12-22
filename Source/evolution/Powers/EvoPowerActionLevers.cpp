// Evolution — levers of the world (phase 7E-3): sky and seasons for the whole planet, brushes of lasting wind, weather and ground,
// temporary emissions of noise, scent and heat. Each tool changes the milieu the living read (never a lineage), shows before the
// gesture what the cells hold now and what it aims at, and leaves the rest to the systems.

#include "Powers/EvoPowerAction.h"
#include "Powers/EvoPowerDefinition.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Powers/EvoPowerWords.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Simulation/EvoSimulationConfig.h"

#define LOCTEXT_NAMESPACE "EvoPowers"

namespace EvoLeverActions
{
	using namespace EvoPowerWords;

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
	Stakes.Changes.Add(Change(LOCTEXT("TiltName", "Tilt"), Degrees(TiltNow), Degrees(Tilt)));
	Stakes.Changes.Add(Change(LOCTEXT("DayName", "One day"), Minutes(DayNow), Minutes(Day)));
	Stakes.Changes.Add(Change(LOCTEXT("YearName", "One year"), Minutes(YearNow), Minutes(Year)));
	Stakes.Facts.Add(LOCTEXT("SkyLasting", "The whole planet, until you change it; the sun and the year go on from where they are"));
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
	// The axis can also be turned with the mouse: a degree at a time.
	Out.Emplace(LOCTEXT("TiltName", "Tilt"), Degrees(Tilt), Tilt, 0.f, MaxTilt, 1.f, 180.f);
	Out.Emplace(LOCTEXT("DayName", "One day"), Minutes(Day), Day / 60.f, DayRange.X, DayRange.Y, 0.5f, 150.f);
	Out.Emplace(LOCTEXT("YearName", "One year"), Minutes(Year), Year / 60.f, YearRange.X, YearRange.Y, 5.f, 160.f);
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
	Stakes.Title = Factor <= 0.f ? LOCTEXT("WindTitleShelter", "A sheltered place") : Factor < 1.f ? LOCTEXT("WindTitleGentle", "A gentler wind") : Factor == 1.f ? LOCTEXT("WindTitleNature", "The wind of nature")
		: Factor <= 2.f ? LOCTEXT("WindTitleStrong", "A stronger wind") : LOCTEXT("WindTitleGale", "A gale");
	Stakes.Changes.Add(Change(LOCTEXT("WindName", "Wind"), Times(Setting), Times(Factor)));
	const FEvoWorldFields& W = Sim.GetWorldFields();
	const float Chill = Sim.GetConfig() ? Sim.GetConfig()->Fields.Heat.WindChill : 0.f;
	if (W.FeltTemperature.IsValidIndex(Cell) && Chill > 0.f)
	{
		Stakes.Changes.Add(Heat(W.FeltTemperature[Cell], W.FeltTemperature[Cell] - Chill * Belts * (Factor - Setting), LOCTEXT("FeltName", "Felt temperature")));
	}
	Stakes.Facts.Add(LOCTEXT("ClimateLasting", "Lasts until you change it"));
	Stakes.Possible.Add(Factor < Setting
		? LOCTEXT("WindCalmer", "Calm air chills less and lets fog settle; scents linger, glides lose their push, fires spread less.")
		: LOCTEXT("WindStronger", "Strong wind chills the bodies that do not regulate, carries glides and fires farther, and sweeps fog and scents away."));
}

void UEvoAction_SetWind::GetSettings_Implementation(UEvoPowerSubsystem* Powers, TArray<FEvoToolSetting>& Out) const
{
	const FText Words = Factor <= 0.f ? LOCTEXT("WindShelter", "sheltered") : Factor < 1.f ? LOCTEXT("WindGentle", "gentler") : Factor == 1.f ? LOCTEXT("WindNature", "natural")
		: Factor <= 2.f ? LOCTEXT("WindStrong", "stronger") : LOCTEXT("WindGale", "gale");
	FEvoToolSetting& Breath = Out.Emplace_GetRef(LOCTEXT("BreathName", "Breath"), Words, Factor, 0.f, 3.f, 0.25f, 330.f);
	Breath.Neutral = 1.f;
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
		Stakes.Facts.Add(FText::Format(LOCTEXT("WeatherNow", "At this moment: fog {0}, rain {1}"), Percent(W.Fog[Cell]), Percent(W.Rain[Cell])));
	}
	Stakes.Title = Tendency > 0.f ? LOCTEXT("WeatherTitleWet", "Wetter skies") : Tendency < 0.f ? LOCTEXT("WeatherTitleClear", "Clearer skies") : LOCTEXT("WeatherTitleNature", "The weather of nature");
	Stakes.Facts.Add(LOCTEXT("WeatherLasting", "The fronts keep passing; lasts until you change it"));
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
	const FText Words = Tendency > 0.5f ? LOCTEXT("SkyVeryWet", "very wet") : Tendency > 0.f ? LOCTEXT("SkyWet", "rather wet") : Tendency < -0.5f ? LOCTEXT("SkyVeryClear", "very clear")
		: Tendency < 0.f ? LOCTEXT("SkyClear", "rather clear") : LOCTEXT("WindNature", "natural");
	FEvoToolSetting& Skies = Out.Emplace_GetRef(LOCTEXT("SkiesName", "Sky"), Words, Tendency, -1.f, 1.f, 0.25f, 420.f);
	Skies.Neutral = 0.f;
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
		if (Shares[I].Key >= 0.05f) { Now.Add(FText::Format(LOCTEXT("GroundShare", "{0} {1}"), (*Kinds)[Shares[I].Value].DisplayName, Percent(Shares[I].Key))); }
	}
	const int32 Target = Sim.FindSubstrateKind(Kind);
	const FText Present = Shares.IsEmpty() ? FText::GetEmpty() : (*Kinds)[Shares[0].Value].DisplayName;
	Stakes.Changes.Add(Change(LOCTEXT("GroundName", "Ground"), Present, Target == INDEX_NONE ? LOCTEXT("GroundNature", "Nature") : (*Kinds)[Target].DisplayName));
	Stakes.Facts.Add(FText::Format(LOCTEXT("GroundNow", "Here now: {0}"), FText::Join(FText::FromString(TEXT(", ")), Now)));
	if (Target == INDEX_NONE)
	{
		Stakes.Facts.Add(LOCTEXT("GroundNatureWhy", "The ground follows the relief, the rain and the cold again"));
		return;
	}
	const FEvoSubstrateKind& K = (*Kinds)[Target];
	Stakes.Facts.Add(FText::Format(LOCTEXT("GroundAim", "Walking {0} · effort {1} · digging {2} · trails {3}"), Times(K.WalkSpeed), Times(K.WalkBurn), Times(K.DigEase), Times(K.TrackKeep)));
	Stakes.Facts.Add(LOCTEXT("ClimateLasting", "Lasts until you change it"));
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
	// The last tile gives the ground back to nature.
	const float Value = Index == INDEX_NONE ? static_cast<float>(Count) : static_cast<float>(Index);
	FEvoToolSetting& Grounds = Out.Emplace_GetRef(LOCTEXT("GroundName", "Ground"), FText::GetEmpty(), Value, 0.f, static_cast<float>(Count), 1.f, 76.f * (Count + 1));
	for (int32 K = 0; K < Count; ++K) { Grounds.Choices.Add({ (*Kinds)[K].DisplayName, (*Kinds)[K].Id }); }
	Grounds.Choices.Add({ LOCTEXT("GroundNature", "Nature"), TEXT("Relief") });
	if (Index != INDEX_NONE) { Out.Emplace(LOCTEXT("GroundShareName", "Share"), Percent(Amount), Amount, 0.2f, 1.f, 0.1f, 120.f); }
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
	Stakes.Title = For(Duration);
	switch (Kind)
	{
	case EEvoFieldEmission::Noise:
		if (W.NoiseAmbient.IsValidIndex(Cell)) { Stakes.Facts.Add(FText::Format(LOCTEXT("EmissionNoise", "Noise of the place {0} now, {1} at the centre"), Number(W.NoiseAmbient[Cell], 1), Signed(Amount, 1))); }
		Stakes.Possible.Add(LOCTEXT("EmissionNoisePossible", "It covers the steps and cries of the place. No animal listens for them yet."));
		break;
	case EEvoFieldEmission::Scent:
	{
		const TArray<FEvoScentChannel>* Channels = GetChannels(&Sim);
		const int32 Channel = Channels ? Channels->IndexOfByPredicate([this](const FEvoScentChannel& C) { return C.Id == ScentChannel; }) : INDEX_NONE;
		if (Channel != INDEX_NONE && W.Scent.IsValidIndex(Channel) && W.Scent[Channel].IsValidIndex(Cell))
		{
			Stakes.Facts.Add(FText::Format(LOCTEXT("EmissionScent", "{0}: {1} in the air now, {2} per second at the centre, carried downwind"), (*Channels)[Channel].DisplayName,
				Number(W.Scent[Channel][Cell], 0), Signed(Amount, 0)));
		}
		Stakes.Possible.Add(LOCTEXT("EmissionScentPossible", "A trail to follow for the noses to come. No animal follows scents yet."));
		break;
	}
	case EEvoFieldEmission::Heat:
		if (W.FeltTemperature.IsValidIndex(Cell)) { Stakes.Changes.Add(Heat(W.FeltTemperature[Cell], W.FeltTemperature[Cell] + Amount, LOCTEXT("FeltName", "Felt temperature"))); }
		Stakes.Possible.Add(Amount > 0.f
			? LOCTEXT("EmissionWarm", "In the cold, bodies that do not regulate wake up and eat more, warm-blooded ones spend less; in hot lands both suffer more.")
			: LOCTEXT("EmissionCold", "A cold breath: bodies that do not regulate slow down, warm-blooded ones spend more to stay active."));
		break;
	}
}

void UEvoAction_FieldEmission::GetSettings_Implementation(UEvoPowerSubsystem* Powers, TArray<FEvoToolSetting>& Out) const
{
	using namespace EvoLeverActions;
	// How strong, in words: a third, two thirds of what the tool can give off.
	const float Strong = (Amount - AmountRange.X) / FMath::Max(AmountRange.Y - AmountRange.X, KINDA_SMALL_NUMBER);
	const FText Words = Kind == EEvoFieldEmission::Heat ? Degrees(Amount, true)
		: Strong < 0.3f ? LOCTEXT("EmissionLight", "light") : Strong < 0.65f ? LOCTEXT("EmissionStrong", "marked") : LOCTEXT("EmissionHeavy", "very strong");
	FEvoToolSetting& Force = Out.Emplace_GetRef(Kind == EEvoFieldEmission::Heat ? LOCTEXT("GapName", "Difference") : LOCTEXT("ForceName", "Strength"), Words, Amount, AmountRange.X, AmountRange.Y, AmountStep,
		Kind == EEvoFieldEmission::Heat ? 380.f : Kind == EEvoFieldEmission::Scent ? 150.f : 320.f);
	if (Kind == EEvoFieldEmission::Heat) { Force.Neutral = 0.f; }
	Out.Emplace(LOCTEXT("DurationName", "Duration"), Minutes(Duration), Duration, 30.f, 300.f, 30.f, Kind == EEvoFieldEmission::Noise ? 280.f : Kind == EEvoFieldEmission::Scent ? 180.f : 230.f);
	const TArray<FEvoScentChannel>* Channels = GetChannels(UEvoSimulationSubsystem::Get(Powers));
	if (Kind == EEvoFieldEmission::Scent && Channels && !Channels->IsEmpty())
	{
		const int32 Index = FMath::Max(0, Channels->IndexOfByPredicate([this](const FEvoScentChannel& C) { return C.Id == ScentChannel; }));
		FEvoToolSetting& Scents = Out.Emplace_GetRef(LOCTEXT("ScentName", "Scent"), FText::GetEmpty(), static_cast<float>(Index), 0.f, static_cast<float>(Channels->Num() - 1), 1.f, 88.f * Channels->Num());
		for (const FEvoScentChannel& One : *Channels) { Scents.Choices.Add({ One.DisplayName, One.Id }); }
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
