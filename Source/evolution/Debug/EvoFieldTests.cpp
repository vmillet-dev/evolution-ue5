// Evolution — fields of the world (phase 7E-1): evo.Fields reports them, evo.TestFields checks the transport (conservation, calm,
// wind and its inversion, poles and pentagons, half-life, rain, cap) on copies, then the cadence and the save in the live game:
// a replay from a save just before and just after a deadline, in the rain, with fading trails, ends on the same fields and the
// same biology; pure fields come back without advancing anything; an older save starts without traces; a gesture redraws the
// fields of the relief at their own step. PASSED / FAILED in the log. Puts the world back at the end.

#include "Core/EvoTypes.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoWorldFields.h"
#include "Simulation/EvoHexGrid.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"

#if !UE_BUILD_SHIPPING
namespace EvoFieldTests
{
	static double Total(const TArray<float>& Values)
	{
		double Sum = 0.0;
		for (const float V : Values) { Sum += V; }
		return Sum;
	}

	/** Weighted mean position of a quantity, back on the sphere. */
	static FVector3f Centroid(const FEvoHexGrid& Grid, const TArray<float>& Values)
	{
		FVector3f Sum = FVector3f::ZeroVector;
		for (int32 Cell = 0; Cell < Values.Num(); ++Cell) { Sum += Grid.GetCellCenter(Cell) * Values[Cell]; }
		return Sum.GetSafeNormal();
	}

