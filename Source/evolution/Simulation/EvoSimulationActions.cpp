// Evolution — free limbs (phase 7D-2): taking food away and eating it from the hand, carrying a young, dropping a load, and
// the milestones of body forms (legs regained, upright posture, prehensile hands). Nothing here touches a body without free
// limbs: its carry grasp is 0, so it never takes anything, and no random draw is made for anyone.

#include "Simulation/EvoSimulationSubsystem.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Ecology/EvoFoodResource.h"
#include "Genetics/EvoBodyGraph.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Creatures/EvoSpeciesArchetype.h"
#include "Planet/EvoHexGrid.h"
#include "Algo/BinarySearch.h"

namespace EvoActionsPrivate
{
	static constexpr uint8 GroundLayer = static_cast<uint8>(EEvoHabitatLayer::Ground);
	static constexpr uint8 CanopyLayer = static_cast<uint8>(EEvoHabitatLayer::Canopy);

	static float Growth(const FEvoCreature& C)
	{
		return FMath::Clamp(C.Age / FMath::Max(C.Phenotype.MaturityAge, 0.1f), 0.35f, 1.f);
	}
}
using namespace EvoActionsPrivate;

// ------------------------------------------------------------------------------------------------ Queries

int32 UEvoSimulationSubsystem::FindCreatureIndex(int32 CreatureId) const
{
	if (CreatureId == INDEX_NONE) { return INDEX_NONE; }
	// Ids only grow and removals keep the order: the array is sorted by Id.
	const int32 Index = Algo::LowerBoundBy(Creatures, CreatureId, [](const FEvoCreature& C) { return C.Id; });
	return Creatures.IsValidIndex(Index) && Creatures[Index].Id == CreatureId ? Index : INDEX_NONE;
}

double UEvoSimulationSubsystem::GetHeldFood() const
{
	double Held = 0.0;
	for (const FEvoCreature& C : Creatures)
	{
		if (C.bAlive && C.Action.Kind == EEvoActionKind::Food && C.Action.IsHolding()) { Held += C.Action.Amount; }
	}
	return Held;
}

float UEvoSimulationSubsystem::GetCarryCapacity(const FEvoCreature& C) const
{
	const float Grasp = C.Phenotype.Body.CarryGrasp;
	if (!Config || Grasp < Config->MinCarryGrasp) { return 0.f; }
	return Config->CarrySeconds * C.Phenotype.EatRate * FMath::Min(1.f, Grasp / FMath::Max(Config->CarryGraspFull, 0.01f));
}

float UEvoSimulationSubsystem::GetLoadShare(const FEvoCreature& C) const
{
	if (!C.Action.IsHolding()) { return 0.f; }
	if (C.Action.Kind == EEvoActionKind::Young) { return FMath::Clamp(C.Action.Amount, 0.f, 1.f); }
	const float Capacity = GetCarryCapacity(C);
	return Capacity > 0.f ? FMath::Clamp(C.Action.Amount / Capacity, 0.f, 1.f) : 1.f;
}

float UEvoSimulationSubsystem::GetFoodRoom(int32 FoodIndex, int32 Cell) const
{
	if (!Foods.IsValidIndex(FoodIndex) || !Altitude.IsValidIndex(Cell)) { return 0.f; }
	const UEvoFoodResource* Food = Foods[FoodIndex];
	const float Stock = GetFoodStock(FoodIndex)[Cell];
	float Capacity = 0.f;
	switch (Food->Source)
	{
	case EEvoFoodSource::Grass: Capacity = BiomassCapacity[Cell]; break;
	case EEvoFoodSource::Fruit: Capacity = TreeCover[Cell] * Config->FruitCapacity; break;
	case EEvoFoodSource::Carcass: Capacity = Food->MaxAmount; break;
	default: Capacity = ComputeFoodCapacity(FoodIndex, Cell); break;
	}
	return FMath::Max(0.f, Capacity - Stock);
}

