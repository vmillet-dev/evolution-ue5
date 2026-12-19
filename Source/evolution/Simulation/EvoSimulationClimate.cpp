// Evolution — climate (temperature, humidity), plants and biomes.

#include "Simulation/EvoSimulationSubsystem.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoSimulationCVars.h"
#include "Simulation/EvoBiomeSet.h"
#include "Objectives/EvoLevelDefinition.h"
#include "Planet/EvoHexGrid.h"
#include "Environment/EvoEnvironmentFactor.h"

void UEvoSimulationSubsystem::RecomputeWaterInfluence()
{
	const int32 N = Grid->Num();
	constexpr int32 MaxDistance = 10;

	// Multi-source breadth-first distance (in cells) to the nearest water cell.
	TArray<int32> Distance;
	Distance.Init(MaxDistance, N);
	TArray<int32> Queue;
	Queue.Reserve(N);
	for (int32 Cell = 0; Cell < N; ++Cell)
	{
		if (Altitude[Cell] < 0.f)
		{
			Distance[Cell] = 0;
			Queue.Add(Cell);
		}
	}
	for (int32 Head = 0; Head < Queue.Num(); ++Head)
	{
		const int32 Cell = Queue[Head];
		const int32 Next = Distance[Cell] + 1;
		if (Next >= MaxDistance)
		{
			continue;
		}
		for (const int32 Neighbor : Grid->GetNeighbors(Cell))
		{
			if (Distance[Neighbor] > Next)
			{
				Distance[Neighbor] = Next;
				Queue.Add(Neighbor);
			}
		}
	}

	const float Range = FMath::Max(Config->WaterInfluenceRange, 0.5f);
	for (int32 Cell = 0; Cell < N; ++Cell)
	{
		WaterInfluence[Cell] = Distance[Cell] >= MaxDistance ? 0.f : FMath::Exp(-float(Distance[Cell]) / Range);
		NextToWater[Cell] = (Altitude[Cell] >= 0.f && Distance[Cell] == 1) ? 1 : 0;
		BaseTemperature[Cell] = ComputeBaseTemperature(Cell);
	}
}

float UEvoSimulationSubsystem::ComputeBaseTemperature(int32 Cell) const
{
	// Latitude gives the base temperature: cold poles, warm equator.
	const float LatitudeRatio = FMath::Abs(Grid->GetLatitude(Cell)) / 90.f;
	float Temp = FMath::Lerp(Config->EquatorTemperature, Config->PoleTemperature, FMath::Pow(LatitudeRatio, Config->LatitudeExponent));

	// Altitude cools.
	Temp -= Config->AltitudeLapse * FMath::Max(0.f, Altitude[Cell]);

	// Water softens the extremes.
	constexpr float MildTemperature = 14.f;
	Temp += (MildTemperature - Temp) * Config->WaterModeration * WaterInfluence[Cell];
	return Temp;
}

float UEvoSimulationSubsystem::ComputePlantCapacity(int32 Cell) const
{
	if (Altitude[Cell] < 0.f)
	{
		return 0.f;
	}
	const float TempDelta = (Temperature[Cell] - Config->PlantOptimalTemperature) / FMath::Max(Config->PlantTemperatureTolerance, 1.f);
	const float TempFactor = FMath::Exp(-TempDelta * TempDelta);
	const float HumidityFactor = FMath::SmoothStep(Config->PlantMinHumidity, Config->PlantIdealHumidity, Humidity[Cell]);
	const float FertilityFactor = 0.4f + 0.6f * Fertility[Cell];
	const float BiomeFactor = BiomeSet->Get(static_cast<EEvoBiome>(Biome[Cell])).CapacityMultiplier;
	return Config->MaxBiomass * TempFactor * HumidityFactor * FertilityFactor * BiomeFactor;
}

void UEvoSimulationSubsystem::ClassifyBiomes()
{
	const float MaxB = GetMaxBiomass();
	for (int32 Cell = 0; Cell < Grid->Num(); ++Cell)
	{
		Biome[Cell] = static_cast<uint8>(BiomeSet->Classify(Altitude[Cell], Temperature[Cell], Humidity[Cell], Biomass[Cell] / MaxB, NextToWater[Cell] != 0));
	}
}