	static void Report(UWorld* World)
	{
		const UEvoSimulationSubsystem* Sim = World ? World->GetSubsystem<UEvoSimulationSubsystem>() : nullptr;
		if (!Sim || !Sim->HasWorld()) { return; }
		const FEvoWorldFields& W = Sim->GetWorldFields();
		const FEvoWorldFieldSettings& S = Sim->GetConfig()->Fields;
		const FEvoHexGrid& Grid = Sim->GetGrid();
		const int32 N = W.NumCells;
		UE_LOG(LogEvolution, Display, TEXT("evo.Fields: step %lld, year %.2f (season %d), declination %.1f deg, checksum %08x"),
			Sim->GetStepCount(), W.YearPhase, FMath::FloorToInt(W.YearPhase * 4.f) + 1, W.Declination, Sim->ComputeFieldChecksum());
		for (int32 F = 0; F < EvoWorldFieldCount; ++F)
		{
			UE_LOG(LogEvolution, Display, TEXT("  %-10s every %2d steps, last %lld"), *FEvoWorldFields::FieldId(static_cast<EEvoWorldField>(F)).ToString(), S.GetInterval(static_cast<EEvoWorldField>(F)), W.LastStep[F]);
		}
		double Day = 0.0, Wind = 0.0, MaxWind = 0.0, Felt = 0.0, Air = 0.0, Ambient = 0.0, Noise = 0.0, Heat = 0.0;
		int32 Raining = 0, Foggy = 0, Stormy = 0, Land = 0;
		TArray<double> Grounds;
		Grounds.Init(0.0, W.Substrate.Num());
		for (int32 Cell = 0; Cell < N; ++Cell)
		{
			Day += W.Daylight[Cell];
			Wind += W.Wind[Cell].Size();
			MaxWind = FMath::Max(MaxWind, double(W.Wind[Cell].Size()));
			Raining += W.Rain[Cell] > 0.1f;
			Foggy += W.Fog[Cell] > 0.3f;
			Stormy += W.Storm[Cell] > 0.1f;
			Ambient += W.NoiseAmbient[Cell];
			for (int32 L = 0; L < EvoLayerCount; ++L) { Noise += W.NoiseEmitted[L][Cell]; Heat += W.HeatEmitted[L][Cell]; }
			if (Sim->GetAltitudes()[Cell] >= 0.f)
			{
				++Land;
				Felt += W.FeltTemperature[Cell];
				Air += Sim->GetTemperatures()[Cell];
				for (int32 K = 0; K < Grounds.Num(); ++K) { Grounds[K] += W.Substrate[K][Cell]; }
			}
		}
		UE_LOG(LogEvolution, Display, TEXT("  light: mean daylight %.2f; wind: mean %.3f, max %.3f cells/s; weather: rain %d, fog %d, storm %d cells of %d"),
			Day / N, Wind / N, MaxWind, Raining, Foggy, Stormy, N);
		UE_LOG(LogEvolution, Display, TEXT("  noise: animals %.1f, ambient mean %.2f; heat of the bodies %.1f; felt %.1f C against %.1f C on land"),
			Noise, Ambient / N, Heat, Felt / FMath::Max(1, Land), Air / FMath::Max(1, Land));
		for (int32 C = 0; C < W.Scent.Num(); ++C)
		{
			float Max = 0.f;
			int32 Cells = 0;
			for (const float V : W.Scent[C]) { Max = FMath::Max(Max, V); Cells += V > 1.f; }
			UE_LOG(LogEvolution, Display, TEXT("  scent %-10s total %.1f, max %.1f, %d cells above 1"), *S.Scent.Channels[C].Id.ToString(), Total(W.Scent[C]), Max, Cells);
		}
		// Slopes and moisture of the land: what the ground rules read.
		TArray<float> Slopes, Wet;
		for (int32 Cell = 0; Cell < N; ++Cell) { if (Sim->GetAltitudes()[Cell] >= 0.f) { Slopes.Add(W.Slope[Cell]); Wet.Add(Sim->GetHumidities()[Cell]); } }
		Slopes.Sort();
		Wet.Sort();
		auto At = [](const TArray<float>& Sorted, float Q) { return Sorted.IsEmpty() ? 0.f : Sorted[FMath::Clamp(FMath::FloorToInt(Q * Sorted.Num()), 0, Sorted.Num() - 1)]; };
		UE_LOG(LogEvolution, Display, TEXT("  land: slope p25 %.3f, p50 %.3f, p75 %.3f, p90 %.3f; humidity p25 %.2f, p50 %.2f, p75 %.2f, p90 %.2f"),
			At(Slopes, 0.25f), At(Slopes, 0.5f), At(Slopes, 0.75f), At(Slopes, 0.9f), At(Wet, 0.25f), At(Wet, 0.5f), At(Wet, 0.75f), At(Wet, 0.9f));
		FString Ground;
		for (int32 K = 0; K < Grounds.Num(); ++K) { Ground += FString::Printf(TEXT(" %s %.0f%%"), *S.Substrate.Kinds[K].Id.ToString(), 100.0 * Grounds[K] / FMath::Max(1, Land)); }
		UE_LOG(LogEvolution, Display, TEXT("  ground (land):%s"), *Ground);
		const TArray<FEvoHeatmapLayer> Layers = Sim->GetHeatmapLayers();
		FString Maps;
		for (int32 I = 0; I < Layers.Num(); ++I) { if (Layers[I].Source == EEvoHeatmapSource::WorldField) { Maps += FString::Printf(TEXT(" %d=%s"), I, *Layers[I].Name.ToString()); } }
		UE_LOG(LogEvolution, Display, TEXT("  maps:%s"), *Maps);
		(void)Grid;
	}

