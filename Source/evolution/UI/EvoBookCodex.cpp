// Evolution — the book of the planet: codex of the species, living or not, and their remarkable specimens.

#include "UI/EvoBookWidget.h"
#include "UI/EvoBookText.h"
#include "UI/EvoCensusSubsystem.h"
#include "Core/EvoPlayerController.h"
#include "Creatures/EvoSpeciesArchetype.h"
#include "Ecology/EvoFoodResource.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Narrative/EvoChronicleDefinition.h"
#include "Narrative/EvoJournalSubsystem.h"
#include "Simulation/EvoBiomeSet.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoSimulationSubsystem.h"

#define LOCTEXT_NAMESPACE "EvoBook"

using namespace EvoBookText;

namespace
{
	FText SpecimenTitle(EEvoSpecimenKind Kind)
	{
		switch (Kind)
		{
		case EEvoSpecimenKind::First: return LOCTEXT("SpecimenFirst", "First representative");
		case EEvoSpecimenKind::Last: return LOCTEXT("SpecimenLast", "Last representative");
		case EEvoSpecimenKind::Oldest: return LOCTEXT("SpecimenOldest", "Longest life");
		case EEvoSpecimenKind::Largest: return LOCTEXT("SpecimenLargest", "Largest body");
		case EEvoSpecimenKind::Fastest: return LOCTEXT("SpecimenFastest", "Fastest");
		default: return LOCTEXT("SpecimenProlific", "Most children");
		}
	}

	FText SpecimenRecord(const FEvoSpecimenRecord& S)
	{
		switch (S.Kind)
		{
		case EEvoSpecimenKind::Oldest: return FText::Format(LOCTEXT("RecordAge", "{0} s"), FMath::RoundToInt(S.Value));
		case EEvoSpecimenKind::Largest: return FText::Format(LOCTEXT("RecordMass", "mass {0}"), Rounded(S.Value, 2));
		case EEvoSpecimenKind::Fastest: return FText::Format(LOCTEXT("RecordSpeed", "{0} cells/s"), Rounded(S.Value, 2));
		case EEvoSpecimenKind::Prolific: return FText::Format(LOCTEXT("RecordChildren", "{0} {0}|plural(one=child,other=children)"), FMath::RoundToInt(S.Value));
		default: return FText::Format(LOCTEXT("RecordGeneration", "generation {0}"), S.Generation);
		}
	}
}

void UEvoBookWidget::ReadCodex()
{
	const UEvoSimulationSubsystem* Sim = GetSimulation();
	const TArray<FEvoSpecies>& All = Sim->GetAllSpecies();
	// The same count as the portraits of the bottom line.
	UEvoCensusSubsystem* Census = UEvoCensusSubsystem::Get(this);
	auto Alive = [Census](int32 Id) { const FEvoSpeciesReading* Reading = Census ? Census->Find(Id) : nullptr; return Reading ? Reading->Count : 0; };
	const int32 Living = Census ? Census->GetLiving().Num() : 0;
	HeadingText = LOCTEXT("CodexTitle", "Living codex");
	SummaryText = FText::Format(LOCTEXT("CodexSummary", "{0} {0}|plural(one=species,other=species) known on this planet · {1} alive · {2} gone"), All.Num(), Living, All.Num() - Living);

	TArray<int32> Order;
	for (const FEvoSpecies& S : All) { Order.Add(S.Id); }
	Order.Sort([&](int32 A, int32 B)
	{
		return All[A].bExtinct != All[B].bExtinct ? !All[A].bExtinct : Alive(A) != Alive(B) ? Alive(A) > Alive(B) : A < B;
	});
	for (const int32 Id : Order)
	{
		FEntry& Entry = Entries.AddDefaulted_GetRef();
		Entry.Id = Id;
		Entry.Label = All[Id].bExtinct ? FText::Format(LOCTEXT("EntryExtinct", "{0} †"), All[Id].Name) : FText::Format(LOCTEXT("EntryLiving", "{0} · {1}"), All[Id].Name, FText::AsNumber(Alive(Id)));
		Entry.Tone = All[Id].bExtinct ? 1 : 0;
	}
	int32& Current = Subjects[static_cast<int32>(EEvoBookPage::Codex)];
	if (!Sim->FindSpecies(Current)) { Current = Order.IsEmpty() ? INDEX_NONE : Order[0]; SpecimenShown = INDEX_NONE; }
	if (const FEvoSpecies* S = Sim->FindSpecies(Current)) { ReadSpecies(*S); }
}

