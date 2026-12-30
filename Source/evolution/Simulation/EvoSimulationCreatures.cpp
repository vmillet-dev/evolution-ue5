// Evolution — an animal in its place: what the world does to it, its meals, its step, its death.

#include "Simulation/EvoSimulation.h"
#include "Ecology/EvoFoodResource.h"
#include "Environment/EvoEnvironmentFactor.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Genetics/EvoInnovationDefinition.h"
#include "Simulation/EvoHexGrid.h"
#include "Simulation/EvoSimulationCVars.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoSpeciesArchetype.h"

const FEvoCreatureTuning& UEvoSimulation::GetTuning(int32 ArchetypeIndex) const
{
	static const FEvoCreatureTuning Default;
	const UEvoSpeciesArchetype* Archetype = GetArchetype(ArchetypeIndex);
	return Archetype ? Archetype->Tuning : Default;
}

int32 UEvoSimulation::GetLayerCount(int32 Cell, uint8 Layer) const
{
	return LayerCount[Layer][Cell];
}

void UEvoSimulation::AdjustLayer(const FEvoCreature& C, int32 Delta)
{
	ensureMsgf(Delta > 0 || LayerCount[C.Layer][C.Cell] > 0, TEXT("Animal %d leaves cell %d, layer %d, where nobody is counted (step %lld)"), C.Id, C.Cell, C.Layer, StepCount);
	LayerCount[C.Layer][C.Cell] += Delta;
	if (C.Diet != EEvoDiet::Herbivore) { LayerPredators[C.Layer][C.Cell] += Delta; }
}

void UEvoSimulation::SetCreatureLayer(FEvoCreature& C, uint8 NewLayer)
{
	if (C.Layer != NewLayer)
	{
		// A young held goes up or down with its carrier: the same path as a move between cells.
		if (C.Action.Kind == EEvoActionKind::Young)
		{
			RelocateCreature(C, C.Cell, NewLayer);
			return;
		}
		AdjustLayer(C, -1);
		C.Layer = NewLayer;
		AdjustLayer(C, 1);
	}
	C.TargetLayer = NewLayer;
}

FEvoPhenotype UEvoSimulation::ComputePhenotype(const FEvoGenome& Genome, int32 ArchetypeIndex) const
{
	return GenomeConfig->ComputePhenotype(Genome, GetTuning(ArchetypeIndex), Factors);
}

FORCEINLINE void UEvoSimulation::EvaluateFactor(const FEvoPhenotype& P, int32 F, int32 Cell, float Shelter, float& Stress, float& Comfort, bool& bAbove) const
{
	const UEvoEnvironmentFactor* Factor = Factors[F];
	const FEvoToleranceWindow& Range = P.Tolerance[F];
	float Value = FactorValues[F][Cell];
	// A source of heat (or cold) of the player warms the body it is felt by: its health too, not only its activity.
	if (F == TemperatureFactor && !ZoneHeat.IsEmpty()) { Value += ZoneHeat[Cell]; }
	Stress = Factor->ComputeStress(Range, Value, bAbove) * Shelter;
	// Regulation of the body's heat: eases the cold, weighs in the heat (1 for the founders' regulation).
	if (F == TemperatureFactor && RegulationTrait != INDEX_NONE && Stress > 0.f)
	{
		const FEvoThermalSettings& Th = Config->Thermal;
		const float Shift = P.GetTrait(RegulationTrait, Th.MissingRegulation) - Th.Neutral;
		Stress *= FMath::Max(0.f, bAbove ? 1.f + Th.HeatLoad * Shift : 1.f - Th.ColdRelief * Shift);
	}
	Comfort = Factor->ComputeComfortOffset(Range, Value) * Shelter;
}

float UEvoSimulation::ComputeAvoidance(const FEvoPhenotype& P, int32 Cell) const
{
	const float Shelter = FeatureStress.IsValidIndex(Cell) ? FeatureStress[Cell] : 1.f;
	const int32 NumFactors = FMath::Min(Factors.Num(), EvoMaxFactors);
	float Avoidance = 0.f;
	for (int32 F = 0; F < NumFactors; ++F)
	{
		if (!Factors[F]) { continue; }
		bool bAbove = false;
		float Stress = 0.f, Comfort = 0.f;
		EvaluateFactor(P, F, Cell, Shelter, Stress, Comfort, bAbove);
		Avoidance += Factors[F]->AvoidanceWeight * (Stress + 3.f * Comfort);
	}
	return Avoidance;
}

void UEvoSimulation::EvaluateEnvironment(const FEvoPhenotype& P, int32 Cell, FEvoPerformance& Out) const
{
	Out = FEvoPerformance();
	float WorstDamage = 0.f;

	// Shelter planted in the cell (thickets...) softens what is felt of the cold, the heat and the drought.
	const float Shelter = FeatureStress.IsValidIndex(Cell) ? FeatureStress[Cell] : 1.f;
	const int32 NumFactors = FMath::Min(Factors.Num(), EvoMaxFactors);
	for (int32 F = 0; F < NumFactors; ++F)
	{
		const UEvoEnvironmentFactor* Factor = Factors[F];
		if (!Factor)
		{
			continue;
		}
		bool bAbove = false;
		float Stress = 0.f, Comfort = 0.f;
		EvaluateFactor(P, F, Cell, Shelter, Stress, Comfort, bAbove);
		const float Burn = P.BaseBurn * Factor->ComfortCurvature * Comfort + Stress * Factor->StressBurnPerUnit;
		const float Damage = Stress * Factor->StressDamagePerUnit;

		Out.Avoidance += Factor->AvoidanceWeight * (Stress + 3.f * Comfort);
		Out.EnvironmentBurn += Burn;
		Out.Damage += Damage;
		Out.FactorStress[F] = Stress;
		Out.FactorBurn[F] = Burn;
		Out.FactorDamage[F] = Damage;
		if (Damage > WorstDamage)
		{
			WorstDamage = Damage;
			Out.WorstCause = EvoDeath::Environment(F, bAbove);
		}
	}
}

