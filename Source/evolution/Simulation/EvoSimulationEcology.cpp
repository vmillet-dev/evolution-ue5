// Evolution — food web: food resources, digestion, carcasses and the matter loop (vision 4.2, 8.4).

#include "Simulation/EvoSimulationSubsystem.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoParallel.h"
#include "Ecology/EvoFoodResource.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Simulation/EvoSpeciesArchetype.h"
#include "Simulation/EvoHexGrid.h"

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
		UEvoSimulationConfig::UpgradeFood(*TreeFruit);
		Foods.Add(TreeFruit);
	}

	constexpr int32 NumLayers = EvoLayerCount;
	RawFoods.Reset();
	for (const UEvoFoodResource* Food : Foods) { RawFoods.Add(Food); }
	LayerFoods.Reset();
	LayerFoods.SetNum(NumLayers);
	ExtractFoods.Reset();
	ExtractFoods.SetNum(NumLayers);
	FoodTraits.Reset();
	CarcassFood = INDEX_NONE;
	for (int32 F = 0; F < Foods.Num(); ++F)
	{
		const UEvoFoodResource* Food = Foods[F];
		FoodTraits.Add(GenomeConfig ? GenomeConfig->FindTrait(Food->DigestionTrait) : INDEX_NONE);
		LayerFoods[FMath::Clamp(static_cast<int32>(Food->Layer), 0, NumLayers - 1)].Add(F);
		if (Food->bLimbExtraction && Food->ExtractLayer != Food->Layer)
		{
			ExtractFoods[FMath::Clamp(static_cast<int32>(Food->ExtractLayer), 0, NumLayers - 1)].Add(F);
		}
		if (Food->Source == EEvoFoodSource::Carcass && CarcassFood == INDEX_NONE)
		{
			CarcassFood = F;
		}
	}
}

TArray<FName> UEvoSimulationSubsystem::MakeFoodLayout() const
{
	TArray<FName> Out;
	for (const UEvoFoodResource* Food : Foods) { Out.Add(Food ? Food->Id : NAME_None); }
	return Out;
}

int32 UEvoSimulationSubsystem::FindFood(FName FoodId) const
{
	return Foods.IndexOfByPredicate([FoodId](const UEvoFoodResource* Food) { return Food && Food->Id == FoodId; });
}

