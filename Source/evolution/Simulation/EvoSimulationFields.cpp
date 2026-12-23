// Evolution — fields of the world (phase 7E, Docs/PHASE_7_MONDE.md): when each field is computed, what feeds it, how it is
// saved and restored, and what the living read of them (phase 7E-2: seasons, wind, weather, ground, regulation of the heat).

#include "Simulation/EvoSimulationSubsystem.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoParallel.h"
#include "Ecology/EvoFoodResource.h"
#include "Planet/EvoHexGrid.h"

namespace EvoFieldsPrivate
{
	static const FName Fog(TEXT("Fog")), Rain(TEXT("Rain")), Storm(TEXT("Storm")), Felt(TEXT("Felt"));
	static FName PendingId(int32 Layer) { return FName(*FString::Printf(TEXT("Pending.%d"), Layer)); }
	static FName SourcesId(FName Channel) { return FName(*(Channel.ToString() + TEXT(".Sources"))); }

	/** The step of the last regular update at or before Step. */
	static int64 LastBeat(int64 Step, int32 Interval) { return Step - Step % FMath::Max(1, Interval); }
}

// ------------------------------------------------------------------------------------------------ Lifecycle

double UEvoSimulationSubsystem::GetFieldTime(int64 Step) const
{
	// From the step count, never from the summed time: the same step always gives the same moment.
	return static_cast<double>(Step) / FMath::Max(1, Config->StepsPerSecond);
}

void UEvoSimulationSubsystem::AllocateFields()
{
	WorldFields = FEvoWorldFields();
	if (Grid.IsValid() && Config) { WorldFields.Allocate(*Grid, Config->Fields); }
	bAmbientDirty = false;
}

void UEvoSimulationSubsystem::StartFields()
{
	if (!WorldFields.IsReady()) { return; }
	RefreshSlope();
	UpdateSun(StepCount);
	ComputeWindField(StepCount);
	ComputeWeatherField();
	ComputeDaylight();
	ComputeSubstrate();
	ComputeFeltTemperature();
	ComputeAmbientNoise();
	for (int64& Step : WorldFields.LastStep) { Step = StepCount; }
}

void UEvoSimulationSubsystem::SaveFields(TArray<FEvoFieldSave>& Out) const
{
	using namespace EvoFieldsPrivate;
	Out.Reset();
	if (!WorldFields.IsReady()) { return; }
	const FEvoWorldFields& W = WorldFields;
	auto Field = [&Out, &W](EEvoWorldField Kind) -> FEvoFieldSave&
	{
		FEvoFieldSave& Save = Out.AddDefaulted_GetRef();
		Save.Id = FEvoWorldFields::FieldId(Kind);
		Save.LastStep = W.LastStep[static_cast<int32>(Kind)];
		return Save;
	};
	auto Channel = [](FEvoFieldSave& Save, FName Id, const TArray<float>& Values)
	{
		FEvoFieldChannelSave& C = Save.Channels.AddDefaulted_GetRef();
		C.Id = Id;
		C.Values = Values;
	};
	// Pure fields (light, wind) only keep their step: they are computed again at loading.
	Field(EEvoWorldField::Light);
	Field(EEvoWorldField::Wind);
	FEvoFieldSave& Weather = Field(EEvoWorldField::Weather);
	Channel(Weather, Fog, W.Fog);
	Channel(Weather, Rain, W.Rain);
	Channel(Weather, Storm, W.Storm);
	// The noise of this step is laid again from the living at the next one; the calls of this step wait for it.
	FEvoFieldSave& Noise = Field(EEvoWorldField::Noise);
	for (int32 L = 0; L < EvoLayerCount; ++L)
	{
		if (W.NoisePending[L].ContainsByPredicate([](float V) { return V != 0.f; })) { Channel(Noise, PendingId(L), W.NoisePending[L]); }
	}
	FEvoFieldSave& Scent = Field(EEvoWorldField::Scent);
	const TArray<FEvoScentChannel>& Channels = Config->Fields.Scent.Channels;
	for (int32 C = 0; C < W.Scent.Num(); ++C)
	{
		Channel(Scent, Channels[C].Id, W.Scent[C]);
		if (W.ScentSources[C].ContainsByPredicate([](float V) { return V != 0.f; })) { Channel(Scent, SourcesId(Channels[C].Id), W.ScentSources[C]); }
	}
	FEvoFieldSave& Substrate = Field(EEvoWorldField::Substrate);
	const TArray<FEvoSubstrateKind>& Kinds = Config->Fields.Substrate.Kinds;
	for (int32 K = 0; K < W.Substrate.Num(); ++K) { Channel(Substrate, Kinds[K].Id, W.Substrate[K]); }
	FEvoFieldSave& Heat = Field(EEvoWorldField::Heat);
	Channel(Heat, Felt, W.FeltTemperature);
}

void UEvoSimulationSubsystem::RestoreFields(const TArray<FEvoFieldSave>& Saved)
{
	using namespace EvoFieldsPrivate;
	if (!WorldFields.IsReady()) { return; }
	FEvoWorldFields& W = WorldFields;
	const int32 N = W.NumCells;
	W.ResetClocks();
	W.PendingLayers = 0;
	auto Find = [&Saved](EEvoWorldField Kind) { return Saved.FindByPredicate([Kind](const FEvoFieldSave& S) { return S.Id == FEvoWorldFields::FieldId(Kind); }); };
	auto Take = [N](const FEvoFieldSave* Save, FName Id, TArray<float>& Into)
	{
		const FEvoFieldChannelSave* C = Save ? Save->Channels.FindByPredicate([Id](const FEvoFieldChannelSave& Ch) { return Ch.Id == Id; }) : nullptr;
		if (!C || C->Values.Num() != N) { return false; }
		Into = C->Values;
		return true;
	};
	auto Step = [this](const FEvoFieldSave* Save) { return Save && Save->LastStep >= 0 && Save->LastStep <= StepCount ? Save->LastStep : StepCount; };

	RefreshSlope();
	UpdateSun(StepCount);
	// Wind: a pure function of the step it was last computed at (and of the relief, restored).
	const FEvoFieldSave* Wind = Find(EEvoWorldField::Wind);
	ComputeWindField(Wind ? Step(Wind) : LastBeat(StepCount, Config->Fields.Wind.IntervalSteps));
	// Weather: its fronts are pure, but it read the moisture of its own step: published values come from the save.
	const FEvoFieldSave* Weather = Find(EEvoWorldField::Weather);
	if (Take(Weather, Fog, W.Fog) && Take(Weather, Rain, W.Rain) && Take(Weather, Storm, W.Storm)) { W.LastStep[static_cast<int32>(EEvoWorldField::Weather)] = Step(Weather); }
	else { ComputeWeatherField(); }
	const FEvoFieldSave* Noise = Find(EEvoWorldField::Noise);
	for (int32 L = 0; L < EvoLayerCount; ++L)
	{
		W.NoiseEmitted[L].Init(0.f, N);
		W.HeatEmitted[L].Init(0.f, N);
		if (!Take(Noise, PendingId(L), W.NoisePending[L])) { W.NoisePending[L].Init(0.f, N); }
		else { W.PendingLayers |= 1u << L; }
	}
	W.EmittedLayers = W.HeatLayers = 0;
	W.LastStep[static_cast<int32>(EEvoWorldField::Noise)] = Step(Noise);
	// Scents and sources by channel Id: a channel the save did not hold starts empty (no fictive trace).
	const FEvoFieldSave* Scent = Find(EEvoWorldField::Scent);
	const TArray<FEvoScentChannel>& Channels = Config->Fields.Scent.Channels;
	for (int32 C = 0; C < W.Scent.Num(); ++C)
	{
		if (!Take(Scent, Channels[C].Id, W.Scent[C])) { W.Scent[C].Init(0.f, N); }
		if (!Take(Scent, SourcesId(Channels[C].Id), W.ScentSources[C])) { W.ScentSources[C].Init(0.f, N); }
	}
	W.LastStep[static_cast<int32>(EEvoWorldField::Scent)] = Scent ? Step(Scent) : LastBeat(StepCount, Config->Fields.Scent.IntervalSteps);
	const FEvoFieldSave* Substrate = Find(EEvoWorldField::Substrate);
	bool bSubstrate = Substrate != nullptr;
	const TArray<FEvoSubstrateKind>& Kinds = Config->Fields.Substrate.Kinds;
	for (int32 K = 0; K < W.Substrate.Num() && bSubstrate; ++K) { bSubstrate = Take(Substrate, Kinds[K].Id, W.Substrate[K]); }
	if (bSubstrate)
	{
		for (int32 Cell = 0; Cell < N; ++Cell)
		{
			int32 Main = 0;
			for (int32 K = 1; K < W.Substrate.Num(); ++K) { if (W.Substrate[K][Cell] > W.Substrate[Main][Cell]) { Main = K; } }
			W.MainSubstrate[Cell] = static_cast<uint8>(Main);
		}
		W.LastStep[static_cast<int32>(EEvoWorldField::Substrate)] = Step(Substrate);
		MixSubstrateEffects();
	}
	else { ComputeSubstrate(); }
	// Light of the last step: the sun of its time, the weather and the zones it saw (all restored).
	ComputeDaylight();
	const FEvoFieldSave* Heat = Find(EEvoWorldField::Heat);
	if (Take(Heat, Felt, W.FeltTemperature)) { W.LastStep[static_cast<int32>(EEvoWorldField::Heat)] = Step(Heat); }
	else { ComputeFeltTemperature(); }
	ComputeAmbientNoise();
}