void UEvoBookWidget::ReadSpecies(const FEvoSpecies& S)
{
	const UEvoSimulationSubsystem* Sim = GetSimulation();
	const UEvoGenomeConfig* Genome = Sim->GetGenomeConfig();
	const UEvoSpeciesArchetype* Kind = Sim->GetArchetype(S.Archetype);
	const FEvoSpecimenRecord* Specimen = S.Specimens.IsValidIndex(SpecimenShown) ? &S.Specimens[SpecimenShown] : nullptr;
	// Portraits: the first form and the latest one, or the chosen specimen. Always redrawn from genomes.
	if (Specimen) { Portraits.Add(Specimen->Genome); }
	else
	{
		Portraits.Add(S.TypeSpecimen.CreatureId != INDEX_NONE ? S.TypeSpecimen.Genome : S.FounderGenome);
		if (S.AncestorForms.Num() > 0) { Portraits.Add(S.AncestorForms.Last().MeanGenome); }
	}

	if (Specimen)
	{
		Write(ELine::Title, SpecimenTitle(Specimen->Kind));
		TArray<FText> Facts = { FText::Format(LOCTEXT("SpecimenId", "no. {0}"), EvoBookText::Id(Specimen->CreatureId)), SpecimenRecord(*Specimen), FText::Format(LOCTEXT("SpecimenBorn", "born at {0}"), At(Specimen->BirthTime)) };
		if (Specimen->Biome != INDEX_NONE) { Facts.Add(Sim->GetBiomeSet()->GetBiomeName(static_cast<EEvoBiome>(Specimen->Biome))); }
		Write(ELine::Body, Joined(Facts));
		Write(ELine::Body, FText::Format(LOCTEXT("SpecimenBody", "Mass {0}, speed {1} cells/s, {2} s old when recorded."), Rounded(Specimen->Mass, 2), Rounded(Specimen->Speed, 2), FMath::RoundToInt(Specimen->Age)));
		if (Specimen->DeathCause != INDEX_NONE) { Write(ELine::Body, FText::Format(LOCTEXT("SpecimenDeath", "Died of: {0}."), Sim->GetDeathCauseName(Specimen->DeathCause))); }
		// Why it stands out: the genes furthest from those of the founders.
		TArray<int32> Order;
		for (int32 G = 0; G < Genome->NumGenes(); ++G) { Order.Add(G); }
		Order.StableSort([&](int32 A, int32 B) { return FMath::Abs(Specimen->Genome.Genes[A] - S.FounderGenome.Genes[A]) > FMath::Abs(Specimen->Genome.Genes[B] - S.FounderGenome.Genes[B]); });
		TArray<FText> Apart;
		for (int32 I = 0; I < FMath::Min(5, Order.Num()); ++I)
		{
			if (FMath::Abs(Specimen->Genome.Genes[Order[I]] - S.FounderGenome.Genes[Order[I]]) < 0.02f) { break; }
			Apart.Add(FText::Format(LOCTEXT("GeneMoved", "{0} {1} → {2}"), Genome->Genes[Order[I]].DisplayName, FText::AsPercent(S.FounderGenome.Genes[Order[I]]), FText::AsPercent(Specimen->Genome.Genes[Order[I]])));
		}
		if (!Apart.IsEmpty()) { Write(ELine::Body, FText::Format(LOCTEXT("SpecimenApart", "Furthest from the founders: {0}."), Joined(Apart))); }
	}

	Write(ELine::Title, S.bExtinct ? FText::Format(LOCTEXT("SpeciesExtinctTitle", "{0} †"), S.Name) : S.Name);
	if (const UEvoChronicleDefinition* Definition = Sim->GetChronicleDefinition())
	{
		for (const TPair<int32, float>& Title : Sim->GetSpeciesTitles(S.Id))
		{
			const FEvoTitleDefinition& T = Definition->Titles[Title.Key];
			Write(ELine::Accent, FText::Format(LOCTEXT("SpeciesTitle", "« {0} » · {1}"), T.Title, FText::Format(T.Record, FMath::RoundToInt(Title.Value))));
		}
	}
	Write(ELine::Body, Joined({ Kind ? Kind->DisplayName : FText::GetEmpty(), S.bExtinct ? FText::Format(LOCTEXT("SpeciesSpan", "lived from {0} to {1}"), At(S.FoundedTime), At(S.ExtinctTime)) : FText::Format(LOCTEXT("SpeciesSince", "since {0}"), At(S.FoundedTime)),
		FText::Format(LOCTEXT("SpeciesGenerations", "generations {0} to {1}"), S.FoundedGeneration, S.MaxGeneration) }));

	Write(ELine::Title, LOCTEXT("CodexLineage", "Lineage"));
	const FEvoSpecies* Parent = Sim->FindSpecies(S.ParentSpeciesId);
	Write(ELine::Body, Parent ? FText::Format(LOCTEXT("CodexParent", "Split from {0}. {1}"), Parent->Name, S.DescribeSplit()) : LOCTEXT("CodexRoot", "First of its lineage: placed on the planet."));
	TArray<FText> Daughters;
	for (const int32 Id : Sim->GetDaughterSpecies(S.Id)) { Daughters.Add(Sim->FindSpecies(Id)->bExtinct ? FText::Format(LOCTEXT("EntryExtinct", "{0} †"), Sim->FindSpecies(Id)->Name) : Sim->FindSpecies(Id)->Name); }
	Write(ELine::Body, Daughters.IsEmpty() ? LOCTEXT("CodexNoDaughter", "No daughter species.") : FText::Format(LOCTEXT("CodexDaughters", "Daughter species: {0}"), Joined(Daughters)));

	Write(ELine::Title, LOCTEXT("CodexHabitats", "Habitats and diet"));
	TArray<FText> Lands, Layers;
	for (int32 B = 0; B < EvoBiomeCount; ++B) { if (S.ColonizedBiomes & (1 << B)) { Lands.Add(Sim->GetBiomeSet()->GetBiomeName(static_cast<EEvoBiome>(B))); } }
	for (int32 L = 0; L < EvoLayerCount; ++L) { if ((S.ColonizedLayers & (1 << L)) && Sim->Habitat(L)) { Layers.Add(Sim->Habitat(L)->Name); } }
	Write(ELine::Body, Lands.IsEmpty() ? LOCTEXT("CodexNoLand", "Settled nowhere for long.") : FText::Format(LOCTEXT("CodexLands", "Settled in: {0}"), Joined(Lands)));
	if (!Layers.IsEmpty()) { Write(ELine::Body, FText::Format(LOCTEXT("CodexLayers", "Lived in: {0}"), Joined(Layers))); }
	TArray<FText> Foods;
	for (int32 F = 0; F < Sim->GetNumFoods(); ++F) { if (S.KnownFoods > 0 && (S.KnownFoods & (1 << F))) { Foods.Add(Sim->GetFood(F)->DisplayName); } }
	if (S.KnownFoods > 0 && (S.KnownFoods & (1 << Sim->GetNumFoods()))) { Foods.Add(LOCTEXT("CodexHunting", "Hunting")); }
	Write(ELine::Body, Foods.IsEmpty() ? LOCTEXT("CodexNoFood", "No food measured yet.") : FText::Format(LOCTEXT("CodexFoods", "Drew a real part of its energy from: {0}"), Joined(Foods)));

	ReadBiology(S);

	Write(ELine::Title, LOCTEXT("CodexTraits", "Traits"));
	TArray<int32> Genes;
	for (int32 G = 0; G < Genome->NumGenes(); ++G) { Genes.Add(G); }
	Genes.StableSort([&](int32 A, int32 B) { return FMath::Abs(S.GeneMean.Values[A] - S.FounderGenome.Genes[A]) > FMath::Abs(S.GeneMean.Values[B] - S.FounderGenome.Genes[B]); });
	TArray<FText> Moved;
	for (int32 I = 0; I < FMath::Min(6, Genes.Num()); ++I)
	{
		if (FMath::Abs(S.GeneMean.Values[Genes[I]] - S.FounderGenome.Genes[Genes[I]]) < 0.02f) { break; }
		Moved.Add(FText::Format(LOCTEXT("GeneMoved", "{0} {1} → {2}"), Genome->Genes[Genes[I]].DisplayName, FText::AsPercent(S.FounderGenome.Genes[Genes[I]]), FText::AsPercent(S.GeneMean.Values[Genes[I]])));
	}
	Write(ELine::Body, Moved.IsEmpty() ? LOCTEXT("CodexUnchanged", "Still close to its founders.") : FText::Format(LOCTEXT("CodexMoved", "Since its founders: {0}"), Joined(Moved)));

	Write(ELine::Title, LOCTEXT("CodexNumbers", "Numbers"));
	UEvoCensusSubsystem* Census = UEvoCensusSubsystem::Get(this);
	const FEvoSpeciesReading* Now = Census ? Census->Find(S.Id) : nullptr;
	Write(ELine::Body, FText::Format(LOCTEXT("CodexCounts", "{0} alive, {1} at most, {2} births in all"), FText::AsNumber(Now ? Now->Count : 0), FText::AsNumber(FMath::Max(S.PeakPopulation, Now ? Now->Count : 0)), FText::AsNumber(S.TotalBirths)));
	int32 Cause = INDEX_NONE, Most = 0, Deaths = 0;
	for (int32 I = 0; I < S.DeathsByCause.Num(); ++I) { Deaths += S.DeathsByCause[I]; if (S.DeathsByCause[I] > Most) { Most = S.DeathsByCause[I]; Cause = I; } }
	if (Cause != INDEX_NONE) { Write(ELine::Body, FText::Format(LOCTEXT("CodexDeaths", "Main cause of death: {0} ({1} of {2})"), Sim->GetDeathCauseName(Cause), FText::AsNumber(Most), FText::AsNumber(Deaths))); }

	Write(ELine::Title, LOCTEXT("CodexHistory", "History"));
	int32 Told = 0;
	for (int32 I = Sim->GetEvents().Num() - 1; I >= 0 && Told < 8; --I)
	{
		const FEvoEvent& Event = Sim->GetEvents()[I];
		if (!Event.Involves(S.Id) || (Event.Importance == EEvoEventImportance::Minor && Event.Type != EEvoEventType::SpeciesIntroduced)) { continue; }
		Write(ELine::Body, FText::Format(LOCTEXT("HistoryLine", "{0} · {1}"), At(Event.Time), UEvoJournalSubsystem::DescribeSimulationEvent(*Sim, Event)));
		++Told;
	}
	if (Told == 0) { Write(ELine::Dim, LOCTEXT("CodexNoHistory", "Nothing notable so far.")); }

	for (int32 I = 0; I < S.Specimens.Num(); ++I) { Actions.Add({ SpecimenTitle(S.Specimens[I].Kind), TEXT("Specimen"), I, true, SpecimenShown == I }); }
	if (!Specimen) { Actions.Add({ LOCTEXT("SeeGenes", "Genes and curve"), TEXT("Genes"), S.Id }); }
	Actions.Add({ LOCTEXT("SeeAncestors", "Gallery of ancestors"), TEXT("Ancestors"), S.Id });
	if (!S.bExtinct)
	{
		Actions.Add({ LOCTEXT("CompareGroups", "Compare two populations"), TEXT("Compare"), S.Id });
		// The animal followed when it is one of them, otherwise the first one.
		const AEvoPlayerController* Controller = GetEvoController();
		const FEvoCreature* Any = Controller ? Sim->FindCreature(Controller->GetFollowedCreature()) : nullptr;
		if (!Any || Any->SpeciesId != S.Id) { Any = Sim->GetCreatures().FindByPredicate([&S](const FEvoCreature& C) { return C.bAlive && C.SpeciesId == S.Id; }); }
		if (Any) { Actions.Add({ LOCTEXT("MeetOne", "Meet one of them"), TEXT("Life"), Any->Id }); }
	}
}

#undef LOCTEXT_NAMESPACE
