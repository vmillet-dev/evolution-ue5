// Evolution — climate (temperature, humidity), plants and biomes.

#include "Simulation/EvoSimulationSubsystem.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoParallel.h"
#include "Simulation/EvoSimulationCVars.h"
#include "Simulation/EvoBiomeSet.h"
#include "Simulation/EvoLevelDefinition.h"
#include "Simulation/EvoHexGrid.h"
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
	// Shade: under a dense canopy little grass grows, the forest's food is up in the trees.
	const float ShadeFactor = 1.f - Config->TreeShade * (TreeCover.IsValidIndex(Cell) ? TreeCover[Cell] : 0.f);
	const float Room = FeatureGrass.IsValidIndex(Cell) ? FeatureGrass[Cell] : 1.f;
	return Config->MaxBiomass * TempFactor * HumidityFactor * FertilityFactor * BiomeFactor * ShadeFactor * Room;
}

float UEvoSimulationSubsystem::ComputeTreeCapacity(int32 Cell) const
{
	// Trees need dry land below the mountains, moist air and no long frost (they do not depend on the biome:
	// the forest biome is where they stand).
	if (Altitude[Cell] < 0.f || Altitude[Cell] > BiomeSet->MountainAltitude)
	{
		return 0.f;
	}
	const float HumidityFactor = FMath::SmoothStep(Config->TreeMinHumidity, FMath::Max(Config->TreeIdealHumidity, Config->TreeMinHumidity + 0.01f), Humidity[Cell]);
	const float ColdFactor = FMath::SmoothStep(Config->TreeMinTemperature, Config->TreeMinTemperature + 8.f, Temperature[Cell]);
	const float TempDelta = (Temperature[Cell] - Config->PlantOptimalTemperature) / FMath::Max(Config->PlantTemperatureTolerance, 1.f);
	const float HeatFactor = FMath::Exp(-TempDelta * TempDelta * 0.5f);
	return FMath::Clamp(HumidityFactor * ColdFactor * HeatFactor * (0.6f + 0.4f * Fertility[Cell]), 0.f, 1.f);
}

void UEvoSimulationSubsystem::InitializeTrees()
{
	for (int32 Cell = 0; Cell < Grid->Num(); ++Cell)
	{
		TreeCover[Cell] = ComputeTreeCapacity(Cell);
		Fruit[Cell] = TreeCover[Cell] * Config->FruitCapacity;
	}
}

void UEvoSimulationSubsystem::ClassifyBiomes()
{
	ClassifyBiomes(0, Grid->Num());
}