void UEvoSimulationSubsystem::InvalidateTerrainFields()
{
	if (!WorldFields.IsReady()) { return; }
	// At their own step: a gesture while paused redraws them without advancing anything.
	RefreshSlope();
	const int64 WindStep = WorldFields.LastStep[static_cast<int32>(EEvoWorldField::Wind)];
	ComputeWindField(WindStep >= 0 ? WindStep : StepCount);
	ComputeSubstrate();
	ComputeAmbientNoise();
}

uint32 UEvoSimulationSubsystem::ComputeFieldChecksum() const
{
	return WorldFields.Checksum();
}

// ------------------------------------------------------------------------------------------------ Step

namespace EvoFieldsPrivate
{
	/** Adds the time of one part to the profile while evo.StepCost runs (reads the clock only then). */
	struct FPartTimer
	{
		double* Slot;
		double Start;
		FPartTimer(bool bProfile, FEvoWorldFields& Fields, int32 Part) : Slot(bProfile ? &Fields.ProfileMs[Part] : nullptr), Start(bProfile ? FPlatformTime::Seconds() : 0.0) {}
		~FPartTimer() { if (Slot) { *Slot += (FPlatformTime::Seconds() - Start) * 1000.0; } }
	};
}

void UEvoSimulationSubsystem::UpdateFieldsBeforeClimate()
{
	using namespace EvoFieldsPrivate;
	if (!WorldFields.IsReady()) { return; }
	const FEvoWorldFieldSettings& S = Config->Fields;
	if (StepCount % S.GetInterval(EEvoWorldField::Wind) == 0)
	{
		const FPartTimer Timer(StepProfile != nullptr, WorldFields, 1);
		ComputeWindField(StepCount);
		bAmbientDirty = true;
	}
	if (StepCount % S.GetInterval(EEvoWorldField::Weather) == 0)
	{
		const FPartTimer Timer(StepProfile != nullptr, WorldFields, 2);
		ComputeWeatherField();
		bAmbientDirty = true;
	}
}

void UEvoSimulationSubsystem::UpdateFieldsAfterClimate()
{
	using namespace EvoFieldsPrivate;
	if (!WorldFields.IsReady()) { return; }
	const FEvoWorldFieldSettings& S = Config->Fields;
	const bool bProfile = StepProfile != nullptr;
	if (StepCount % S.GetInterval(EEvoWorldField::Substrate) == 0) { const FPartTimer Timer(bProfile, WorldFields, 5); ComputeSubstrate(); }
	if (StepCount % S.GetInterval(EEvoWorldField::Heat) == 0) { const FPartTimer Timer(bProfile, WorldFields, 6); ComputeFeltTemperature(); }
	if (bAmbientDirty) { const FPartTimer Timer(bProfile, WorldFields, 7); ComputeAmbientNoise(); }
}

