// Evolution — hands laid directly on a simulation, for experiments and tests.

#include "Simulation/EvoSimulationLab.h"

#if !UE_BUILD_SHIPPING
#include "Genetics/EvoGenomeConfig.h"
#include "Simulation/EvoHexGrid.h"
#include "Simulation/EvoSimulationConfig.h"

FEvoCreature* FEvoSimulationLab::Find(int32 CreatureId)
{
	const int32 Index = S.FindCreatureIndex(CreatureId);
	return Index != INDEX_NONE && S.Creatures[Index].bAlive ? &S.Creatures[Index] : nullptr;
}

bool FEvoSimulationLab::SetGenome(int32 CreatureId, const FEvoGenome& Genome)
{
	FEvoCreature* C = Find(CreatureId);
	if (!C) { return false; }
	C->Genome = Genome;
	S.GenomeConfig->Sanitize(C->Genome);
	C->Phenotype = S.ComputePhenotype(C->Genome, C->Archetype);
	C->Phenotype.Lifespan *= C->LifespanScale;
	C->Energy = 0.9f * C->Phenotype.MaxEnergy;
	C->Health = 1.f;
	C->Age = C->Phenotype.MaturityAge;
	C->ReproCooldown = C->Phenotype.ReproCooldown;
	C->Abilities = S.AbilitiesOf(*C);
	FEvoMilestoneMeasure Measures[EvoMilestones::Count];
	C->Milestones = S.EvaluateMilestones(C->Genome, C->Phenotype, Measures);
	// A body without free limbs lets go of what it held.
	if (C->Action.IsBusy() && C->Phenotype.Body.CarryGrasp < S.Config->MinCarryGrasp) { S.DropLoad(*C); }
	return true;
}

bool FEvoSimulationLab::SetEnergy(int32 CreatureId, float Fraction)
{
	FEvoCreature* C = Find(CreatureId);
	if (C) { C->Energy = FMath::Clamp(Fraction, 0.f, 1.f) * C->Phenotype.MaxEnergy; }
	return C != nullptr;
}

bool FEvoSimulationLab::Hurt(int32 CreatureId, float Share)
{
	FEvoCreature* C = Find(CreatureId);
	if (C)
	{
		C->Health = FMath::Max(0.01f, C->Health - FMath::Clamp(Share, 0.f, 1.f));
	}
	return C != nullptr;
}

bool FEvoSimulationLab::Place(int32 CreatureId, int32 Cell, uint8 Layer)
{
	FEvoCreature* C = Find(CreatureId);
	if (!C || !S.Grid->IsValidCell(Cell) || Layer >= EvoLayerCount) { return false; }
	C->TargetCell = INDEX_NONE;
	C->MoveProgress = 0.f;
	C->State = EEvoCreatureState::Idle;
	S.RelocateCreature(*C, Cell, Layer);
	return true;
}

bool FEvoSimulationLab::StartMove(int32 CreatureId, int32 Cell, uint8 Layer)
{
	FEvoCreature* C = Find(CreatureId);
	if (!C || !S.Grid->IsValidCell(Cell) || Layer >= EvoLayerCount) { return false; }
	// A move under way is dropped where it stands (its layer and cell unchanged).
	C->TargetCell = INDEX_NONE;
	C->TargetLayer = C->Layer;
	C->MoveProgress = 0.f;
	C->State = EEvoCreatureState::Idle;
	S.StartMove(*C, Cell, Layer);
	return true;
}

bool FEvoSimulationLab::MakeYoung(int32 CreatureId, int32 ParentId, float AgeShare)
{
	FEvoCreature* C = Find(CreatureId);
	if (!C) { return false; }
	C->ParentId = ParentId;
	C->Age = FMath::Max(0.f, AgeShare) * C->Phenotype.MaturityAge;
	return true;
}