void UEvoSimulationSubsystem::ClassifyBiomes(int32 First, int32 Last)
{
	for (int32 Cell = First; Cell < Last; ++Cell)
	{
		Biome[Cell] = static_cast<uint8>(BiomeSet->Classify(Altitude[Cell], Temperature[Cell], Humidity[Cell], TreeCover[Cell], NextToWater[Cell] != 0));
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

	// Slow global climate change ("the great cold"), set by the level or by the current objective.
	if (ClimateDriftRate != 0.f)
	{
		GlobalTemperatureDrift = FMath::Clamp(GlobalTemperatureDrift + ClimateDriftRate * Dt / 60.f, -ClimateDriftMax, ClimateDriftMax);
	}

	const float TempAlpha = 1.f - FMath::Exp(-Dt / Config->TemperatureResponseTime);
	const float HumAlpha = 1.f - FMath::Exp(-Dt / Config->HumidityResponseTime);
	const float TransientDecay = FMath::Exp(-Dt * UE_LN2 / Config->TransientTemperatureHalfLife);
	const float HumidityOffsetDecay = FMath::Exp(-Dt * UE_LN2 / Config->HumidityOffsetHalfLife);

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
			Target = ComputeNaturalHumidity(Cell) + (HumiditySetting.IsValidIndex(Cell) ? HumiditySetting[Cell] : 0.f);
			Target = FMath::Clamp(Target + HumidityOffset[Cell] + ZoneHumidity[Cell], 0.f, 1.f);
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

	// Capacity from the biome of the last update, then the biome of this one: each cell only reads its own values.
	EvoParallel::Cells(N, [this](int32 First, int32 Last)
	{
		for (int32 Cell = First; Cell < Last; ++Cell) { BiomassCapacity[Cell] = ComputePlantCapacity(Cell); }
		ClassifyBiomes(First, Last);
	});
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

	// No time, no fading: at loading, what is left of a boost stays as it was.
	if (Dt > 0.f)
	{
		const float BoostDecay = FMath::Exp(-Dt * UE_LN2 / FMath::Max(Config->MutationBoostHalfLife, 1.f));
		for (float& Boost : MutationBoost)
		{
			Boost = Boost > 0.01f ? Boost * BoostDecay : 0.f;
		}
	}
}

void UEvoSimulationSubsystem::UpdatePlants(float Dt)
{
	const int32 N = Grid->Num();
	const float GrowthScale = EvoCVars::PlantGrowthScale.GetValueOnGameThread();
	const float GrowthRate = Config->PlantGrowthRate * GrowthScale;
	const float SeedRate = Config->PlantSeedRate * GrowthScale;
	const float SpreadRate = Config->PlantSpreadRate;
	const float BaseFertility = PlanetParams.BaseFertility;
	const float GrowthSwing = Config->Fields.Calendar.GrowthSwing;

	// Growth reads the grass of the last update and writes the next one aside: every cell on its own.
	EvoParallel::Cells(N, [&](int32 First, int32 Last)
	{
	for (int32 Cell = First; Cell < Last; ++Cell)
	{
		if (Altitude[Cell] < 0.f)
		{
			ScratchLayer[Cell] = 0.f;
			continue;
		}

		const float Capacity = BiomassCapacity[Cell];
		float B = Biomass[Cell];
		// Seasons (phase 7E-2): growth swings with the season of the cell, its yearly mean unchanged (exactly 1 without tilt).
		const float BiomeGrowth = BiomeSet->Get(static_cast<EEvoBiome>(Biome[Cell])).GrowthMultiplier * FMath::Max(0.05f, 1.f + GrowthSwing * GetSeason(Cell));

		if (Capacity > 0.5f && B < Capacity)
		{
			// Logistic growth plus wind-borne seeds on nearly empty ground.
			B += GrowthRate * BiomeGrowth * ZoneFood[Cell] * B * (1.f - B / Capacity) * Dt;
			if (B < Capacity * 0.15f)
			{
				B += SeedRate * BiomeGrowth * ZoneFood[Cell] * Capacity * Dt;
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
	});
	Swap(Biomass, ScratchLayer);
}

void UEvoSimulationSubsystem::UpdateTrees(float Dt)
{
	// Trees grow slowly towards what the climate allows and die back faster; their fruit grows back.
	const float GrowthScale = EvoCVars::PlantGrowthScale.GetValueOnGameThread();
	const float FruitStep = FMath::Min(1.f, Config->FruitGrowthRate * GrowthScale * Dt);
	for (int32 Cell = 0; Cell < Grid->Num(); ++Cell)
	{
		if (Altitude[Cell] < 0.f)
		{
			TreeCover[Cell] = 0.f;
			Fruit[Cell] = 0.f;
			continue;
		}
		const float TreeCapacity = ComputeTreeCapacity(Cell);
		float& Trees = TreeCover[Cell];
		Trees += (TreeCapacity - Trees) * FMath::Min(1.f, (TreeCapacity > Trees ? Config->TreeGrowthRate * FMath::Lerp(Config->UnassistedTreeSpread, 1.f, FMath::Clamp(Trees / 0.5f, 0.f, 1.f)) : Config->TreeDeclineRate) * Dt);
		const float FruitMax = Trees * Config->FruitCapacity;
		// Fruit grows back with the season (phase 7E-2), its yearly mean unchanged.
		const float Season = FMath::Max(0.05f, 1.f + Config->Fields.Calendar.FruitSwing * GetSeason(Cell));
		Fruit[Cell] = Fruit[Cell] < FruitMax ? Fruit[Cell] + (FruitMax - Fruit[Cell]) * FMath::Min(1.f, FruitStep * ZoneFood[Cell] * Season) : FruitMax;
	}
	UpdatePlantings(Dt);
}
