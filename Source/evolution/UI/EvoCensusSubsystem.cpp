// Evolution — the count of the interface.

#include "UI/EvoCensusSubsystem.h"
#include "Creatures/EvoPortraitSubsystem.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

namespace
{
	/** Seconds a count stays good for readers that do not ask for a new one. */
	constexpr double Freshness = 0.15;
	/** A species under this number is in danger as soon as it is far from its best days; above it, only while it falls. */
	constexpr int32 FewAnimals = 20;
	/** Share of its animals a species loses in a minute when it is falling, and share under which its number is said to be steady. */
	constexpr float FallShare = 0.15f, SteadyShare = 0.05f;
}

UEvoCensusSubsystem* UEvoCensusSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	return World ? World->GetSubsystem<UEvoCensusSubsystem>() : nullptr;
}

bool UEvoCensusSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UEvoCensusSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (auto* Simulation = InWorld.GetSubsystem<UEvoSimulationSubsystem>())
	{
		Simulation->OnSimulationStarted.AddUniqueDynamic(this, &ThisClass::Forget);
		Simulation->OnStatisticsUpdated.AddUniqueDynamic(this, &ThisClass::Sample);
	}
}

void UEvoCensusSubsystem::Forget()
{
	Endangered.Reset();
	Samples.Reset();
	Models.Reset();
	BestSpecies = BestIndividuals = 0;
	Recount();
	Sample();
}

const TArray<FEvoSpeciesReading>& UEvoCensusSubsystem::GetLiving()
{
	if (FPlatformTime::Seconds() - CountedAt > Freshness) { Recount(); }
	return Living;
}

const FEvoSpeciesReading* UEvoCensusSubsystem::Find(int32 SpeciesId)
{
	return GetLiving().FindByPredicate([SpeciesId](const FEvoSpeciesReading& R) { return R.SpeciesId == SpeciesId; });
}

const FEvoCreature* UEvoCensusSubsystem::FindModel(int32 SpeciesId)
{
	const UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(this);
	const UEvoPortraitSubsystem* Portraits = UEvoPortraitSubsystem::Get(this);
	if (!Simulation || !Portraits) { return nullptr; }
	FModel& Model = Models.FindOrAdd(SpeciesId);
	const FEvoCreature* Kept = Simulation->FindCreature(Model.CreatureId);
	const double Now = FPlatformTime::Seconds();
	if (Kept && Now < Model.Until) { return Kept; }
	const FEvoSpecies* Species = Simulation->FindSpecies(SpeciesId);
	Kept = Species ? Portraits->ChooseModel(*Species) : nullptr;
	Model.CreatureId = Kept ? Kept->Id : INDEX_NONE;
	// Not all of them in the same frame next time.
	Model.Until = Now + 4. + 0.37 * (SpeciesId % 7);
	return Kept;
}

void UEvoCensusSubsystem::Recount()
{
	CountedAt = FPlatformTime::Seconds();
	Living.Reset();
	const auto* Simulation = UEvoSimulationSubsystem::Get(this);
	if (!Simulation || !Simulation->HasWorld()) { return; }
	const TArray<FEvoSpecies>& Species = Simulation->GetAllSpecies();
	Counts.Init(0, Species.Num());
	for (const FEvoCreature& C : Simulation->GetCreatures())
	{
		if (C.bAlive && Counts.IsValidIndex(C.SpeciesId)) { ++Counts[C.SpeciesId]; }
	}
	int32 Total = 0;
	for (int32 Id = 0; Id < Species.Num(); ++Id)
	{
		if (Counts[Id] == 0) { Endangered.Remove(Id); continue; }
		const FEvoSpecies& S = Species[Id];
		FEvoSpeciesReading& Out = Living.AddDefaulted_GetRef();
		Out.SpeciesId = Id;
		Out.Count = Counts[Id];
		Total += Out.Count;
		// The curve kept with the species reaches back over a load. A species just released has none yet.
		const int32 Back = FMath::RoundToInt(Window / FMath::Max(S.HistorySampleInterval, 0.1f));
		const int32 Before = S.PopulationHistory.IsEmpty() ? Out.Count : FMath::RoundToInt(S.PopulationHistory[FMath::Max(0, S.PopulationHistory.Num() - 1 - Back)]);
		Out.Change = Out.Count - Before;
		Out.Trend = FMath::Abs(Out.Change) >= FMath::Max(2.f, Before * SteadyShare) ? FMath::Sign(Out.Change) : 0;

		// The same threshold as the announcement of a lineage in danger. A large herd is only in danger while it falls; leaving takes a real rise.
		const int32 Threshold = S.GetDangerThreshold();
		const bool bFalling = -Out.Change >= FMath::Max(2.f, Before * FallShare);
		const bool bWas = Endangered.Contains(Id);
		Out.bDanger = bWas ? Out.Count < Threshold * 1.25f && (Out.Count < FewAnimals * 1.25f || bFalling)
			: Out.Count < Threshold && Out.Count < S.PeakPopulation && (Out.Count < FewAnimals || bFalling);
		if (Out.bDanger) { Endangered.Add(Id); }
		else { Endangered.Remove(Id); }
	}
	Living.StableSort([](const FEvoSpeciesReading& A, const FEvoSpeciesReading& B) { return A.Count > B.Count; });
	BestSpecies = FMath::Max(BestSpecies, Living.Num());
	BestIndividuals = FMath::Max(BestIndividuals, Total);
}