void UEvoSimulationSubsystem::UpdateFieldsBeforeDecisions(float Dt)
{
	if (!WorldFields.IsReady())
	{
		UpdateSun(StepCount);
		return;
	}
	using namespace EvoFieldsPrivate;
	FEvoWorldFields& W = WorldFields;
	const FEvoWorldFieldSettings& S = Config->Fields;
	const int32 N = W.NumCells;
	{
		const FPartTimer Timer(StepProfile != nullptr, W, 0);
		UpdateSun(StepCount);
		ComputeDaylight();
	}
	TOptional<FPartTimer> Living;
	Living.Emplace(StepProfile != nullptr, W, 3);

	// Noise of this step: the calls of the last one, then the steps of the living at the start of this one. Heat of the bodies.
	// Only the layers that held something are cleared (most animals live on the ground or in the trees).
	for (int32 L = 0; L < EvoLayerCount; ++L)
	{
		Swap(W.NoiseEmitted[L], W.NoisePending[L]);
		if (W.EmittedLayers & (1u << L)) { FMemory::Memzero(W.NoisePending[L].GetData(), N * sizeof(float)); }
		if (W.HeatLayers & (1u << L)) { FMemory::Memzero(W.HeatEmitted[L].GetData(), N * sizeof(float)); }
	}
	W.EmittedLayers = W.PendingLayers;
	W.PendingLayers = 0;
	W.HeatLayers = 0;
	PrepareCreatures();
	const int32 Channels = W.Scent.Num();
	// Channels fed by each kind of source (EEvoScentSource), as bit masks.
	int32 SourceOf[static_cast<int32>(EEvoScentSource::Carcass) + 1];
	for (int32& Source : SourceOf) { Source = 0; }
	const TArray<FEvoScentChannel>& ChannelSettings = S.Scent.Channels;
	for (int32 C = 0; C < Channels; ++C) { SourceOf[static_cast<int32>(ChannelSettings[C].Source)] |= 1 << C; }
	for (int32 Index = 0; Index < Creatures.Num(); ++Index)
	{
		const FEvoCreature& C = Creatures[Index];
		if (!C.bAlive || !W.Daylight.IsValidIndex(C.Cell) || C.Layer >= EvoLayerCount) { continue; }
		const float Mass = C.Phenotype.BodyMass;
		if (C.TargetCell != INDEX_NONE && C.TargetCell != C.Cell && C.State != EEvoCreatureState::Gliding && C.CarrierId == INDEX_NONE)
		{
			W.NoiseEmitted[C.Layer][C.Cell] += S.Noise.StepLoudness * Mass * C.Phenotype.Speed;
			W.EmittedLayers |= 1u << C.Layer;
		}
		W.HeatEmitted[C.Layer][C.Cell] += Prepared[Index].BodyHeat;
		W.HeatLayers |= 1u << C.Layer;
		if (Channels == 0) { continue; }
		const bool bAdult = C.Age >= C.Phenotype.MaturityAge;
		int32 Mask = SourceOf[static_cast<int32>(C.Diet == EEvoDiet::Herbivore ? EEvoScentSource::Prey : EEvoScentSource::Hunters)];
		if (bAdult) { Mask |= SourceOf[static_cast<int32>(EEvoScentSource::Adults)]; }
		if (bAdult && C.ReproCooldown <= 0.f) { Mask |= SourceOf[static_cast<int32>(EEvoScentSource::Mates)]; }
		for (int32 Ch = 0; Mask; ++Ch, Mask >>= 1)
		{
			if (Mask & 1) { W.ScentSources[Ch][C.Cell] += ChannelSettings[Ch].Rate * Mass * Dt; }
		}
	}
	// Carrion smells by the stock of every carcass food.
	if (const int32 Carrion = SourceOf[static_cast<int32>(EEvoScentSource::Carcass)])
	{
		for (int32 F = 0; F < Foods.Num(); ++F)
		{
			if (Foods[F]->Source != EEvoFoodSource::Carcass || FoodStocks[F].Num() != N) { continue; }
			for (int32 Ch = 0; Ch < Channels; ++Ch)
			{
				if (!(Carrion & (1 << Ch))) { continue; }
				const float Rate = ChannelSettings[Ch].Rate * Dt;
				TArray<float>& Sources = W.ScentSources[Ch];
				for (int32 Cell = 0; Cell < N; ++Cell) { Sources[Cell] += Rate * FoodStocks[F][Cell]; }
			}
		}
	}
	// Lures of the player (phase 7E-3): scent laid by the zones while they last, carried like any other.
	for (const FZoneScent& Lure : ZoneScents)
	{
		if (W.ScentSources.IsValidIndex(Lure.Channel) && W.ScentSources[Lure.Channel].IsValidIndex(Lure.Cell)) { W.ScentSources[Lure.Channel][Lure.Cell] += Lure.Rate * Dt; }
	}
	W.LastStep[static_cast<int32>(EEvoWorldField::Noise)] = StepCount;
	Living.Reset();

	// Scents: what was laid since the last update joins the field, which is then carried, washed and faded.
	const int32 ScentInterval = S.GetInterval(EEvoWorldField::Scent);
	if (Channels > 0 && StepCount % ScentInterval == 0)
	{
		const FPartTimer Timer(StepProfile != nullptr, W, 4);
		W.AdvanceScent(*Grid, S.Scent, Dt * ScentInterval);
		W.LastStep[static_cast<int32>(EEvoWorldField::Scent)] = StepCount;
	}
}

void UEvoSimulationSubsystem::PrepareCreatures()
{
	// What the world does to each animal where it stands: read from the layers of the step, written on the animal alone.
	Prepared.SetNumUninitialized(Creatures.Num(), EAllowShrinking::No);
	PreparedStep = StepCount;
	auto Prepare = [this](int32 Index)
	{
		FEvoCreature& C = Creatures[Index];
		FPrepared& Out = Prepared[Index];
		Out.Cell = INDEX_NONE;
		Out.BodyHeat = 0.f;
		if (!C.bAlive || !WorldFields.Daylight.IsValidIndex(C.Cell) || C.Layer >= EvoLayerCount) { return; }
		const float Mass = C.Phenotype.BodyMass;
		if (C.Phenotype.HeatMassOf != Mass)
		{
			C.Phenotype.HeatMass = ComputeHeatMass(Mass);
			C.Phenotype.HeatMassOf = Mass;
		}
		// Thermal response of the step (phase 7E-2), for every animal before the first decision: what the others read of it too.
		const FEvoThermalResponse Thermal = EvaluateThermal(C.Phenotype, C.Cell, C.Layer);
		C.Activity = Thermal.Activity;
		C.ThermalUpkeep = Thermal.Upkeep;
		Out.BodyHeat = Thermal.BodyHeat;
		Out.Cell = C.Cell;
		EvaluateEnvironment(C.Phenotype, C.Cell, Out.Here);
	};
	// A small population is quicker on one thread.
	const int32 Num = Creatures.Num();
	if (Num < 400)
	{
		for (int32 Index = 0; Index < Num; ++Index) { Prepare(Index); }
		return;
	}
	EvoParallel::Cells(Num, [&Prepare](int32 First, int32 Last)
	{
		for (int32 Index = First; Index < Last; ++Index) { Prepare(Index); }
	});
}

void UEvoSimulationSubsystem::DepositCall(const FEvoCreature& C, EEvoCreatureAction Action)
{
	if (!WorldFields.IsReady() || !WorldFields.Daylight.IsValidIndex(C.Cell) || C.Layer >= EvoLayerCount) { return; }
	const FEvoCallLoudness& Calls = Config->Fields.Noise.Calls;
	float Loudness = 0.f;
	switch (Action)
	{
	case EEvoCreatureAction::Watch: Loudness = Calls.Alarm; break;
	case EEvoCreatureAction::Hunt:
	case EEvoCreatureAction::PackHunt: Loudness = Calls.Attack; break;
	case EEvoCreatureAction::Capture: Loudness = Calls.Capture; break;
	case EEvoCreatureAction::Flee: Loudness = Calls.Flight; break;
	case EEvoCreatureAction::Defend: Loudness = Calls.Defence; break;
	case EEvoCreatureAction::Wrestle: Loudness = Calls.Wrestle; break;
	case EEvoCreatureAction::Birth: Loudness = Calls.Birth; break;
	default: break;
	}
	if (Loudness > 0.f)
	{
		WorldFields.NoisePending[C.Layer][C.Cell] += Loudness;
		WorldFields.PendingLayers |= 1u << C.Layer;
	}
}

// ------------------------------------------------------------------------------------------------ Fields

void UEvoSimulationSubsystem::UpdateSun(int64 Step)
{
	// The calendar of the step, then the sun of the last completed step (never the interpolated sky of the display).
	const FEvoCalendarSettings& Calendar = Config->Fields.Calendar;
	// Length and tilt of the levers (phase 7E-3), or the config's.
	WorldFields.YearPhase = GetYearPhase(Step);
	const float Swing = FMath::Sin(2.f * UE_PI * WorldFields.YearPhase);
	const float TiltDegrees = GetSeasonTilt();
	WorldFields.Declination = Calendar.BaseDeclination + TiltDegrees * Swing;
	// The season of a cell is SeasonLatitude x SeasonSwing (phase 7E-2): exactly 0 without tilt, mean 0 over a year.
	WorldFields.SeasonSwing = Swing * TiltDegrees / FMath::Max(1.f, Calendar.ReferenceTilt);
	const FQuat Tilt = FRotator(0.f, 0.f, 23.f).Quaternion();
	WorldFields.SunAxis = FVector3f(Tilt.RotateVector(FVector::UpVector));
	// SeasonTilt 0 and BaseDeclination 12: exactly the course of the sun before phase 7E.
	SunDirection = FVector3f(-(Tilt * FRotator(-WorldFields.Declination, GetSunAngle(), 0.f).Quaternion()).GetForwardVector());
}

