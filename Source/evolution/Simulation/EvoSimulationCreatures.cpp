// Evolution — creature life: metabolism, thermal stress, grazing, movement, reproduction, death.

#include "Simulation/EvoSimulationSubsystem.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoSimulationCVars.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Planet/EvoHexGrid.h"

float UEvoSimulationSubsystem::ComputeThermalStress(const FEvoCreatureStats& Stats, float CellTemperature) const
{
	if (CellTemperature < Stats.ColdLimit)
	{
		return Stats.ColdLimit - CellTemperature;
	}
	if (CellTemperature > Stats.HeatLimit)
	{
		return CellTemperature - Stats.HeatLimit;
	}
	return 0.f;
}

float UEvoSimulationSubsystem::ComputeComfortOffset(const FEvoCreatureStats& Stats, float CellTemperature) const
{
	const float Center = 0.5f * (Stats.ColdLimit + Stats.HeatLimit);
	const float HalfWidth = FMath::Max(4.f, 0.5f * (Stats.HeatLimit - Stats.ColdLimit));
	const float Offset = FMath::Clamp((CellTemperature - Center) / HalfWidth, -1.5f, 1.5f);
	return Offset * Offset;
}

void UEvoSimulationSubsystem::RebuildOccupancy()
{
	for (uint16& Count : CreatureCount)
	{
		Count = 0;
	}
	for (const FEvoCreature& C : Creatures)
	{
		if (C.bAlive && CreatureCount.IsValidIndex(C.Cell))
		{
			++CreatureCount[C.Cell];
		}
	}
}

int32 UEvoSimulationSubsystem::AddCreature(int32 SpeciesId, const FEvoGenome& Genome, int32 Cell, int32 Generation, float EnergyFraction)
{
	const FEvoCreatureTuning& Tuning = Config->Creature;

	FEvoCreature& C = Creatures.AddDefaulted_GetRef();
	C.Id = NextCreatureId++;
	C.SpeciesId = SpeciesId;
	C.Generation = Generation;
	C.Genome = Genome;
	C.Stats = GenomeConfig->ComputeStats(Genome, Tuning);
	C.LifespanScale = 1.f + Rng.FRandRange(-Tuning.LifespanJitter, Tuning.LifespanJitter);
	C.Stats.Lifespan *= C.LifespanScale;
	C.Cell = Cell;
	C.FacingCell = Grid->GetNeighbors(Cell)[Rng.RandRange(0, Grid->GetNeighbors(Cell).Num() - 1)];
	C.Energy = C.Stats.MaxEnergy * EnergyFraction;
	C.ThinkTimer = Rng.FRandRange(0.f, Tuning.ThinkInterval);
	C.ReproCooldown = C.Stats.ReproCooldown;

	if (CreatureCount.IsValidIndex(Cell))
	{
		++CreatureCount[Cell];
	}
	if (Species.IsValidIndex(SpeciesId))
	{
		FEvoSpecies& S = Species[SpeciesId];
		++S.TotalBirths;
		S.MaxGeneration = FMath::Max(S.MaxGeneration, Generation);
		if (S.bExtinct)
		{
			S.bExtinct = false;
		}
	}
	return Creatures.Num() - 1;
}

void UEvoSimulationSubsystem::KillCreature(FEvoCreature& C, EEvoDeathCause Cause)
{
	if (!C.bAlive)
	{
		return;
	}
	C.bAlive = false;
	C.DeathCause = Cause;

	if (CreatureCount.IsValidIndex(C.Cell) && CreatureCount[C.Cell] > 0)
	{
		--CreatureCount[C.Cell];
	}
	if (Fertility.IsValidIndex(C.Cell))
	{
		// Corpses feed the soil: the matter loop is closed.
		Fertility[C.Cell] = FMath::Min(1.f, Fertility[C.Cell] + Config->CorpseFertility);
	}
	if (Species.IsValidIndex(C.SpeciesId) && Species[C.SpeciesId].DeathsByCause.IsValidIndex(static_cast<int32>(Cause)))
	{
		++Species[C.SpeciesId].DeathsByCause[static_cast<int32>(Cause)];
	}

	FEvoDeathRecord& Record = PendingDeaths.AddDefaulted_GetRef();
	Record.CreatureId = C.Id;
	Record.SpeciesId = C.SpeciesId;
	Record.Cell = C.Cell;
	Record.TargetCell = C.TargetCell;
	Record.FacingCell = C.FacingCell;
	Record.MoveProgress = C.MoveProgress;
	Record.GrowthRatio = FMath::Clamp(C.Age / FMath::Max(C.Stats.MaturityAge, 0.1f), 0.f, 1.f);
	Record.Genome = C.Genome;
	Record.Cause = Cause;

	// The renderer may not be listening (background level): keep the queue bounded.
	if (PendingDeaths.Num() > 512)
	{
		PendingDeaths.RemoveAt(0, PendingDeaths.Num() - 512);
	}
}

