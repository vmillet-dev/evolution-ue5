// Evolution — food web: food resources, digestion, carcasses and the matter loop (vision 4.2, 8.4).

#include "Simulation/EvoSimulationSubsystem.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Ecology/EvoFoodResource.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Creatures/EvoSpeciesArchetype.h"
#include "Planet/EvoHexGrid.h"

void UEvoSimulationSubsystem::LoadFoods()
{
	Foods.Reset();
	for (UEvoFoodResource* Food : Config->FoodResources)
	{
		if (Food && Foods.Num() < EvoMaxFoods)
		{
			Foods.Add(Food);
		}
	}
	if (Foods.Num() == 0)
	{
		// Configs made before the food web: grass on the ground and fruit in the canopy, with the numbers they had.
		UEvoFoodResource* Grass = NewObject<UEvoFoodResource>(this, NAME_None, RF_Transient);
		Grass->Id = TEXT("Grass");
		Grass->DisplayName = NSLOCTEXT("EvoFood", "Grass", "Grass");
		Grass->Source = EEvoFoodSource::Grass;
		Grass->Layer = EEvoHabitatLayer::Ground;
		Grass->EnergyValue = 1.f;
		Grass->DigestionTrait = GenomeConfig ? GenomeConfig->GrassDigestionTrait : FName(TEXT("GrassDigestion"));
		Grass->DefaultDigestion = 1.f;
		Grass->MinAmountScale = 1.f;
		Foods.Add(Grass);

		UEvoFoodResource* TreeFruit = NewObject<UEvoFoodResource>(this, NAME_None, RF_Transient);
		TreeFruit->Id = TEXT("Fruit");
		TreeFruit->DisplayName = NSLOCTEXT("EvoFood", "Fruit", "Fruit");
		TreeFruit->Source = EEvoFoodSource::Fruit;
		TreeFruit->Layer = EEvoHabitatLayer::Canopy;
		TreeFruit->EnergyValue = 2.f;
		TreeFruit->DigestionTrait = GenomeConfig ? GenomeConfig->FruitDigestionTrait : FName(TEXT("FruitDigestion"));
		TreeFruit->DefaultDigestion = 0.f;
		TreeFruit->MinAmountScale = 0.5f;
		Foods.Add(TreeFruit);
	}

	constexpr int32 NumLayers = EvoLayerCount;
	LayerFoods.Reset();
	LayerFoods.SetNum(NumLayers);
	FoodTraits.Reset();
	CarcassFood = INDEX_NONE;
	for (int32 F = 0; F < Foods.Num(); ++F)
	{
		const UEvoFoodResource* Food = Foods[F];
		FoodTraits.Add(GenomeConfig ? GenomeConfig->FindTrait(Food->DigestionTrait) : INDEX_NONE);
		LayerFoods[FMath::Clamp(static_cast<int32>(Food->Layer), 0, NumLayers - 1)].Add(F);
		if (Food->Source == EEvoFoodSource::Carcass && CarcassFood == INDEX_NONE)
		{
			CarcassFood = F;
		}
	}
}

int32 UEvoSimulationSubsystem::FindFood(FName FoodId) const
{
	return Foods.IndexOfByPredicate([FoodId](const UEvoFoodResource* Food) { return Food && Food->Id == FoodId; });
}

TArray<float>& UEvoSimulationSubsystem::GetFoodLayer(int32 FoodIndex)
{
	switch (Foods[FoodIndex]->Source)
	{
	case EEvoFoodSource::Grass: return Biomass;
	case EEvoFoodSource::Fruit: return Fruit;
	default: return FoodStocks[FoodIndex];
	}
}

const TArray<float>& UEvoSimulationSubsystem::GetFoodStock(int32 FoodIndex) const
{
	return const_cast<UEvoSimulationSubsystem*>(this)->GetFoodLayer(FoodIndex);
}

float UEvoSimulationSubsystem::GetFoodAmount(int32 FoodIndex, int32 Cell) const
{
	if (!Foods.IsValidIndex(FoodIndex))
	{
		return 0.f;
	}
	const TArray<float>& Stock = GetFoodStock(FoodIndex);
	return Stock.IsValidIndex(Cell) ? Stock[Cell] : 0.f;
}