uint8 UEvoSimulationSubsystem::GetHoldingPair(const FEvoCreature& C) const
{
	const FEvoDevelopedBody& D = C.Phenotype.Developed;
	uint8 Key = 0;
	float Best = 0.f;
	for (int32 I = 0; I < D.NumPairs; ++I)
	{
		const FEvoDevelopedPair& P = D.Pairs[I];
		const float Free = P.Grasp * (1.f - FMath::Max(P.Bearing, P.Contact));
		if (Free > Best) { Best = Free; Key = P.Key; }
	}
	return Key;
}

bool UEvoSimulationSubsystem::CanTakeYoung(const FEvoCreature& Carrier, const FEvoCreature& Young) const
{
	if (!Young.bAlive || Young.Id == Carrier.Id || Young.CarrierId != INDEX_NONE || Young.Action.IsBusy() || Young.TargetCell != INDEX_NONE
		|| Young.Cell != Carrier.Cell || Young.Layer != Carrier.Layer || (Young.ParentId != Carrier.Id && Young.OtherParentId != Carrier.Id))
	{
		return false;
	}
	if (Young.Age >= Young.Phenotype.MaturityAge * Config->CarryYoungAge) { return false; }
	const float Hold = FMath::Min(1.f, Carrier.Phenotype.Body.CarryGrasp / FMath::Max(Config->CarryGraspFull, 0.01f));
	const float Heaviest = Carrier.Phenotype.BodyMass * Config->YoungLoad * Hold;
	return Carrier.Phenotype.Body.CarryGrasp >= Config->MinCarryGrasp && Young.Phenotype.BodyMass * Growth(Young) <= Heaviest;
}

// ------------------------------------------------------------------------------------------------ Moving with a load

void UEvoSimulationSubsystem::RelocateCreature(FEvoCreature& C, int32 NewCell, uint8 Layer)
{
	// A young held goes with its carrier; one that cannot stand where the carrier goes (water, a burrow) is put down first,
	// where they are (up a tree a parent may carry it: the young comes down by itself once let go).
	FEvoCreature* Young = nullptr;
	if (C.Action.Kind == EEvoActionKind::Young && C.Action.Phase == EEvoActionPhase::Transport)
	{
		const int32 YoungIndex = FindCreatureIndex(C.Action.Target);
		Young = YoungIndex != INDEX_NONE ? &Creatures[YoungIndex] : nullptr;
		if (Young && (!Young->bAlive || Young->CarrierId != C.Id)) { Young = nullptr; C.Action = FEvoAction(); }
		else if (Young && Layer != CanopyLayer && !CanOccupy(*Young, NewCell, Layer)) { ReleaseYoung(C); Young = nullptr; }
	}
	TrackMove(C, NewCell);
	AdjustLayer(C, -1);
	--CreatureCount[C.Cell];
	++CreatureCount[NewCell];
	if (C.Diet != EEvoDiet::Herbivore)
	{
		--PredatorCount[C.Cell];
		++PredatorCount[NewCell];
	}
	C.Cell = NewCell;
	C.Layer = C.TargetLayer = Layer;
	AdjustLayer(C, 1);
	if (Young)
	{
		TrackMove(*Young, NewCell);
		AdjustLayer(*Young, -1);
		--CreatureCount[Young->Cell];
		++CreatureCount[NewCell];
		if (Young->Diet != EEvoDiet::Herbivore)
		{
			--PredatorCount[Young->Cell];
			++PredatorCount[NewCell];
		}
		Young->Cell = NewCell;
		Young->FacingCell = C.FacingCell;
		Young->Layer = Young->TargetLayer = Layer;
		AdjustLayer(*Young, 1);
	}
}

// ------------------------------------------------------------------------------------------------ Taking

