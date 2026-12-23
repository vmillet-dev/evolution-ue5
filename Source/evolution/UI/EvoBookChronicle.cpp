// Evolution — the book of the planet: the chronicle (gestures and what followed, firsts, eras, events and their causes).

#include "UI/EvoBookTextWidget.h"
#include "Core/EvoPlayerController.h"
#include "Narrative/EvoChronicleDefinition.h"
#include "Narrative/EvoJournalSubsystem.h"
#include "Simulation/EvoBiomeSet.h"
#include "Simulation/EvoSimulationSubsystem.h"

#define LOCTEXT_NAMESPACE "EvoBook"

namespace
{
	FText When(float Seconds) { return UEvoJournalSubsystem::FormatSimTime(Seconds); }
	FText Share(float Value) { return FText::AsPercent(FMath::RoundToFloat(Value * 100.f) / 100.f); }
	FText Whole(float Value) { return FText::AsNumber(FMath::RoundToInt(Value)); }

	/** One observation in words: "Grass 62 % → 41 % (rest of the planet 48 % → 47 %)". */
	FText DescribeFollowUp(const UEvoSimulationSubsystem& Sim, const FEvoFollowUp& F)
	{
		auto Change = [&F](const FText& Name, auto Format, bool bWorld)
		{
			const FText Here = FText::Format(LOCTEXT("ChangeHere", "{0} {1} → {2}"), Name, Format(F.Before), Format(F.After));
			return bWorld ? FText::Format(LOCTEXT("ChangeWorld", "{0} (rest of the planet {1} → {2})"), Here, Format(F.WorldBefore), Format(F.WorldAfter)) : Here;
		};
		const bool bWorld = F.WorldBefore != 0.f || F.WorldAfter != 0.f;
		switch (F.Quantity)
		{
		case EEvoTracked::Grass: return Change(LOCTEXT("QuantityGrass", "Grass"), Share, bWorld);
		case EEvoTracked::Trees: return Change(LOCTEXT("QuantityTrees", "Trees"), Share, bWorld);
		case EEvoTracked::Humidity: return Change(LOCTEXT("QuantityMoisture", "Moisture"), Share, bWorld);
		case EEvoTracked::Fertility: return Change(LOCTEXT("QuantityFertility", "Fertility"), Share, bWorld);
		case EEvoTracked::Temperature: return Change(LOCTEXT("QuantityTemperature", "Temperature (°C)"), Whole, bWorld);
		case EEvoTracked::Water: return Change(LOCTEXT("QuantityWater", "Cells under water"), Whole, false);
		case EEvoTracked::Lands: return F.After > F.Before ? Change(LOCTEXT("QuantityCut", "Lands cut off from each other"), Whole, false) : Change(LOCTEXT("QuantityJoined", "Lands joined"), Whole, false);
		case EEvoTracked::Victims: return FText::Format(LOCTEXT("QuantityVictims", "{0} {0}|plural(one=animal,other=animals) killed"), FMath::RoundToInt(F.After));
		case EEvoTracked::Grazers: return Change(LOCTEXT("QuantityGrazers", "Grazers here"), Whole, false);
		case EEvoTracked::Hunters: return Change(LOCTEXT("QuantityHunters", "Hunters here"), Whole, false);
		case EEvoTracked::Event:
		{
			const FEvoEvent* Event = Sim.FindEvent(F.EventId);
			return Event ? UEvoJournalSubsystem::DescribeSimulationEvent(Sim, *Event) : LOCTEXT("EventForgotten", "An event the history no longer holds.");
		}
		default: return FText::GetEmpty();
		}
	}
}