bool FEvoSimulationLab::MakeChild(int32 CreatureId, int32 MotherId, int32 FatherId)
{
	FEvoCreature* Mother = Find(MotherId);
	FEvoCreature* Father = Find(FatherId);
	if (!Mother || !Father || !SetGenome(CreatureId, S.GenomeConfig->Recombine(Mother->Genome, Father->Genome, S.Rng)))
	{
		return false;
	}
	FEvoCreature& Child = *Find(CreatureId);
	Child.ParentId = MotherId;
	Child.OtherParentId = FatherId;
	if (const int32 Record = S.Life.Find(CreatureId); Record != INDEX_NONE)
	{
		S.Life.Mothers[Record] = MotherId;
		S.Life.Fathers[Record] = FatherId;
	}
	++Mother->Offspring;
	++Father->Offspring;
	return true;
}

bool FEvoSimulationLab::Rest(int32 CreatureId, float Seconds)
{
	FEvoCreature* C = Find(CreatureId);
	if (C)
	{
		// Half a step more: it wakes after them, never during the last one.
		C->ThinkTimer = Seconds + 0.5f * S.GetStepDuration();
	}
	return C != nullptr;
}

bool FEvoSimulationLab::ReadyToBreed(int32 CreatureId)
{
	FEvoCreature* C = Find(CreatureId);
	if (!C) { return false; }
	C->Age = FMath::Max(C->Age, C->Phenotype.MaturityAge);
	C->TargetCell = INDEX_NONE;
	C->TargetLayer = C->Layer;
	C->MoveProgress = 0.f;
	C->State = EEvoCreatureState::Idle;
	C->ReproCooldown = 0.f;
	C->FeedTimer = 0.f;
	C->Energy = C->Phenotype.MaxEnergy;
	return true;
}

bool FEvoSimulationLab::TakeFood(int32 CreatureId, int32 FoodIndex)
{
	FEvoCreature* C = Find(CreatureId);
	return C && S.StartTakeFood(*C, FoodIndex);
}

bool FEvoSimulationLab::TakeYoung(int32 CarrierId, int32 YoungId)
{
	FEvoCreature* C = Find(CarrierId);
	return C && S.StartTakeYoung(*C, S.FindCreatureIndex(YoungId));
}

bool FEvoSimulationLab::Flee(int32 CreatureId)
{
	FEvoCreature* C = Find(CreatureId);
	if (C) { S.Flee(*C, C->Cell); }
	return C != nullptr;
}

bool FEvoSimulationLab::Kill(int32 CreatureId, EEvoDeathCause Cause)
{
	FEvoCreature* C = Find(CreatureId);
	if (C) { S.KillCreature(*C, Cause); }
	return C != nullptr;
}

void FEvoSimulationLab::StepCreatures(int32 Steps)
{
	const float Dt = S.GetStepDuration();
	for (int32 Step = 0; Step < Steps; ++Step)
	{
		S.SimTime += Dt;
		++S.StepCount;
		S.LiveScales = FEvoLiveScales::Read();
		S.UpdateFieldsBeforeDecisions(Dt);
		S.UpdateCreatures(Dt);
		S.RemoveDeadCreatures();
	}
}

void FEvoSimulationLab::ShiftGene(int32 SpeciesId, int32 Gene, float Delta)
{
	if (!S.GenomeConfig || !S.GenomeConfig->Genes.IsValidIndex(Gene)) { return; }
	const FEvoGeneDefinition& Def = S.GenomeConfig->Genes[Gene];
	for (FEvoCreature& C : S.Creatures)
	{
		if (!C.bAlive || C.SpeciesId != SpeciesId) { continue; }
		C.Genome.Genes[Gene] = FMath::Clamp(C.Genome.Genes[Gene] + Delta, Def.MinValue, Def.MaxValue);
		if (C.Genome.Latent[Gene] >= 0.f) { C.Genome.Latent[Gene] = FMath::Clamp(C.Genome.Latent[Gene] + Delta, Def.MinValue, Def.MaxValue); }
		C.Phenotype = S.ComputePhenotype(C.Genome, C.Archetype);
		C.Phenotype.Lifespan *= C.LifespanScale;
		C.Abilities = S.AbilitiesOf(C);
	}
}

void FEvoSimulationLab::MakeNatives()
{
	for (FEvoCreature& C : S.Creatures) { C.ParentId = C.ParentId == INDEX_NONE ? 0 : C.ParentId; }
}

void FEvoSimulationLab::Reseed(int32 Salt)
{
	S.Rng.Initialize(S.Seed * 7919 + Salt * 104729 + 17);
}

#endif