void UEvoSimulationSubsystem::SettleClimate(int32 Iterations)
{
	// Start the world at equilibrium so the first minutes are not spent converging.
	const int32 N = Grid->Num();
	for (int32 Cell = 0; Cell < N; ++Cell)
	{
		Temperature[Cell] = GetTargetTemperature(Cell);
	}
	ClassifyBiomes();
	for (int32 Iteration = 0; Iteration < Iterations; ++Iteration)
	{
		UpdateClimate(Config->HumidityResponseTime * 3.f);
	}
	for (int32 Cell = 0; Cell < N; ++Cell)
	{
		Temperature[Cell] = GetTargetTemperature(Cell);
	}
	UpdateFactors(0.f);
}

void UEvoSimulationSubsystem::UpdateClimate(float Dt)
{
	const int32 N = Grid->Num();
	const FEvoPlanetGenParams* Params = Level ? &Level->Planet : nullptr;

	// Slow global climate change ("the great cold"), set by the level or by the current objective.
	if (ClimateDriftRate != 0.f)
	{
		GlobalTemperatureDrift = FMath::Clamp(GlobalTemperatureDrift + ClimateDriftRate * Dt / 60.f, -ClimateDriftMax, ClimateDriftMax);
	}

	const float TempAlpha = 1.f - FMath::Exp(-Dt / Config->TemperatureResponseTime);
	const float HumAlpha = 1.f - FMath::Exp(-Dt / Config->HumidityResponseTime);
	const float TransientDecay = FMath::Exp(-Dt * UE_LN2 / Config->TransientTemperatureHalfLife);
	const float HumidityOffsetDecay = FMath::Exp(-Dt * UE_LN2 / Config->HumidityOffsetHalfLife);
	const float HumidityScale = Params ? Params->HumidityScale : 1.f;

	// Temperature follows its target slowly: creatures get time to react.
	for (int32 Cell = 0; Cell < N; ++Cell)
	{
		TransientTemperature[Cell] *= TransientDecay;
		HumidityOffset[Cell] *= HumidityOffsetDecay;
		Temperature[Cell] += (GetTargetTemperature(Cell) - Temperature[Cell]) * TempAlpha;
	}

	// Diffusion between neighbours (smooth gradients).
	const float TempDiffusion = FMath::Clamp(Config->TemperatureDiffusion * Dt, 0.f, 0.5f);
	for (int32 Cell = 0; Cell < N; ++Cell)
	{
		float Sum = 0.f;
		const TConstArrayView<int32> Neighbors = Grid->GetNeighbors(Cell);
		for (const int32 Neighbor : Neighbors)
		{
			Sum += Temperature[Neighbor];
		}
		ScratchLayer[Cell] = FMath::Lerp(Temperature[Cell], Sum / Neighbors.Num(), TempDiffusion);
	}
	Swap(Temperature, ScratchLayer);

	// Humidity: water brings moisture, heat dries the land.
	for (int32 Cell = 0; Cell < N; ++Cell)
	{
		float Target;
		if (Altitude[Cell] < 0.f)
		{
			Target = 1.f;
		}
		else
		{
			Target = (0.06f + 0.9f * WaterInfluence[Cell]) * HumidityScale;
			Target *= FMath::Clamp(1.f - FMath::Max(0.f, Temperature[Cell] - 26.f) * 0.025f, 0.35f, 1.f);
			Target = FMath::Clamp(Target + HumidityOffset[Cell], 0.f, 1.f);
		}
		Humidity[Cell] += (Target - Humidity[Cell]) * HumAlpha;
	}

	const float HumDiffusion = FMath::Clamp(Config->HumidityDiffusion * Dt, 0.f, 0.5f);
	for (int32 Cell = 0; Cell < N; ++Cell)
	{
		if (Altitude[Cell] < 0.f)
		{
			ScratchLayer[Cell] = Humidity[Cell];
			continue;
		}
		float Sum = 0.f;
		const TConstArrayView<int32> Neighbors = Grid->GetNeighbors(Cell);
		for (const int32 Neighbor : Neighbors)
		{
			Sum += Humidity[Neighbor];
		}
		ScratchLayer[Cell] = FMath::Lerp(Humidity[Cell], Sum / Neighbors.Num(), HumDiffusion * 0.5f);
	}
	Swap(Humidity, ScratchLayer);

	for (int32 Cell = 0; Cell < N; ++Cell)
	{
		BiomassCapacity[Cell] = ComputePlantCapacity(Cell);
	}
	ClassifyBiomes();
	UpdateFactors(Dt);
}