void UEvoBookTextWidget::ReadChronicle()
{
	const UEvoSimulationSubsystem* Sim = GetSimulation();
	const UEvoChronicleDefinition* Definition = Sim->GetChronicleDefinition();
	const FEvoChronicleState& State = Sim->GetChronicle();
	const FEvoEraDefinition* Era = Definition && !State.Eras.IsEmpty() ? Definition->FindEra(State.Eras.Last().Id) : nullptr;
	HeadingText = Era ? FText::Format(LOCTEXT("ChronicleEra", "Chronicle · {0}"), Era->Title) : LOCTEXT("ChronicleTitle", "Chronicle");
	SummaryText = FText::Format(LOCTEXT("ChronicleSummary", "{0} {0}|plural(one=gesture,other=gestures) · {1} {1}|plural(one=first,other=firsts) · {2} {2}|plural(one=era,other=eras) · {3} events kept"),
		State.Interventions.Num(), State.Firsts.Num(), State.Eras.Num(), Sim->GetEvents().Num());

	// Newest first. Filter: 0 everything worth telling, 1 gestures, 2 firsts and eras, 3 life.
	const TArray<FEvoEvent>& Events = Sim->GetEvents();
	for (int32 I = Events.Num() - 1; I >= 0 && Entries.Num() < 120; --I)
	{
		const FEvoEvent& Event = Events[I];
		const bool bGesture = State.Interventions.ContainsByPredicate([&Event](const FEvoIntervention& G) { return G.EventId == Event.Id; });
		const bool bHistory = Event.Type == EEvoEventType::HistoricFirst || Event.Type == EEvoEventType::Era;
		const bool bShown = Filter == 1 ? bGesture : Filter == 2 ? bHistory : Filter == 3 ? !bGesture && !bHistory && Event.Importance != EEvoEventImportance::Minor
			: bGesture || bHistory || Event.Importance != EEvoEventImportance::Minor;
		if (!bShown) { continue; }
		FEntry& Entry = Entries.AddDefaulted_GetRef();
		Entry.Id = Event.Id;
		FText Short;
		switch (Event.Type)
		{
		case EEvoEventType::HistoricFirst: Short = FText::Format(LOCTEXT("EntryFirst", "A first · {0}"), Event.Cause.SourceName); break;
		case EEvoEventType::Era: Short = FText::Format(LOCTEXT("EntryEra", "Era · {0}"), Event.Cause.SourceName); break;
		case EEvoEventType::ResearchMilestone:
		case EEvoEventType::ResearchNode: Short = FText::Format(LOCTEXT("EntryResearch", "Research · {0}"), Event.Cause.SourceName); break;
		default:
			if (bGesture) { Short = FText::Format(LOCTEXT("EntryGesture", "You · {0}"), Event.Cause.SourceName); break; }
			// The first words of the sentence, never cut inside one.
			FString Text = UEvoJournalSubsystem::DescribeSimulationEvent(*Sim, Event).ToString();
			if (Text.Len() > 64)
			{
				const int32 Space = Text.Find(TEXT(" "), ESearchCase::CaseSensitive, ESearchDir::FromEnd, 62);
				Text = Text.Left(Space > 20 ? Space : 62).TrimEnd() + TEXT("…");
			}
			Short = FText::FromString(Text);
		}
		Entry.Label = FText::Format(LOCTEXT("EntryTimed", "{0} · {1}"), When(Event.Time), Short);
		Entry.Tone = bGesture ? 2 : bHistory ? 3 : 0;
	}
	int32& Current = Subjects[static_cast<int32>(EMode::Chronicle)];
	if (!Sim->FindEvent(Current)) { Current = Entries.IsEmpty() ? INDEX_NONE : Entries[0].Id; }

	const FEvoEvent* Event = Sim->FindEvent(Current);
	if (!Event) { Write(ELine::Body, LOCTEXT("ChronicleEmpty", "Nothing to tell yet. Shape the planet or let time run: your gestures, the firsts and the eras are written here.")); }
	else { ReadEvent(*Event); }

	const FText Filters[] = { LOCTEXT("FilterAll", "Everything"), LOCTEXT("FilterGestures", "My gestures"), LOCTEXT("FilterHistory", "Firsts and eras"), LOCTEXT("FilterLife", "Life") };
	for (int32 I = 0; I < 4; ++I) { Actions.Add({ Filters[I], TEXT("Filter"), I, true, Filter == I }); }
}