void UEvoSimulationSubsystem::ConsiderTaking(FEvoCreature& C, int32 MealFood)
{
	// Only a body with free limbs, an adult on its own feet, that just decided to go somewhere else.
	if (C.Phenotype.Body.CarryGrasp < Config->MinCarryGrasp || C.Action.IsBusy() || C.CarrierId != INDEX_NONE
		|| C.TargetCell == INDEX_NONE || C.Age < C.Phenotype.MaturityAge || C.State == EEvoCreatureState::Gliding)
	{
		return;
	}
	// One of its young first (the youngest: the highest Id), else a handful of what it was eating.
	int32 Young = INDEX_NONE;
	if (CellListStart.IsValidIndex(C.Cell + 1))
	{
		for (int32 K = CellListStart[C.Cell]; K < CellListStart[C.Cell + 1]; ++K)
		{
			const int32 Candidate = CellListItems[K];
			if (Creatures.IsValidIndex(Candidate) && CanTakeYoung(C, Creatures[Candidate]) && (Young == INDEX_NONE || Creatures[Candidate].Id > Creatures[Young].Id))
			{
				Young = Candidate;
			}
		}
	}
	if (Young != INDEX_NONE) { StartTakeYoung(C, Young); }
	else if (MealFood >= 0) { StartTakeFood(C, MealFood); }
}

bool UEvoSimulationSubsystem::StartTakeFood(FEvoCreature& C, int32 FoodIndex)
{
	if (!Foods.IsValidIndex(FoodIndex) || C.Action.IsBusy() || GetCarryCapacity(C) <= 0.f) { return false; }
	C.Action = FEvoAction();
	C.Action.Kind = EEvoActionKind::Food;
	C.Action.Food = static_cast<int8>(FoodIndex);
	C.Action.PairKey = GetHoldingPair(C);
	C.Action.Phase = Config->ApproachSteps > 0 ? EEvoActionPhase::Approach : EEvoActionPhase::Grasp;
	C.Action.Timer = static_cast<float>(Config->ApproachSteps > 0 ? Config->ApproachSteps : Config->GraspSteps);
	return true;
}

bool UEvoSimulationSubsystem::StartTakeYoung(FEvoCreature& C, int32 YoungIndex)
{
	if (!Creatures.IsValidIndex(YoungIndex) || C.Action.IsBusy() || !CanTakeYoung(C, Creatures[YoungIndex])) { return false; }
	C.Action = FEvoAction();
	C.Action.Kind = EEvoActionKind::Young;
	C.Action.Target = Creatures[YoungIndex].Id;
	C.Action.PairKey = GetHoldingPair(C);
	C.Action.Phase = Config->ApproachSteps > 0 ? EEvoActionPhase::Approach : EEvoActionPhase::Grasp;
	C.Action.Timer = static_cast<float>(Config->ApproachSteps > 0 ? Config->ApproachSteps : Config->GraspSteps);
	// The young waits for the hands (it decides nothing until it is held, or the grasp is given up).
	FEvoCreature& Young = Creatures[YoungIndex];
	Young.ThinkTimer = FMath::Max(Young.ThinkTimer, (Config->ApproachSteps + FMath::Max(1, Config->GraspSteps) + 1) * GetStepDuration());
	return true;
}