/** What a body takes from a stock at once, above the floor under which it finds nothing more: no more than it can eat, and never the last crumbs. */
static FORCEINLINE float GetBite(float Stock, float Floor, float Most)
{
	return FMath::Min(Stock - Floor * 0.5f, Most);
}

float UEvoSimulation::EstimateIntake(const FEvoPhenotype& P, int32 ArchetypeIndex, int32 Cell, uint8 Layer, float Activity) const
{
	struct FChoice
	{
		int32 Food;
		FEvoMeal Meal;
	};
	TArray<FChoice, TInlineAllocator<EvoMaxFoods>> Choices;
	auto Consider = [&](int32 Food)
	{
		const FEvoMeal Meal = EvaluateMeal(P, ArchetypeIndex, Food, Cell, Layer);
		if (Meal.bEaten && Meal.Worth > 0.f && GetFoodStock(Food)[Cell] > Meal.Floor)
		{
			Choices.Add({ Food, Meal });
		}
	};
	for (const int32 Food : GetLayerFoods(Layer)) { Consider(Food); }
	for (const int32 Food : GetExtractFoods(Layer)) { Consider(Food); }
	// The best meal first, then the next one once it has eaten it up: the order of ChooseMeal.
	Choices.StableSort([](const FChoice& A, const FChoice& B) { return A.Meal.Worth > B.Meal.Worth; });

	const FEvoCreatureTuning& T = GetTuning(ArchetypeIndex);
	const float Dt = GetStepDuration();
	const int32 Steps = FMath::Max(1, FMath::RoundToInt32(T.ThinkInterval / Dt));
	int32 Left = Steps;
	float Energy = 0.f;
	for (const FChoice& One : Choices)
	{
		const float Value = T.PlantEnergyValue * One.Meal.DietScale * Foods[One.Food]->EnergyValue * One.Meal.Digestion;
		const float Effort = One.Meal.Handling * P.BaseBurn * EvoCVars::MetabolismScale.GetValueOnGameThread() * Dt;
		const float Most = P.EatRate * One.Meal.RateScale * Activity * Dt;
		for (float Stock = GetFoodStock(One.Food)[Cell]; Left > 0 && Stock > One.Meal.Floor; --Left)
		{
			const float Bite = GetBite(Stock, One.Meal.Floor, Most);
			Stock -= Bite;
			Energy += Bite * Value - Effort;
		}
	}
	return Energy / (Steps * Dt);
}

FEvoHabitatPerformance UEvoSimulation::EvaluatePerformance(const FEvoPhenotype& P, int32 ArchetypeIndex, int32 Cell, uint8 Layer) const
{
	FEvoHabitatPerformance Out;
	if (!Grid.IsValid() || !Grid->IsValidCell(Cell))
	{
		return Out;
	}
	FEvoPerformance Environment;
	EvaluateEnvironment(P, Cell, Environment);

	// Same terms as the steps of an animal alone and at rest: the meals it would choose in that layer, at the pace its heat allows, then its basal burn there, the
	// burn of the place and the upkeep of its heat (metabolism scale included).
	const FEvoThermalResponse Heat = EvaluateThermal(P, Cell, Layer);
	const UEvoSpeciesArchetype* Archetype = GetArchetype(ArchetypeIndex);
	const bool bEatsPlants = !Archetype || Archetype->Diet != EEvoDiet::Carnivore;
	Out.Cell = Cell;
	Out.Biome = static_cast<EEvoBiome>(Biome[Cell]);
	Out.Layer = static_cast<EEvoHabitatLayer>(Layer);
	Out.bWalkable = IsWalkable(Cell);
	Out.FoodIntake = EstimateIntake(P, ArchetypeIndex, Cell, Layer, Heat.Activity);
	const FEvoHabitat* Home = Habitat(Layer);
	Out.EnergyBurn = (P.BaseBurn * (Home ? Home->BurnScale : 1.f) + Environment.EnvironmentBurn + Heat.Upkeep) * EvoCVars::MetabolismScale.GetValueOnGameThread();
	Out.EnergyBalance = Out.FoodIntake - Out.EnergyBurn;
	Out.HealthDamage = Environment.Damage;
	Out.WorstCause = Environment.WorstCause;
	Out.bViable = IsLayerOpen(Cell, Layer) && Environment.Damage <= 0.f && (!bEatsPlants || Out.EnergyBalance > 0.f);
	const int32 NumFactors = FMath::Min(Factors.Num(), EvoMaxFactors);
	Out.FactorStress.Append(Environment.FactorStress, NumFactors);
	Out.FactorBurn.Append(Environment.FactorBurn, NumFactors);
	Out.FactorDamage.Append(Environment.FactorDamage, NumFactors);
	return Out;
}

FEvoCreature UEvoSimulation::MakeSample(const FEvoGenome& Genome, int32 ArchetypeIndex) const
{
	FEvoCreature Out;
	const UEvoSpeciesArchetype* Archetype = GetArchetype(ArchetypeIndex);
	Out.Archetype = static_cast<uint8>(ArchetypeIndex);
	Out.Diet = Archetype ? Archetype->Diet : EEvoDiet::Herbivore;
	Out.Genome = Genome;
	Out.Phenotype = ComputePhenotype(Genome, ArchetypeIndex);
	Out.Abilities = AbilitiesOf(Out);
	return Out;
}

