// Evolution — editing the living world during a game (phase 6B2): lasting climate settings, plantings, land features.

#include "Simulation/EvoSimulationSubsystem.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Ecology/EvoFoodResource.h"
#include "Ecology/EvoLandFeature.h"
#include "Simulation/EvoLevelDefinition.h"
#include "Simulation/EvoHexGrid.h"

// ------------------------------------------------------------------------------------------------
// Climate settings: what the place tends to once temporary effects are over

float UEvoSimulationSubsystem::GetSettledTemperature(int32 Cell) const
{
	return GetTargetTemperature(Cell) - TransientTemperature[Cell] - ZoneTemperature[Cell];
}

float UEvoSimulationSubsystem::ComputeNaturalHumidity(int32 Cell) const
{
	if (Altitude[Cell] < 0.f) { return 1.f; }
	const float Scale = PlanetParams.HumidityScale;
	return (0.06f + 0.9f * WaterInfluence[Cell]) * Scale * FMath::Clamp(1.f - FMath::Max(0.f, Temperature[Cell] - 26.f) * 0.025f, 0.35f, 1.f);
}

float UEvoSimulationSubsystem::GetSettledHumidity(int32 Cell) const
{
	return Altitude[Cell] < 0.f ? 1.f : FMath::Clamp(ComputeNaturalHumidity(Cell) + (HumiditySetting.IsValidIndex(Cell) ? HumiditySetting[Cell] : 0.f), 0.f, 1.f);
}

void UEvoSimulationSubsystem::SetClimateTowards(TConstArrayView<int32> Cells, TConstArrayView<float> Weights, const float* TargetTemperature, const float* TargetHumidity, float Share)
{
	if (TargetHumidity && HumiditySetting.IsEmpty()) { HumiditySetting.Init(0.f, Grid->Num()); }
	for (int32 Index = 0; Index < Cells.Num(); ++Index)
	{
		const int32 Cell = Cells[Index];
		const float Step = FMath::Clamp(Share * (Weights.IsValidIndex(Index) ? Weights[Index] : 1.f), 0.f, 1.f);
		if (TargetTemperature)
		{
			TemperatureOffset[Cell] = FMath::Clamp(TemperatureOffset[Cell] + (*TargetTemperature - GetSettledTemperature(Cell)) * Step, -45.f, 45.f);
		}
		if (TargetHumidity && Altitude[Cell] >= 0.f)
		{
			HumiditySetting[Cell] = FMath::Clamp(HumiditySetting[Cell] + (*TargetHumidity - GetSettledHumidity(Cell)) * Step, -1.f, 1.f);
		}
	}
}

FEvoCellSettings UEvoSimulationSubsystem::GetCellSettings(int32 Cell) const
{
	FEvoCellSettings Out;
	if (!TemperatureOffset.IsValidIndex(Cell)) { return Out; }
	Out.Temperature = TemperatureOffset[Cell];
	Out.Humidity = HumiditySetting.IsValidIndex(Cell) ? HumiditySetting[Cell] : 0.f;
	Out.Rain = HumidityOffset[Cell];
	Out.Heat = TransientTemperature[Cell];
	Out.Soil = Fertility[Cell] - PlanetParams.BaseFertility;
	Out.Mutation = MutationBoost[Cell];
	return Out;
}

// ------------------------------------------------------------------------------------------------
// Plantings

void UEvoSimulationSubsystem::LoadPlantings()
{
	Plantings.Reset();
	Features.Reset();
	for (int32 F = 0; F < Foods.Num(); ++F)
	{
		if (Foods[F]->Source == EEvoFoodSource::Produced && Foods[F]->bPlanted)
		{
			FEvoPlanting& P = Plantings.AddDefaulted_GetRef();
			P.Id = Foods[F]->Id;
			P.Food = F;
		}
	}
	for (UEvoLandFeature* Feature : Config->LandFeatures)
	{
		if (Feature)
		{
			FEvoPlanting& P = Plantings.AddDefaulted_GetRef();
			P.Id = Feature->Id;
			P.Feature = Features.Add(Feature);
		}
	}
}

const FEvoPlanting* UEvoSimulationSubsystem::FindPlanting(FName Id) const
{
	return Plantings.FindByPredicate([Id](const FEvoPlanting& P) { return P.Id == Id; });
}