void UEvoSimulationSubsystem::UpdateAction(FEvoCreature& C, float Dt)
{
	FEvoAction& A = C.Action;
	if (A.Kind == EEvoActionKind::Young)
	{
		const int32 YoungIndex = FindCreatureIndex(A.Target);
		FEvoCreature* Young = YoungIndex != INDEX_NONE ? &Creatures[YoungIndex] : nullptr;
		if (!Young || !Young->bAlive) { A = FEvoAction(); return; }
		if (A.IsReaching())
		{
			// The young must still be there, on its own feet, small enough.
			if (!CanTakeYoung(C, *Young)) { A = FEvoAction(); return; }
			A.Timer -= 1.f;
			if (A.Timer > 0.f) { return; }
			if (A.Phase == EEvoActionPhase::Approach) { A.Phase = EEvoActionPhase::Grasp; A.Timer = static_cast<float>(FMath::Max(1, Config->GraspSteps)); return; }
			Young->CarrierId = C.Id;
			Young->TargetCell = INDEX_NONE;
			Young->TargetLayer = Young->Layer;
			Young->MoveProgress = 0.f;
			Young->State = EEvoCreatureState::Idle;
			A.Phase = EEvoActionPhase::Transport;
			A.Timer = 0.f;
			++CarryLedger.YoungTaken;
			RecordAction(C, EEvoCreatureAction::TakeYoung, Young->Id);
			ObserveMilestoneUse(C, EvoMilestones::PrehensileHands);
		}
		if (Young->CarrierId != C.Id) { A = FEvoAction(); return; }
		A.Timer += Dt;
		const float Hold = FMath::Min(1.f, C.Phenotype.Body.CarryGrasp / FMath::Max(Config->CarryGraspFull, 0.01f));
		A.Amount = Young->Phenotype.BodyMass * Growth(*Young) / FMath::Max(KINDA_SMALL_NUMBER, C.Phenotype.BodyMass * Config->YoungLoad * Hold);
		// Grown enough to walk on its own: put down.
		if (Young->Age >= Young->Phenotype.MaturityAge * Config->CarryYoungAge || A.Amount > 1.f) { ReleaseYoung(C); }
		return;
	}
	if (A.Kind != EEvoActionKind::Food) { A = FEvoAction(); return; }
	if (A.IsReaching())
	{
		A.Timer -= 1.f;
		if (A.Timer > 0.f) { return; }
		if (A.Phase == EEvoActionPhase::Approach) { A.Phase = EEvoActionPhase::Grasp; A.Timer = static_cast<float>(FMath::Max(1, Config->GraspSteps)); return; }
		// The digits close: what is still there now, above what this body can no longer take, up to a handful.
		FEvoFoodAccess Access;
		if (!Foods.IsValidIndex(A.Food) || !EvaluateFoodAccess(C.Phenotype, C.Archetype, A.Food, C.Cell, C.Layer, Access)) { A = FEvoAction(); return; }
		float& Stock = GetFoodLayer(A.Food)[C.Cell];
		const float Take = FMath::Min(GetCarryCapacity(C), Stock - Access.Floor * 0.5f);
		if (Take <= 0.f) { A = FEvoAction(); return; }
		if (A.Food == CarcassFood && Stock > 0.f) { HuntRemains[C.Cell] -= HuntRemains[C.Cell] * Take / Stock; }
		Stock -= Take;
		A.Amount = Take;
		A.Origin = C.Cell;
		A.Phase = EEvoActionPhase::Transport;
		A.Timer = 0.f;
		CarryLedger.Taken[A.Food] += Take;
		++CarryLedger.Grasps;
		RecordAction(C, EEvoCreatureAction::Grasp, A.Food);
		ObserveMilestoneUse(C, EvoMilestones::PrehensileHands);
		return;
	}
	A.Timer += Dt;
	if (A.Timer > Config->MaxHoldSeconds) { DropLoad(C); }
}

bool UEvoSimulationSubsystem::EatFromHand(FEvoCreature& C, float Dt)
{
	FEvoAction& A = C.Action;
	if (A.Kind != EEvoActionKind::Food || !A.IsHolding() || C.Energy >= C.Phenotype.MaxEnergy * 0.98f) { return false; }
	FEvoFoodAccess Access;
	if (!Foods.IsValidIndex(A.Food) || !EvaluateFoodAccess(C.Phenotype, C.Archetype, A.Food, INDEX_NONE, static_cast<uint8>(Foods[A.Food]->Layer), Access))
	{
		DropLoad(C);
		return false;
	}
	// From the hand to the mouth at its own pace, nobody to share it with.
	float Eaten = FMath::Min(A.Amount, C.Phenotype.EatRate * Dt);
	if (A.Amount - Eaten < 1e-4f) { Eaten = A.Amount; }
	const UEvoFoodResource* Resource = Foods[A.Food];
	const double FoodValue = Access.Value;
	const double Energy = Eaten * FoodValue;
	C.Energy += static_cast<float>(Energy);
	A.Amount -= Eaten;
	A.Phase = EEvoActionPhase::Consume;
	CarryLedger.HandEaten[A.Food] += Eaten;
	// The meal, the diet and the seeds counted once, here: a fruit drops its seeds where it was eaten, from where it grew.
	if (Resource->Source == EEvoFoodSource::Fruit)
	{
		C.Ecology.SeedOrigin = A.Origin != INDEX_NONE ? A.Origin : C.Cell;
		C.Ecology.SeedLife = 18.f;
	}
	if (Species.IsValidIndex(C.SpeciesId))
	{
		FEvoSelectionTally& Tally = Species[C.SpeciesId].SelectionTally;
		Tally.FoodEnergy += Energy;
		Tally.FruitEnergy += Resource->Source == EEvoFoodSource::Fruit ? Energy : 0.0;
		Tally.FoodSources[A.Food] += Energy;
		Tally.LastMealCell[A.Food] = C.Cell;
		Tally.LocalDiet[Biome[C.Cell]][A.Food] += static_cast<float>(Energy);
	}
	if (Colonies.IsValidIndex(C.Ecology.Colony)) { Colonies[C.Ecology.Colony].Meals.FindOrAdd(Resource->Id) += Energy; }
	HabitatMeasures.LayerMealSeconds[C.Layer] += Dt;
	HabitatMeasures.LayerMealEnergy[C.Layer] += Energy;
	HabitatMeasures.BiomeEnergy[Biome[C.Cell]] += Energy;
	C.State = EEvoCreatureState::Eating;
	C.MealFood = static_cast<int8>(A.Food);
	if (A.Amount <= 0.f) { A = FEvoAction(); }
	return true;
}