FEvoHabitatPerformance UEvoSimulation::EvaluateBestLayer(const FEvoCreature& Animal, int32 Cell) const
{
	FEvoHabitatPerformance Best;
	bool bOpen = false;
	for (uint8 L = 0; L < EvoLayerCount; ++L)
	{
		if (!CanOccupy(Animal, Cell, L))
		{
			continue;
		}
		FEvoHabitatPerformance There = EvaluatePerformance(Animal.Phenotype, Animal.Archetype, Cell, L);
		const bool bBetter = There.bViable != Best.bViable ? There.bViable : There.EnergyBalance > Best.EnergyBalance;
		if (!bOpen || bBetter)
		{
			Best = MoveTemp(There);
			bOpen = true;
		}
	}
	// Nowhere to stand: what the open ground would be for it, and it could not live there.
	return bOpen ? Best : EvaluatePerformance(Animal.Phenotype, Animal.Archetype, Cell);
}

bool UEvoSimulation::CouldLive(const FEvoCreature& Animal, int32 Cell) const
{
	const bool bHunts = Animal.Diet != EEvoDiet::Herbivore;
	for (uint8 L = 0; L < EvoLayerCount; ++L)
	{
		if (!CanOccupy(Animal, Cell, L)) { continue; }
		const FEvoHabitatPerformance There = EvaluatePerformance(Animal.Phenotype, Animal.Archetype, Cell, L);
		if (There.HealthDamage > 0.f) { continue; }
		if (There.EnergyBalance > 0.f || (bHunts && HuntingOpportunity(Cell, L) >= 0.3f)) { return true; }
	}
	return false;
}

FEvoHabitatPerformance UEvoSimulation::EvaluateCreaturePerformance(int32 CreatureId, int32 Cell) const
{
	const FEvoCreature* C = FindCreature(CreatureId);
	return C ? EvaluateBestLayer(*C, Cell) : FEvoHabitatPerformance();
}

void UEvoSimulation::RebuildOccupancy()
{
	for (uint16& Count : CreatureCount) { Count = 0; }
	for (uint16& Count : PredatorCount) { Count = 0; }
	for (int32 I = 0; I < EvoLayerCount; ++I)
	{
		LayerCount[I].Init(0, Grid->Num());
		LayerPredators[I].Init(0, Grid->Num());
	}
	for (const FEvoCreature& C : Creatures)
	{
		if (C.bAlive && CreatureCount.IsValidIndex(C.Cell))
		{
			const bool bPredator = C.Diet != EEvoDiet::Herbivore;
			++CreatureCount[C.Cell];
			PredatorCount[C.Cell] += bPredator ? 1 : 0;
			AdjustLayer(C, 1);
		}
	}
}

void UEvoSimulation::RebuildCellLists()
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Evo_CellLists);
	const int32 N = Grid->Num();
	CellListStart.Reset();
	CellListStart.SetNumZeroed(N + 1);
	for (auto& Mass : LayerMasses) { FMemory::Memzero(Mass.GetData(), N * sizeof(float)); }

	for (const FEvoCreature& C : Creatures)
	{
		if (C.bAlive)
		{
			++CellListStart[C.Cell + 1];
			if (C.Diet != EEvoDiet::Carnivore)
			{
				// Body mass of the plant eaters present in each layer: big bodies push small ones away from the food.
				LayerMasses[C.Layer][C.Cell] += C.Phenotype.BodyMass;
			}
		}
	}
	for (int32 Cell = 0; Cell < N; ++Cell)
	{
		CellListStart[Cell + 1] += CellListStart[Cell];
	}
	CellListItems.SetNumUninitialized(CellListStart[N]);
	TArray<int32> Cursor(CellListStart.GetData(), N);
	for (int32 Index = 0; Index < Creatures.Num(); ++Index)
	{
		const FEvoCreature& C = Creatures[Index];
		if (C.bAlive)
		{
			CellListItems[Cursor[C.Cell]++] = Index;
		}
	}
}

int32 UEvoSimulation::AddCreature(int32 SpeciesId, const FEvoGenome& Genome, int32 Cell, int32 Generation, float EnergyFraction, int32 ParentId, float MutationDistance, uint8 Layer, const FEvoPhenotype* Developed)
{
	const int32 ArchetypeIndex = Species.IsValidIndex(SpeciesId) ? Species[SpeciesId].Archetype : 0;
	const FEvoCreatureTuning& Tuning = GetTuning(ArchetypeIndex);

	FEvoCreature& C = Creatures.AddDefaulted_GetRef();
	C.Id = NextCreatureId++;
	C.SpeciesId = SpeciesId;
	C.Generation = Generation;
	C.ParentId = ParentId;
	C.MutationDistance = MutationDistance;
	C.Archetype = static_cast<uint8>(ArchetypeIndex);
	C.Diet = Species.IsValidIndex(SpeciesId) ? Species[SpeciesId].Diet : EEvoDiet::Herbivore;
	C.Genome = Genome;
	// Pairs changed by the mutation of this birth get their carrier: where a bud or an atavism starts.
	if (C.Genome.BodyGraph.IsPresent()) { EvoBodyGraph::StampCarrier(C.Genome.BodyGraph, C.Id); }
	// A birth has developed the body already (viability): the same phenotype, not a second development.
	C.Phenotype = Developed ? *Developed : ComputePhenotype(Genome, ArchetypeIndex);
	C.Abilities = AbilitiesOf(C);
	if (C.Genome.BodyGraph.IsPresent())
	{
		FEvoMilestoneMeasure Measures[EvoMilestones::Count];
		C.Milestones = EvaluateMilestones(C.Genome, C.Phenotype, Measures);
	}
	C.LifespanScale = 1.f + Rng.FRandRange(-Tuning.LifespanJitter, Tuning.LifespanJitter);
	C.Phenotype.Lifespan *= C.LifespanScale;
	C.Cell = Cell;
	C.FacingCell = Grid->GetNeighbors(Cell)[Rng.RandRange(0, Grid->GetNeighbors(Cell).Num() - 1)];
	C.Energy = C.Phenotype.MaxEnergy * EnergyFraction;
	C.ThinkTimer = Rng.FRandRange(0.f, Tuning.ThinkInterval);
	C.ReproCooldown = C.Phenotype.ReproCooldown;
	if (bLandsDirty) { RefreshLands(); }
	C.Ecology.BirthLand = C.Ecology.HomeLand = GetLandId(Cell);
	C.Ecology.BornAt = ParentId != INDEX_NONE ? GetSimTime() : -1.f;
	C.Ecology.BirthTemperature = Temperature.IsValidIndex(Cell) ? Temperature[Cell] : -1000.f;
	C.HuntTimer = Rng.FRandRange(0.f, 1.f);

	if (CreatureCount.IsValidIndex(Cell))
	{
		++CreatureCount[Cell];
		if (C.Diet != EEvoDiet::Herbivore)
		{
			++PredatorCount[Cell];
		}
		C.Layer = C.TargetLayer = Layer;
		AdjustLayer(C, 1);
	}
	if (Species.IsValidIndex(SpeciesId))
	{
		FEvoSpecies& S = Species[SpeciesId];
		++S.TotalBirths;
		S.MaxGeneration = FMath::Max(S.MaxGeneration, Generation);
		S.bExtinct = false;
	}
	if (ParentId != INDEX_NONE)
	{
		RecordAction(C, EEvoCreatureAction::Birth, ParentId);
		if (Biome.IsValidIndex(Cell)) { ++HabitatMeasures.BiomeBirths[Biome[Cell]]; }
	}
	return Creatures.Num() - 1;
}

