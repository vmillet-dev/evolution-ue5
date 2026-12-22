// Evolution — herds.

#include "UI/EvoHerdSubsystem.h"
#include "Planet/EvoHexGrid.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Engine/World.h"

UEvoHerdSubsystem* UEvoHerdSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	return World ? World->GetSubsystem<UEvoHerdSubsystem>() : nullptr;
}

void UEvoHerdSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (auto* Simulation = InWorld.GetSubsystem<UEvoSimulationSubsystem>()) { Simulation->OnSimulationStarted.AddUniqueDynamic(this, &ThisClass::Clear); }
}

TConstArrayView<FEvoHerd> UEvoHerdSubsystem::GetHerds(int32 SpeciesId) const
{
	const TArray<FEvoHerd>* Found = Herds.Find(SpeciesId);
	return Found ? TConstArrayView<FEvoHerd>(*Found) : TConstArrayView<FEvoHerd>();
}

void UEvoHerdSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	const UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(this);
	if (!Simulation || !Simulation->HasWorld()) { return; }
	const TArray<FEvoSpecies>& Species = Simulation->GetAllSpecies();
	// The next living species after the one of the previous frame; those that died out are forgotten on the way.
	for (int32 Tries = 0; Tries < Species.Num(); ++Tries)
	{
		Next = (Next + 1) % Species.Num();
		if (!Species[Next].bExtinct) { Group(Species[Next].Id); return; }
		Herds.Remove(Species[Next].Id);
	}
}

void UEvoHerdSubsystem::Group(int32 SpeciesId)
{
	const double Start = FPlatformTime::Seconds();
	const UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(this);
	const FEvoHexGrid& Grid = Simulation->GetGrid();
	CellCounts.SetNumZeroed(Grid.Num());
	Occupied.Reset();
	for (const FEvoCreature& C : Simulation->GetCreatures())
	{
		if (C.bAlive && C.SpeciesId == SpeciesId && CellCounts.IsValidIndex(C.Cell) && CellCounts[C.Cell]++ == 0) { Occupied.Add(C.Cell); }
	}
	TArray<FEvoHerd>& Out = Herds.FindOrAdd(SpeciesId);
	Out.Reset();
	// Spread from each cell not reached yet; a cell reached has its count cleared.
	TArray<TPair<int32, int32>> Cells;
	for (const int32 First : Occupied)
	{
		if (CellCounts[First] == 0) { continue; }
		Cells.Reset();
		auto Reach = [&](int32 Cell) { if (CellCounts[Cell] > 0) { Cells.Emplace(Cell, CellCounts[Cell]); CellCounts[Cell] = 0; } };
		Reach(First);
		for (int32 I = 0; I < Cells.Num(); ++I)
		{
			for (const int32 Near : Grid.GetNeighbors(Cells[I].Key))
			{
				Reach(Near);
				for (const int32 Far : Grid.GetNeighbors(Near)) { Reach(Far); }
			}
		}
		FEvoHerd& Herd = Out.AddDefaulted_GetRef();
		Herd.SpeciesId = SpeciesId;
		FVector3f Sum = FVector3f::ZeroVector;
		for (const TPair<int32, int32>& Cell : Cells) { Herd.Count += Cell.Value; Sum += Grid.GetCellCenter(Cell.Key) * float(Cell.Value); }
		Herd.Middle = Sum.GetSafeNormal(UE_SMALL_NUMBER, Grid.GetCellCenter(First));
		float Best = -2.f;
		for (const TPair<int32, int32>& Cell : Cells)
		{
			const float Close = Grid.GetCellCenter(Cell.Key) | Herd.Middle;
			if (Close > Best) { Best = Close; Herd.Cell = Cell.Key; }
		}
	}
	Out.StableSort([](const FEvoHerd& A, const FEvoHerd& B) { return A.Count > B.Count; });
	while (Out.Num() > 1 && Out.Last().Count < MinHerd) { Out.Pop(EAllowShrinking::No); }
	LastMs = float((FPlatformTime::Seconds() - Start) * 1000.);
}