void UEvoSimulationSubsystem::RefreshSlope()
{
	if (!WorldFields.IsReady()) { return; }
	for (int32 Cell = 0; Cell < WorldFields.NumCells; ++Cell)
	{
		float Steepest = 0.f;
		for (const int32 Neighbor : Grid->GetNeighbors(Cell)) { Steepest = FMath::Max(Steepest, FMath::Abs(Altitude[Cell] - Altitude[Neighbor])); }
		WorldFields.Slope[Cell] = Steepest;
	}
}

void UEvoSimulationSubsystem::ComputeWindField(int64 Step)
{
	const FEvoWorldFieldSettings& S = Config->Fields;
	const double Time = GetFieldTime(Step);
	// The belts follow the seasons (10 degrees of swing while the sun keeps its course).
	const float Phase = GetYearPhase(Step);
	const float Tilt = GetSeasonTilt();
	const float Shift = S.Calendar.WindBeltShift * (Tilt > 0.f ? Tilt : 10.f) * FMath::Sin(2.f * UE_PI * Phase);
	WorldFields.ComputeWindField(*Grid, Time, Seed, Shift, S.Wind, WorldFields.Wind);
	for (int32 Cell = 0; Cell < WorldFields.NumCells; ++Cell)
	{
		if (Altitude[Cell] > 0.f) { WorldFields.Wind[Cell] *= 1.f - S.Wind.HighlandDrag * FMath::Clamp(Altitude[Cell] / S.Wind.HighlandAltitude, 0.f, 1.f); }
	}
	// Lasting wind of the player (phase 7E-3): sheltered valleys and wind corridors.
	if (WindSetting.Num() == WorldFields.NumCells)
	{
		for (int32 Cell = 0; Cell < WorldFields.NumCells; ++Cell) { WorldFields.Wind[Cell] *= WindSetting[Cell]; }
	}
	WorldFields.LastStep[static_cast<int32>(EEvoWorldField::Wind)] = Step;
}

void UEvoSimulationSubsystem::ComputeWeatherField()
{
	const FEvoWeatherSettings& S = Config->Fields.Weather;
	TArray<FEvoFront> Fronts;
	FEvoWorldFields::ComputeFronts(GetFieldTime(StepCount), Seed, Grid->GetMeanCellAngle(), Config->Fields.Wind, S, Fronts);
	FEvoWorldFields& W = WorldFields;
	for (int32 Cell = 0; Cell < W.NumCells; ++Cell)
	{
		const FVector3f& P = Grid->GetCellCenter(Cell);
		float Clear = 1.f;
		for (const FEvoFront& Front : Fronts)
		{
			const float Dot = FVector3f::DotProduct(P, Front.Center);
			if (Dot <= Front.CosRadius) { continue; }
			const float T = FMath::Clamp((Dot - Front.CosRadius) / FMath::Max(1.e-6f, 1.f - Front.CosRadius), 0.f, 1.f);
			Clear *= 1.f - Front.Strength * T * T * (3.f - 2.f * T);
		}
		const float Moisture = Altitude[Cell] < 0.f ? 1.f : FMath::SmoothStep(S.DryAir, FMath::Min(1.f, S.DryAir + 0.5f), Humidity[Cell]);
		// Lasting tendency of the player (phase 7E-3): a drizzle on wet skies, fronts that dissolve under clear ones.
		const float Tendency = WeatherSetting.IsValidIndex(Cell) ? WeatherSetting[Cell] : 0.f;
		float Wet = (1.f - Clear) * Moisture;
		if (Tendency > 0.f) { Wet += Tendency * S.TendencyDrizzle * Moisture; }
		else if (Tendency < 0.f) { Wet *= 1.f + Tendency; }
		const float Rain = FMath::Clamp((Wet - S.RainThreshold) / FMath::Max(0.05f, 1.f - S.RainThreshold), 0.f, 1.f);
		W.Rain[Cell] = Rain;
		W.Storm[Cell] = FMath::Clamp((Rain - S.StormRain) / FMath::Max(0.05f, 1.f - S.StormRain), 0.f, 1.f) * FMath::SmoothStep(S.StormWarmFrom, S.StormWarmFull, Temperature[Cell]);
		const float FogShift = Tendency * S.TendencyFog;
		W.Fog[Cell] = FMath::SmoothStep(S.FogMoistureFrom - FogShift, S.FogMoistureFull - FogShift, Humidity[Cell]) * (1.f - FMath::SmoothStep(0.f, S.FogCalm, W.Wind[Cell].Size()))
			* (1.f - FMath::SmoothStep(S.FogWarmth - 8.f, S.FogWarmth, Temperature[Cell]));
	}
	W.LastStep[static_cast<int32>(EEvoWorldField::Weather)] = StepCount;
}

void UEvoSimulationSubsystem::ComputeDaylight()
{
	const FEvoLightSettings& S = Config->Fields.Light;
	FEvoWorldFields& W = WorldFields;
	for (int32 Cell = 0; Cell < W.NumCells; ++Cell)
	{
		if (ZoneDark.IsValidIndex(Cell) && ZoneDark[Cell]) { W.Daylight[Cell] = 0.f; continue; }
		const float Sun = FMath::SmoothStep(S.DuskEnd, S.DayStart, FVector3f::DotProduct(SunDirection, Grid->GetCellCenter(Cell)));
		W.Daylight[Cell] = Sun * (1.f - S.CloudDim * FMath::Max(W.Rain[Cell], 0.6f * W.Fog[Cell]));
	}
	W.LastStep[static_cast<int32>(EEvoWorldField::Light)] = StepCount;
}

void UEvoSimulationSubsystem::ComputeSubstrate()
{
	FEvoWorldFields& W = WorldFields;
	const TArray<FEvoSubstrateKind>& Kinds = Config->Fields.Substrate.Kinds;
	const int32 K = W.Substrate.Num();
	if (K == 0) { return; }
	for (int32 Cell = 0; Cell < W.NumCells; ++Cell)
	{
		// In order of priority: each kind takes its share of what the earlier ones left; the last takes the rest.
		float Left = 1.f;
		int32 Main = K - 1;
		float Best = -1.f;
		for (int32 Kind = 0; Kind < K; ++Kind)
		{
			const float Share = Kind == K - 1 ? Left : Left * EvaluateDrivers(Kinds[Kind].Conditions, Cell);
			W.Substrate[Kind][Cell] = Share;
			Left -= Share;
			if (Share > Best) { Best = Share; Main = Kind; }
		}
		// Painted ground (phase 7E-3): the painted shares replace as much of the mix the rules give.
		float Painted = 0.f;
		for (int32 Kind = 0; Kind < FMath::Min(K, GroundPaint.Num()); ++Kind) { Painted += GroundPaint[Kind].IsValidIndex(Cell) ? GroundPaint[Kind][Cell] : 0.f; }
		if (Painted > 0.f)
		{
			const float Kept = FMath::Max(0.f, 1.f - Painted);
			Best = -1.f;
			for (int32 Kind = 0; Kind < K; ++Kind)
			{
				const float Share = W.Substrate[Kind][Cell] * Kept + GetGroundPaint(Kind, Cell);
				W.Substrate[Kind][Cell] = Share;
				if (Share > Best) { Best = Share; Main = Kind; }
			}
		}
		W.MainSubstrate[Cell] = static_cast<uint8>(Main);
	}
	W.LastStep[static_cast<int32>(EEvoWorldField::Substrate)] = StepCount;
	MixSubstrateEffects();
}