void UEvoCensusSubsystem::Sample()
{
	const auto* Simulation = UEvoSimulationSubsystem::Get(this);
	if (!Simulation || !Simulation->HasWorld()) { return; }
	FSample Now;
	Now.Time = Simulation->GetSimTime();
	Now.Individuals = Simulation->GetTotalPopulation();
	for (const FEvoSpecies& S : Simulation->GetAllSpecies())
	{
		Now.Extinctions += S.bExtinct;
		// Conceptions that did not develop are not deaths of the living (phase 7B).
		for (int32 Cause = 0; Cause < S.DeathsByCause.Num(); ++Cause) { Now.Deaths += Cause == EvoDeath::Development() ? 0 : S.DeathsByCause[Cause]; }
	}
	// The births of a species include its founders; those of the biomes only count the young of a parent.
	for (const int32 Births : Simulation->GetHabitatMeasures().BiomeBirths) { Now.Births += Births; }
	for (const float Stock : Simulation->GetBiomass()) { Now.Grass += Stock; }
	BestIndividuals = FMath::Max(BestIndividuals, Now.Individuals);

	// The first reading, then one per second of the planet at most, over the last minute.
	if (!Samples.IsEmpty() && Now.Time < Samples[0].Time) { Samples.Reset(); }
	if (Samples.Num() > 1 && FMath::FloorToInt(Samples.Last().Time) == FMath::FloorToInt(Now.Time)) { Samples.Last() = Now; }
	else { Samples.Add(Now); }
	while (Samples.Num() > 2 && Samples[0].Time < Now.Time - Window) { Samples.RemoveAt(0, 1, EAllowShrinking::No); }
}

FEvoPlanetMinute UEvoCensusSubsystem::GetLastMinute()
{
	Sample();
	FEvoPlanetMinute Out;
	if (Samples.IsEmpty()) { return Out; }
	const FSample &Was = Samples[0], &Now = Samples.Last();
	Out.Seconds = Now.Time - Was.Time;
	Out.Births = Now.Births - Was.Births;
	Out.Deaths = Now.Deaths - Was.Deaths;
	Out.Released = Now.Individuals - Was.Individuals - Out.Births + Out.Deaths;
	Out.Extinctions = Now.Extinctions - Was.Extinctions;
	Out.GrassBefore = float(Was.Grass);
	Out.GrassNow = float(Now.Grass);
	return Out;
}

int32 UEvoCensusSubsystem::GetBestSpecies() const
{
	const auto* Simulation = UEvoSimulationSubsystem::Get(this);
	return FMath::Max(BestSpecies, Simulation ? Simulation->GetResearch().BestSpecies : 0);
}

int32 UEvoCensusSubsystem::GetBestIndividuals() const
{
	const auto* Simulation = UEvoSimulationSubsystem::Get(this);
	return FMath::Max(BestIndividuals, Simulation ? Simulation->GetResearch().BestIndividuals : 0);
}