float UEvoSimulationSubsystem::GetPlantingCover(FName Id, int32 Cell) const
{
	const FEvoPlanting* P = FindPlanting(Id);
	return P && P->Cover.IsValidIndex(Cell) ? P->Cover[Cell] : 0.f;
}

FText UEvoSimulationSubsystem::GetPlantingName(const FEvoPlanting& P) const
{
	return Foods.IsValidIndex(P.Food) ? Foods[P.Food]->DisplayName : Features.IsValidIndex(P.Feature) ? Features[P.Feature]->DisplayName : FText::FromName(P.Id);
}

float UEvoSimulationSubsystem::ReadCellQuantity(EEvoCellQuantity Quantity, int32 Cell) const
{
	switch (Quantity)
	{
	case EEvoCellQuantity::TreeCover: return TreeCover[Cell];
	case EEvoCellQuantity::Grass: return Biomass[Cell] / FMath::Max(Config->MaxBiomass, 1.f);
	case EEvoCellQuantity::GrassCapacity: return BiomassCapacity[Cell] / FMath::Max(Config->MaxBiomass, 1.f);
	case EEvoCellQuantity::Temperature: return Temperature[Cell];
	case EEvoCellQuantity::Humidity: return Humidity[Cell];
	case EEvoCellQuantity::Fertility: return Fertility[Cell];
	case EEvoCellQuantity::Altitude: return Altitude[Cell];
	case EEvoCellQuantity::Slope: return WorldFields.Slope.IsValidIndex(Cell) ? WorldFields.Slope[Cell] : 0.f;
	case EEvoCellQuantity::Shore: return Altitude[Cell] < 0.f ? 1.f : WaterInfluence[Cell];
	case EEvoCellQuantity::Season: return GetSeason(Cell);
	case EEvoCellQuantity::FeltTemperature: return WorldFields.FeltTemperature.IsValidIndex(Cell) ? WorldFields.FeltTemperature[Cell] : Temperature[Cell];
	}
	return 0.f;
}

float UEvoSimulationSubsystem::EvaluateDrivers(const TArray<FEvoFoodDriver>& Drivers, int32 Cell) const
{
	float Result = 1.f;
	for (const FEvoFoodDriver& Driver : Drivers)
	{
		Result *= Driver.Evaluate(ReadCellQuantity(Driver.Quantity, Cell));
		if (Result <= 0.f) { return 0.f; }
	}
	return Result;
}

float UEvoSimulationSubsystem::GetPlantingSuitability(const FEvoPlanting& P, int32 Cell) const
{
	const bool bSea = Altitude[Cell] < 0.f;
	if (Foods.IsValidIndex(P.Food))
	{
		const UEvoFoodResource* Food = Foods[P.Food];
		const bool bAquatic = Food->Layer == EEvoHabitatLayer::Water || Food->Layer == EEvoHabitatLayer::Seabed;
		return bAquatic == bSea ? EvaluateDrivers(Food->Drivers, Cell) : 0.f;
	}
	return Features.IsValidIndex(P.Feature) && Features[P.Feature]->bAquatic == bSea ? EvaluateDrivers(Features[P.Feature]->Drivers, Cell) : 0.f;
}

void UEvoSimulationSubsystem::Plant(FName Id, TConstArrayView<int32> Cells, TConstArrayView<float> Weights, float Amount)
{
	FEvoPlanting* P = const_cast<FEvoPlanting*>(FindPlanting(Id));
	if (!P || !Grid.IsValid()) { return; }
	if (P->Cover.IsEmpty()) { P->Cover.Init(0.f, Grid->Num()); }
	for (int32 Index = 0; Index < Cells.Num(); ++Index)
	{
		const int32 Cell = Cells[Index];
		const float Weight = Weights.IsValidIndex(Index) ? Weights[Index] : 1.f;
		// Planted where it cannot live, it would only wither: nothing takes root there.
		if (GetPlantingSuitability(*P, Cell) < 0.05f && Amount > 0.f) { continue; }
		P->Cover[Cell] = FMath::Clamp(P->Cover[Cell] + Amount * Weight, 0.f, 1.f);
		if (P->Food != INDEX_NONE && Amount > 0.f)
		{
			float& Stock = FoodStocks[P->Food][Cell];
			Stock = FMath::Max(Stock, Config->SeedlingStock * ComputeFoodCapacity(P->Food, Cell));
		}
	}
	++ExperimentVersion;
	RefreshFeatureLayers();
}