void UEvoSimulationSubsystem::MixSubstrateEffects()
{
	// The effects of the ground of each cell, mixed by the shares of its kinds (derived from the shares: never saved).
	FEvoWorldFields& W = WorldFields;
	const TArray<FEvoSubstrateKind>& Kinds = Config->Fields.Substrate.Kinds;
	const int32 K = FMath::Min(W.Substrate.Num(), Kinds.Num());
	for (int32 Cell = 0; Cell < W.NumCells; ++Cell)
	{
		float Speed = 0.f, Burn = 0.f, Dig = 0.f, Keep = 0.f, Total = 0.f;
		for (int32 Kind = 0; Kind < K; ++Kind)
		{
			const float Share = W.Substrate[Kind][Cell];
			if (Share <= 0.f) { continue; }
			Speed += Share * Kinds[Kind].WalkSpeed;
			Burn += Share * Kinds[Kind].WalkBurn;
			Dig += Share * Kinds[Kind].DigEase;
			Keep += Share * Kinds[Kind].TrackKeep;
			Total += Share;
		}
		const bool bAny = Total > 1.e-6f;
		const float Scale = Config->Fields.Substrate.EffectScale;
		W.WalkSpeed[Cell] = bAny ? FMath::Lerp(1.f, Speed / Total, Scale) : 1.f;
		W.WalkBurn[Cell] = bAny ? FMath::Lerp(1.f, Burn / Total, Scale) : 1.f;
		W.DigEase[Cell] = bAny ? FMath::Lerp(1.f, Dig / Total, Scale) : 1.f;
		W.TrackInverse[Cell] = bAny ? FMath::Lerp(1.f, Total / FMath::Max(0.05f * Total, Keep), Scale) : 1.f;
	}
}

void UEvoSimulationSubsystem::ComputeFeltTemperature()
{
	const FEvoHeatSettings& S = Config->Fields.Heat;
	FEvoWorldFields& W = WorldFields;
	for (int32 Cell = 0; Cell < W.NumCells; ++Cell)
	{
		W.FeltTemperature[Cell] = Temperature[Cell] - S.WindChill * W.Wind[Cell].Size() - S.RainChill * W.Rain[Cell] + S.SunWarmth * (W.Daylight[Cell] - 0.5f);
	}
	// Heat (or cold) given off by the zones of the player (phase 7E-3), while they last.
	if (ZoneHeat.Num() == W.NumCells)
	{
		for (int32 Cell = 0; Cell < W.NumCells; ++Cell) { W.FeltTemperature[Cell] += ZoneHeat[Cell]; }
	}
	W.LastStep[static_cast<int32>(EEvoWorldField::Heat)] = StepCount;
}

void UEvoSimulationSubsystem::ComputeAmbientNoise()
{
	const FEvoNoiseSettings& S = Config->Fields.Noise;
	FEvoWorldFields& W = WorldFields;
	for (int32 Cell = 0; Cell < W.NumCells; ++Cell)
	{
		const float Waves = NextToWater[Cell] ? 1.f : Altitude[Cell] < 0.f ? 0.5f : 0.f;
		W.NoiseAmbient[Cell] = S.WaveLoudness * Waves * W.Wind[Cell].Size() + S.RainLoudness * W.Rain[Cell] + S.StormLoudness * W.Storm[Cell];
	}
	// Noise of the zones of the player (phase 7E-3): it covers the sounds of the place like the waves and the rain.
	if (ZoneNoise.Num() == W.NumCells)
	{
		for (int32 Cell = 0; Cell < W.NumCells; ++Cell) { W.NoiseAmbient[Cell] += ZoneNoise[Cell]; }
	}
	bAmbientDirty = false;
}

// ------------------------------------------------------------------------------------------------ Queries

float UEvoSimulationSubsystem::GetWindAlong(int32 Cell, int32 Target) const
{
	const FEvoWorldFields& W = WorldFields;
	if (!W.Wind.IsValidIndex(Cell) || !W.EdgeOffsets.IsValidIndex(Cell + 1)) { return 0.f; }
	const TConstArrayView<int32> Neighbors = Grid->GetNeighbors(Cell);
	for (int32 K = 0; K < Neighbors.Num(); ++K)
	{
		if (Neighbors[K] == Target) { return FVector3f::DotProduct(W.Wind[Cell], W.EdgeDirections[W.EdgeOffsets[Cell] + K]); }
	}
	return 0.f;
}

FEvoThermalResponse UEvoSimulationSubsystem::EvaluateThermal(const FEvoPhenotype& P, int32 Cell, uint8 Layer) const
{
	if (!Grid.IsValid() || !Grid->IsValidCell(Cell) || TemperatureFactor == INDEX_NONE || !WorldFields.FeltTemperature.IsValidIndex(Cell))
	{
		return EvaluateThermalAt(P, TNumericLimits<float>::Max(), 0.f);
	}
	// Air of the factor (offsets of the powers included) plus what wind, rain and sun add, damped in a burrow or in the water.
	const FEvoThermalSettings& S = Config->Thermal;
	const bool bBuffered = Layer == static_cast<uint8>(EEvoHabitatLayer::Burrow) || Layer == static_cast<uint8>(EEvoHabitatLayer::Water)
		|| Layer == static_cast<uint8>(EEvoHabitatLayer::Seabed);
	const float Air = FactorValues[TemperatureFactor][Cell];
	const float Felt = Air + (WorldFields.FeltTemperature[Cell] - Temperature[Cell]) * (bBuffered ? 1.f - S.BurrowBuffer : 1.f);
	return EvaluateThermalAt(P, Felt, FeatureStress.IsValidIndex(Cell) ? FeatureStress[Cell] : 1.f);
}

float UEvoSimulationSubsystem::ComputeHeatMass(float BodyMass)
{
	return FMath::Pow(FMath::Max(BodyMass, 0.f), 0.75f);
}