bool UEvoSimulationSubsystem::GetFoodDigestion(const FEvoPhenotype& P, int32 ArchetypeIndex, int32 FoodIndex, float& OutDietScale, float& OutDigestion) const
{
	const UEvoFoodResource* Food = Foods[FoodIndex];
	OutDietScale = 1.f;
	if (Food->bPlantFood)
	{
		// Plants need a plant eater's gut (the archetype), then each body digests them more or less well.
		const UEvoSpeciesArchetype* Archetype = GetArchetype(ArchetypeIndex);
		if (Archetype && !Archetype->EatsPlants())
		{
			OutDigestion = 0.f;
			return false;
		}
		OutDietScale = Archetype ? Archetype->PlantEfficiency : 1.f;
	}
	OutDigestion = P.GetTrait(FoodTraits[FoodIndex], Food->DefaultDigestion);
	// Reach of the body plan: grazing needs the mouth on the ground, browsing a head up high.
	if (OutDigestion > 0.f && Food->GroundReach > 0.f)
	{
		OutDigestion *= FMath::Lerp(1.f, P.Body.GrazeEase, Food->GroundReach);
	}
	if (OutDigestion > 0.f && Food->HighReach > 0.f)
	{
		OutDigestion *= FMath::Max(0.2f, 1.f + Food->HighReach * FMath::Clamp(P.Body.Stature - 1.f, -0.8f, 1.2f));
	}
	if (OutDigestion <= 0.f || OutDietScale <= 0.f)
	{
		return false;
	}
	// Optimal foraging: a food that does not even pay for the basal burn while eating it is not worth the time.
	const float Intake = P.EatRate * GetTuning(ArchetypeIndex).PlantEnergyValue * OutDietScale * Food->EnergyValue * OutDigestion;
	return Intake >= P.BaseBurn * Config->MinFoodIntake;
}

float UEvoSimulationSubsystem::GetFoodValue(const FEvoPhenotype& P, int32 ArchetypeIndex, int32 FoodIndex) const
{
	float DietScale = 0.f, Digestion = 0.f;
	if (!Foods.IsValidIndex(FoodIndex) || !GetFoodDigestion(P, ArchetypeIndex, FoodIndex, DietScale, Digestion))
	{
		return 0.f;
	}
	return GetTuning(ArchetypeIndex).PlantEnergyValue * DietScale * (Foods[FoodIndex]->EnergyValue * Digestion);
}

float UEvoSimulationSubsystem::ComputeFoodCapacity(int32 FoodIndex, int32 Cell) const
{
	if (!Foods.IsValidIndex(FoodIndex) || !Altitude.IsValidIndex(Cell))
	{
		return 0.f;
	}
	const UEvoFoodResource* Food = Foods[FoodIndex];
	const bool bAquatic = Food->Layer == EEvoHabitatLayer::Water || Food->Layer == EEvoHabitatLayer::Seabed;
	if (Food->Source != EEvoFoodSource::Produced || (Food->Layer != EEvoHabitatLayer::Air && bAquatic != (Altitude[Cell] < 0.f)))
	{
		return 0.f;
	}
	// Planted foods: only where someone planted them, or where they have spread since.
	const float Cover = Food->bPlanted ? GetPlantingCover(Food->Id, Cell) : 1.f;
	if (Cover <= 0.f) { return 0.f; }
	// The cell sets what grows: trees for leaves, warmth and moisture for insects, grass and dryness for seeds...
	const float MaxGrass = FMath::Max(Config->MaxBiomass, 1.f);
	float Capacity = Food->Capacity * Cover;
	for (const FEvoFoodDriver& Driver : Food->Drivers)
	{
		float Value = 0.f;
		switch (Driver.Quantity)
		{
		case EEvoCellQuantity::TreeCover: Value = TreeCover[Cell]; break;
		case EEvoCellQuantity::Grass: Value = Biomass[Cell] / MaxGrass; break;
		case EEvoCellQuantity::GrassCapacity: Value = BiomassCapacity[Cell] / MaxGrass; break;
		case EEvoCellQuantity::Temperature: Value = Temperature[Cell]; break;
		case EEvoCellQuantity::Humidity: Value = Humidity[Cell]; break;
		case EEvoCellQuantity::Fertility: Value = Fertility[Cell]; break;
		case EEvoCellQuantity::Altitude: Value = Altitude[Cell]; break;
		}
		Capacity *= Driver.Evaluate(Value);
		if (Capacity <= 0.f)
		{
			return 0.f;
		}
	}
	return Capacity;
}