void UEvoSimulation::KillCreature(FEvoCreature& C, int32 Cause, float CarcassFraction)
{
	if (!C.bAlive)
	{
		return;
	}
	C.bAlive = false;
	bDeadToRemove = true;
	if (Colonies.IsValidIndex(C.Ecology.Colony))
	{
		auto& Group = Colonies[C.Ecology.Colony];
		++Group.Deaths;
		++Group.DeathsByCause.FindOrAdd(Cause);
	}
	C.DeathCause = static_cast<uint8>(FMath::Clamp(Cause, 0, 255));
	RememberDeath(C);
	// Free limbs: what it held falls on the spot, a young it held is put down; a young held is let go of.
	if (C.Action.IsBusy()) { DropLoad(C); }
	if (C.CarrierId != INDEX_NONE)
	{
		const int32 CarrierIndex = FindCreatureIndex(C.CarrierId);
		if (CarrierIndex != INDEX_NONE && Creatures[CarrierIndex].Action.Kind == EEvoActionKind::Young && Creatures[CarrierIndex].Action.Target == C.Id)
		{
			Creatures[CarrierIndex].Action = FEvoAction();
		}
		C.CarrierId = INDEX_NONE;
	}

	if (ensureMsgf(CreatureCount.IsValidIndex(C.Cell) && CreatureCount[C.Cell] > 0, TEXT("Animal %d dies in cell %d, where nobody is counted (step %lld)"), C.Id, C.Cell, StepCount))
	{
		AdjustLayer(C, -1);
		--CreatureCount[C.Cell];
		if (C.Diet != EEvoDiet::Herbivore && PredatorCount[C.Cell] > 0)
		{
			--PredatorCount[C.Cell];
		}
	}
	if (CarcassFood != INDEX_NONE)
	{
		// The remains feed scavengers, then decomposers return them to the soil (UpdateFoods).
		DepositCarcass(C, CarcassFraction);
	}
	else if (Fertility.IsValidIndex(C.Cell))
	{
		// Without carcasses, corpses feed the soil at once.
		Fertility[C.Cell] = FMath::Min(1.f, Fertility[C.Cell] + Config->CorpseFertility);
	}
	if (Species.IsValidIndex(C.SpeciesId) && Species[C.SpeciesId].DeathsByCause.IsValidIndex(Cause))
	{
		++Species[C.SpeciesId].DeathsByCause[Cause];
	}
	if (Species.IsValidIndex(C.SpeciesId) && Species[C.SpeciesId].SelectionTally.Deaths.IsValidIndex(Cause))
	{
		++Species[C.SpeciesId].SelectionTally.Deaths[Cause];
	}
	if (Species.IsValidIndex(C.SpeciesId))
	{
		Species[C.SpeciesId].LastDeathCell = C.Cell;
		// Victims of a power being applied (one event for all of them).
		if (EventCause.bActive)
		{
			if (!EventCause.Victims.IsValidIndex(C.SpeciesId))
			{
				EventCause.Victims.SetNumZeroed(C.SpeciesId + 1);
			}
			++EventCause.Victims[C.SpeciesId];
		}
	}

	FEvoDeathRecord& Record = PendingDeaths.AddDefaulted_GetRef();
	Record.CreatureId = C.Id;
	Record.SpeciesId = C.SpeciesId;
	Record.Archetype = C.Archetype;
	Record.Cell = C.Cell;
	Record.TargetCell = C.TargetCell;
	Record.FacingCell = C.FacingCell;
	Record.MoveProgress = C.MoveProgress;
	Record.GrowthRatio = FMath::Clamp(C.Age / FMath::Max(C.Phenotype.MaturityAge, 0.1f), 0.f, 1.f);
	Record.Genome = C.Genome;
	Record.Cause = C.DeathCause;
	Record.bGliding = C.State == EEvoCreatureState::Gliding;
	Record.Layer = C.Layer;
	Record.TargetLayer = C.TargetLayer;

	// The renderer may not be listening (background level): keep the queue bounded.
	if (PendingDeaths.Num() > 512)
	{
		PendingDeaths.RemoveAt(0, PendingDeaths.Num() - 512);
	}
}

