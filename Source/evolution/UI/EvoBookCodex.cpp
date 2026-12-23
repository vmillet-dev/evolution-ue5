// Evolution — the book of the planet: codex of the species, living or not, and their remarkable specimens.

#include "UI/EvoBookTextWidget.h"
#include "UI/EvoBookText.h"
#include "UI/EvoCensusSubsystem.h"
#include "Simulation/EvoSimulationSubsystem.h"

#define LOCTEXT_NAMESPACE "EvoBook"

using namespace EvoBookText;

void UEvoBookTextWidget::ReadCodex()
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
	Write(ELine::Body, LOCTEXT("CodexHelp", "Choose a species to open its page."));
}

#undef LOCTEXT_NAMESPACE
