// Evolution — procedural relief and rain.

#include "Simulation/EvoPlanetGenerator.h"
#include "Simulation/EvoHexGrid.h"
#include "Simulation/EvoLevelDefinition.h"

namespace EvoPlanetGenerator
{
	static float FractalNoise(const FVector& P, int32 Octaves, float Persistence)
	{
		float Sum = 0.f;
		float Amplitude = 1.f;
		float Frequency = 1.f;
		float Norm = 0.f;
		for (int32 Octave = 0; Octave < Octaves; ++Octave)
		{
			Sum += FMath::PerlinNoise3D(P * Frequency) * Amplitude;
			Norm += Amplitude;
			Amplitude *= Persistence;
			Frequency *= 2.03f;
		}
		return Sum / FMath::Max(Norm, KINDA_SMALL_NUMBER);
	}

	static float RidgedNoise(const FVector& P, int32 Octaves)
	{
		float Sum = 0.f;
		float Amplitude = 0.6f;
		float Frequency = 1.f;
		for (int32 Octave = 0; Octave < Octaves; ++Octave)
		{
			const float N = 1.f - FMath::Abs(FMath::PerlinNoise3D(P * Frequency));
			Sum += N * N * Amplitude;
			Amplitude *= 0.5f;
			Frequency *= 2.1f;
		}
		return Sum;
	}

	void GenerateAltitudes(const FEvoHexGrid& Grid, const FEvoPlanetGenParams& Params, int32 Seed, TArray<float>& OutAltitudes)
	{
		const int32 NumCells = Grid.Num();
		OutAltitudes.SetNumUninitialized(NumCells);

		FRandomStream Rng(Seed);
		const FVector Offset(Rng.FRandRange(-100.f, 100.f), Rng.FRandRange(-100.f, 100.f), Rng.FRandRange(-100.f, 100.f));
		const FVector RidgeOffset(Rng.FRandRange(-100.f, 100.f), Rng.FRandRange(-100.f, 100.f), Rng.FRandRange(-100.f, 100.f));

		TArray<float> Raw;
		Raw.SetNumUninitialized(NumCells);
		for (int32 Cell = 0; Cell < NumCells; ++Cell)
		{
			const FVector P = FVector(Grid.GetCellCenter(Cell));
			const float Base = FractalNoise(P * Params.NoiseFrequency + Offset, Params.NoiseOctaves, Params.NoisePersistence);
			const float Ridge = RidgedNoise(P * Params.NoiseFrequency * 1.7f + RidgeOffset, 3);
			Raw[Cell] = Base + Params.RidgeStrength * Ridge * FMath::Clamp(Base + 0.4f, 0.f, 1.f);
		}

		// Sea level chosen so that OceanCoverage of the cells are under water.
		TArray<float> Sorted = Raw;
		Sorted.Sort();
		const int32 SeaIndex = FMath::Clamp(FMath::RoundToInt(Params.OceanCoverage * (NumCells - 1)), 0, NumCells - 1);
		const bool bAllWater = Params.OceanCoverage >= 1.f;
		const float SeaLevel = bAllWater ? Sorted.Last() + 0.02f * (Sorted.Last() - Sorted[0]) : Sorted[SeaIndex];
		const float MinValue = Sorted[0];
		const float MaxValue = Sorted.Last();

		for (int32 Cell = 0; Cell < NumCells; ++Cell)
		{
			const float V = Raw[Cell];
			if (V >= SeaLevel)
			{
				const float T = (V - SeaLevel) / FMath::Max(MaxValue - SeaLevel, KINDA_SMALL_NUMBER);
				OutAltitudes[Cell] = FMath::Clamp(0.015f + FMath::Pow(T, Params.LandExponent) * Params.LandHeight, 0.f, 1.f);
			}
			else
			{
				const float T = (SeaLevel - V) / FMath::Max(SeaLevel - MinValue, KINDA_SMALL_NUMBER);
				OutAltitudes[Cell] = -FMath::Clamp(0.08f + FMath::Pow(T, 0.7f) * 0.92f, 0.f, 1.f);
			}
		}
	}

	void GenerateRainfall(const FEvoHexGrid& Grid, const FEvoPlanetGenParams& Params, int32 Seed, TArray<float>& OutRainfall)
	{
		OutRainfall.Reset();
		if (Params.RainContrast <= 0.f)
		{
			return;
		}
		// Draws of its own: the relief of a seed stays what it was.
		FRandomStream Rng(Seed ^ 0x5241494E);
		const FVector Offset(Rng.FRandRange(-100.f, 100.f), Rng.FRandRange(-100.f, 100.f), Rng.FRandRange(-100.f, 100.f));

		// Regions as wide as a small continent, with ragged edges.
		constexpr float RegionFrequency = 1.6f;
		OutRainfall.SetNumUninitialized(Grid.Num());
		float Mean = 0.f;
		for (int32 Cell = 0; Cell < Grid.Num(); ++Cell)
		{
			OutRainfall[Cell] = FractalNoise(FVector(Grid.GetCellCenter(Cell)) * RegionFrequency + Offset, 3, 0.5f);
			Mean += OutRainfall[Cell] / Grid.Num();
		}
		float Largest = KINDA_SMALL_NUMBER;
		for (float& Place : OutRainfall)
		{
			Place -= Mean;
			Largest = FMath::Max(Largest, FMath::Abs(Place));
		}
		for (float& Place : OutRainfall)
		{
			Place *= Params.RainContrast / Largest;
		}
	}
}