float UEvoSimulationSubsystem::GetFoodDisplayMax(int32 FoodIndex) const
{
	const UEvoFoodResource* Food = GetFood(FoodIndex);
	if (!Food)
	{
		return 1.f;
	}
	if (Food->bShowHeatmap)
	{
		return Food->GetDisplayMax();
	}
	switch (Food->Source)
	{
	case EEvoFoodSource::Produced: return FMath::Max(Food->Capacity, 1.f);
	case EEvoFoodSource::Fruit: return FMath::Max(Config->FruitCapacity, 1.f);
	case EEvoFoodSource::Grass: return FMath::Max(Config->MaxBiomass, 1.f);
	case EEvoFoodSource::Carcass: return FMath::Max(Food->MaxAmount, 1.f);
	default: return Food->GetDisplayMax();
	}
}

float UEvoSimulationSubsystem::GetFoodPotential(int32 FoodIndex, int32 Cell) const
{
	const UEvoFoodResource* Food = GetFood(FoodIndex);
	if (!Food)
	{
		return 0.f;
	}
	return Food->Source == EEvoFoodSource::Produced ? ComputeFoodCapacity(FoodIndex, Cell) : GetFoodDisplayMax(FoodIndex);
}

void UEvoSimulationSubsystem::FillProducedFoods(const TArray<bool>* Restored)
{
	const int32 N = Grid->Num();
	for (int32 F = 0; F < Foods.Num(); ++F)
	{
		if (Foods[F]->Source == EEvoFoodSource::Produced && !(Restored && Restored->IsValidIndex(F) && (*Restored)[F]))
		{
			for (int32 Cell = 0; Cell < N; ++Cell)
			{
				FoodStocks[F][Cell] = ComputeFoodCapacity(F, Cell);
			}
		}
	}
}

void UEvoSimulationSubsystem::UpdateFoods(float Dt)
{
	const int32 N = Grid->Num();
	for (int32 F = 0; F < Foods.Num(); ++F)
	{
		const UEvoFoodResource* Food = Foods[F];
		if (Food->Source == EEvoFoodSource::Produced)
		{
			// Leaves, insects and seeds grow back towards what the cell can hold, and fade where it holds less.
			TArray<float>& Stock = FoodStocks[F];
			const float Step = FMath::Min(1.f, Food->GrowthRate * Dt);
			for (int32 Cell = 0; Cell < N; ++Cell)
			{
				Stock[Cell] += (ComputeFoodCapacity(F, Cell) - Stock[Cell]) * FMath::Min(1.f, Step * ZoneFood[Cell]);
			}
			continue;
		}
		if (Food->Source != EEvoFoodSource::Carcass)
		{
			continue;
		}
		// Decomposers recycle what scavengers leave: faster in warm, moist cells, slowly in the cold.
		TArray<float>& Stock = FoodStocks[F];
		const float BaseRate = UE_LN2 / FMath::Max(Food->DecayHalfLife, 1.f);
		for (int32 Cell = 0; Cell < N; ++Cell)
		{
			float& Amount = Stock[Cell];
			if (Amount <= 0.f)
			{
				continue;
			}
			const float Warmth = FMath::Clamp(Temperature[Cell] / 30.f, 0.f, 1.f) * FMath::Clamp(Humidity[Cell], 0.f, 1.f);
			const float Rate = BaseRate * (1.f + (Food->WarmDecayFactor - 1.f) * Warmth);
			float Decayed = Amount * (1.f - FMath::Exp(-Rate * Dt));
			if (Amount - Decayed < 0.05f)
			{
				Decayed = Amount;
			}
			HuntRemains[Cell] *= 1.f - Decayed / Amount;
			Amount -= Decayed;
			Fertility[Cell] = FMath::Min(1.f, Fertility[Cell] + Decayed * Food->NutrientsPerUnit);
		}
	}
}

void UEvoSimulationSubsystem::DepositCarcass(const FEvoCreature& C, float Fraction)
{
	if (CarcassFood == INDEX_NONE || Fraction <= 0.f || !FoodStocks[CarcassFood].IsValidIndex(C.Cell))
	{
		return;
	}
	// Young leave little: the carcass follows the body the creature had grown.
	const UEvoFoodResource* Food = Foods[CarcassFood];
	const float Growth = FMath::Clamp(C.Age / FMath::Max(C.Phenotype.MaturityAge, 0.1f), 0.35f, 1.f);
	float& Amount = FoodStocks[CarcassFood][C.Cell];
	const float Before = Amount;
	Amount = FMath::Min(Food->MaxAmount, Amount + C.Phenotype.BodyMass * Growth * Food->AmountPerMass * FMath::Min(Fraction, 1.f));
	if (C.DeathCause == static_cast<uint8>(EEvoDeathCause::Predation)) { HuntRemains[C.Cell] += Amount - Before; }
}