void UEvoSimulationSubsystem::UpdateFactors(float Dt)
{
	const int32 N = Grid->Num();

	// Every environment factor refreshes its layer; power offsets fade on top of it.
	for (int32 F = 0; F < Factors.Num(); ++F)
	{
		const UEvoEnvironmentFactor* Factor = Factors[F];
		TArray<float>& Values = FactorValues[F];
		if (!Factor)
		{
			continue;
		}
		Factor->ComputeLayer(*this, TArrayView<float>(Values));
		if (Factor->UsesOffsetLayer())
		{
			TArray<float>& Offsets = FactorOffsets[F];
			const float Decay = Factor->OffsetHalfLife > 0.f ? FMath::Exp(-Dt * UE_LN2 / Factor->OffsetHalfLife) : 1.f;
			for (int32 Cell = 0; Cell < N; ++Cell)
			{
				Offsets[Cell] *= Decay;
				Values[Cell] += Offsets[Cell];
			}
		}
	}

	const float BoostDecay = FMath::Exp(-Dt * UE_LN2 / FMath::Max(Config->MutationBoostHalfLife, 1.f));
	for (float& Boost : MutationBoost)
	{
		Boost = Boost > 0.01f ? Boost * BoostDecay : 0.f;
	}
}

void UEvoSimulationSubsystem::UpdatePlants(float Dt)
{
	const int32 N = Grid->Num();
	const float GrowthScale = EvoCVars::PlantGrowthScale.GetValueOnGameThread();
	const float GrowthRate = Config->PlantGrowthRate * GrowthScale;
	const float SeedRate = Config->PlantSeedRate * GrowthScale;
	const float SpreadRate = Config->PlantSpreadRate;
	const float BaseFertility = Level ? Level->Planet.BaseFertility : 0.5f;

	for (int32 Cell = 0; Cell < N; ++Cell)
	{
		if (Altitude[Cell] < 0.f)
		{
			ScratchLayer[Cell] = 0.f;
			continue;
		}

		const float Capacity = BiomassCapacity[Cell];
		float B = Biomass[Cell];
		const float BiomeGrowth = BiomeSet->Get(static_cast<EEvoBiome>(Biome[Cell])).GrowthMultiplier;

		if (Capacity > 0.5f && B < Capacity)
		{
			// Logistic growth plus wind-borne seeds on nearly empty ground.
			B += GrowthRate * BiomeGrowth * B * (1.f - B / Capacity) * Dt;
			if (B < Capacity * 0.15f)
			{
				B += SeedRate * BiomeGrowth * Capacity * Dt;
			}

			// Slow dispersion from greener neighbours.
			float Sum = 0.f;
			const TConstArrayView<int32> Neighbors = Grid->GetNeighbors(Cell);
			for (const int32 Neighbor : Neighbors)
			{
				Sum += Biomass[Neighbor];
			}
			const float Mean = Sum / Neighbors.Num();
			if (Mean > B)
			{
				B += (Mean - B) * SpreadRate * Dt;
			}
			B = FMath::Min(B, Capacity);
		}
		else if (B > Capacity)
		{
			B -= (B - Capacity) * Config->PlantWitherRate * Dt;
		}

		ScratchLayer[Cell] = FMath::Max(B, 0.f);
		Fertility[Cell] += (BaseFertility - Fertility[Cell]) * Config->FertilityRecovery * Dt;
	}
	Swap(Biomass, ScratchLayer);
}