// ------------------------------------------------------------------------------------------------ Letting go

void UEvoSimulationSubsystem::ReleaseYoung(FEvoCreature& Carrier)
{
	if (Carrier.Action.Kind != EEvoActionKind::Young) { return; }
	const int32 YoungIndex = FindCreatureIndex(Carrier.Action.Target);
	if (YoungIndex != INDEX_NONE && Creatures[YoungIndex].CarrierId == Carrier.Id)
	{
		// Put down where the carrier stands; its own update moves it to a layer it can stand in (habitat fallback).
		FEvoCreature& Young = Creatures[YoungIndex];
		Young.CarrierId = INDEX_NONE;
		Young.ThinkTimer = 0.f;
		++CarryLedger.YoungReleased;
	}
	Carrier.Action = FEvoAction();
}

void UEvoSimulationSubsystem::DropLoad(FEvoCreature& C)
{
	FEvoAction& A = C.Action;
	if (A.Kind == EEvoActionKind::Young)
	{
		if (A.Phase == EEvoActionPhase::Transport) { RecordAction(C, EEvoCreatureAction::Drop, A.Target); }
		ReleaseYoung(C);
		return;
	}
	if (A.Kind == EEvoActionKind::Food && A.IsHolding() && A.Amount > 0.f)
	{
		// Back to the stock of its cell up to the room it has (a fruit falls where trees still hold some); the rest is lost.
		const float Back = Foods.IsValidIndex(A.Food) && Grid->IsValidCell(C.Cell) ? FMath::Min(A.Amount, GetFoodRoom(A.Food, C.Cell)) : 0.f;
		if (Back > 0.f) { GetFoodLayer(A.Food)[C.Cell] += Back; }
		const int32 Slot = FMath::Clamp<int32>(A.Food, 0, EvoMaxFoods - 1);
		CarryLedger.Deposited[Slot] += Back;
		CarryLedger.Lost[Slot] += A.Amount - Back;
		++CarryLedger.Drops;
		RecordAction(C, EEvoCreatureAction::Drop, A.Food);
	}
	A = FEvoAction();
}

// ------------------------------------------------------------------------------------------------ Dev hooks

bool UEvoSimulationSubsystem::DevTakeFood(int32 CreatureId, int32 FoodIndex)
{
	const int32 Index = FindCreatureIndex(CreatureId);
	return Index != INDEX_NONE && Creatures[Index].bAlive && StartTakeFood(Creatures[Index], FoodIndex);
}

bool UEvoSimulationSubsystem::DevTakeYoung(int32 CarrierId, int32 YoungId)
{
	const int32 Index = FindCreatureIndex(CarrierId);
	const int32 YoungIndex = FindCreatureIndex(YoungId);
	return Index != INDEX_NONE && Creatures[Index].bAlive && StartTakeYoung(Creatures[Index], YoungIndex);
}