void UEvoSimulation::RemoveDeadCreatures()
{
	// Closing the gaps moves every animal born after the first dead one: only when there is a gap.
	if (!bDeadToRemove) { return; }
	bDeadToRemove = false;
	TRACE_CPUPROFILER_EVENT_SCOPE(Evo_RemoveDead);
	Creatures.RemoveAll([](const FEvoCreature& C) { return !C.bAlive; });
}

// The parts of an animal's step, then the loop that chains them. Each has one caller, in this file: they are inlined there,
// because a call per part and per animal costs a few percent of the step.

FORCEINLINE void UEvoSimulation::AgeCreature(FEvoCreature& C, float Dt)
{
	if (Colonies.IsValidIndex(C.Ecology.Colony))
	{
		auto& Group = Colonies[C.Ecology.Colony];
		Group.Lived += Dt;
		Group.TemperatureSeconds += Dt * Temperature[C.Cell];
		Group.HumiditySeconds += Dt * Humidity[C.Cell];
	}
	const bool bJuvenile = C.Age < C.Phenotype.MaturityAge;
	C.Age += Dt;
	if (bJuvenile && C.Age >= C.Phenotype.MaturityAge) { C.Ecology.MaturityTemperature = Temperature[C.Cell]; }
	C.ReproCooldown -= Dt;
	C.HuntTimer -= Dt;
	C.FeedTimer -= Dt;
	C.MealFood = -1;
}

FORCEINLINE bool UEvoSimulation::KeepInHabitat(FEvoCreature& C)
{
	// A young held by its parent: let go of if the parent no longer holds it.
	if (C.CarrierId != INDEX_NONE)
	{
		const int32 CarrierIndex = FindCreatureIndex(C.CarrierId);
		const bool bHeld = CarrierIndex != INDEX_NONE && Creatures[CarrierIndex].bAlive && Creatures[CarrierIndex].Action.Kind == EEvoActionKind::Young
			&& Creatures[CarrierIndex].Action.Target == C.Id && Creatures[CarrierIndex].Cell == C.Cell;
		if (!bHeld) { C.CarrierId = INDEX_NONE; }
	}
	// Habitat lost to a power, depleted cover, or an offspring lacking the parental adaptation (a young held up a tree
	// stays in its parent's arms).
	if (C.CarrierId != INDEX_NONE || CanOccupy(C, C.Cell, C.Layer) || C.State == EEvoCreatureState::Gliding) { return true; }
	if (IsWalkable(C.Cell)) { SetCreatureLayer(C, EvoGroundLayer); }
	else if (CanOccupy(C, C.Cell, static_cast<uint8>(EEvoHabitatLayer::Water)))
	{
		SetCreatureLayer(C, static_cast<uint8>(EEvoHabitatLayer::Water));
	}
	else
	{
		int32 Escape = INDEX_NONE;
		for (int32 Neighbor : Grid->GetNeighbors(C.Cell))
		{
			if (IsWalkable(Neighbor)) { Escape = Neighbor; break; }
		}
		if (Escape == INDEX_NONE)
		{
			KillCreature(C, EEvoDeathCause::Catastrophe);
			return false;
		}
		RelocateCreature(C, Escape, EvoGroundLayer);
	}
	C.TargetCell = INDEX_NONE;
	C.MoveProgress = 0.f;
	return true;
}

FORCEINLINE bool UEvoSimulation::FeelEnvironment(FEvoCreature& C, FLivingStep& Step)
{
	const FEvoHabitat* Home = Habitat(C.Layer);
	if (Home) { ObserveAbility(C, Home->Requires); }
	if (IsNight(C.Cell)) { ObserveAbility(C, EEvoAdaptation::NightVision); }
	ObserveAbility(C, EEvoAdaptation::Shell);

	const float Drain = C.Ecology.Parasite > 0.f && C.Ecology.ParasiteHost == C.SpeciesId
		? Config->Health.ParasiteDrain * (1.f - C.Phenotype.Resistance) : 0.f;
	Species[C.SpeciesId].Ecology.Drained += Drain * Step.Dt * Step.BurnScale;
	Step.Basal = C.Phenotype.BaseBurn * (Home ? Home->BurnScale : 1.f) + Drain;
	// Upkeep of the regulation of the body's heat (set before the first decision of the step).
	Step.Burn = Step.Basal + Step.Here->EnvironmentBurn + C.ThermalUpkeep;

	if (C.Ecology.Fever > 0.f)
	{
		C.Health -= Config->Health.Severity * (1.f - C.Phenotype.Resistance) * Step.Dt;
		if (C.Health <= 0.f)
		{
			KillCreature(C, EEvoDeathCause::Disease);
			return false;
		}
	}
	if (Step.Here->Damage > 0.f || C.Ecology.Fever > 0.f)
	{
		C.Health -= Step.Here->Damage * Step.Dt;
	}
	else
	{
		C.Health = FMath::Min(1.f, C.Health + Step.Tuning.HealthRegenPerSecond * Step.Dt);
	}
	return true;
}

FORCEINLINE void UEvoSimulation::UseLimbs(FEvoCreature& C, FLivingStep& Step)
{
	// Free limbs: the limb reaching or closing, what it holds, and its weight (nothing for an empty hand).
	if (!C.Action.IsBusy()) { return; }
	UpdateAction(C, Step.Dt);
	Step.Load = GetLoadShare(C);
	if (Step.Load > 0.f)
	{
		const float Effort = Config->CarryBurn * Step.Load * C.Phenotype.BaseBurn;
		Step.MovementBurn += Effort;
		Step.Burn += Effort;
	}
}

