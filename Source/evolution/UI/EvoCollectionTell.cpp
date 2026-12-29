// Evolution — what the collection says.

#include "UI/EvoCollectionTell.h"
#include "UI/EvoCensusSubsystem.h"
#include "Narrative/EvoNames.h"
#include "UI/EvoPageText.h"
#include "Simulation/EvoChronicleDefinition.h"
#include "Simulation/EvoSimulationSubsystem.h"

#define LOCTEXT_NAMESPACE "EvoCollection"

int32 EvoCollectionTell::Alive(const UObject* WorldContext, const FEvoSpecies& Species)
{
	UEvoCensusSubsystem* Census = Species.bExtinct ? nullptr : UEvoCensusSubsystem::Get(WorldContext);
	const FEvoSpeciesReading* Reading = Census ? Census->Find(Species.Id) : nullptr;
	return Reading ? Reading->Count : 0;
}

TArray<int32> EvoCollectionTell::Species(const UObject* WorldContext, const UEvoSimulationSubsystem& Simulation)
{
	// A species whose last animal has just died is gone, even before the simulation writes it down.
	struct FOne { int32 Id = INDEX_NONE; int32 Alive = 0; float End = 0.f; };
	TArray<FOne> All;
	for (const FEvoSpecies& S : Simulation.GetAllSpecies()) { All.Add({ S.Id, Alive(WorldContext, S), S.bExtinct ? S.ExtinctTime : Simulation.GetSimTime() }); }
	All.Sort([](const FOne& A, const FOne& B) { return A.Alive != B.Alive ? A.Alive > B.Alive : A.Alive == 0 && A.End != B.End ? A.End > B.End : A.Alive == 0 ? A.Id > B.Id : A.Id < B.Id; });
	TArray<int32> Out;
	for (const FOne& One : All) { Out.Add(One.Id); }
	return Out;
}

FText EvoCollectionTell::Life(const UObject* WorldContext, const FEvoSpecies& Species)
{
	if (const int32 Number = Alive(WorldContext, Species); Number > 0) { return FText::Format(LOCTEXT("Alive", "{0} alive"), Number); }
	const UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(WorldContext);
	const float End = Species.bExtinct || !Simulation ? Species.ExtinctTime : Simulation->GetSimTime();
	const int32 From = FMath::FloorToInt(Species.FoundedTime / 60.f), To = FMath::FloorToInt(End / 60.f);
	return From == To ? FText::Format(LOCTEXT("OneMinute", "minute {0}"), To) : FText::Format(LOCTEXT("Minutes", "minutes {0} to {1}"), From, To);
}