bool UEvoSimulationSubsystem::DevFlee(int32 CreatureId)
{
	const int32 Index = FindCreatureIndex(CreatureId);
	if (Index == INDEX_NONE || !Creatures[Index].bAlive) { return false; }
	Flee(Creatures[Index], Creatures[Index].Cell);
	return true;
}

bool UEvoSimulationSubsystem::DevKill(int32 CreatureId)
{
	const int32 Index = FindCreatureIndex(CreatureId);
	if (Index == INDEX_NONE || !Creatures[Index].bAlive) { return false; }
	KillCreature(Creatures[Index], EEvoDeathCause::Catastrophe);
	return true;
}

void UEvoSimulationSubsystem::DevStepCreatures(int32 Steps)
{
	// The creatures alone, as StepSimulation runs them: no climate, no plants, no decay, so that the stocks change only by
	// what the animals eat, take and drop (the balance of the free limbs is then exact).
	const float Dt = GetStepDuration();
	for (int32 Step = 0; Step < Steps; ++Step)
	{
		SimTime += Dt;
		++StepCount;
		UpdateCreatures(Dt);
		RemoveDeadCreatures();
	}
}

bool UEvoSimulationSubsystem::DevPlace(int32 CreatureId, int32 Cell, uint8 Layer)
{
	const int32 Index = FindCreatureIndex(CreatureId);
	if (Index == INDEX_NONE || !Creatures[Index].bAlive || !Grid->IsValidCell(Cell) || Layer >= EvoLayerCount) { return false; }
	FEvoCreature& C = Creatures[Index];
	C.TargetCell = INDEX_NONE;
	C.MoveProgress = 0.f;
	C.State = EEvoCreatureState::Idle;
	RelocateCreature(C, Cell, Layer);
	return true;
}

bool UEvoSimulationSubsystem::DevMakeYoung(int32 CreatureId, int32 ParentId, float AgeShare)
{
	const int32 Index = FindCreatureIndex(CreatureId);
	if (Index == INDEX_NONE || !Creatures[Index].bAlive) { return false; }
	FEvoCreature& C = Creatures[Index];
	C.ParentId = ParentId;
	C.Age = FMath::Max(0.f, AgeShare) * C.Phenotype.MaturityAge;
	return true;
}

bool UEvoSimulationSubsystem::DevReadyToBreed(int32 CreatureId)
{
	const int32 Index = FindCreatureIndex(CreatureId);
	if (Index == INDEX_NONE || !Creatures[Index].bAlive) { return false; }
	FEvoCreature& C = Creatures[Index];
	C.Age = FMath::Max(C.Age, C.Phenotype.MaturityAge);
	C.TargetCell = INDEX_NONE;
	C.TargetLayer = C.Layer;
	C.MoveProgress = 0.f;
	C.State = EEvoCreatureState::Idle;
	C.ReproCooldown = 0.f;
	C.FeedTimer = 0.f;
	C.Energy = C.Phenotype.MaxEnergy;
	return true;
}

bool UEvoSimulationSubsystem::DevSetEnergy(int32 CreatureId, float Fraction)
{
	const int32 Index = FindCreatureIndex(CreatureId);
	if (Index == INDEX_NONE || !Creatures[Index].bAlive) { return false; }
	Creatures[Index].Energy = FMath::Clamp(Fraction, 0.f, 1.f) * Creatures[Index].Phenotype.MaxEnergy;
	return true;
}

// ------------------------------------------------------------------------------------------------ Milestones of body forms