FORCEINLINE void UEvoSimulation::AdvanceMove(FEvoCreature& C, FLivingStep& Step)
{
	const bool bGliding = C.State == EEvoCreatureState::Gliding;
	C.State = bGliding ? EEvoCreatureState::Gliding : EEvoCreatureState::Walking;
	// Soft ground costs more to walk on; a body slowed by the cold spends less.
	const float Footing = !bGliding && C.Layer == EvoGroundLayer && C.TargetLayer == EvoGroundLayer && C.TargetCell != C.Cell ? GetWalkBurn(C.Cell) : 1.f;
	const float MoveBurn = C.Phenotype.MoveBurn * (bGliding ? Config->GlideBurnScale : Footing * C.Activity);
	Step.MovementBurn += MoveBurn;
	Step.Burn += MoveBurn;
	C.MoveProgress += Step.Load > 0.f ? GetCreatureMoveRate(C) * (1.f - Config->CarrySlow * Step.Load) * Step.Dt : GetCreatureMoveRate(C) * Step.Dt;
	if (C.MoveProgress < 1.f) { return; }

	const int32 Departure = C.Cell;
	if (C.TargetCell == C.Cell)
	{
		// Up or down the trunk (the trees may have gone meanwhile).
		if (CanOccupy(C, C.Cell, C.TargetLayer)) { SetCreatureLayer(C, C.TargetLayer); }
	}
	else if (CanOccupy(C, C.TargetCell, C.TargetLayer))
	{
		// SetCreatureLayer resets TargetLayer: the landing layer goes by value. One path for every move, the young held
		// included.
		RelocateCreature(C, C.TargetCell, C.TargetLayer);
		// A walk on the ground is the first use of legs found again, or of an upright gait (observation only).
		if (C.Milestones && C.Layer == EvoGroundLayer) { ObserveMilestoneUse(C, EvoMilestones::RegainedLegs | EvoMilestones::Upright); }
	}
	C.TargetLayer = C.Layer;
	C.TargetCell = INDEX_NONE;
	C.MoveProgress = 0.f;
	C.ThinkTimer = 0.f;
	C.State = EEvoCreatureState::Idle;
	if (bGliding && C.Cell != Departure)
	{
		RecordGlide(C, Departure);
	}
}

FORCEINLINE int32 UEvoSimulation::ChooseMeal(FEvoCreature& C, FEvoMeal& OutMeal) const
{
	int32 Food = INDEX_NONE;
	auto Consider = [&](int32 Candidate, const FEvoMeal& Meal)
	{
		if (!Meal.bEaten || !(GetFoodStock(Candidate)[C.Cell] > Meal.Floor) || (Food != INDEX_NONE && !(Meal.Worth > OutMeal.Worth))) { return; }
		Food = Candidate;
		OutMeal = Meal;
	};
	// The foods of its layer, where the body alone decides whatever the cell, then those its limbs pull out of another one
	// (tubers from the ground): one access rule for all of them, the same the choice of destination uses.
	const FEvoMeal* Meals = GetMeals(C);
	for (const int32 Candidate : GetLayerFoods(C.Layer)) { Consider(Candidate, Meals[Candidate]); }
	for (const int32 Candidate : GetExtractFoods(C.Layer))
	{
		// An empty stock is never above the floor: no need to know what the body would make of it.
		if (GetFoodStock(Candidate)[C.Cell] <= 0.f) { continue; }
		Consider(Candidate, EvaluateMeal(C.Phenotype, C.Archetype, Candidate, C.Cell, C.Layer));
	}
	return Food;
}