TArray<FEvoHero> EvoCollectionTell::Heroes(const UEvoSimulationSubsystem& Simulation)
{
	constexpr int32 Kinds = int32(EEvoSpecimenKind::Prolific) + 1;
	struct FBest { const FEvoSpecies* Species = nullptr; const FEvoSpecimenRecord* Record = nullptr; const FEvoCreature* Living = nullptr; float Value = 0.f; };
	FBest Best[Kinds];
	for (const FEvoSpecies& S : Simulation.GetAllSpecies())
	{
		for (const FEvoSpecimenRecord& R : S.Specimens)
		{
			// The last of a species still alive is only the last one that died.
			if (R.CreatureId == INDEX_NONE || int32(R.Kind) >= Kinds || (R.Kind == EEvoSpecimenKind::Last && !S.bExtinct)) { continue; }
			FBest& B = Best[int32(R.Kind)];
			const bool bBetter = !B.Record || (R.Kind == EEvoSpecimenKind::First ? R.BirthTime < B.Record->BirthTime || (R.BirthTime == B.Record->BirthTime && R.CreatureId < B.Record->CreatureId)
				: R.Kind == EEvoSpecimenKind::Last ? S.ExtinctTime > B.Species->ExtinctTime : R.Value > B.Value);
			if (bBetter) { B = { &S, &R, nullptr, R.Value }; }
		}
	}
	FBest &Oldest = Best[int32(EEvoSpecimenKind::Oldest)], &Prolific = Best[int32(EEvoSpecimenKind::Prolific)];
	for (const FEvoCreature& C : Simulation.GetCreatures())
	{
		if (!C.bAlive) { continue; }
		if (C.Age > Oldest.Value) { Oldest = { Simulation.FindSpecies(C.SpeciesId), nullptr, &C, C.Age }; }
		if (C.Offspring > Prolific.Value) { Prolific = { Simulation.FindSpecies(C.SpeciesId), nullptr, &C, float(C.Offspring) }; }
	}

	TArray<FEvoHero> Out;
	for (const EEvoSpecimenKind Kind : { EEvoSpecimenKind::Oldest, EEvoSpecimenKind::Prolific, EEvoSpecimenKind::Largest, EEvoSpecimenKind::Fastest, EEvoSpecimenKind::First, EEvoSpecimenKind::Last })
	{
		const FBest& B = Best[int32(Kind)];
		if (!B.Species || (!B.Record && !B.Living)) { continue; }
		FEvoHero& Hero = Out.AddDefaulted_GetRef();
		Hero.Kind = Kind;
		Hero.CreatureId = B.Living ? B.Living->Id : B.Record->CreatureId;
		Hero.SpeciesId = B.Species->Id;
		Hero.Archetype = B.Species->Archetype;
		Hero.Generation = B.Living ? B.Living->Generation : B.Record->Generation;
		Hero.Value = B.Value;
		Hero.bAlive = B.Living || Simulation.FindCreature(Hero.CreatureId);
		if (!Hero.bAlive) { Hero.Genome = B.Record->Genome; Hero.DeathCause = B.Record->DeathCause; }
		Hero.Name = EvoNames::Of(Hero.CreatureId);
		switch (Kind)
		{
		case EEvoSpecimenKind::Oldest:
			Hero.Line = FText::Format(Hero.bAlive ? LOCTEXT("OldestSoFar", "The longest life, {0} s so far") : LOCTEXT("Oldest", "The longest life, {0} s"), FMath::RoundToInt(B.Value));
			break;
		case EEvoSpecimenKind::Prolific:
		{
			int32 Living = 0;
			for (const FEvoCreature& C : Simulation.GetCreatures()) { Living += C.bAlive && (C.ParentId == Hero.CreatureId || C.OtherParentId == Hero.CreatureId); }
			Hero.Line = Living > 0 ? FText::Format(LOCTEXT("ProlificAlive", "{0} young, {1} alive"), FMath::RoundToInt(B.Value), Living) : FText::Format(LOCTEXT("ProlificGone", "{0} young, all gone"), FMath::RoundToInt(B.Value));
			break;
		}
		case EEvoSpecimenKind::Largest: Hero.Line = FText::Format(LOCTEXT("Largest", "The largest, mass {0}"), EvoPageText::Rounded(B.Value, 2)); break;
		case EEvoSpecimenKind::Fastest: Hero.Line = FText::Format(LOCTEXT("Fastest", "The fastest, {0} cells/s"), EvoPageText::Rounded(B.Value, 2)); break;
		case EEvoSpecimenKind::First: Hero.Line = LOCTEXT("VeryFirst", "The very first on the planet"); break;
		default: Hero.Line = FText::Format(LOCTEXT("LastOf", "The last of the {0}"), B.Species->Name); break;
		}
	}
	return Out;
}

TArray<FEvoFirstSeen> EvoCollectionTell::Firsts(const UEvoSimulationSubsystem& Simulation)
{
	TArray<FEvoFirstSeen> Out;
	const UEvoChronicleDefinition* Definition = Simulation.GetChronicleDefinition();
	if (!Definition) { return Out; }
	for (const FEvoFirstDefinition& First : Definition->Firsts)
	{
		FEvoFirstSeen& Seen = Out.AddDefaulted_GetRef();
		Seen.What = &First;
		if (const FEvoFirstRecord* Record = Simulation.GetChronicle().Firsts.FindByPredicate([&First](const FEvoFirstRecord& R) { return R.Id == First.Id; }))
		{
			Seen.EventId = Record->EventId;
			Seen.Time = FMath::Max(Record->Time, 0.f);
		}
	}
	return Out;
}

#undef LOCTEXT_NAMESPACE