TArray<float>& UEvoSimulationSubsystem::GetFoodLayer(int32 FoodIndex)
{
	switch (RawFoods[FoodIndex]->Source)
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

bool UEvoSimulationSubsystem::GetFoodDigestion(const FEvoPhenotype& P, int32 ArchetypeIndex, int32 FoodIndex, float& OutDietScale, float& OutDigestion, float ExtraDigestion) const
{
	const UEvoFoodResource* Food = RawFoods[FoodIndex];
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
	// Limbs that pull the food out of the ground (phase 7D): a term of their own, nothing for a body without them.
	if (ExtraDigestion > 0.f) { OutDigestion += ExtraDigestion; }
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
	return Intake >= P.BaseBurn * RawConfig->MinFoodIntake;
}

float UEvoSimulationSubsystem::GetFoodValue(const FEvoPhenotype& P, int32 ArchetypeIndex, int32 FoodIndex) const
{
	FEvoFoodAccess Access;
	if (!Foods.IsValidIndex(FoodIndex) || !EvaluateFoodAccess(P, ArchetypeIndex, FoodIndex, INDEX_NONE, static_cast<uint8>(Foods[FoodIndex]->Layer), Access))
	{
		return 0.f;
	}
	return Access.Value;
}

uint32 UEvoSimulationSubsystem::ComputeMealRules() const
{
	TArray<float, TInlineAllocator<256>> Rules;
	Rules.Add(Config->MinFoodIntake);
	for (int32 F = 0; F < Foods.Num(); ++F)
	{
		const UEvoFoodResource* Food = Foods[F];
		Rules.Append({ static_cast<float>(FoodTraits[F]), static_cast<float>(Food->Layer), Food->bPlantFood ? 1.f : 0.f, Food->DefaultDigestion, Food->EnergyValue, Food->MinAmountScale,
			Food->GroundReach, Food->HighReach, Food->bLimbExtraction ? 1.f : 0.f, Food->ExtractDigestion, Food->ExtractDifficulty, Food->GraspExtraction, Food->ReachRate, Food->ReachFloor,
			Food->ReachGrasp, Food->HandlingBurn });
	}
	for (int32 A = 0; A < Config->Archetypes.Num(); ++A)
	{
		const UEvoSpeciesArchetype* Archetype = GetArchetype(A);
		const FEvoCreatureTuning& T = GetTuning(A);
		Rules.Append({ Archetype && !Archetype->EatsPlants() ? 0.f : 1.f, Archetype ? Archetype->PlantEfficiency : 1.f, T.PlantEnergyValue, T.MinGrazeBiomass });
	}
	return FMath::Max(1u, FCrc::MemCrc32(Rules.GetData(), Rules.Num() * sizeof(float)));
}

FEvoMeal UEvoSimulationSubsystem::EvaluateMeal(const FEvoPhenotype& P, int32 ArchetypeIndex, int32 FoodIndex, int32 Cell, uint8 Layer) const
{
	FEvoFoodAccess Access;
	FEvoMeal Meal;
	Meal.bEaten = EvaluateFoodAccess(P, ArchetypeIndex, FoodIndex, Cell, Layer, Access);
	Meal.DietScale = Access.DietScale;
	Meal.Digestion = Access.Digestion;
	Meal.Floor = Access.Floor;
	Meal.Worth = Access.Worth;
	Meal.RateScale = Access.RateScale;
	Meal.Handling = Access.Handling;
	return Meal;
}

const FEvoMeal* UEvoSimulationSubsystem::GetMeals(FEvoCreature& C) const
{
	FEvoPhenotype& P = C.Phenotype;
	if (P.MealRules != MealRules)
	{
		for (int32 F = 0; F < Foods.Num(); ++F)
		{
			P.Meals[F] = EvaluateMeal(P, C.Archetype, F, INDEX_NONE, static_cast<uint8>(Foods[F]->Layer));
		}
		P.MealRules = MealRules;
	}
	return P.Meals;
}

bool UEvoSimulationSubsystem::EvaluateFoodAccess(const FEvoPhenotype& P, int32 ArchetypeIndex, int32 FoodIndex, int32 Cell, uint8 Layer, FEvoFoodAccess& Out) const
{
	Out = FEvoFoodAccess();
	Out.Food = FoodIndex;
	Out.Cell = Cell;
	if (!Foods.IsValidIndex(FoodIndex))
	{
		Out.Refusal = EEvoFoodRefusal::Layer;
		return false;
	}
	const UEvoFoodResource* Food = RawFoods[FoodIndex];
	Out.StockLayer = Food->Layer;
	const FEvoBodyPlan& Body = P.Body;
	const FEvoCreatureTuning& T = GetTuning(ArchetypeIndex);

	// Where it is eaten from: its own layer, or pulled out of it from another one by limbs that dig or grasp.
	const bool bHere = static_cast<uint8>(Food->Layer) == Layer;
	const float Force = Body.Dig + Food->GraspExtraction * Body.Grasp;
	float Extraction = 0.f;
	if (Force > 0.f && (Food->ExtractDigestion > 0.f || Food->bLimbExtraction))
	{
		Extraction = FMath::Min(1.f, Force / FMath::Max(Food->ExtractDifficulty, 0.01f));
	}
	if (!bHere)
	{
		if (!Food->bLimbExtraction || static_cast<uint8>(Food->ExtractLayer) != Layer)
		{
			Out.Refusal = EEvoFoodRefusal::Layer;
			return false;
		}
		if (Extraction <= 0.f)
		{
			Out.Refusal = EEvoFoodRefusal::Strength;
			return false;
		}
		// The soil must let it be pulled out: its own layer is open in the cell (soft, fertile ground for tubers).
		if (Cell != INDEX_NONE && !IsLayerOpen(Cell, static_cast<uint8>(Food->Layer)))
		{
			Out.Refusal = EEvoFoodRefusal::Substrate;
			return false;
		}
	}

	const float ExtraDigestion = Food->ExtractDigestion * Extraction;
	if (!GetFoodDigestion(P, ArchetypeIndex, FoodIndex, Out.DietScale, Out.Digestion, ExtraDigestion))
	{
		Out.Refusal = EEvoFoodRefusal::Digestion;
		return false;
	}
	Out.Kind = EEvoFoodAccessKind::Direct;
	Out.Floor = T.MinGrazeBiomass * Food->MinAmountScale;
	if (!bHere)
	{
		Out.Kind = EEvoFoodAccessKind::Extraction;
		// The ground decides how easily it gives way (phase 7E-2): sand and mud dig well, rock hardly.
		Out.RateScale = Food->ExtractRate * Extraction * GetDigEase(Cell);
		Out.Handling = Food->HandlingBurn * Extraction;
		// Pulled out slowly: still worth the time spent?
		const float Intake = P.EatRate * Out.RateScale * T.PlantEnergyValue * Out.DietScale * Food->EnergyValue * Out.Digestion;
		if (Intake < P.BaseBurn * Config->MinFoodIntake)
		{
			Out.Kind = EEvoFoodAccessKind::None;
			Out.Refusal = EEvoFoodRefusal::Digestion;
			return false;
		}
	}
	else if (Body.Grasp > 0.f && (Food->ReachRate > 0.f || Food->ReachFloor > 0.f))
	{
		// Grasping limbs pick faster, and the last pieces at the tips of the branches.
		const float Reach = FMath::Min(1.f, Body.Grasp / FMath::Max(Food->ReachGrasp, 0.01f));
		Out.Kind = EEvoFoodAccessKind::Reach;
		Out.RateScale = 1.f + Food->ReachRate * Reach;
		Out.Floor *= 1.f - Food->ReachFloor * Reach;
		Out.Handling = Food->HandlingBurn * Reach;
	}
	Out.Value = T.PlantEnergyValue * Out.DietScale * (Food->EnergyValue * Out.Digestion);
	Out.Worth = Out.DietScale * Out.Digestion * Food->EnergyValue;
	if (Out.RateScale != 1.f) { Out.Worth *= Out.RateScale; }
	if (Cell != INDEX_NONE && GetFoodStock(FoodIndex).IsValidIndex(Cell) && GetFoodStock(FoodIndex)[Cell] <= Out.Floor)
	{
		Out.Refusal = EEvoFoodRefusal::Depleted;
	}
	return true;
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
	float Capacity = Food->Capacity * Cover;
	for (const FEvoFoodDriver& Driver : Food->Drivers)
	{
		Capacity *= Driver.Evaluate(ReadCellQuantity(Driver.Quantity, Cell));
		if (Capacity <= 0.f)
		{
			return 0.f;
		}
	}
	return Capacity;
}

void UEvoSimulationSubsystem::ComputeFoodCapacities(int32 FoodIndex, const TArray<float>* Cover, int32 First, int32 Last, float* Out) const
{
	// ComputeFoodCapacity over a range of cells, one driver after the other: the same products in the same order.
	const UEvoFoodResource* Food = Foods[FoodIndex];
	const bool bAnywhere = Food->Layer == EEvoHabitatLayer::Air;
	const bool bAquatic = Food->Layer == EEvoHabitatLayer::Water || Food->Layer == EEvoHabitatLayer::Seabed;
	for (int32 Cell = First; Cell < Last; ++Cell)
	{
		const float Planted = !Food->bPlanted ? 1.f : Cover && Cover->IsValidIndex(Cell) ? (*Cover)[Cell] : 0.f;
		Out[Cell - First] = Planted > 0.f && (bAnywhere || bAquatic == (Altitude[Cell] < 0.f)) ? Food->Capacity * Planted : 0.f;
	}
	for (const FEvoFoodDriver& Driver : Food->Drivers)
	{
		for (int32 Cell = First; Cell < Last; ++Cell)
		{
			float& Capacity = Out[Cell - First];
			if (Capacity == 0.f) { continue; }
			Capacity *= Driver.Evaluate(ReadCellQuantity(Driver.Quantity, Cell));
			if (Capacity <= 0.f) { Capacity = 0.f; }
		}
	}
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
	// Produced foods that follow each other in the list grow together, over ranges of cells: they only write their own stock.
	TArray<int32, TInlineAllocator<EvoMaxFoods>> Growing;
	auto Grow = [this, &Growing, N, Dt]
	{
		if (Growing.IsEmpty()) { return; }
		TArray<const TArray<float>*, TInlineAllocator<EvoMaxFoods>> Covers;
		for (const int32 F : Growing)
		{
			const FEvoPlanting* Planting = Foods[F]->bPlanted ? FindPlanting(Foods[F]->Id) : nullptr;
			Covers.Add(Planting ? &Planting->Cover : nullptr);
		}
		EvoParallel::Cells(N, [this, &Growing, &Covers, Dt](int32 First, int32 Last)
		{
			TArray<float, TInlineAllocator<512>> Capacity;
			Capacity.SetNumUninitialized(Last - First);
			for (int32 K = 0; K < Growing.Num(); ++K)
			{
				// Leaves, insects and seeds grow back towards what the cell can hold, and fade where it holds less.
				const int32 F = Growing[K];
				ComputeFoodCapacities(F, Covers[K], First, Last, Capacity.GetData());
				TArray<float>& Stock = FoodStocks[F];
				const float Step = FMath::Min(1.f, Foods[F]->GrowthRate * Dt);
				for (int32 Cell = First; Cell < Last; ++Cell)
				{
					Stock[Cell] += (Capacity[Cell - First] - Stock[Cell]) * FMath::Min(1.f, Step * ZoneFood[Cell]);
				}
			}
		});
		Growing.Reset();
	};
	for (int32 F = 0; F < Foods.Num(); ++F)
	{
		const UEvoFoodResource* Food = Foods[F];
		if (Food->Source == EEvoFoodSource::Produced)
		{
			Growing.Add(F);
			continue;
		}
		if (Food->Source != EEvoFoodSource::Carcass)
		{
			continue;
		}
		// Carcasses feed the soil, which the foods before them have read and those after them will read.
		Grow();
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
	Grow();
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
