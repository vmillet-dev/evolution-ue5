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

	constexpr int32 NumLayers = static_cast<int32>(EEvoHabitatLayer::Canopy) + 1;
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

void UEvoSimulationSubsystem::UpdateFoods(float Dt)
{
	const int32 N = Grid->Num();
	for (int32 F = 0; F < Foods.Num(); ++F)
	{
		const UEvoFoodResource* Food = Foods[F];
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
	Amount = FMath::Min(Food->MaxAmount, Amount + C.Phenotype.BodyMass * Growth * Food->AmountPerMass * FMath::Min(Fraction, 1.f));
}