void UEvoSimulationSubsystem::UpdatePlantings(float Dt)
{
	bool bFeatures = false;
	for (FEvoPlanting& P : Plantings)
	{
		if (P.Cover.IsEmpty()) { continue; }
		bFeatures |= P.Feature != INDEX_NONE;
		float Sum = 0.f;
		for (int32 Cell = 0; Cell < Grid->Num(); ++Cell)
		{
			float Cover = P.Cover[Cell];
			float Around = 0.f;
			const TConstArrayView<int32> Neighbors = Grid->GetNeighbors(Cell);
			for (const int32 Neighbor : Neighbors) { Around += P.Cover[Neighbor]; }
			if (Cover > 0.f || Around > 0.f)
			{
				const float Allowed = GetPlantingSuitability(P, Cell);
				if (Cover > Allowed) { Cover += (Allowed - Cover) * FMath::Min(1.f, Config->PlantingDeclineRate * Dt); }
				else
				{
					// Takes root, then gains ground from the neighbouring cells.
					if (Cover > 0.02f) { Cover += (Allowed - Cover) * FMath::Min(1.f, Config->PlantingGrowthRate * Dt); }
					if (Allowed > 0.25f) { Cover = FMath::Min(Allowed, Cover + Config->PlantingSpreadRate * Dt * Around / Neighbors.Num()); }
				}
				if (Cover < 0.001f && Around <= 0.f) { Cover = 0.f; }
			}
			ScratchLayer[Cell] = Cover;
			Sum += Cover;
		}
		Swap(P.Cover, ScratchLayer);
		// Died out everywhere: back to the state of a planet where it was never planted.
		if (Sum <= 0.01f) { P.Cover.Reset(); }
	}
	if (bFeatures) { RefreshFeatureLayers(); }
}

void UEvoSimulationSubsystem::RefreshFeatureLayers()
{
	const bool bAny = Plantings.ContainsByPredicate([](const FEvoPlanting& P) { return P.Feature != INDEX_NONE && !P.Cover.IsEmpty(); });
	if (!bAny)
	{
		FeatureHunting.Reset(); FeatureDisease.Reset(); FeatureStress.Reset(); FeatureGrass.Reset();
		return;
	}
	const int32 N = Grid->Num();
	FeatureHunting.Init(1.f, N); FeatureDisease.Init(1.f, N); FeatureStress.Init(1.f, N); FeatureGrass.Init(1.f, N);
	for (const FEvoPlanting& P : Plantings)
	{
		if (P.Feature == INDEX_NONE || P.Cover.IsEmpty()) { continue; }
		const UEvoLandFeature* Feature = Features[P.Feature];
		for (int32 Cell = 0; Cell < N; ++Cell)
		{
			const float Cover = P.Cover[Cell];
			if (Cover <= 0.f) { continue; }
			FeatureHunting[Cell] *= FMath::Lerp(1.f, Feature->HuntingFactor, Cover);
			FeatureDisease[Cell] *= FMath::Lerp(1.f, Feature->DiseaseFactor, Cover);
			FeatureStress[Cell] *= FMath::Lerp(1.f, Feature->StressFactor, Cover);
			FeatureGrass[Cell] *= FMath::Lerp(1.f, Feature->GrassFactor, Cover);
		}
	}
}

bool UEvoSimulationSubsystem::HasConsumer(int32 FoodIndex) const
{
	if (!Foods.IsValidIndex(FoodIndex)) { return false; }
	// Judged on living bodies, refreshed with the statistics: a new diet shows up as soon as one animal can digest the food.
	if (ConsumersStep != StepCount)
	{
		ConsumersStep = StepCount;
		Consumers.Init(false, Foods.Num());
		int32 Missing = Foods.Num();
		for (const FEvoCreature& C : Creatures)
		{
			if (!C.bAlive || Missing == 0) { continue; }
			for (int32 F = 0; F < Foods.Num(); ++F)
			{
				float Scale = 0.f, Digestion = 0.f;
				if (!Consumers[F] && GetFoodDigestion(C.Phenotype, C.Archetype, F, Scale, Digestion)) { Consumers[F] = true; --Missing; }
			}
		}
	}
	return Consumers[FoodIndex];
}
