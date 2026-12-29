// Evolution — shaping the relief during a game (phase 6B1): sculpting, sea level, stakes before a gesture.

#include "Simulation/EvoSimulationSubsystem.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Environment/EvoEnvironmentFactor.h"
#include "Simulation/EvoHexGrid.h"

namespace
{
	/** Razor-thin land exactly at sea level fights with the water surface: keep every cell clearly on one side. */
	float ClearShore(float Value, bool bRising)
	{
		constexpr float Clear = 0.012f;
		return FMath::Abs(Value) < 0.01f ? (bRising ? Clear : -Clear) : Value;
	}
}

float UEvoSimulationSubsystem::GetMetersPerAltitude() const
{
	for (const UEvoEnvironmentFactor* Factor : Factors)
	{
		if (const auto* Relief = Cast<UEvoAltitudeFactor>(Factor)) { return Relief->MetersAtMaxAltitude; }
	}
	return 6000.f;
}

void UEvoSimulationSubsystem::ComputeSculpt(TConstArrayView<int32> Cells, TConstArrayView<float> Weights, EEvoSculptMode Mode, float Amount, float Reference, TArray<float>& OutAltitudes) const
{
	OutAltitudes.Reset(Cells.Num());
	for (int32 Index = 0; Index < Cells.Num(); ++Index)
	{
		const int32 Cell = Cells[Index];
		const float Weight = Weights.IsValidIndex(Index) ? Weights[Index] : 1.f;
		const float Old = Altitude[Cell];
		float New = Old;
		switch (Mode)
		{
		case EEvoSculptMode::Offset:
			New = Old + Amount * Weight;
			break;
		case EEvoSculptMode::Flatten:
			New = Old + FMath::Clamp(Reference - Old, -FMath::Abs(Amount) * Weight, FMath::Abs(Amount) * Weight);
			break;
		case EEvoSculptMode::Smooth:
		{
			float Sum = Old;
			const TConstArrayView<int32> Neighbors = Grid->GetNeighbors(Cell);
			for (const int32 Neighbor : Neighbors) { Sum += Altitude[Neighbor]; }
			New = FMath::Lerp(Old, Sum / (Neighbors.Num() + 1), FMath::Clamp(FMath::Abs(Amount) * Weight, 0.f, 1.f));
			break;
		}
		}
		New = FMath::Clamp(New, -1.f, 1.f);
		OutAltitudes.Add(FMath::IsNearlyEqual(New, Old, 1.e-6f) ? Old : ClearShore(New, New > Old));
	}
}

int32 UEvoSimulationSubsystem::ApplyAltitudes(TConstArrayView<int32> Cells, TConstArrayView<float> Altitudes)
{
	if (!Grid.IsValid() || Cells.Num() != Altitudes.Num()) { return 0; }
	SetAltitudes(Cells, Altitudes);
	return ResolveFlooded(Cells);
}

void UEvoSimulationSubsystem::ComputeSeaLevel(float NewLevel, TArray<float>& OutAltitudes) const
{
	const int32 N = Altitude.Num();
	OutAltitudes.SetNumUninitialized(N);
	for (int32 Cell = 0; Cell < N; ++Cell)
	{
		// The ground layer keeps what the clamp hides: lowering the sea again gives back the same relief.
		const float Height = Ground.IsValidIndex(Cell) ? Ground[Cell] : Altitude[Cell] + SeaLevel;
		OutAltitudes[Cell] = NewLevel == SeaLevel ? Altitude[Cell] : ClearShore(FMath::Clamp(Height - NewLevel, -1.f, 1.f), Height >= NewLevel);
	}
}

int32 UEvoSimulationSubsystem::SetSeaLevel(float NewLevel)
{
	NewLevel = FMath::Clamp(NewLevel, -Config->MaxSeaLevelChange, Config->MaxSeaLevelChange);
	if (!Grid.IsValid() || NewLevel == SeaLevel) { return 0; }
	if (Ground.IsEmpty())
	{
		Ground.SetNumUninitialized(Altitude.Num());
		for (int32 Cell = 0; Cell < Altitude.Num(); ++Cell) { Ground[Cell] = Altitude[Cell] + SeaLevel; }
	}
	TArray<float> New;
	ComputeSeaLevel(NewLevel, New);
	Altitude = MoveTemp(New);
	SeaLevel = NewLevel;
	TArray<int32> All;
	All.Reserve(Altitude.Num());
	for (int32 Cell = 0; Cell < Altitude.Num(); ++Cell) { All.Add(Cell); }
	RefreshTerrain(All);
	return ResolveFlooded(All);
}