FORCEINLINE void UEvoSimulation::EatInCell(FEvoCreature& C, FLivingStep& Step)
{
	// Each layer has its own foods (grass on the ground, fruit in the canopy, carcasses...) and its own competitors: the
	// creature eats the food its body digests best among those left in its cell. Food held in the hand is eaten first,
	// wherever it stands: no other meal this step.
	if (C.Action.Kind == EEvoActionKind::Food && EatFromHand(C, Step.Dt)) { return; }
	if (!(C.Energy < C.Phenotype.MaxEnergy * 0.98f)) { return; }
	FEvoMeal Meal;
	const int32 Food = ChooseMeal(C, Meal);
	Step.Food = Food;
	if (Food == INDEX_NONE) { return; }

	const float Dt = Step.Dt;
	const UEvoFoodResource* Resource = Foods[Food];
	float& CellFood = GetFoodLayer(Food)[C.Cell];
	float Dominance = 1.f;
	if (Resource->bPlantFood)
	{
		// Plant eaters of the layer share the food: big bodies push small ones away.
		const int32 Present = FMath::Max<int32>(1, GetLayerCount(C.Cell, C.Layer) - (C.Diet != EEvoDiet::Herbivore ? 0 : GetLayerPredators(C.Cell, C.Layer)));
		const float LayerMass = LayerMasses[C.Layer][C.Cell];
		const float MeanMass = LayerMass > 0.f ? LayerMass / Present : C.Phenotype.BodyMass;
		Dominance = Present > 1 ? FMath::Clamp(C.Phenotype.BodyMass / MeanMass, 0.35f, 1.6f) : 1.f;
		if (ZoneCompetition[C.Cell] != 1.f)
		{
			Dominance = FMath::Clamp(FMath::Lerp(1.f, Dominance, ZoneCompetition[C.Cell]), 0.35f, 1.6f);
		}
	}
	// Hands pick faster (or pull out slower) than the mouth alone; a body without them eats at its own rate.
	// A body slowed by the cold also eats slower.
	const float EatRate = (Meal.RateScale != 1.f ? C.Phenotype.EatRate * Meal.RateScale : C.Phenotype.EatRate) * C.Activity;
	const float Eaten = GetBite(CellFood, Meal.Floor, EatRate * Dominance * Dt);
	// Selection report: food eaten, and what body size won or lost compared with an even share.
	const float EvenShare = GetBite(CellFood, Meal.Floor, EatRate * Dt);
	if (Meal.Handling > 0.f)
	{
		// Grasping or pulling out costs effort while the meal lasts (counted with the activity of the body).
		const float Effort = Meal.Handling * C.Phenotype.BaseBurn;
		Step.MovementBurn += Effort;
		Step.Burn += Effort;
	}
	const double FoodValue = Step.Tuning.PlantEnergyValue * Meal.DietScale * (Resource->EnergyValue * Meal.Digestion);
	FEvoEcologyRecord& Record = Species[C.SpeciesId].Ecology;
	if (Resource->Source == EEvoFoodSource::Fruit)
	{
		C.Ecology.SeedOrigin = C.Cell;
		C.Ecology.SeedLife = 18.f;
	}
	if (Food == CarcassFood)
	{
		const float Share = HuntRemains[C.Cell] * Eaten / CellFood;
		HuntRemains[C.Cell] -= Share;
		Record.SharedRemains += Share * FoodValue;
	}
	if (Dominance < 1.f)
	{
		for (int32 K = CellListStart[C.Cell]; K < CellListStart[C.Cell + 1]; ++K)
		{
			const FEvoCreature& Rival = Creatures[CellListItems[K]];
			if (Rival.SpeciesId != C.SpeciesId && Rival.Cell == C.Cell && Rival.IsInHuntingReach(C.Layer)
				&& GetFoodValue(Rival.Phenotype, Rival.Archetype, Food) > 0.f)
			{
				Record.ContestedEnergy += (EvenShare - Eaten) * FoodValue;
				break;
			}
		}
	}
	CellFood -= Eaten;
	CarryLedger.StockEaten[Food] += Eaten;
	C.Energy += static_cast<float>(Eaten * FoodValue);
	// Picking with the hands is the first use of prehensile hands (observation only).
	if ((C.Milestones & EvoMilestones::PrehensileHands) && Meal.RateScale != 1.f) { ObserveMilestoneUse(C, EvoMilestones::PrehensileHands); }
	if (Species.IsValidIndex(C.SpeciesId))
	{
		FEvoSelectionTally& Tally = Species[C.SpeciesId].SelectionTally;
		Tally.FoodEnergy += Eaten * FoodValue;
		Tally.FruitEnergy += Resource->Source == EEvoFoodSource::Fruit ? Eaten * FoodValue : 0.0;
		Tally.FoodSources[Food] += Eaten * FoodValue;
		Tally.LastMealCell[Food] = C.Cell;
		Tally.Diet(Biome[C.Cell], Food) += static_cast<float>(Eaten * FoodValue);
		Tally.CompetitionEnergy += (Eaten - EvenShare) * FoodValue;
	}
	C.State = EEvoCreatureState::Eating;
	C.MealFood = static_cast<int8>(Food);
	if (Colonies.IsValidIndex(C.Ecology.Colony)) { Colonies[C.Ecology.Colony].Meals.FindOrAdd(Resource->Id) += Eaten * FoodValue; }
	HabitatMeasures.LayerMealSeconds[C.Layer] += Dt;
	HabitatMeasures.LayerMealEnergy[C.Layer] += Eaten * FoodValue;
	HabitatMeasures.BiomeEnergy[Biome[C.Cell]] += Eaten * FoodValue;
}

FORCEINLINE float UEvoSimulation::GetHungerLevel(const FEvoCreature& C, const UEvoSpeciesArchetype& Archetype)
{
	return C.Phenotype.MaxEnergy * FMath::Min(1.f, Archetype.HungerThreshold + 0.25f * (C.Phenotype.Aggression - 0.5f));
}

FORCEINLINE void UEvoSimulation::HuntIfHungry(const FLivingStep& Step)
{
	FEvoCreature& C = Creatures[Step.Index];
	if (C.Diet == EEvoDiet::Herbivore || !Step.Archetype) { return; }
	// A meal keeps the hunter busy for a while.
	if (C.FeedTimer > 0.f)
	{
		C.State = EEvoCreatureState::Eating;
		C.MealFood = -2;
	}
	else if (C.HuntTimer <= 0.f && C.Energy < GetHungerLevel(C, *Step.Archetype))
	{
		TryHunt(Step.Index);
	}
}

FORCEINLINE void UEvoSimulation::BreedIfReady(const FLivingStep& Step)
{
	const FEvoCreature& C = Creatures[Step.Index];
	// Winter asks for more reserve before breeding (1 without seasons and in summer).
	const float Winter = 1.f + Config->Fields.Calendar.WinterBreeding * FMath::Max(0.f, -GetSeason(C.Cell));
	if (C.Age >= C.Phenotype.MaturityAge && C.ReproCooldown <= 0.f && C.Energy >= C.Phenotype.MaxEnergy * FMath::Min(0.99f, Step.Tuning.ReproEnergyThreshold * Winter) * GetBlessingFactor(C) * CapacityFactor && C.FeedTimer <= 0.f)
	{
		TryReproduce(Step.Index);
	}
}

FORCEINLINE void UEvoSimulation::ThinkIfDue(const FLivingStep& Step)
{
	FEvoCreature& C = Creatures[Step.Index];
	C.ThinkTimer -= Step.Dt;
	// A young held by its parent makes no move of its own.
	if (C.ThinkTimer > 0.f || C.FeedTimer > 0.f || C.CarrierId != INDEX_NONE) { return; }
	C.ThinkTimer = Step.Tuning.ThinkInterval * Rng.FRandRange(0.6f, 1.4f);
	const bool bUnharmed = Step.Here->Damage <= 0.f;
	const bool bThreatened = C.Diet == EEvoDiet::Herbivore && GetLayerPredators(C.Cell, C.Layer) > 0;
	const bool bSatisfied = C.State == EEvoCreatureState::Eating && C.Energy < C.Phenotype.MaxEnergy * 0.9f && bUnharmed && !bThreatened;
	// Fed hunters rest instead of roaming (big predators spend most of their time idle).
	const bool bResting = C.Diet == EEvoDiet::Carnivore && Step.Archetype && bUnharmed && C.Energy >= GetHungerLevel(C, *Step.Archetype) && Rng.FRand() < 0.85f;
	if (bSatisfied || bResting) { return; }
	ChooseDestination(C);
	// Leaving with free limbs: one of its young, or a handful of what it was eating (nothing for other bodies).
	if (C.Phenotype.Body.CarryGrasp > 0.f) { ConsiderTaking(C, Step.Food); }
}

