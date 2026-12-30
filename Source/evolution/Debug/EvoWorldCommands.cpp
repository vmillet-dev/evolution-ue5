// Evolution — reads the world in the log: its fields and their maps, a cell with all its figures, what each habitat gives to those who live there.

#include "Algo/Accumulate.h"
#include "Core/EvoTypes.h"
#include "Engine/World.h"
#include "Game/EvoPlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Simulation/EvoBiomeSet.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoWorldFields.h"
#include "UI/EvoPlaceReading.h"

#if !UE_BUILD_SHIPPING
namespace EvoWorldCommands
{
	static void Fields(UWorld* World)
	{
		const UEvoSimulation* Sim = UEvoSimulation::Get(World);
		if (!Sim || !Sim->HasWorld()) { return; }
		const FEvoWorldFields& W = Sim->GetWorldFields();
		const FEvoWorldFieldSettings& S = Sim->GetConfig()->Fields;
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
			UE_LOG(LogEvolution, Display, TEXT("  scent %-10s total %.1f, max %.1f, %d cells above 1"), *S.Scent.Channels[C].Id.ToString(), Algo::Accumulate(W.Scent[C], 0.), Max, Cells);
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
	}

	static void Cell(const TArray<FString>& Args, UWorld* World)
	{
		const UEvoSimulation* Sim = UEvoSimulation::Get(World);
		const auto* Player = World ? Cast<AEvoPlayerController>(World->GetFirstPlayerController()) : nullptr;
		if (!Sim || !Sim->HasWorld()) { return; }
		const int32 Chosen = !Args.IsEmpty() ? FCString::Atoi(*Args[0]) : Player ? Player->GetHoveredCell() : INDEX_NONE;
		if (Chosen < 0 || Chosen >= Sim->GetNumCells()) { UE_LOG(LogEvolution, Display, TEXT("evo.Cell: a number from 0 to %d, or the mouse on the planet"), Sim->GetNumCells() - 1); return; }
		UE_LOG(LogEvolution, Display, TEXT("evo.Cell %d: %s"), Chosen, *EvoPlace::Describe(*Sim, Chosen).ToString());
	}

	static void Habitats(UWorld* World)
	{
		const UEvoSimulation* Sim = UEvoSimulation::Get(World);
		if (!Sim || !Sim->HasWorld()) { return; }
		const FEvoHabitatMeasures& M = Sim->GetHabitatMeasures();
		double Lived = 0.;
		for (int32 L = 0; L < EvoLayerCount; ++L) { Lived += M.LayerSeconds[L]; }
		UE_LOG(LogEvolution, Display, TEXT("evo.Habitats: since this planet was opened, %.0f minutes lived by all the animals"), Lived / 60.);
		for (int32 L = 0; L < EvoLayerCount; ++L)
		{
			if (M.LayerSeconds[L] <= 0.) { continue; }
			const FEvoHabitat* Layer = Sim->Habitat(static_cast<uint8>(L));
			UE_LOG(LogEvolution, Display, TEXT("  %-12s %5.1f %% of it; a meal gives %.2f a second; eaten less spent %+.3f a second"), Layer ? *Layer->Name.ToString() : *StaticEnum<EEvoHabitatLayer>()->GetNameStringByValue(L), 100. * M.LayerSeconds[L] / Lived,
				M.LayerMealSeconds[L] > 0. ? M.LayerMealEnergy[L] / M.LayerMealSeconds[L] : 0., (M.LayerMealEnergy[L] - M.LayerBurn[L]) / M.LayerSeconds[L]);
		}
		for (int32 B = 0; B < EvoBiomeCount; ++B)
		{
			if (M.BiomeSeconds[B] <= 0.) { continue; }
			UE_LOG(LogEvolution, Display, TEXT("  %-12s %5.1f %% of it; eaten %.3f a second; %.2f births for a hundred minutes lived"), *Sim->GetBiomeSet()->GetBiomeName(static_cast<EEvoBiome>(B)).ToString(), 100. * M.BiomeSeconds[B] / Lived,
				M.BiomeEnergy[B] / M.BiomeSeconds[B], 6000. * M.BiomeBirths[B] / M.BiomeSeconds[B]);
		}
	}

	static FAutoConsoleCommandWithWorldAndArgs CellCommand(TEXT("evo.Cell"), TEXT("evo.Cell [number]: every figure of a cell, that under the mouse by default"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Cell));
	static FAutoConsoleCommandWithWorld HabitatsCommand(TEXT("evo.Habitats"), TEXT("evo.Habitats: for each layer (ground, trees, burrows, water...) and each biome, the time spent there, what was eaten and the births"),
		FConsoleCommandWithWorldDelegate::CreateStatic(&Habitats));
	static FAutoConsoleCommandWithWorldAndArgs FieldsCommand(TEXT("evo.Fields"), TEXT("evo.Fields: light, wind, weather, noise, scents, ground and heat of the planet, the step of each and their maps"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World) { Fields(World); }));
}
#endif