uint8 UEvoSimulationSubsystem::EvaluateMilestones(const FEvoGenome& Genome, const FEvoPhenotype& P, FEvoMilestoneMeasure Out[EvoMilestones::Count]) const
{
	for (int32 I = 0; I < EvoMilestones::Count; ++I) { Out[I] = FEvoMilestoneMeasure(); }
	// Only lineages whose body a change of structure touched: a body built from the legacy modules shows what it always had.
	const FEvoBodyGenome& G = Genome.BodyGraph;
	if (!G.IsPresent() || !Config) { return 0; }
	const FEvoDevelopedBody& D = P.Developed;
	auto GeneIndex = [&G](uint8 Key)
	{
		for (int32 I = 0; I < G.NumPairs; ++I) { if (G.Pairs[I].Key == Key) { return I; } }
		return static_cast<int32>(INDEX_NONE);
	};
	uint8 Bits = 0;
	for (int32 I = 0; I < D.NumPairs; ++I)
	{
		const FEvoDevelopedPair& Pair = D.Pairs[I];
		const int32 Gene = GeneIndex(Pair.Key);
		if (Gene == INDEX_NONE) { continue; }
		// Legs found again: a pair that lay dormant, expressed again, now carries its share.
		if (G.Pairs[Gene].Origin == EEvoAppendageOrigin::Reexpressed && Pair.Bearing >= Config->RegainedBearing && Pair.Bearing > Out[0].First)
		{
			Bits |= EvoMilestones::RegainedLegs;
			Out[0] = { Pair.Bearing, Pair.Growth, Pair.Key, Gene, G.Pairs[Gene].OriginCarrier };
		}
		// Prehensile hands: a free pair in front of the feet (of the centre of mass without any), a hand, a useful grasp.
		const float Front = D.BearingPairs > 0.f ? D.Pelvis : D.CenterOfMass;
		if (Pair.Tip == EEvoLimbTip::Hand && FMath::Max(Pair.Bearing, Pair.Contact) < 0.1f && Pair.X > Front && Pair.Grasp >= Config->HandsMinGrasp && Pair.Grasp > Out[2].First)
		{
			Bits |= EvoMilestones::PrehensileHands;
			Out[2] = { Pair.Grasp, Pair.Opposition, Pair.Key, Gene, G.Pairs[Gene].OriginCarrier };
		}
	}
	// Upright: one pair carries the body, reared up, with a margin of balance.
	if (D.BearingPairs > 0.5f && D.BearingPairs < 1.5f && P.Body.Uprightness >= Config->UprightMin && P.Body.Balance >= Config->UprightBalance)
	{
		Bits |= EvoMilestones::Upright;
		Out[1] = { P.Body.Uprightness, P.Body.Balance, 0, INDEX_NONE, INDEX_NONE };
	}
	return Bits;
}

void UEvoSimulationSubsystem::RebuildMilestoneSeen()
{
	MilestoneSeen = 0;
	for (const FEvoBodyMilestone& M : Life.Milestones)
	{
		const int32 Form = EvoMilestones::IndexOf(M.Id);
		if (Form != INDEX_NONE) { MilestoneSeen |= static_cast<uint16>(1u << (Form * 3 + static_cast<int32>(M.Stage))); }
	}
}

void UEvoSimulationSubsystem::ObserveBirthMilestones(const FEvoCreature& Child, uint8 ParentForms)
{
	if (!Child.Milestones || bExperiment) { return; }
	FEvoMilestoneMeasure Measures[EvoMilestones::Count];
	EvaluateMilestones(Child.Genome, Child.Phenotype, Measures);
	for (int32 Form = 0; Form < EvoMilestones::Count; ++Form)
	{
		if (!(Child.Milestones & (1 << Form))) { continue; }
		if (!(MilestoneSeen & (1u << (Form * 3)))) { RecordMilestone(Child, Form, EEvoMilestoneStage::Appearance, Measures[Form]); }
		if ((MilestoneSeen & (1u << (Form * 3 + 2))) || !(ParentForms & (1 << Form)) || !Child.Origins.bKnown) { continue; }
		// Handed down, not made again: the pair concerned (the whole graph for a posture) did not change at this birth.
		const FEvoGeneOrigins& O = Child.Origins;
		const bool bInherited = Measures[Form].PairIndex != INDEX_NONE
			? !((O.PairsMutated | O.PairsReexpressed) & (1u << Measures[Form].PairIndex))
			: (O.PairsMutated | O.PairsReexpressed) == 0;
		if (bInherited) { RecordMilestone(Child, Form, EEvoMilestoneStage::Transmission, Measures[Form]); }
	}
}