void UEvoSimulationSubsystem::RemoveDeadCreatures()
{
	Creatures.RemoveAll([](const FEvoCreature& C) { return !C.bAlive; });
}

void UEvoSimulationSubsystem::UpdateCreatures(float Dt)
{
	const FEvoCreatureTuning& T = Config->Creature;
	const float BurnScale = EvoCVars::MetabolismScale.GetValueOnGameThread();
	const int32 NumAtStart = Creatures.Num();

	// Body mass present in each cell: big bodies push small ones away from the food.
	for (float& Mass : CellMass)
	{
		Mass = 0.f;
	}
	for (const FEvoCreature& C : Creatures)
	{
		if (C.bAlive && CellMass.IsValidIndex(C.Cell))
		{
			CellMass[C.Cell] += C.Stats.BodyMass;
		}
	}

	// Newborns are appended during the loop: reserve so references stay valid within an iteration.
	Creatures.Reserve(NumAtStart * 2 + 16);

	for (int32 Index = 0; Index < NumAtStart; ++Index)
	{
		FEvoCreature& C = Creatures[Index];
		if (!C.bAlive)
		{
			continue;
		}

		C.Age += Dt;
		C.ReproCooldown -= Dt;

		// The ground vanished under its feet (flooded): flee to dry land or drown.
		if (!IsWalkable(C.Cell))
		{
			int32 Escape = INDEX_NONE;
			for (const int32 Neighbor : Grid->GetNeighbors(C.Cell))
			{
				if (IsWalkable(Neighbor)) { Escape = Neighbor; break; }
			}
			if (Escape == INDEX_NONE)
			{
				KillCreature(C, EEvoDeathCause::Catastrophe);
				continue;
			}
			--CreatureCount[C.Cell];
			C.Cell = Escape;
			++CreatureCount[C.Cell];
			C.TargetCell = INDEX_NONE;
			C.MoveProgress = 0.f;
		}

		const float CellTemperature = Temperature[C.Cell];
		const float Stress = ComputeThermalStress(C.Stats, CellTemperature);
		float Burn = C.Stats.BaseBurn * (1.f + T.ComfortCurvature * ComputeComfortOffset(C.Stats, CellTemperature)) + Stress * T.ThermalBurnPerDegree;

		if (Stress > 0.f)
		{
			C.Health -= Stress * T.ThermalDamagePerDegree * Dt;
		}
		else
		{
			C.Health = FMath::Min(1.f, C.Health + T.HealthRegenPerSecond * Dt);
		}

		if (C.TargetCell != INDEX_NONE)
		{
			C.State = EEvoCreatureState::Walking;
			Burn += C.Stats.MoveBurn;
			C.MoveProgress += C.Stats.Speed * Dt;
			if (C.MoveProgress >= 1.f)
			{
				if (IsWalkable(C.TargetCell))
				{
					--CreatureCount[C.Cell];
					C.Cell = C.TargetCell;
					++CreatureCount[C.Cell];
				}
				C.TargetCell = INDEX_NONE;
				C.MoveProgress = 0.f;
				C.ThinkTimer = 0.f;
				C.State = EEvoCreatureState::Idle;
			}
		}
		else
		{
			float& CellBiomass = Biomass[C.Cell];
			const bool bHungry = C.Energy < C.Stats.MaxEnergy * 0.98f;
			if (bHungry && CellBiomass > T.MinGrazeBiomass)
			{
				const int32 Present = FMath::Max<int32>(1, CreatureCount[C.Cell]);
				const float MeanMass = CellMass[C.Cell] > 0.f ? CellMass[C.Cell] / Present : C.Stats.BodyMass;
				const float Dominance = Present > 1 ? FMath::Clamp(C.Stats.BodyMass / MeanMass, 0.35f, 1.6f) : 1.f;
				const float Eaten = FMath::Min(CellBiomass - T.MinGrazeBiomass * 0.5f, C.Stats.EatRate * Dominance * Dt);
				CellBiomass -= Eaten;
				C.Energy += Eaten * T.PlantEnergyValue;
				C.State = EEvoCreatureState::Eating;
			}
			else
			{
				C.State = EEvoCreatureState::Idle;
			}

			if (C.Age >= C.Stats.MaturityAge && C.ReproCooldown <= 0.f && C.Energy >= C.Stats.MaxEnergy * T.ReproEnergyThreshold)
			{
				TryReproduce(Index);
			}

			FEvoCreature& Self = Creatures[Index];
			Self.ThinkTimer -= Dt;
			if (Self.ThinkTimer <= 0.f)
			{
				Self.ThinkTimer = T.ThinkInterval * Rng.FRandRange(0.6f, 1.4f);
				const bool bSatisfied = Self.State == EEvoCreatureState::Eating && Self.Energy < Self.Stats.MaxEnergy * 0.9f && Stress <= 0.f;
				if (!bSatisfied)
				{
					ChooseDestination(Self);
				}
			}
		}

		FEvoCreature& Self = Creatures[Index];
		Self.Energy = FMath::Min(Self.Energy - Burn * BurnScale * Dt, Self.Stats.MaxEnergy);

		if (Self.Energy <= 0.f)
		{
			KillCreature(Self, EEvoDeathCause::Starvation);
		}
		else if (Self.Age >= Self.Stats.Lifespan)
		{
			KillCreature(Self, EEvoDeathCause::OldAge);
		}
		else if (Self.Health <= 0.f)
		{
			KillCreature(Self, CellTemperature < Self.Stats.ColdLimit ? EEvoDeathCause::Cold : EEvoDeathCause::Heat);
		}
	}
}