int32 UEvoSimulationSubsystem::ResolveFlooded(TConstArrayView<int32> Cells)
{
	TSet<int32> Drowned;
	for (const int32 Cell : Cells)
	{
		if (Altitude[Cell] < 0.f && CreatureCount[Cell] > 0) { Drowned.Add(Cell); }
	}
	if (Drowned.IsEmpty()) { return 0; }
	int32 Victims = 0;
	TArray<int32> Around, Rings, FirstSteps;
	const uint8 WaterLayer = static_cast<uint8>(EEvoHabitatLayer::Water);
	for (FEvoCreature& C : Creatures)
	{
		if (!C.bAlive || !Drowned.Contains(C.Cell) || CanOccupy(C, C.Cell, C.Layer)) { continue; }
		// The flood breaks every hold (phase 7D-2): food falls, a young is let go of and runs on its own.
		if (C.Action.IsBusy()) { DropLoad(C); }
		C.CarrierId = INDEX_NONE;
		C.TargetCell = INDEX_NONE;
		C.MoveProgress = 0.f;
		C.State = EEvoCreatureState::Idle;
		if (CanOccupy(C, C.Cell, WaterLayer))
		{
			SetCreatureLayer(C, WaterLayer);
			continue;
		}
		// Animals run ahead of the water to the nearest land; those with none within reach drown.
		Grid->GatherRings(C.Cell, 2, Around, Rings, FirstSteps);
		const int32* Refuge = Around.FindByPredicate([this](int32 Cell) { return IsWalkable(Cell); });
		if (!Refuge)
		{
			KillCreature(C, EEvoDeathCause::Catastrophe);
			++Victims;
			continue;
		}
		AdjustLayer(C, -1);
		--CreatureCount[C.Cell];
		const bool bPredator = C.Diet != EEvoDiet::Herbivore;
		PredatorCount[C.Cell] -= bPredator && PredatorCount[C.Cell] > 0 ? 1 : 0;
		C.Cell = C.FacingCell = *Refuge;
		C.Layer = C.TargetLayer = 0;
		++CreatureCount[C.Cell];
		PredatorCount[C.Cell] += bPredator ? 1 : 0;
		AdjustLayer(C, 1);
	}
	return Victims;
}

int32 UEvoSimulationSubsystem::CountLands(const TArray<float>& Altitudes) const
{
	// A land is what an animal can walk across without swimming: the same rule as RefreshLands.
	TBitArray<> Seen(false, Altitudes.Num());
	TArray<int32> Stack;
	int32 Lands = 0;
	for (int32 Start = 0; Start < Altitudes.Num(); ++Start)
	{
		if (Seen[Start] || Altitudes[Start] < 0.f) { continue; }
		++Lands;
		Seen[Start] = true;
		Stack.Add(Start);
		while (!Stack.IsEmpty())
		{
			for (const int32 Neighbor : Grid->GetNeighbors(Stack.Pop(EAllowShrinking::No)))
			{
				if (!Seen[Neighbor] && Altitudes[Neighbor] >= 0.f) { Seen[Neighbor] = true; Stack.Add(Neighbor); }
			}
		}
	}
	return Lands;
}