void UEvoSimulationSubsystem::ObserveMilestoneUse(const FEvoCreature& C, uint8 Forms)
{
	const uint8 Shown = C.Milestones & Forms;
	if (!Shown || bExperiment) { return; }
	FEvoMilestoneMeasure Measures[EvoMilestones::Count];
	bool bMeasured = false;
	for (int32 Form = 0; Form < EvoMilestones::Count; ++Form)
	{
		// A use counts once the form has appeared in a newborn of this world (a form already there in a loaded older save waits
		// for its first newborn): the dates stay in order.
		if (!(Shown & (1 << Form)) || (MilestoneSeen & (1u << (Form * 3 + 1))) || !(MilestoneSeen & (1u << (Form * 3)))) { continue; }
		if (!bMeasured) { EvaluateMilestones(C.Genome, C.Phenotype, Measures); bMeasured = true; }
		RecordMilestone(C, Form, EEvoMilestoneStage::FirstUse, Measures[Form]);
	}
}

void UEvoSimulationSubsystem::RecordMilestone(const FEvoCreature& C, int32 Form, EEvoMilestoneStage Stage, const FEvoMilestoneMeasure& Measure)
{
	FEvoBodyMilestone& R = Life.Milestones.AddDefaulted_GetRef();
	R.Id = EvoMilestones::Id(Form);
	R.Stage = Stage;
	R.CreatureId = C.Id;
	R.SpeciesId = C.SpeciesId;
	R.ParentId = C.ParentId;
	R.OtherParentId = C.OtherParentId;
	R.Generation = C.Generation;
	R.Cell = C.Cell;
	R.Step = StepCount;
	R.Time = static_cast<float>(SimTime);
	R.First = Measure.First;
	R.Second = Measure.Second;
	R.PairKey = Measure.PairKey;
	R.OriginCarrier = Measure.OriginCarrier;
	R.Genome = C.Genome;
	// The line of its mothers, as far as the registry knows it (the chain the gallery follows).
	int32 Ancestor = C.ParentId;
	for (int32 Depth = 0; Depth < 16 && Ancestor != INDEX_NONE; ++Depth)
	{
		R.Ancestors.Add(Ancestor);
		const int32 Index = Life.Find(Ancestor);
		Ancestor = Index != INDEX_NONE && Life.Mothers.IsValidIndex(Index) ? Life.Mothers[Index] : INDEX_NONE;
	}
	MilestoneSeen |= static_cast<uint16>(1u << (Form * 3 + static_cast<int32>(Stage)));

	FEvoEvent Event;
	Event.Type = EEvoEventType::BodyMilestone;
	Event.Importance = Stage == EEvoMilestoneStage::Appearance ? EEvoEventImportance::Notable : EEvoEventImportance::Minor;
	Event.Category = EEvoEventCategory::Biological;
	Event.Species.Add({ C.SpeciesId, EEvoEventRole::Subject, 1 });
	Event.Context = MakeEventContext(C.SpeciesId, C.Cell);
	Event.Cause.Kind = Stage == EEvoMilestoneStage::Appearance ? EEvoEventCauseKind::Mutation : EEvoEventCauseKind::Morphology;
	Event.Cause.Source = R.Id;
	Event.Cause.Value = static_cast<float>(C.Id);
	Event.Consequence.Trait = R.Id;
	Event.Consequence.Count = static_cast<int32>(Stage);
	Event.Consequence.Before = Measure.First;
	Event.Consequence.After = Measure.Second;
	const int32 EventId = AddEvent(Event);
	// AddEvent may have grown the array: find the record again.
	Life.Milestones.Last().EventId = EventId;
	if (Stage == EEvoMilestoneStage::Appearance && Species.IsValidIndex(C.SpeciesId))
	{
		AddLineageEvent(Species[C.SpeciesId], EEvoLineageEventType::Innovation, INDEX_NONE, C.Id, Form, EvoMilestones::Id(Form));
	}
}