	static void Run(UWorld* World)
	{
		UEvoSimulationSubsystem* Sim = World ? World->GetSubsystem<UEvoSimulationSubsystem>() : nullptr;
		if (!Sim || !Sim->HasWorld() || !Sim->GetWorldFields().IsReady()) { UE_LOG(LogEvolution, Display, TEXT("evo.TestFields: FAILED (no world)")); return; }
		int32 Failures = 0, Checks = 0;
		auto Check = [&](bool bCondition, const FString& What)
		{
			++Checks;
			if (!bCondition) { ++Failures; UE_LOG(LogEvolution, Warning, TEXT("  fields: %s"), *What); }
		};
		const FEvoHexGrid& Grid = Sim->GetGrid();
		const FEvoWorldFieldSettings& S = Sim->GetConfig()->Fields;
		const int32 N = Grid.Num();
		const FEvoWorldFields& Live = Sim->GetWorldFields();
		const TArray<FVector3f> Calm;

		// --- Transport on copies of the real grid.
		{
			TArray<float> A, B;
			A.SetNumUninitialized(N);
			for (int32 Cell = 0; Cell < N; ++Cell) { A[Cell] = 100.f * FEvoWorldFields::Hash01(Cell, 3u); }
			const double Start = Total(A);
			TArray<FVector3f> Strong = Live.Wind;
			for (FVector3f& V : Strong) { V *= 4.f; }
			for (int32 I = 0; I < 500; ++I) { FEvoWorldFields::Transport(Grid, Live.EdgeDirections, I % 2 ? Strong : Calm, 0.2f, 0.05f, 0.5f, A, B); Swap(A, B); }
			const double Drift = FMath::Abs(Total(A) - Start) / Start;
			float Lowest = 0.f;
			for (const float V : A) { Lowest = FMath::Min(Lowest, V); }
			Check(Drift < 1.e-4 && Lowest >= 0.f, FString::Printf(TEXT("conservation: %.2e of the total lost in 500 updates (calm and four times the live wind), lowest %.3g"), Drift, Lowest));
			UE_LOG(LogEvolution, Display, TEXT("  fields: conservation %.2e over 500 updates"), Drift);
		}
		// A source at 30 degrees north: still air, an east wind, the same wind turned back.
		int32 Source = 0;
		for (int32 Cell = 1; Cell < N; ++Cell)
		{
			if (FMath::Abs(Grid.GetLatitude(Cell) - 30.f) + 0.1f * FMath::Abs(Grid.GetCellCenter(Cell).Y) < FMath::Abs(Grid.GetLatitude(Source) - 30.f) + 0.1f * FMath::Abs(Grid.GetCellCenter(Source).Y)) { Source = Cell; }
		}
		auto Spread = [&](float EastSpeed, int32 Updates, float Diffusion)
		{
			TArray<FVector3f> Wind;
			Wind.SetNumUninitialized(N);
			for (int32 Cell = 0; Cell < N; ++Cell)
			{
				const FVector3f& P = Grid.GetCellCenter(Cell);
				Wind[Cell] = FVector3f::CrossProduct(FVector3f::UnitZ(), P).GetSafeNormal() * EastSpeed;
			}
			TArray<float> A, B;
			A.Init(0.f, N);
			A[Source] = 1000.f;
			for (int32 I = 0; I < Updates; ++I) { FEvoWorldFields::Transport(Grid, Live.EdgeDirections, Wind, 0.2f, Diffusion, 0.5f, A, B); Swap(A, B); }
			return Centroid(Grid, A);
		};
		const FVector3f Home = Grid.GetCellCenter(Source);
		const FVector3f East = FVector3f::CrossProduct(FVector3f::UnitZ(), Home).GetSafeNormal();
		const FVector3f North = FVector3f::CrossProduct(Home, East);
		const float CellAngle = Grid.GetMeanCellAngle();
		auto Shift = [&](const FVector3f& Point, const FVector3f& Axis) { return FVector3f::DotProduct(Point - Home, Axis) / CellAngle; };
		const FVector3f Still = Spread(0.f, 100, 0.05f);
		const FVector3f Downwind = Spread(0.3f, 100, 0.05f);
		const FVector3f Upwind = Spread(-0.3f, 100, 0.05f);
		const float StillShift = FMath::Sqrt(FMath::Square(Shift(Still, East)) + FMath::Square(Shift(Still, North)));
		const float Carried = Shift(Downwind, East), Back = Shift(Upwind, East);
		UE_LOG(LogEvolution, Display, TEXT("  fields: centre of a scent after 20 s: still air %.3f cells, east wind 0.3 cells/s %+.2f cells east (%+.2f north), turned back %+.2f"),
			StillShift, Carried, Shift(Downwind, North), Back);
		Check(StillShift < 0.15f, FString::Printf(TEXT("still air moves the centre of a scent by %.3f cells"), StillShift));
		// 0.3 cells/s for 20 s: 6 cells along a great circle, a little less on the sphere (the centroid is pulled inwards).
		Check(Carried > 3.f && Carried < 7.5f, FString::Printf(TEXT("an east wind of 0.3 cells/s carries the scent %.2f cells in 20 s (expected about 6)"), Carried));
		Check(FMath::Abs(Carried + Back) < 0.15f * Carried, FString::Printf(TEXT("the wind turned back carries it %.2f cells instead of %.2f"), Back, -Carried));
		// Poles: the live belts at the cell nearest to each pole, and a pentagon spreading evenly in still air.
		for (const float Pole : { 1.f, -1.f })
		{
			const int32 Top = Grid.FindNearestCell(FVector3f(0.f, 0.f, Pole));
			TArray<float> A, B;
			A.Init(0.f, N);
			A[Top] = 500.f;
			for (int32 I = 0; I < 200; ++I) { FEvoWorldFields::Transport(Grid, Live.EdgeDirections, Live.Wind, 0.2f, 0.05f, 0.5f, A, B); Swap(A, B); }
			bool bFinite = true;
			for (const float V : A) { bFinite &= FMath::IsFinite(V) && V >= 0.f; }
			Check(bFinite && FMath::Abs(Total(A) - 500.0) < 0.01, FString::Printf(TEXT("pole %+.0f: total %.4f of 500, finite %d"), Pole, Total(A), bFinite));
		}
		{
			int32 Pentagon = INDEX_NONE;
			for (int32 C = 0; C < N && Pentagon == INDEX_NONE; ++C) { if (Grid.GetNeighbors(C).Num() == 5) { Pentagon = C; } }
			TArray<float> A, B;
			A.Init(0.f, N);
			if (Pentagon != INDEX_NONE) { A[Pentagon] = 100.f; }
			FEvoWorldFields::Transport(Grid, Live.EdgeDirections, Calm, 0.2f, 0.05f, 0.5f, A, B);
			float Low = 1.e9f, High = 0.f;
			if (Pentagon != INDEX_NONE) { for (const int32 Nb : Grid.GetNeighbors(Pentagon)) { Low = FMath::Min(Low, B[Nb]); High = FMath::Max(High, B[Nb]); } }
			Check(Pentagon != INDEX_NONE && High - Low < 1.e-4f && FMath::IsNearlyEqual(B[Pentagon], 95.f, 1.e-3f), FString::Printf(TEXT("pentagon: neighbours %.5f to %.5f, kept %.4f of 100"), Low, High, Pentagon != INDEX_NONE ? B[Pentagon] : 0.f));
		}
		// Half-life, rain and cap through the same update as the game (a copy of the live fields, still and dry).
		{
			FEvoWorldFields Copy = Live;
			// The decay alone first: no floor (it is checked at the end).
			FEvoScentSettings Settings = S.Scent;
			Settings.Floor = 0.f;
			for (FVector3f& V : Copy.Wind) { V = FVector3f::ZeroVector; }
			for (float& V : Copy.Rain) { V = 0.f; }
			// The same ground everywhere: trails keep their own half-life (the ground's is checked by evo.TestFieldEffects).
			for (float& V : Copy.TrackInverse) { V = 1.f; }
			for (int32 C = 0; C < Copy.Scent.Num(); ++C) { Copy.Scent[C].Init(0.f, N); Copy.ScentSources[C].Init(0.f, N); }
			if (Copy.Scent.Num() > 0)
			{
				const float HalfLife = Settings.Channels[0].HalfLife;
				Copy.ScentSources[0][Source] = 50.f;
				const int32 Updates = FMath::RoundToInt(HalfLife / 0.2f);
				Copy.AdvanceScent(Grid, Settings, 0.2f);
				for (int32 I = 1; I < Updates; ++I) { Copy.AdvanceScent(Grid, Settings, 0.2f); }
				const double Left = Total(Copy.Scent[0]);
				Check(FMath::Abs(Left - 25.0) < 0.5, FString::Printf(TEXT("half-life %.0f s: %.2f of 50 left (expected 25)"), HalfLife, Left));
				for (float& V : Copy.Rain) { V = 1.f; }
				const double Before = Total(Copy.Scent[0]);
				Copy.AdvanceScent(Grid, Settings, 1.f);
				const double Washed = Total(Copy.Scent[0]) / Before;
				const double Expected = FMath::Pow(0.5, 1.0 / HalfLife) * FMath::Exp(-Settings.RainWash);
				Check(FMath::Abs(Washed - Expected) < 1.e-3, FString::Printf(TEXT("rain: %.4f kept in 1 s (expected %.4f)"), Washed, Expected));
				Copy.ScentSources[0][Source] = 100.f * Settings.Channels[0].Max;
				Copy.AdvanceScent(Grid, Settings, 0.2f);
				float Max = 0.f;
				for (const float V : Copy.Scent[0]) { Max = FMath::Max(Max, V); }
				Check(Max <= Settings.Channels[0].Max, FString::Printf(TEXT("cap: %.1f in a cell above the cap %.1f"), Max, Settings.Channels[0].Max));
				// Floor: a trace weaker than it is gone, none is left between 0 and the floor.
				Settings.Floor = FMath::Max(S.Scent.Floor, 0.01f);
				for (int32 I = 0; I < 50; ++I) { Copy.AdvanceScent(Grid, Settings, 0.2f); }
				int32 Faint = 0;
				for (const float V : Copy.Scent[0]) { Faint += V > 0.f && V < Settings.Floor; }
				Check(Faint == 0, FString::Printf(TEXT("floor: %d cells hold a trace below %.3f"), Faint, Settings.Floor));
			}
		}

		// --- Cadence and save in the live game.
		FEvoSimulationSnapshot Original;
		Sim->CaptureSnapshot(Original);
		const bool bWasExperiment = Sim->IsExperiment();
		Sim->SetExperiment(true);
		const float Dt = Sim->GetStepDuration();
		auto StepTo = [&](int32 Remainder, int32 Period, int32 MaxSteps)
		{
			for (int32 I = 0; I < MaxSteps && Sim->GetStepCount() % Period != Remainder; ++I) { Sim->RunHeadless(Dt * 0.5f); }
		};
		auto Rainy = [&]() { int32 Cells = 0; for (const float V : Sim->GetWorldFields().Rain) { Cells += V > 0.2f; } return Cells; };
		// In the rain if the weather brings some within ten minutes (rain is not guaranteed on every planet).
		for (int32 I = 0; I < 600 && Rainy() == 0; ++I) { Sim->RunHeadless(1.f); }
		const int32 WeatherPeriod = S.GetInterval(EEvoWorldField::Weather);
		for (const int32 Remainder : { WeatherPeriod - 1, 1 })
		{
			StepTo(Remainder, WeatherPeriod, 2 * WeatherPeriod);
			const int64 At = Sim->GetStepCount();
			FEvoSimulationSnapshot Saved;
			Sim->CaptureSnapshot(Saved);
			const FEvoWorldFields Before = Sim->GetWorldFields();
			double Trails = 0.0;
			for (const TArray<float>& Channel : Before.Scent) { Trails += Total(Channel); }
			Sim->RunHeadless(Dt * 25.f - Dt * 0.5f);
			const uint32 Fields1 = Sim->ComputeFieldChecksum(), State1 = Sim->ComputeStateChecksum();
			Sim->RestoreSnapshot(Sim->GetLevel(), Saved);
			// Pure fields come back without advancing time: the same light, wind, weather, trails, ground, felt heat and calls.
			const FEvoWorldFields& After = Sim->GetWorldFields();
			bool bSame = After.Daylight == Before.Daylight && After.Wind == Before.Wind && After.Fog == Before.Fog && After.Rain == Before.Rain && After.Storm == Before.Storm
				&& After.Scent == Before.Scent && After.ScentSources == Before.ScentSources && After.Substrate == Before.Substrate && After.FeltTemperature == Before.FeltTemperature
				&& After.NoiseAmbient == Before.NoiseAmbient;
			for (int32 L = 0; L < EvoLayerCount; ++L) { bSame &= After.NoisePending[L] == Before.NoisePending[L]; }
			for (int32 F = 0; F < EvoWorldFieldCount; ++F) { bSame &= After.LastStep[F] == Before.LastStep[F]; }
			Check(bSame, FString::Printf(TEXT("step %lld: the fields read back from the save differ from the ones saved"), At));
			Sim->RunHeadless(Dt * 25.f - Dt * 0.5f);
			const uint32 Fields2 = Sim->ComputeFieldChecksum(), State2 = Sim->ComputeStateChecksum();
			Check(Fields1 == Fields2 && State1 == State2, FString::Printf(TEXT("step %lld (weather every %d): replay after loading %08x/%08x against %08x/%08x"), At, WeatherPeriod, Fields2, State2, Fields1, State1));
			UE_LOG(LogEvolution, Display, TEXT("  fields: save at step %lld (%d raining cells, trails %.0f): 25 steps replayed after loading, fields %08x, biology %08x"),
				At, Rainy(), Trails, Fields2, State2);
		}

		// An older save: no trace, weather and ground computed at loading.
		{
			FEvoSimulationSnapshot Older;
			Sim->CaptureSnapshot(Older);
			Older.Version = 16;
			Older.Fields.Reset();
			Sim->RestoreSnapshot(Sim->GetLevel(), Older);
			const FEvoWorldFields& W = Sim->GetWorldFields();
			double Scents = 0.0;
			for (const TArray<float>& Channel : W.Scent) { Scents += Total(Channel) + 0.0; }
			bool bFinite = true;
			for (int32 Cell = 0; Cell < N; ++Cell) { bFinite &= FMath::IsFinite(W.FeltTemperature[Cell]) && FMath::IsFinite(W.Rain[Cell]) && FMath::IsFinite(W.Daylight[Cell]); }
			Check(Scents == 0.0 && bFinite && W.LastStep[static_cast<int32>(EEvoWorldField::Weather)] == Sim->GetStepCount(), FString::Printf(TEXT("older save: scents %.1f, finite %d"), Scents, bFinite));
			Sim->RunHeadless(2.f);
			Scents = 0.0;
			for (const TArray<float>& Channel : Sim->GetWorldFields().Scent) { Scents += Total(Channel); }
			Check(Sim->GetTotalPopulation() == 0 || Scents > 0.0, TEXT("older save: the living lay no scent after loading"));
		}

		// A gesture while paused: slope and ground of the relief again, the wind at its own step.
		{
			// A low plain cell (the highest ones may already stand at the ceiling of the relief).
			int32 Peak = 0;
			for (int32 Cell = 1; Cell < N; ++Cell) { if (FMath::Abs(Sim->GetAltitudes()[Cell] - 0.1f) < FMath::Abs(Sim->GetAltitudes()[Peak] - 0.1f)) { Peak = Cell; } }
			const int64 WindStep = Sim->GetFieldStep(EEvoWorldField::Wind);
			const float SlopeBefore = Sim->GetWorldFields().Slope[Peak];
			const TArray<int32> Cells = { Peak };
			const TArray<float> Weights = { 1.f };
			Sim->ApplyAltitudeDelta(Cells, Weights, 0.3f);
			Check(Sim->GetWorldFields().Slope[Peak] > SlopeBefore + 0.1f && Sim->GetFieldStep(EEvoWorldField::Wind) == WindStep,
				FString::Printf(TEXT("gesture: slope %.3f -> %.3f, wind step %lld -> %lld"), SlopeBefore, Sim->GetWorldFields().Slope[Peak], WindStep, Sim->GetFieldStep(EEvoWorldField::Wind)));
		}

		Sim->RestoreSnapshot(Sim->GetLevel(), Original);
		Sim->SetExperiment(bWasExperiment);
		Report(World);
		UE_LOG(LogEvolution, Display, TEXT("evo.TestFields: %s (%d checks, %d failed)"), Failures == 0 ? TEXT("PASSED") : TEXT("FAILED"), Checks, Failures);
	}

	static FAutoConsoleCommandWithWorldAndArgs FieldsCommand(TEXT("evo.Fields"), TEXT("evo.Fields: the fields of the world (light, wind, weather, noise, scents, ground, heat), their steps and their maps"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World) { Report(World); }));
	static FAutoConsoleCommandWithWorldAndArgs TestCommand(TEXT("evo.TestFields"), TEXT("evo.TestFields: transport, cadence and save of the fields of the world (PASSED / FAILED)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World) { Run(World); }));
}
#endif
