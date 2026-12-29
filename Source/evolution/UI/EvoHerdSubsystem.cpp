// Evolution — herds.

#include "UI/EvoHerdSubsystem.h"
#include "Simulation/EvoHexGrid.h"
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
	int32 Total = 0;
	for (const FEvoCreature& C : Simulation->GetCreatures())
	{
		if (!C.bAlive || C.SpeciesId != SpeciesId || !CellCounts.IsValidIndex(C.Cell)) { continue; }
		if (CellCounts[C.Cell]++ == 0) { Occupied.Add(C.Cell); }
		++Total;
	}
	TArray<FEvoHerd>& Out = Herds.FindOrAdd(SpeciesId);
	const float Wide = FMath::Lerp(Reach, WideReach, FMath::Clamp((Total - 200) / 800.f, 0.f, 1.f)) * Grid.GetMeanCellAngle();
	const float Near = FMath::Cos(Wide), Same = FMath::Cos(Joined * Wide);
	// Each cell belongs to the herd it was closest to a moment ago. Around the fullest of those left, a new one.
	TArray<FVector3f> Middles;
	for (const FEvoHerd& Herd : Out) { Middles.Add(Herd.Middle); }
	Owners.Init(INDEX_NONE, Occupied.Num());
	auto Assign = [&](int32 I)
	{
		float Best = Near;
		Owners[I] = INDEX_NONE;
		for (int32 H = 0; H < Middles.Num(); ++H) { if (const float Close = Grid.GetCellCenter(Occupied[I]) | Middles[H]; Close >= Best) { Best = Close; Owners[I] = H; } }
	};
	for (int32 I = 0; I < Occupied.Num(); ++I) { Assign(I); }
	while (true)
	{
		int32 Fullest = INDEX_NONE;
		for (int32 I = 0; I < Occupied.Num(); ++I) { if (Owners[I] == INDEX_NONE && (Fullest == INDEX_NONE || CellCounts[Occupied[I]] > CellCounts[Occupied[Fullest]])) { Fullest = I; } }
		if (Fullest == INDEX_NONE) { break; }
		Middles.Add(Grid.GetCellCenter(Occupied[Fullest]));
		for (int32 I = 0; I < Occupied.Num(); ++I) { if (Owners[I] == INDEX_NONE) { Assign(I); } }
	}
	// Two herds that have met are one: the smaller joins the larger.
	const int32 Known = Out.Num();
	TArray<FEvoHerd> Found;
	Found.SetNum(Middles.Num());
	auto Gather = [&]()
	{
		for (FEvoHerd& Herd : Found) { Herd.Count = 0; Herd.Middle = FVector3f::ZeroVector; }
		for (int32 I = 0; I < Occupied.Num(); ++I) { FEvoHerd& Herd = Found[Owners[I]]; Herd.Count += CellCounts[Occupied[I]]; Herd.Middle += Grid.GetCellCenter(Occupied[I]) * float(CellCounts[Occupied[I]]); }
		for (FEvoHerd& Herd : Found) { Herd.Middle = Herd.Middle.GetSafeNormal(UE_SMALL_NUMBER, FVector3f::UpVector); }
	};
	Gather();
	for (int32 A = 0; A < Found.Num(); ++A)
	{
		for (int32 B = 0; B < A; ++B)
		{
			if (Found[A].Count == 0 || Found[B].Count == 0 || (Found[A].Middle | Found[B].Middle) < Same) { continue; }
			const int32 Larger = Found[A].Count > Found[B].Count ? A : B, Smaller = A + B - Larger;
			for (int32& Owner : Owners) { if (Owner == Smaller) { Owner = Larger; } }
			Gather();
		}
	}
	// The mark stands among the animals: on the cell closest to their middle when that middle is empty (a bay, a ring of shores).
	TArray<float> Closest;
	Closest.Init(-2.f, Found.Num());
	for (int32 I = 0; I < Occupied.Num(); ++I)
	{
		const float Close = Grid.GetCellCenter(Occupied[I]) | Found[Owners[I]].Middle;
		if (Close > Closest[Owners[I]]) { Closest[Owners[I]] = Close; Found[Owners[I]].Cell = Occupied[I]; }
	}
	Out.Reset();
	for (int32 H = 0; H < Found.Num(); ++H)
	{
		FEvoHerd& Herd = Found[H];
		if (Herd.Count == 0) { continue; }
		Herd.SpeciesId = SpeciesId;
		if (Closest[H] < FMath::Cos(1.1f * Grid.GetMeanCellAngle())) { Herd.Middle = Grid.GetCellCenter(Herd.Cell); }
		// Those known before stay in their order, a new one comes in by its number.
		int32 At = Out.Num();
		while (H >= Known && At > 0 && Out[At - 1].Count < Herd.Count) { --At; }
		Out.Insert(Herd, At);
	}
	for (int32 Pass = 0; Pass < Out.Num(); ++Pass)
	{
		bool bMoved = false;
		for (int32 I = 0; I + 1 < Out.Num(); ++I) { if (Out[I + 1].Count > Out[I].Count * 1.25f + 1.f) { Out.Swap(I, I + 1); bMoved = true; } }
		if (!bMoved) { break; }
	}
	if (Total > FewAnimals)
	{
		// Never none: the largest stays even when all are small.
		int32 Most = 0;
		for (const FEvoHerd& Herd : Out) { Most = FMath::Max(Most, Herd.Count); }
		Out.RemoveAll([Most](const FEvoHerd& Herd) { return Herd.Count < FMath::Min(MinHerd, Most); });
	}
	for (const int32 Cell : Occupied) { CellCounts[Cell] = 0; }
	LastMs = float((FPlatformTime::Seconds() - Start) * 1000.);
}