void UEvoBookTextWidget::ReadEvent(const FEvoEvent& Event)
{
	const UEvoSimulationSubsystem* Sim = GetSimulation();
	const FEvoChronicleState& State = Sim->GetChronicle();
	const FEvoIntervention* Gesture = State.Interventions.FindByPredicate([&Event](const FEvoIntervention& G) { return G.EventId == Event.Id; });
	Write(ELine::Title, Gesture ? FText::Format(LOCTEXT("GestureTitle", "Your gesture · {0}"), Gesture->Label) : UEvoJournalSubsystem::DescribeSimulationEvent(*Sim, Event));

	// Place, date, species and data.
	TArray<FText> Facts = { When(Event.Time) };
	if (Event.Context.Biome != INDEX_NONE && Sim->GetBiomeSet()) { Facts.Add(Sim->GetBiomeSet()->GetBiomeName(static_cast<EEvoBiome>(Event.Context.Biome))); }
	if (Gesture)
	{
		Facts.Add(FText::Format(LOCTEXT("GestureCells", "{0} {0}|plural(one=cell,other=cells)"), Gesture->Cells.Num()));
		if (Gesture->Strokes > 1) { Facts.Add(FText::Format(LOCTEXT("GestureStrokes", "{0} strokes"), Gesture->Strokes)); }
	}
	Facts.Add(FText::Format(LOCTEXT("EventWorld", "{0} {0}|plural(one=animal,other=animals) and {1} {1}|plural(one=species,other=species) on the planet"), Event.Context.TotalPopulation, Event.Context.LivingSpecies));
	Write(ELine::Dim, FText::Join(FText::FromString(TEXT(" · ")), Facts));
	for (const FEvoEventSpecies& Who : Event.Species)
	{
		const FEvoSpecies* Species = Sim->FindSpecies(Who.SpeciesId);
		if (!Species) { continue; }
		Write(ELine::Body, Who.Count > 0 ? FText::Format(LOCTEXT("EventSpeciesCount", "{0}: {1} concerned"), Species->Name, Who.Count) : Species->Name);
	}

	// Chain of causes, in both directions.
	if (const FEvoEvent* Origin = Event.Cause.EventId != INDEX_NONE ? Sim->FindEvent(Event.Cause.EventId) : nullptr)
	{
		Write(ELine::Title, LOCTEXT("FollowsFrom", "Follows from"));
		Write(ELine::Body, FText::Format(LOCTEXT("TimedSentence", "{0} · {1}"), When(Origin->Time), UEvoJournalSubsystem::DescribeSimulationEvent(*Sim, *Origin)));
		Actions.Add({ LOCTEXT("GoToCause", "Go to its cause"), TEXT("Event"), Origin->Id });
	}
	if (Gesture) { ReadGesture(*Gesture); }
	else
	{
		bool bTitle = false;
		int32 First = INDEX_NONE;
		for (const FEvoEvent& Other : Sim->GetEvents())
		{
			if (Other.Cause.EventId != Event.Id || Other.Id == Event.Id) { continue; }
			if (!bTitle) { Write(ELine::Title, LOCTEXT("LedTo", "Led to")); bTitle = true; First = Other.Id; }
			Write(ELine::Body, FText::Format(LOCTEXT("TimedSentence", "{0} · {1}"), When(Other.Time), UEvoJournalSubsystem::DescribeSimulationEvent(*Sim, Other)));
		}
		if (First != INDEX_NONE) { Actions.Add({ LOCTEXT("GoToEffect", "Go to its effect"), TEXT("Event"), First }); }
	}
	if (Event.Context.Cell != INDEX_NONE) { Actions.Insert({ LOCTEXT("SeePlace", "See the place"), TEXT("Place"), Event.Context.Cell }, 0); }
	const int32 Subject = Event.Species.IsEmpty() ? INDEX_NONE : Event.Species[0].SpeciesId;
	if (Sim->FindSpecies(Subject)) { Actions.Add({ LOCTEXT("OpenCodex", "Its page in the codex"), TEXT("Codex"), Subject }); }
}

void UEvoBookTextWidget::ReadGesture(const FEvoIntervention& Gesture)
{
	const UEvoSimulationSubsystem* Sim = GetSimulation();
	const UEvoChronicleDefinition* Definition = Sim->GetChronicleDefinition();
	const FText Titles[] = { LOCTEXT("LinkEstablished", "Established by the planet's own rules"), LOCTEXT("LinkHypothesis", "Hypotheses: same place, same moment"), LOCTEXT("LinkContemporary", "Only at the same time") };
	const FText Help[] = { FText::GetEmpty(), LOCTEXT("HypothesisHelp", "The rest of the planet did not change as much. Repeat the gesture elsewhere, or compare two places, to find out."), LOCTEXT("ContemporaryHelp", "It also happened elsewhere, or like everywhere else: nothing points at your gesture.") };
	for (int32 Kind = 0; Kind < 3; ++Kind)
	{
		bool bTitle = false;
		for (const FEvoFollowUp& F : Gesture.FollowUps)
		{
			if (static_cast<int32>(F.Certainty) != Kind) { continue; }
			if (!bTitle)
			{
				Write(ELine::Title, Titles[Kind]);
				if (!Help[Kind].IsEmpty()) { Write(ELine::Dim, Help[Kind]); }
				bTitle = true;
			}
			const float Delay = F.Time - Gesture.Time;
			Write(Kind == 0 ? ELine::Accent : ELine::Body, FText::Format(LOCTEXT("FollowUpTimed", "{0} · {1}"),
				Delay < 1.f ? LOCTEXT("AtOnce", "at once") : FText::Format(LOCTEXT("AfterDelay", "after {0} s"), FMath::RoundToInt(Delay)), DescribeFollowUp(*Sim, F)));
		}
	}
	if (Gesture.FollowUps.IsEmpty()) { Write(ELine::Body, LOCTEXT("NothingYet", "Nothing noticeable so far.")); }
	if (Definition && Definition->Looks.IsValidIndex(Gesture.Looks))
	{
		Write(ELine::Dim, FText::Format(LOCTEXT("NextLook", "The place is looked at again {0} s after the gesture ({1} s from now)."), FMath::RoundToInt(Definition->Looks[Gesture.Looks]),
			FMath::Max(0, FMath::RoundToInt(Gesture.Time + Definition->Looks[Gesture.Looks] - Sim->GetSimTime()))));
	}
	else { Write(ELine::Dim, LOCTEXT("WindowClosed", "The window of observation is closed.")); }
}

#undef LOCTEXT_NAMESPACE