FEvoThermalResponse UEvoSimulationSubsystem::EvaluateThermalAt(const FEvoPhenotype& P, float Felt, float Shelter) const
{
	FEvoThermalResponse Out;
	const FEvoThermalSettings& S = Config->Thermal;
	Out.Regulation = RegulationTrait != INDEX_NONE ? FMath::Clamp(P.GetTrait(RegulationTrait, S.MissingRegulation), 0.f, 1.f) : S.MissingRegulation;
	const float Endotherm = FMath::Lerp(S.EctothermHeat, 1.f, Out.Regulation);
	Out.BodyHeat = Config->Fields.Heat.BodyHeat * (P.HeatMassOf == P.BodyMass ? P.HeatMass : ComputeHeatMass(P.BodyMass)) * Endotherm;
	if (TemperatureFactor == INDEX_NONE || Felt == TNumericLimits<float>::Max()) { return Out; }
	Out.Felt = Felt;
	const FEvoToleranceWindow& Range = P.Tolerance[TemperatureFactor];
	Out.Cold = FMath::Clamp((Range.Low - Out.Felt) / FMath::Max(0.5f, S.ColdSpan), 0.f, 1.f) * Shelter;
	Out.Heat = FMath::Clamp((Out.Felt - Range.High) / FMath::Max(0.5f, S.HeatSpan), 0.f, 1.f) * Shelter;
	Out.Activity = FMath::Clamp(1.f - S.ColdSlowdown * Out.Cold * (1.f - Out.Regulation), S.MinActivity, 1.f);
	const float Shift = Out.Regulation - S.Neutral;
	Out.Upkeep = P.BaseBurn * Shift * (S.FixedCost + S.HeatingCost * Out.Cold + S.CoolingCost * Out.Heat);
	Out.ColdStress = FMath::Max(0.f, 1.f - S.ColdRelief * Shift);
	Out.HeatStress = FMath::Max(0.f, 1.f + S.HeatLoad * Shift);
	return Out;
}

void UEvoSimulationSubsystem::ComputeFireZone(TConstArrayView<int32> Cells, TConstArrayView<float> Weights, TArray<int32>& OutCells, TArray<float>& OutWeights) const
{
	// The brush burns at its strength; each ring, every burning cell sets alight the neighbours its wind blows towards
	// (FireWind x wind along the edge, share of its own strength). The gesture and its preview read the same zone.
	OutCells = TArray<int32>(Cells.GetData(), Cells.Num());
	OutWeights.Reset(Cells.Num());
	for (int32 Index = 0; Index < Cells.Num(); ++Index) { OutWeights.Add(Weights.IsValidIndex(Index) ? Weights[Index] : 1.f); }
	const FEvoWindSettings& S = Config->Fields.Wind;
	if (!WorldFields.IsReady() || S.FireWind <= 0.f || S.FireSpreadRings <= 0) { return; }
	TMap<int32, int32> Slot;
	for (int32 Index = 0; Index < OutCells.Num(); ++Index) { Slot.Add(OutCells[Index], Index); }
	TArray<float> Next;
	for (int32 Ring = 0; Ring < S.FireSpreadRings; ++Ring)
	{
		Next = OutWeights;
		const int32 Count = OutCells.Num();
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const int32 Cell = OutCells[Index];
			const float Strength = OutWeights[Index];
			if (Strength <= 0.01f || Altitude[Cell] < 0.f) { continue; }
			const TConstArrayView<int32> Neighbors = Grid->GetNeighbors(Cell);
			for (int32 K = 0; K < Neighbors.Num(); ++K)
			{
				const float Along = FVector3f::DotProduct(WorldFields.Wind[Cell], WorldFields.EdgeDirections[WorldFields.EdgeOffsets[Cell] + K]);
				const float Catch = Strength * FMath::Min(1.f, S.FireWind * Along);
				if (Catch <= 0.01f || Altitude[Neighbors[K]] < 0.f) { continue; }
				// Canonical order (cells of the brush, then in the order they caught): the same zone every time.
				int32* Found = Slot.Find(Neighbors[K]);
				if (!Found)
				{
					Found = &Slot.Add(Neighbors[K], OutCells.Num());
					OutCells.Add(Neighbors[K]);
					OutWeights.Add(0.f);
					Next.Add(0.f);
				}
				Next[*Found] = FMath::Max(Next[*Found], Catch);
			}
		}
		OutWeights = Next;
	}
}

float UEvoSimulationSubsystem::GetLight(int32 Cell, uint8 Layer) const
{
	if (!WorldFields.Daylight.IsValidIndex(Cell)) { return 0.f; }
	const FEvoLightSettings& S = Config->Fields.Light;
	const float Sky = WorldFields.Daylight[Cell];
	const float Depth = FMath::Max(0.f, -Altitude[Cell]);
	switch (static_cast<EEvoHabitatLayer>(Layer))
	{
	case EEvoHabitatLayer::Ground: return Sky * (1.f - S.CanopyShade * TreeCover[Cell]);
	case EEvoHabitatLayer::Understory: return Sky * (1.f - S.UnderstoryShade * TreeCover[Cell]);
	case EEvoHabitatLayer::Burrow: return 0.f;
	case EEvoHabitatLayer::Water: return Sky * FMath::Exp(-S.WaterAbsorption * 0.25f * Depth);
	case EEvoHabitatLayer::Seabed: return Sky * FMath::Exp(-S.WaterAbsorption * Depth);
	default: return Sky;
	}
}

float UEvoSimulationSubsystem::GetPhotoperiod(int32 Cell) const
{
	if (!Grid.IsValid() || !Grid->IsValidCell(Cell)) { return 0.f; }
	// Latitude about the axis the sun turns around, declination of the step.
	const float Latitude = FMath::Asin(FMath::Clamp(FVector3f::DotProduct(Grid->GetCellCenter(Cell), WorldFields.SunAxis), -1.f, 1.f));
	const float X = -FMath::Tan(Latitude) * FMath::Tan(FMath::DegreesToRadians(WorldFields.Declination));
	return FMath::Acos(FMath::Clamp(X, -1.f, 1.f)) / UE_PI;
}

float UEvoSimulationSubsystem::GetFieldMapValue(int32 MapCode, int32 Cell) const
{
	const FEvoWorldFields& W = WorldFields;
	if (!W.Daylight.IsValidIndex(Cell)) { return 0.f; }
	const EEvoFieldMap Map = static_cast<EEvoFieldMap>(MapCode / 16);
	const int32 Channel = MapCode % 16;
	auto Log = [](float Value, float Max) { return FMath::Clamp(FMath::Loge(1.f + FMath::Max(0.f, Value)) / FMath::Loge(1.f + Max), 0.f, 1.f); };
	auto SumLayers = [Cell](const TArray<float>* Layers) { float Sum = 0.f; for (int32 L = 0; L < EvoLayerCount; ++L) { Sum += Layers[L][Cell]; } return Sum; };
	switch (Map)
	{
	case EEvoFieldMap::Daylight: return W.Daylight[Cell];
	case EEvoFieldMap::Photoperiod: return GetPhotoperiod(Cell);
	case EEvoFieldMap::Wind:
	{
		const FEvoWindSettings& S = Config->Fields.Wind;
		return FMath::Clamp(W.Wind[Cell].Size() / FMath::Max(0.05f, S.BeltSpeed + S.SwirlSpeed), 0.f, 1.f);
	}
	case EEvoFieldMap::Weather: return FMath::Max3(W.Fog[Cell], W.Rain[Cell], W.Storm[Cell]);
	case EEvoFieldMap::NoiseEmitted: return Log(SumLayers(W.NoiseEmitted), 40.f);
	case EEvoFieldMap::NoiseAmbient: return Log(W.NoiseAmbient[Cell], 4.f);
	case EEvoFieldMap::Scent:
		// Shown up to 100 (or the cap, if lower): traces stay far below the cap of a crowded cell.
		return W.Scent.IsValidIndex(Channel) ? Log(W.Scent[Channel][Cell], FMath::Min(100.f, Config->Fields.Scent.Channels[Channel].Max)) : 0.f;
	case EEvoFieldMap::Substrate: return W.Substrate.Num() > 1 ? static_cast<float>(W.MainSubstrate[Cell]) / (W.Substrate.Num() - 1) : 0.f;
	case EEvoFieldMap::FeltTemperature: return FMath::Clamp((W.FeltTemperature[Cell] + 30.f) / 70.f, 0.f, 1.f);
	case EEvoFieldMap::BodyHeat: return Log(SumLayers(W.HeatEmitted), 40.f);
	}
	return 0.f;
}