void UEvoSimulationSubsystem::DescribeRelief(TConstArrayView<int32> Cells, TConstArrayView<float> NewAltitudes, FEvoStakes& Stakes) const
{
	TArray<float> After = Altitude;
	bool bShoreMoves = false;
	for (int32 Index = 0; Index < Cells.Num() && Index < NewAltitudes.Num(); ++Index)
	{
		const int32 Cell = Cells[Index];
		const float Old = Altitude[Cell], New = NewAltitudes[Index];
		After[Cell] = New;
		if (Old >= 0.f && New < 0.f) { Stakes.Submerged.AddUnique(Cell); bShoreMoves = true; }
		else if (Old < 0.f && New >= 0.f) { Stakes.Emerged.AddUnique(Cell); bShoreMoves = true; }
		else if (Old < Config->RidgeAltitude && New >= Config->RidgeAltitude) { Stakes.Closed.AddUnique(Cell); }
		else if (Old >= Config->RidgeAltitude && New < Config->RidgeAltitude) { Stakes.Opened.AddUnique(Cell); }
	}
	if (!Cells.IsEmpty() && !NewAltitudes.IsEmpty())
	{
		// Thin air on the heights: the animals of the footprint are compared with the new ground.
		const float Meters = GetMetersPerAltitude();
		FEvoStakesAim Heights;
		Heights.Factor = FindFactor(TEXT("Altitude"));
		for (int32 Index = 0; Index < Cells.Num() && Index < NewAltitudes.Num(); ++Index) { Heights.Values.Add(Cells[Index], FMath::Max(0.f, NewAltitudes[Index]) * Meters); }
		if (Heights.Factor != INDEX_NONE) { Stakes.Aims.Add(MoveTemp(Heights)); }
		Stakes.bRelief = true;
		Stakes.CentreBefore = Altitude[Cells[0]];
		Stakes.CentreAfter = NewAltitudes[0];
	}
	Stakes.LandsBefore = CountLands(Altitude);
	Stakes.LandsAfter = bShoreMoves ? CountLands(After) : Stakes.LandsBefore;
}

void UEvoSimulationSubsystem::DescribeResidents(FEvoStakes& Stakes) const
{
	const TSet<int32> Zone(Stakes.Cells);
	const TSet<int32> Drowned(Stakes.Submerged);
	// Per species: its animals, those asked too much, and the reasons said to them (the most frequent one is told).
	struct FTally { int32 Count = 0, Strained = 0; TArray<TPair<FText, int32>> Reasons; };
	TMap<int32, FTally> Tallies;
	for (const FEvoCreature& C : Creatures)
	{
		if (!C.bAlive || !Zone.Contains(C.Cell)) { continue; }
		FTally& Tally = Tallies.FindOrAdd(C.SpeciesId);
		++Tally.Count;
		++Stakes.Animals;
		FText Reason;
		if (Drowned.Contains(C.Cell) && !HasAbility(C, EEvoAdaptation::Swimming))
		{
			++Stakes.Exposed;
			Reason = NSLOCTEXT("EvoPowers", "StrainSwim", "unable to swim");
		}
		for (const FEvoStakesDanger& Danger : Stakes.Dangers) { if (Reason.IsEmpty() && Danger.Cells.Contains(C.Cell)) { Reason = Danger.Reason; } }
		for (const FEvoStakesAim& Aim : Stakes.Aims)
		{
			const float* Value = Aim.Values.Find(C.Cell);
			const UEvoEnvironmentFactor* Factor = Value && Reason.IsEmpty() ? GetFactor(Aim.Factor) : nullptr;
			bool bAbove = false;
			if (Factor && Factor->ComputeStress(C.Phenotype.Tolerance[Aim.Factor], *Value, bAbove) > 0.f) 
			{
				const FText& Said = bAbove ? Factor->TooHigh : Factor->TooLow;
				Reason = !Said.IsEmpty() ? Said : bAbove ? Factor->HighStressName : Factor->LowStressName;
			}
		}
		if (Reason.IsEmpty()) { continue; }
		++Tally.Strained;
		TPair<FText, int32>* Known = Tally.Reasons.FindByPredicate([&Reason](const TPair<FText, int32>& One) { return One.Key.EqualTo(Reason); });
		if (Known) { ++Known->Value; }
		else { Tally.Reasons.Emplace(Reason, 1); }
	}
	for (TPair<int32, FTally>& Item : Tallies)
	{
		FEvoStakesGroup& Group = Stakes.Groups.AddDefaulted_GetRef();
		Group.SpeciesId = Item.Key;
		Group.Count = Item.Value.Count;
		Group.Strained = Item.Value.Strained;
		Item.Value.Reasons.StableSort([](const TPair<FText, int32>& A, const TPair<FText, int32>& B) { return A.Value > B.Value; });
		if (!Item.Value.Reasons.IsEmpty()) { Group.Strain = Item.Value.Reasons[0].Key; }
	}
	Stakes.Groups.Sort([](const FEvoStakesGroup& A, const FEvoStakesGroup& B) { return A.Count != B.Count ? A.Count > B.Count : A.SpeciesId < B.SpeciesId; });
}