FORCEINLINE void UEvoSimulation::SettleStep(const FLivingStep& Step)
{
	FEvoCreature& C = Creatures[Step.Index];
	if (!C.bAlive) { return; }
	const float Dt = Step.Dt;
	const float BurnScale = Step.BurnScale;
	C.Energy = FMath::Min(C.Energy - Step.Burn * BurnScale * Dt, C.Phenotype.MaxEnergy);
	HabitatMeasures.LayerSeconds[C.Layer] += Dt;
	HabitatMeasures.LayerBurn[C.Layer] += Step.Burn * BurnScale * Dt;
	HabitatMeasures.BiomeSeconds[Biome[C.Cell]] += Dt;

	// Selection report: time lived and where the energy and the health went (same terms as just applied).
	if (Species.IsValidIndex(C.SpeciesId))
	{
		FEvoSelectionTally& Tally = Species[C.SpeciesId].SelectionTally;
		const double Scaled = static_cast<double>(BurnScale) * Dt;
		Tally.CreatureSeconds += Dt;
		Tally.LifespanSeconds += static_cast<double>(C.Phenotype.Lifespan) * Dt;
		Tally.BasalBurn += Step.Basal * Scaled;
		Tally.MoveBurn += Step.MovementBurn * Scaled;
		Tally.ThermalBurn += C.ThermalUpkeep * Scaled;
		if (TemperatureFactor != INDEX_NONE) { Tally.FactorBurn[TemperatureFactor] += C.ThermalUpkeep * Scaled; }
		const int32 NumFactors = FMath::Min(Factors.Num(), EvoMaxFactors);
		for (int32 F = 0; F < NumFactors; ++F)
		{
			Tally.FactorBurn[F] += Step.Here->FactorBurn[F] * Scaled;
			Tally.FactorDamage[F] += Step.Here->Damage > 0.f ? Step.Here->FactorDamage[F] * Dt : 0.0;
		}
	}

	if (C.Energy <= 0.f)
	{
		KillCreature(C, EEvoDeathCause::Starvation);
	}
	else if (C.Age >= C.Phenotype.Lifespan)
	{
		KillCreature(C, EEvoDeathCause::OldAge);
	}
	else if (C.Health <= 0.f)
	{
		KillCreature(C, Step.Here->WorstCause != INDEX_NONE ? Step.Here->WorstCause : EvoDeath::Fixed(EEvoDeathCause::Predation));
	}
}

void UEvoSimulation::UpdateCreatures(float Dt)
{
	const float BurnScale = EvoCVars::MetabolismScale.GetValueOnGameThread();
	const int32 NumAtStart = Creatures.Num();
	const bool bPrepared = PreparedStep == StepCount && Prepared.Num() >= NumAtStart;
	MealRules = ComputeMealRules();

	RebuildCellLists();
	if (bLandsDirty) { RefreshLands(); }
	// The sun of the step is set by UpdateFieldsBeforeDecisions (UpdateSun), the same function at the start and at loading.
	const int32 Second = FMath::Max(1, Config->StepsPerSecond);
	if (StepCount % Second == 0)
	{
		TRACE_CPUPROFILER_EVENT_SCOPE(Evo_Ecology);
		UpdateEcology(Dt * Second);
		if (StepCount % (Second * FMath::Max(1, Config->MigrationSeconds)) == 0) { DetectMigrations(); }
	}

	// Newborns are appended during the loop: reserve so references stay valid within an iteration.
	Creatures.Reserve(NumAtStart * 3 + 16);

	// What the loop reads of the next animals is asked for while this one lives its step.
	auto LoadAhead = [this, NumAtStart](int32 Index)
	{
		if (Index >= NumAtStart) { return; }
		for (int32 Offset = 0; Offset < static_cast<int32>(sizeof(FEvoCreature)); Offset += PLATFORM_CACHE_LINE_SIZE) { FPlatformMisc::Prefetch(&Creatures[Index], Offset); }
	};
	for (int32 Index = 0; Index < NumAtStart; ++Index)
	{
		LoadAhead(Index + 2);
		FEvoCreature& C = Creatures[Index];
		if (!C.bAlive) { continue; }
		FLivingStep Step{ Index, Dt, GetTuning(C.Archetype), GetArchetype(C.Archetype), BurnScale };
		// Worked out ahead for the cell it stood in (PrepareCreatures).
		if (bPrepared) { Step.Here = &Prepared[Index].Here; }

		AgeCreature(C, Dt);
		if (!KeepInHabitat(C)) { continue; }
		if (!Step.Here || Prepared[Index].Cell != C.Cell)
		{
			EvaluateEnvironment(C.Phenotype, C.Cell, Step.Moved);
			Step.Here = &Step.Moved;
		}
		if (!FeelEnvironment(C, Step)) { continue; }
		UseLimbs(C, Step);
		if (C.TargetCell != INDEX_NONE && C.Action.IsReaching())
		{
			// The move waits for the hand to close.
			C.State = EEvoCreatureState::Idle;
		}
		else if (C.TargetCell != INDEX_NONE)
		{
			AdvanceMove(C, Step);
		}
		else
		{
			C.State = EEvoCreatureState::Idle;
			EatInCell(C, Step);
			HuntIfHungry(Step);
			BreedIfReady(Step);
			ThinkIfDue(Step);
		}
		SettleStep(Step);
	}
}