// ------------------------------------------------------------------------------------------------ Reading (hover panel)

#define LOCTEXT_NAMESPACE "EvoFields"

int32 UEvoSimulationSubsystem::GetSeason(int32 Cell, float YearPhase) const
{
	const float Side = WorldFields.SeasonLatitude.IsValidIndex(Cell) ? WorldFields.SeasonLatitude[Cell] : 0.f;
	if (GetSeasonTilt() <= 0.f || FMath::Abs(Side) < 0.1f) { return INDEX_NONE; }
	// The year begins when the days of the north catch up with its nights; the other side is half a year away. A season is centred on its peak.
	const float Year = FMath::Frac(YearPhase + (Side < 0.f ? 0.5f : 0.f) + 0.125f);
	return FMath::Clamp(FMath::FloorToInt32(Year * 12.f), 0, 11);
}

FText UEvoSimulationSubsystem::DescribeSeason(int32 Cell, float YearPhase) const
{
	const int32 Season = GetSeason(Cell, YearPhase);
	if (Season == INDEX_NONE) { return FText::GetEmpty(); }
	static const FText Names[] = { LOCTEXT("EarlySpring", "early spring"), LOCTEXT("MidSpring", "mid spring"), LOCTEXT("LateSpring", "late spring"),
		LOCTEXT("EarlySummer", "early summer"), LOCTEXT("MidSummer", "midsummer"), LOCTEXT("LateSummer", "late summer"),
		LOCTEXT("EarlyAutumn", "early autumn"), LOCTEXT("MidAutumn", "mid autumn"), LOCTEXT("LateAutumn", "late autumn"),
		LOCTEXT("EarlyWinter", "early winter"), LOCTEXT("MidWinter", "midwinter"), LOCTEXT("LateWinter", "late winter") };
	return Names[Season];
}