void UEvoSimulationSubsystem::ChooseDestination(FEvoCreature& C)
{
	const FEvoCreatureTuning& T = Config->Creature;

	// Occasional exploration keeps populations spreading.
	if (Rng.FRand() < T.WanderChance)
	{
		const TConstArrayView<int32> Neighbors = Grid->GetNeighbors(C.Cell);
		const int32 Candidate = Neighbors[Rng.RandRange(0, Neighbors.Num() - 1)];
		if (IsWalkable(Candidate) && CreatureCount[Candidate] < T.MaxCreaturesPerCell)
		{
			C.TargetCell = Candidate;
			C.FacingCell = Candidate;
			C.MoveProgress = 0.f;
		}
		return;
	}

	// Look around (vision gene) and score each visible cell: food, crowding, comfort, distance.
	Grid->GatherRings(C.Cell, C.Stats.VisionRings, ScratchCells, ScratchRings, ScratchFirstSteps);

	float BestScore = -MAX_flt;
	int32 BestIndex = 0;
	for (int32 K = 0; K < ScratchCells.Num(); ++K)
	{
		const int32 Cell = ScratchCells[K];
		if (!IsWalkable(Cell))
		{
			continue;
		}
		const int32 Others = CreatureCount[Cell] - (Cell == C.Cell ? 1 : 0);
		const float Score = Biomass[Cell]
			- T.CrowdPenalty * Others
			- T.ThermalPenalty * (ComputeThermalStress(C.Stats, Temperature[Cell]) + 3.f * ComputeComfortOffset(C.Stats, Temperature[Cell]))
			- T.DistancePenalty * ScratchRings[K]
			+ Rng.FRand() * 2.f;
		if (Score > BestScore)
		{
			BestScore = Score;
			BestIndex = K;
		}
	}

	const int32 BestCell = ScratchCells[BestIndex];
	if (BestCell == C.Cell)
	{
		return;
	}
	const int32 Step = ScratchFirstSteps[BestIndex];
	if (IsWalkable(Step))
	{
		C.TargetCell = Step;
		C.FacingCell = Step;
		C.MoveProgress = 0.f;
	}
}

void UEvoSimulationSubsystem::TryReproduce(int32 ParentIndex)
{
	const FEvoCreatureTuning& T = Config->Creature;
	if (Creatures.Num() >= Config->MaxCreatures)
	{
		return;
	}

	FEvoCreature& Parent = Creatures[ParentIndex];

	// Carrying capacity: a crowded cell pushes the birth to a quieter neighbour, or prevents it.
	int32 BirthCell = Parent.Cell;
	if (CreatureCount[BirthCell] >= T.MaxCreaturesPerCell)
	{
		BirthCell = INDEX_NONE;
		for (const int32 Neighbor : Grid->GetNeighbors(Parent.Cell))
		{
			if (IsWalkable(Neighbor) && CreatureCount[Neighbor] < T.MaxCreaturesPerCell)
			{
				BirthCell = Neighbor;
				break;
			}
		}
		if (BirthCell == INDEX_NONE)
		{
			Parent.ReproCooldown = Parent.Stats.ReproCooldown * 0.5f;
			return;
		}
	}

	// Asexual reproduction: copy with mutations.
	const FEvoGenome ChildGenome = GenomeConfig->Mutate(Parent.Genome, Rng, EvoCVars::MutationScale.GetValueOnGameThread());
	const FEvoCreatureStats ChildStats = GenomeConfig->ComputeStats(ChildGenome, T);
	// Birth cost grows slower than body mass: small species do not get offspring for free.
	const float ChildEnergy = FMath::Min(ChildStats.MaxEnergy, T.EnergyPerMass * FMath::Sqrt(ChildStats.BodyMass) * T.BirthEnergyFraction);
	const float ParentCost = ChildEnergy / FMath::Max(T.ReproEfficiency, 0.1f);
	if (Parent.Energy - ParentCost < Parent.Stats.MaxEnergy * 0.15f)
	{
		return;
	}

	Parent.Energy -= ParentCost;
	Parent.ReproCooldown = Parent.Stats.ReproCooldown;
	const int32 SpeciesId = Parent.SpeciesId;
	const int32 Generation = Parent.Generation + 1;

	// Parent reference is invalid after this call (array growth).
	AddCreature(SpeciesId, ChildGenome, BirthCell, Generation, ChildEnergy / FMath::Max(ChildStats.MaxEnergy, 1.f));
}