FText UEvoSimulationSubsystem::DescribeFieldMap(int32 MapCode, int32 Cell, const FEvoCreature* Subject) const
{
	const FEvoWorldFields& W = WorldFields;
	if (!W.Daylight.IsValidIndex(Cell)) { return FText::GetEmpty(); }
	const FEvoWorldFieldSettings& S = Config->Fields;
	const EEvoFieldMap Map = static_cast<EEvoFieldMap>(MapCode / 16);
	const int32 Channel = MapCode % 16;
	auto Number = [](float Value, int32 Digits)
	{
		FNumberFormattingOptions Options;
		Options.MinimumFractionalDigits = Digits;
		Options.MaximumFractionalDigits = Digits;
		return FText::AsNumber(Value, &Options);
	};
	auto Times = [&Number](float Value) { return FText::Format(LOCTEXT("Times", "x{0}"), Number(Value, 2)); };
	// Age of the reading: the field was last computed at its own step (the map never computes anything).
	auto Age = [this](EEvoWorldField Field)
	{
		const int64 Step = GetFieldStep(Field);
		if (Step < 0) { return LOCTEXT("NotRead", "not read yet"); }
		FNumberFormattingOptions Options;
		Options.MaximumFractionalDigits = 1;
		return FText::Format(LOCTEXT("ReadAgo", "read {0} s ago"), FText::AsNumber((StepCount - Step) / static_cast<float>(FMath::Max(1, Config->StepsPerSecond)), &Options));
	};
	auto SeasonName = [this, Cell]()
	{
		const FText Season = DescribeSeason(Cell);
		return !Season.IsEmpty() ? Season : GetSeasonTilt() <= 0.f ? LOCTEXT("NoSeasons", "no seasons") : LOCTEXT("FewSeasons", "hardly any season here");
	};
	TArray<FText> Parts;
	switch (Map)
	{
	case EEvoFieldMap::Daylight:
	case EEvoFieldMap::Photoperiod:
	{
		const FEvoCalendarSettings& Calendar = S.Calendar;
		Parts.Add(FText::Format(LOCTEXT("ReadLight", "Daylight {0} · day length {1} · {2}"), FText::AsPercent(W.Daylight[Cell]), FText::AsPercent(GetPhotoperiod(Cell)), SeasonName()));
		// The calendar in force (the levers of the player, or the config's).
		Parts.Add(FText::Format(LOCTEXT("ReadCalendar", "Seasons {0}° · a day lasts {1} min, a year {2} min{3}"), Number(GetSeasonTilt(), 0), Number(GetDaySeconds() / 60.f, 1),
			Number(GetYearSeconds() / 60.f, 0), SkyLevers.SeasonTilt >= 0.f || SkyLevers.DaySeconds > 0.f || SkyLevers.YearSeconds > 0.f ? LOCTEXT("ReadCalendarSet", " (set by your hand)") : FText::GetEmpty()));
		const float Season = GetSeason(Cell);
		if (GetSeasonTilt() > 0.f)
		{
			Parts.Add(FText::Format(LOCTEXT("ReadSeason", "Grass grows {0}, fruit {1}; breeding asks {2} of reserve"),
				Times(FMath::Max(0.05f, 1.f + Calendar.GrowthSwing * Season)), Times(FMath::Max(0.05f, 1.f + Calendar.FruitSwing * Season)),
				Times(1.f + Calendar.WinterBreeding * FMath::Max(0.f, -Season))));
		}
		break;
	}
	case EEvoFieldMap::Wind:
	{
		const FVector3f V = W.Wind[Cell];
		const float Speed = V.Size();
		if (Speed < 0.01f || W.East[Cell].IsNearlyZero())
		{
			Parts.Add(FText::Format(LOCTEXT("ReadCalm", "Calm air · {0}"), Age(EEvoWorldField::Wind)));
			if (GetWindSetting(Cell) != 1.f) { Parts.Add(FText::Format(LOCTEXT("ReadWindLever", "Your hand sets the wind here at {0}"), Times(GetWindSetting(Cell)))); }
			break;
		}
		// Compass of the direction the wind blows towards, from the east and north of the cell.
		const float Angle = FMath::RadiansToDegrees(FMath::Atan2(FVector3f::DotProduct(V, W.North[Cell]), FVector3f::DotProduct(V, W.East[Cell])));
		static const FText Towards[] = { LOCTEXT("ToEast", "east"), LOCTEXT("ToNorthEast", "north-east"), LOCTEXT("ToNorth", "north"), LOCTEXT("ToNorthWest", "north-west"),
			LOCTEXT("ToWest", "west"), LOCTEXT("ToSouthWest", "south-west"), LOCTEXT("ToSouth", "south"), LOCTEXT("ToSouthEast", "south-east") };
		const int32 Sector = (FMath::RoundToInt(Angle / 45.f) % 8 + 8) % 8;
		Parts.Add(FText::Format(LOCTEXT("ReadWind", "Wind {0} cell/s towards the {1} · {2}"), Number(Speed, 2), Towards[Sector], Age(EEvoWorldField::Wind)));
		const float Glide = FMath::Clamp(1.f + S.Wind.GlideWind * Speed / FMath::Max(0.1f, Config->GlideSpeed), S.Wind.GlideWindRange.X, S.Wind.GlideWindRange.Y);
		Parts.Add(FText::Format(LOCTEXT("ReadWindEffects", "Glides downwind {0}; felt {1} °C colder; fires spread that way"), Times(Glide), Number(S.Heat.WindChill * Speed, 1)));
		if (GetWindSetting(Cell) != 1.f) { Parts.Add(FText::Format(LOCTEXT("ReadWindLever", "Your hand sets the wind here at {0}"), Times(GetWindSetting(Cell)))); }
		break;
	}
	case EEvoFieldMap::Weather:
	{
		const FEvoWeatherSettings& Weather = S.Weather;
		Parts.Add(FText::Format(LOCTEXT("ReadWeather", "Fog {0} · rain {1} · storm {2} · {3}"), FText::AsPercent(W.Fog[Cell]), FText::AsPercent(W.Rain[Cell]), FText::AsPercent(W.Storm[Cell]), Age(EEvoWorldField::Weather)));
		const float Sight = FMath::Max(Weather.MinSight, 1.f - Weather.FogSight * W.Fog[Cell] - Weather.RainSight * W.Rain[Cell]);
		Parts.Add(W.Fog[Cell] >= Weather.FogBlind
			? FText::Format(LOCTEXT("ReadWeatherBlind", "Sight in a hunt {0}; one ring less to look around"), Times(Sight))
			: FText::Format(LOCTEXT("ReadWeatherSight", "Sight in a hunt {0}"), Times(Sight)));
		const float Tendency = GetWeatherSetting(Cell);
		if (Tendency != 0.f)
		{
			Parts.Add(FText::Format(Tendency > 0.f ? LOCTEXT("ReadWetLever", "Your hand makes the skies wetter here ({0})") : LOCTEXT("ReadClearLever", "Your hand clears the skies here ({0})"),
				FText::AsPercent(FMath::Abs(Tendency))));
		}
		break;
	}
	case EEvoFieldMap::NoiseEmitted:
	{
		float Sum = 0.f;
		for (int32 L = 0; L < EvoLayerCount; ++L) { Sum += W.NoiseEmitted[L][Cell]; }
		Parts.Add(FText::Format(LOCTEXT("ReadNoise", "Animal noise {0} (steps of this step, calls of the last one)"), Number(Sum, 1)));
		break;
	}
	case EEvoFieldMap::NoiseAmbient:
		Parts.Add(FText::Format(LOCTEXT("ReadAmbient", "Ambient noise {0} (waves, rain, thunder)"), Number(W.NoiseAmbient[Cell], 2)));
		if (GetZoneNoise(Cell) > 0.f) { Parts.Add(FText::Format(LOCTEXT("ReadNoiseLever", "A rumble of yours adds {0} while it lasts"), Number(GetZoneNoise(Cell), 2))); }
		break;
	case EEvoFieldMap::Scent:
		if (W.Scent.IsValidIndex(Channel) && S.Scent.Channels.IsValidIndex(Channel))
		{
			const FEvoScentChannel& Def = S.Scent.Channels[Channel];
			Parts.Add(FText::Format(LOCTEXT("ReadScent", "{0} {1} · {2}"), Def.DisplayName, Number(W.Scent[Channel][Cell], 1), Age(EEvoWorldField::Scent)));
			if (Def.bTrail && W.TrackInverse.IsValidIndex(Cell))
			{
				Parts.Add(FText::Format(LOCTEXT("ReadTrail", "Trails here last {0} s (the ground keeps them {1})"), Number(Def.HalfLife / FMath::Max(0.05f, W.TrackInverse[Cell]), 0), Times(1.f / FMath::Max(0.05f, W.TrackInverse[Cell]))));
			}
		}
		break;
	case EEvoFieldMap::Substrate:
	{
		TArray<FText> Grounds;
		for (int32 K = 0; K < FMath::Min(W.Substrate.Num(), S.Substrate.Kinds.Num()); ++K)
		{
			if (W.Substrate[K][Cell] >= 0.05f) { Grounds.Add(FText::Format(LOCTEXT("ReadGroundShare", "{0} {1}"), S.Substrate.Kinds[K].DisplayName, FText::AsPercent(W.Substrate[K][Cell]))); }
		}
		Parts.Add(FText::Format(LOCTEXT("ReadGround", "Ground: {0}"), FText::Join(FText::FromString(TEXT(" · ")), Grounds)));
		Parts.Add(FText::Format(LOCTEXT("ReadGroundEffects", "Walk {0}, effort {1}, digging {2}, trails {3}"),
			Times(GetWalkSpeed(Cell)), Times(GetWalkBurn(Cell)), Times(GetDigEase(Cell)), Times(W.TrackInverse.IsValidIndex(Cell) ? 1.f / FMath::Max(0.05f, W.TrackInverse[Cell]) : 1.f)));
		TArray<FText> Painted;
		for (int32 K = 0; K < FMath::Min(GroundPaint.Num(), S.Substrate.Kinds.Num()); ++K)
		{
			if (GetGroundPaint(K, Cell) >= 0.05f) { Painted.Add(FText::Format(LOCTEXT("ReadGroundShare", "{0} {1}"), S.Substrate.Kinds[K].DisplayName, FText::AsPercent(GetGroundPaint(K, Cell)))); }
		}
		if (!Painted.IsEmpty()) { Parts.Add(FText::Format(LOCTEXT("ReadGroundLever", "Painted by your hand: {0}"), FText::Join(FText::FromString(TEXT(" · ")), Painted))); }
		break;
	}
	case EEvoFieldMap::FeltTemperature:
	case EEvoFieldMap::BodyHeat:
	{
		float Heat = 0.f;
		for (int32 L = 0; L < EvoLayerCount; ++L) { Heat += W.HeatEmitted[L][Cell]; }
		Parts.Add(FText::Format(LOCTEXT("ReadHeat", "Felt {0} °C (air {1} °C) · body heat {2} · {3}"), Number(W.FeltTemperature[Cell], 1), Number(Temperature[Cell], 1), Number(Heat, 1), Age(EEvoWorldField::Heat)));
		if (GetZoneHeat(Cell) != 0.f)
		{
			FNumberFormattingOptions Signed;
			Signed.AlwaysSign = true;
			Signed.MaximumFractionalDigits = 1;
			Parts.Add(FText::Format(LOCTEXT("ReadHeatLever", "A source of yours adds {0} °C felt while it lasts"), FText::AsNumber(GetZoneHeat(Cell), &Signed)));
		}
		// The followed animal here: its own response, as the metabolism would apply it in this cell.
		if (Subject && Subject->bAlive)
		{
			const FEvoThermalResponse R = EvaluateThermal(Subject->Phenotype, Cell, Subject->Layer < EvoLayerCount ? Subject->Layer : 0);
			Parts.Add(FText::Format(LOCTEXT("ReadSubjectHeat", "Followed animal here (regulation {0}): activity {1}, upkeep {2}/s, cold {3}, heat {4}"),
				FText::AsPercent(R.Regulation), FText::AsPercent(R.Activity), Number(R.Upkeep, 2), FText::AsPercent(R.Cold), FText::AsPercent(R.Heat)));
		}
		break;
	}
	default: break;
	}
	return FText::Join(FText::FromString(TEXT("\n")), Parts);
}

#undef LOCTEXT_NAMESPACE
