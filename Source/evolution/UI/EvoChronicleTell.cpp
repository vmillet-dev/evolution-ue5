// Evolution — the history of a planet in words.

#include "UI/EvoChronicleTell.h"
#include "UI/EvoNewsSubsystem.h"
#include "UI/EvoPageText.h"
#include "UI/EvoSpeciesTell.h"
#include "Narrative/EvoTell.h"
#include "UI/EvoUIStyle.h"
#include "Simulation/EvoChronicleDefinition.h"
#include "Narrative/EvoJournalSubsystem.h"
#include "Powers/EvoPowerDefinition.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Engine/Texture2D.h"

#define LOCTEXT_NAMESPACE "EvoChronicleWords"

namespace EvoStoryWords
{
	static UTexture2D* Sign(const TCHAR* Name) { return UEvoUIStyle::Get().FindSign(Name); }
	static FText Whole(float Value) { return FText::AsNumber(FMath::RoundToInt(Value)); }
	static FText Share(float Value) { return FText::AsPercent(FMath::RoundToFloat(Value * 100.f) / 100.f); }

	/** The pictogram of the tool of a gesture, by the name it was written under. */
	static UTexture2D* ToolSign(const UObject* WorldContext, const FText& Label)
	{
		const UEvoPowerSubsystem* Powers = UEvoPowerSubsystem::Get(WorldContext);
		if (Powers) { for (const UEvoPowerDefinition* Tool : Powers->GetAvailablePowers()) { if (Tool && Tool->Icon && Tool->DisplayName.EqualTo(Label)) { return Tool->Icon; } } }
		return Sign(TEXT("Hand"));
	}

	static FText Delay(float Seconds)
	{
		return Seconds < 1.f ? LOCTEXT("RightAway", "right away") : Seconds < 90.f ? FText::Format(LOCTEXT("SecondsLater", "{0} s later"), FMath::RoundToInt(Seconds)) : FText::Format(LOCTEXT("MinutesLater", "{0} min later"), EvoPageText::Rounded(Seconds / 60.f, Seconds < 600.f ? 1 : 0));
	}

	static FText Sure(EEvoLinkCertainty Certainty)
	{
		return Certainty == EEvoLinkCertainty::Established ? LOCTEXT("SureWhy", "The rules of the planet link them.")
			: Certainty == EEvoLinkCertainty::Hypothesis ? LOCTEXT("LikelyWhy", "Same place, same moment, and the rest of the planet did not change as much. Do it again elsewhere, or compare two places, to find out.")
			: LOCTEXT("ChanceWhy", "It happened at the same time, elsewhere or like everywhere else.");
	}

	/** An event in a few words, as the news would say it. */
	static bool Say(const UEvoSimulationSubsystem& Sim, const FEvoEvent& Event, FEvoNews& Out)
	{
		if (UEvoNewsSubsystem::Write(Sim, Event, Out) && !Out.Title.IsEmpty()) { return true; }
		Out.Title = UEvoJournalSubsystem::GetEventTitle(Sim, Event);
		Out.Line = FText::GetEmpty();
		Out.SpeciesId = Event.GetSpecies(EEvoEventRole::Subject);
		return !Out.Title.IsEmpty();
	}

	/** A danger by its own pictogram, everything else by the portrait of its species when it has one. */
	static UTexture2D* SignOf(const FEvoEvent& Event, const FEvoNews& News)
	{
		if (News.SpeciesId != INDEX_NONE && !News.bDanger) { return nullptr; }
		const TCHAR* Name = nullptr;
		switch (Event.Type)
		{
		case EEvoEventType::Outbreak:			Name = TEXT("Epidemic"); break;
		case EEvoEventType::PopulationCrash:	Name = TEXT("Down"); break;
		case EEvoEventType::SpeciesIntroduced:	Name = TEXT("Predator"); break;
		case EEvoEventType::ClimateShift:		Name = TEXT("Thermometer"); break;
		case EEvoEventType::PressureShift:
			switch (Event.Cause.Pressure)
			{
			case EEvoSelectionPressure::Food:			Name = TEXT("Hungry"); break;
			case EEvoSelectionPressure::Predation:		Name = TEXT("Predator"); break;
			case EEvoSelectionPressure::Competition:	Name = TEXT("Crowd"); break;
			case EEvoSelectionPressure::Disease:		Name = TEXT("Epidemic"); break;
			case EEvoSelectionPressure::Reproduction:	Name = TEXT("Heart"); break;
			case EEvoSelectionPressure::Catastrophe:	Name = TEXT("Meteor"); break;
			default:									Name = TEXT("Thermometer"); break;
			}
			break;
		default: break;
		}
		return Name ? Sign(Name) : UEvoUIStyle::Get().FindSign(News.Sign);
	}

	/** What the strokes themselves changed, per cell, from the samples kept with the gesture. */
	static float GetStroke(const FEvoIntervention& G, EEvoTracked Quantity)
	{
		const FEvoZoneSample &B = G.Before, &A = G.After;
		const float Change = Quantity == EEvoTracked::Grass ? A.Grass - B.Grass : Quantity == EEvoTracked::Trees ? A.Trees - B.Trees : Quantity == EEvoTracked::Temperature ? A.Temperature - B.Temperature
			: Quantity == EEvoTracked::Humidity ? A.Humidity - B.Humidity : 0.f;
		return Change / FMath::Max(1, A.Cells);
	}

	/** What the zone of a gesture has become. A place that undoes what the gesture did to it recovers: it is not a change of its own. */
	static void Measure(const FEvoIntervention& Gesture, const FEvoFollowUp& F, float Least, FEvoStoryCard& Out)
	{
		const bool bUp = F.After > F.Before;
		const float Stroke = GetStroke(Gesture, F.Quantity);
		const bool bBack = FMath::Abs(Stroke) >= 0.5f * Least && Stroke * (F.After - F.Before) < 0.f;
		struct FWords { FText Up, Down; const TCHAR* Sign; bool bShare; };
		FWords W;
		switch (F.Quantity)
		{
		case EEvoTracked::Grass:		W = { bBack ? LOCTEXT("GrassBack", "The grass has grown back") : LOCTEXT("GrassUp", "The grass has grown"), LOCTEXT("GrassDown", "The grass has drawn back"), TEXT("Grass"), true }; break;
		case EEvoTracked::Trees:		W = { bBack ? LOCTEXT("TreesBack", "The trees have grown back") : LOCTEXT("TreesUp", "Trees have grown"), LOCTEXT("TreesDown", "The trees have thinned out"), TEXT("Forest"), true }; break;
		case EEvoTracked::Temperature:	W = { bBack ? LOCTEXT("WarmBack", "The warmth has come back") : LOCTEXT("WarmUp", "The place has warmed up"), bBack ? LOCTEXT("CoolBack", "The cool has come back") : LOCTEXT("WarmDown", "The place has cooled down"), TEXT("Thermometer"), false }; break;
		case EEvoTracked::Humidity:		W = { bBack ? LOCTEXT("WetBack", "The moisture has come back") : LOCTEXT("WetUp", "The air is wetter"), bBack ? LOCTEXT("DryBack", "The air has dried out again") : LOCTEXT("WetDown", "The air is drier"), TEXT("Drop"), true }; break;
		case EEvoTracked::Fertility:	W = { LOCTEXT("SoilUp", "The soil is richer"), LOCTEXT("SoilDown", "The soil is poorer"), TEXT("Soil"), true }; break;
		case EEvoTracked::Water:		W = { LOCTEXT("SeaUp", "The sea has come in"), LOCTEXT("SeaDown", "Land has come out of the sea"), TEXT("Sea"), false }; break;
		case EEvoTracked::Lands:		W = { LOCTEXT("LandsUp", "A land cut in two"), LOCTEXT("LandsDown", "Lands joined together"), TEXT("FamilyLand"), false }; break;
		case EEvoTracked::Victims:		W = { FText::Format(LOCTEXT("Victims", "{0} {0}|plural(one=animal died,other=animals died)"), FMath::RoundToInt(F.After)), FText::GetEmpty(), TEXT("Carcass"), false }; break;
		case EEvoTracked::Grazers:		W = { LOCTEXT("GrazersUp", "More grazers here"), LOCTEXT("GrazersDown", "Fewer grazers here"), TEXT("FamilyAnimals"), false }; break;
		case EEvoTracked::Hunters:		W = { LOCTEXT("HuntersUp", "More hunters here"), LOCTEXT("HuntersDown", "Fewer hunters here"), TEXT("Predator"), false }; break;
		default: return;
		}
		Out.Title = bUp || F.Quantity == EEvoTracked::Victims ? W.Up : W.Down;
		Out.Sign = Sign(W.Sign);
		const FText From = W.bShare ? Share(F.Before) : Whole(F.Before), To = W.bShare ? Share(F.After) : Whole(F.After);
		if (F.Quantity != EEvoTracked::Victims)
		{
			Out.Line = F.Quantity == EEvoTracked::Temperature ? FText::Format(LOCTEXT("FromToDegrees", "from {0}° to {1}°"), From, To)
				: F.Quantity == EEvoTracked::Water ? FText::Format(LOCTEXT("FromToWater", "cells under water: {0}, then {1}"), From, To) : FText::Format(LOCTEXT("FromTo", "from {0} to {1}"), From, To);
		}
		if (F.WorldBefore != 0.f || F.WorldAfter != 0.f)
		{
			Out.Tip = FText::Format(LOCTEXT("Elsewhere", "On the rest of the planet: {0}, then {1}."), W.bShare ? Share(F.WorldBefore) : Whole(F.WorldBefore), W.bShare ? Share(F.WorldAfter) : Whole(F.WorldAfter));
		}
	}

	/** The rest of a sentence already begun: no capital, unless it is a name. */
	static FText Rest(const UEvoSimulationSubsystem& Sim, const FText& Line)
	{
		const FString Text = Line.ToString();
		for (const FEvoSpecies& S : Sim.GetAllSpecies()) { if (Text.StartsWith(S.Name.ToString())) { return Line; } }
		return EvoTell::Small(Line);
	}

	static FText Told(const FText& A, const FText& B) { return A.IsEmpty() ? B : B.IsEmpty() ? A : FText::Format(LOCTEXT("CommaTwo", "{0}, {1}"), A, B); }
}

using namespace EvoStoryWords;

FText EvoChronicleTell::When(const UEvoSimulationSubsystem& Sim, float Time)
{
	const int32 Minute = FMath::FloorToInt(Time / 60.f), Year = Sim.GetYearAt(Sim.GetStepAt(Time));
	return Year > 1 ? FText::Format(LOCTEXT("YearMinute", "year {0}, minute {1}"), Year, Minute) : FText::Format(LOCTEXT("Minute", "minute {0}"), Minute);
}

int32 EvoChronicleTell::FindMoment(const UEvoSimulationSubsystem& Sim, int32 EventId)
{
	const FEvoEvent* Event = EventId >= 0 ? Sim.FindEvent(EventId) : nullptr;
	if (!Event) { return EventId; }
	const int32 Subject = Event->GetSpecies(EEvoEventRole::Subject);
	return Event->Type == EEvoEventType::Speciation && Sim.FindSpecies(Subject) ? BirthOf(Subject) : Event->Type == EEvoEventType::Extinction && Sim.FindSpecies(Subject) ? EndOf(Subject) : EventId;
}

TArray<FEvoStoryMoment> EvoChronicleTell::GetMoments(const UObject* WorldContext, const UEvoSimulationSubsystem& Sim, EEvoStoryFilter Filter)
{
	TArray<FEvoStoryMoment> Out;
	const FEvoChronicleState& State = Sim.GetChronicle();
	const UEvoChronicleDefinition* Definition = Sim.GetChronicleDefinition();
	const bool bAll = Filter == EEvoStoryFilter::All;
	if (bAll || Filter == EEvoStoryFilter::Gestures)
	{
		for (const FEvoIntervention& G : State.Interventions)
		{
			FEvoStoryMoment& M = Out.AddDefaulted_GetRef();
			M.Id = G.EventId;
			M.Time = G.Time;
			M.Title = G.Label;
			M.Line = EvoTell::Place(Sim, G.Cell);
			M.Sign = ToolSign(WorldContext, G.Label);
			M.bGesture = true;
			M.Weight = 60;
			for (const FEvoFollowUp& F : G.FollowUps) { M.Weight += F.Certainty == EEvoLinkCertainty::Contemporary ? 0 : 6; }
		}
	}
	if (bAll || Filter == EEvoStoryFilter::History)
	{
		for (const FEvoFirstRecord& R : State.Firsts)
		{
			const FEvoFirstDefinition* First = Definition ? Definition->FindFirst(R.Id) : nullptr;
			if (!First) { continue; }
			FEvoStoryMoment& M = Out.AddDefaulted_GetRef();
			M.Id = R.EventId;
			M.Time = R.Time;
			M.Title = EvoTell::Capital(First->Title);
			M.Line = First->Sentence;
			M.Sign = UEvoUIStyle::Get().FindSign(First->Sign);
			if (!M.Sign) { M.Sign = Sign(TEXT("Star")); }
			M.Weight = 55;
			M.bDanger = First->Id == TEXT("MassDeath");
		}
	}
	if (bAll || Filter == EEvoStoryFilter::Life)
	{
		for (const FEvoSpecies& S : Sim.GetAllSpecies())
		{
			if (S.FoundedTime > 1.f)
			{
				FEvoStoryMoment& M = Out.AddDefaulted_GetRef();
				M.Id = BirthOf(S.Id);
				M.Time = S.FoundedTime;
				M.SpeciesId = S.Id;
				const FEvoSpecies* Mother = Sim.FindSpecies(S.ParentSpeciesId);
				M.Title = Mother ? FText::Format(LOCTEXT("Birth", "Birth of the {0}"), S.Name) : FText::Format(LOCTEXT("Arrival", "The {0} arrive"), S.Name);
				M.Line = Mother ? FText::Format(LOCTEXT("BornOf", "Descended from the {0}"), Mother->Name) : FText::GetEmpty();
				M.Weight = S.PeakPopulation > 30 ? 50 : 20;
			}
			if (S.bExtinct)
			{
				FEvoStoryMoment& M = Out.AddDefaulted_GetRef();
				M.Id = EndOf(S.Id);
				M.Time = S.ExtinctTime;
				M.SpeciesId = S.Id;
				M.Title = FText::Format(LOCTEXT("End", "The {0} are gone"), S.Name);
				M.Line = EvoTell::Capital(EvoSpeciesTell::End(Sim, S));
				M.Sign = Sign(TEXT("Carcass"));
				M.bGone = true;
				M.Weight = 45;
			}
		}
	}
	if (bAll || Filter == EEvoStoryFilter::Life)
	{
		for (const FEvoEvent& Event : Sim.GetEvents())
		{
			switch (Event.Type)
			{
			// Told above by something that lasts, or said by the tree of research.
			case EEvoEventType::Speciation: case EEvoEventType::Extinction: case EEvoEventType::Intervention: case EEvoEventType::HistoricFirst: case EEvoEventType::Era:
			case EEvoEventType::ResearchMilestone: case EEvoEventType::ResearchNode: continue;
			case EEvoEventType::SpeciesIntroduced: continue;
			default: break;
			}
			FEvoNews News;
			if (Event.Importance == EEvoEventImportance::Minor || !Say(Sim, Event, News)) { continue; }
			FEvoStoryMoment& M = Out.AddDefaulted_GetRef();
			M.Id = Event.Id;
			M.Time = Event.Time;
			M.Title = News.Title;
			M.Line = News.Line;
			M.SpeciesId = News.SpeciesId;
			// Those that speak of a species show it; a danger keeps its pictogram.
			M.bDanger = News.bDanger;
			M.Sign = SignOf(Event, News);
			if (Event.Cause.Source == TEXT("Comparison")) { M.Sign = Sign(TEXT("Room")); }
			M.Weight = Event.Importance == EEvoEventImportance::Major ? 40 : 25;
		}
	}
	Out.StableSort([](const FEvoStoryMoment& A, const FEvoStoryMoment& B) { return A.Time < B.Time; });
	return Out;
}

bool EvoChronicleTell::Read(const UObject* WorldContext, const UEvoSimulationSubsystem& Sim, int32 Id, FEvoStory& Out)
{
	Out = FEvoStory();
	const FEvoChronicleState& State = Sim.GetChronicle();
	const UEvoChronicleDefinition* Definition = Sim.GetChronicleDefinition();
	auto CardOf = [&](const FEvoEvent& Event, float After, int32 Column, int32 From, EEvoLinkCertainty Certainty)
	{
		FEvoStoryCard Card;
		FEvoNews News;
		Say(Sim, Event, News);
		Card.Title = News.Title;
		Card.Line = Told(Delay(Event.Time - After), Rest(Sim, News.Line));
		Card.Sign = SignOf(Event, News);
		// A first keeps its own name and pictogram: the news tell it through the event that brought it, which is already there.
		const FEvoFirstRecord* Record = Event.Type == EEvoEventType::HistoricFirst ? State.Firsts.FindByPredicate([&Event](const FEvoFirstRecord& F) { return F.EventId == Event.Id; }) : nullptr;
		if (const FEvoFirstDefinition* Known = Record && Definition ? Definition->FindFirst(Record->Id) : nullptr)
		{
			Card.Title = EvoTell::Capital(Known->Title);
			Card.Line = Told(Delay(Event.Time - After), EvoTell::Small(Known->Sentence));
			if (UTexture2D* Own = UEvoUIStyle::Get().FindSign(Known->Sign)) { Card.Sign = Own; }
		}
		Card.SpeciesId = News.SpeciesId;
		Card.Moment = FindMoment(Sim, Event.Id);
		Card.Cell = Event.Context.Cell;
		Card.Certainty = Certainty;
		Card.Column = Column;
		Card.From = From;
		Card.Tip = FText::Format(LOCTEXT("CardTip", "{0}\n{1}"), UEvoJournalSubsystem::DescribeSimulationEvent(Sim, Event), Sure(Certainty));
		return Card;
	};
	/** What came out of an event, then out of that. */
	auto Follow = [&](int32 EventId, float After, int32 Column, int32 From, int32 Most)
	{
		int32 Number = 0;
		for (const FEvoEvent& Other : Sim.GetEvents())
		{
			if (Other.Cause.EventId != EventId || Other.Id == EventId || Number >= Most || Out.Cards.ContainsByPredicate([&](const FEvoStoryCard& C) { return C.Moment == FindMoment(Sim, Other.Id); })) { continue; }
			Out.Cards.Add(CardOf(Other, After, Column, From, EEvoLinkCertainty::Established));
			++Number;
		}
	};
	auto EventOf = [](const FEvoStoryCard& Card, const UEvoSimulationSubsystem& S) -> int32
	{
		if (Card.Moment >= 0) { return Card.Moment; }
		// A birth or an end: its event, if the history still holds it.
		for (const FEvoEvent& E : S.GetEvents()) { if (FindMoment(S, E.Id) == Card.Moment) { return E.Id; } }
		return INDEX_NONE;
	};

	// ---- The birth or the end of a species: its own records
	if (Id <= -10)
	{
		const bool bEnd = (-Id - 10) % 2 == 1;
		const FEvoSpecies* S = Sim.FindSpecies((-Id - 10) / 2);
		if (!S || (bEnd && !S->bExtinct)) { return false; }
		Out.Id = Id;
		Out.SpeciesId = S->Id;
		Out.Time = bEnd ? S->ExtinctTime : S->FoundedTime;
		Out.Kicker = bEnd ? LOCTEXT("KickerEnd", "A species is gone") : S->ParentSpeciesId != INDEX_NONE ? LOCTEXT("KickerBirth", "A species is born") : LOCTEXT("KickerArrival", "New arrivals");
		Out.Title = S->Name;
		const FEvoEvent* Event = nullptr;
		for (const FEvoEvent& E : Sim.GetEvents()) { if (FindMoment(Sim, E.Id) == Id) { Event = &E; } }
		TArray<FText> Facts = { FText::Format(LOCTEXT("Sentence", "{0}."), EvoTell::Capital(When(Sim, Out.Time))) };
		if (bEnd) { Facts.Add(FText::Format(LOCTEXT("EndFacts", "{0}. {1} at their best, {2} generations."), EvoTell::Capital(EvoSpeciesTell::End(Sim, *S)), FText::AsNumber(S->PeakPopulation), FText::AsNumber(S->MaxGeneration))); }
		else
		{
			const FText Split = S->DescribeSplit();
			if (!Split.IsEmpty()) { Facts.Add(Split); }
			Facts.Add(S->bExtinct ? FText::Format(LOCTEXT("BirthGone", "{0} at their best; they are gone today."), FText::AsNumber(S->PeakPopulation)) : FText::Format(LOCTEXT("BirthToday", "{0} alive today."), FText::AsNumber(S->Population)));
		}
		Out.Facts = FText::Join(FText::FromString(TEXT(" ")), Facts);
		if (Event)
		{
			Out.Cell = Event->Context.Cell;
			if (const FEvoEvent* Origin = Event->Cause.EventId != INDEX_NONE ? Sim.FindEvent(Event->Cause.EventId) : nullptr) { FEvoNews News; Out.Cause = FindMoment(Sim, Origin->Id); Out.CauseTitle = Say(Sim, *Origin, News) ? News.Title : FText::GetEmpty(); }
			Follow(Event->Id, Out.Time, 0, INDEX_NONE, 3);
		}
		// Its daughters last as long as it does.
		if (!bEnd)
		{
			for (const int32 Daughter : Sim.GetDaughterSpecies(S->Id))
			{
				const FEvoSpecies* D = Sim.FindSpecies(Daughter);
				if (!D || Out.Cards.Num() >= 6) { continue; }
				FEvoStoryCard& Card = Out.Cards.AddDefaulted_GetRef();
				Card.Title = FText::Format(LOCTEXT("Birth", "Birth of the {0}"), D->Name);
				Card.Line = Delay(D->FoundedTime - Out.Time);
				Card.SpeciesId = D->Id;
				Card.Moment = BirthOf(D->Id);
				Card.Column = Out.Cards.Num() > 3 ? 1 : 0;
				Card.Tip = D->DescribeSplit();
			}
		}
		if (Out.Cards.IsEmpty()) { Out.Note = bEnd ? LOCTEXT("NothingAfterEnd", "Nothing else is known to come from it.") : LOCTEXT("NoDaughter", "No other species has come from them."); }
		return true;
	}

	const FEvoEvent* Event = Sim.FindEvent(Id);
	const FEvoIntervention* Gesture = State.Interventions.FindByPredicate([Id](const FEvoIntervention& G) { return G.EventId == Id; });
	const FEvoFirstRecord* First = State.Firsts.FindByPredicate([Id](const FEvoFirstRecord& F) { return F.EventId == Id; });
	const FEvoEraRecord* Era = State.Eras.FindByPredicate([Id](const FEvoEraRecord& E) { return E.EventId == Id; });
	if (!Event && !Gesture && !First && !Era) { return false; }
	Out.Id = Id;
	Out.Time = Gesture ? Gesture->Time : First ? First->Time : Era ? Era->StartTime : Event->Time;
	Out.Cell = Gesture ? Gesture->Cell : Event ? Event->Context.Cell : INDEX_NONE;
	Out.SpeciesId = Event ? Event->GetSpecies(EEvoEventRole::Subject) : INDEX_NONE;
	Out.bGesture = Gesture != nullptr;
	const FText Place = Out.Cell != INDEX_NONE ? EvoTell::Small(EvoTell::Place(Sim, Out.Cell)) : FText::GetEmpty();
	FText Where = Told(EvoTell::Capital(When(Sim, Out.Time)), Place);

	// ---- A gesture of the player, and what was observed after it
	if (Gesture)
	{
		Out.Kicker = LOCTEXT("KickerGesture", "Your gesture");
		Out.Title = Gesture->Label;
		Where = Told(Where, FText::Format(LOCTEXT("Cells", "{0} {0}|plural(one=cell,other=cells)"), Gesture->Cells.Num()));
		if (Gesture->Strokes > 1) { Where = Told(Where, FText::Format(LOCTEXT("Strokes", "{0} strokes"), Gesture->Strokes)); }
		const int32 There = Gesture->Before.Grazers + Gesture->Before.Hunters;
		Out.Facts = FText::Format(LOCTEXT("GestureFacts", "{0}. {1}"), Where, There > 0 ? FText::Format(LOCTEXT("LivedThere", "{0} {0}|plural(one=animal lived there.,other=animals lived there.)"), There) : LOCTEXT("NobodyThere", "Nobody lived there."));
		TArray<const FEvoFollowUp*> Direct, After;
		// Its own doing: what the strokes changed at once. An event of the same second is only of the same second.
		for (const FEvoFollowUp& F : Gesture->FollowUps) { (F.Time - Gesture->Time < 1.f && F.Quantity != EEvoTracked::Event && F.Certainty == EEvoLinkCertainty::Established ? Direct : After).Add(&F); }
		After.StableSort([](const FEvoFollowUp& A, const FEvoFollowUp& B) { return A.Certainty != B.Certainty ? A.Certainty < B.Certainty : A.Time < B.Time; });
		auto LeastOf = [Definition](EEvoTracked Quantity) { return !Definition ? 0.f : Quantity == EEvoTracked::Temperature ? Definition->DegreesThreshold : Definition->ShareThreshold; };
		auto Add = [&](const FEvoFollowUp& F, int32 Column, int32 From)
		{
			FEvoStoryCard Card;
			const FEvoEvent* Seen = F.Quantity == EEvoTracked::Event ? Sim.FindEvent(F.EventId) : nullptr;
			if (F.Quantity == EEvoTracked::Event && !Seen) { return; }
			if (Seen) { Card = CardOf(*Seen, Gesture->Time, Column, From, F.Certainty); }
			else
			{
				Measure(*Gesture, F, LeastOf(F.Quantity), Card);
				if (Card.Title.IsEmpty()) { return; }
				Card.Line = Told(F.Time - Gesture->Time >= 1.f ? Delay(F.Time - Gesture->Time) : LOCTEXT("RightAway", "right away"), Card.Line);
				Card.Cell = Gesture->Cell;
				Card.Certainty = F.Certainty;
				Card.Column = Column;
				Card.From = From;
				Card.Tip = Card.Tip.IsEmpty() ? Sure(F.Certainty) : FText::Format(LOCTEXT("CardTip", "{0}\n{1}"), Card.Tip, Sure(F.Certainty));
			}
			Out.Cards.Add(MoveTemp(Card));
		};
		// The simulation lists what a stroke did to the sea, the grass and the soil; the air is only in its samples.
		TArray<TPair<EEvoTracked, int32>> Heads;
		for (const EEvoTracked Quantity : { EEvoTracked::Humidity, EEvoTracked::Temperature })
		{
			if (FMath::Abs(GetStroke(*Gesture, Quantity)) < FMath::Max(0.01f, LeastOf(Quantity))) { continue; }
			const float Inverse = 1.f / FMath::Max(1, Gesture->After.Cells);
			const bool bWet = Quantity == EEvoTracked::Humidity;
			FEvoFollowUp Now;
			Now.Quantity = Quantity;
			Now.Time = Gesture->Time;
			Now.Certainty = EEvoLinkCertainty::Established;
			Now.Before = (bWet ? Gesture->Before.Humidity : Gesture->Before.Temperature) * Inverse;
			Now.After = (bWet ? Gesture->After.Humidity : Gesture->After.Temperature) * Inverse;
			Add(Now, 0, INDEX_NONE);
			if (!Out.Cards.IsEmpty()) { Heads.Emplace(Quantity, Out.Cards.Num() - 1); }
		}
		for (const FEvoFollowUp* F : Direct)
		{
			const int32 Before = Out.Cards.Num();
			Add(*F, 0, INDEX_NONE);
			if (Out.Cards.Num() > Before) { Heads.Emplace(F->Quantity, Before); }
		}
		// Without a direct effect, what came later stands in its place. Otherwise it hangs from the one most like it: the same quantity, the weather for the plants, the
		// dead and the pasture for the living.
		auto HeadOf = [&Heads](EEvoTracked Quantity) -> int32
		{
			using EQ = EEvoTracked;
			TArray<EQ, TInlineAllocator<8>> Likes = { Quantity };
			if (Quantity == EQ::Grass || Quantity == EQ::Trees || Quantity == EQ::Fertility) { Likes.Append({ EQ::Humidity, EQ::Temperature, EQ::Fertility, EQ::Water }); }
			else if (Quantity == EQ::Grazers || Quantity == EQ::Hunters || Quantity == EQ::Event) { Likes.Append({ EQ::Victims, EQ::Grass, EQ::Water, EQ::Lands, EQ::Temperature, EQ::Humidity }); }
			else { Likes.Append({ EQ::Water, EQ::Trees }); }
			for (const EQ Like : Likes) { for (const TPair<EQ, int32>& One : Heads) { if (One.Key == Like) { return One.Value; } } }
			return Heads.IsEmpty() ? INDEX_NONE : Heads[0].Value;
		};
		for (const FEvoFollowUp* F : After) { Add(*F, Heads.IsEmpty() ? 0 : 1, HeadOf(F->Quantity)); }
		const int32 Known = Out.Cards.Num();
		for (int32 I = 0; I < Known; ++I) { if (Out.Cards[I].Moment != INDEX_NONE && Out.Cards[I].Column < 2) { if (const int32 Which = EventOf(Out.Cards[I], Sim); Which != INDEX_NONE) { Follow(Which, Gesture->Time, Out.Cards[I].Column + 1, I, 1); } } }
		if (Definition && Definition->Looks.IsValidIndex(Gesture->Looks))
		{
			const FText Next = FText::Format(LOCTEXT("NextLook", "The place is looked at again in {0} s."), FMath::Max(0, FMath::RoundToInt(Gesture->Time + Definition->Looks[Gesture->Looks] - Sim.GetSimTime())));
			Out.Note = Out.Cards.IsEmpty() ? FText::Format(LOCTEXT("TwoSentences", "{0} {1}"), LOCTEXT("NothingYet", "Nothing to notice yet."), Next) : Next;
		}
		else { Out.Note = Out.Cards.IsEmpty() ? LOCTEXT("NothingAtAll", "Nothing was noticed. The place is no longer observed.") : LOCTEXT("LooksOver", "The place is no longer observed."); }
		return true;
	}

	// ---- A first, an era, any other event
	if (First)
	{
		const FEvoFirstDefinition* What = Definition ? Definition->FindFirst(First->Id) : nullptr;
		Out.Kicker = LOCTEXT("KickerFirst", "A first on this planet");
		Out.Title = What ? EvoTell::Capital(What->Title) : FText::FromName(First->Id);
		Out.Facts = FText::Format(LOCTEXT("GestureFacts", "{0}. {1}"), Where, What ? What->Sentence : FText::GetEmpty());
	}
	else if (Era)
	{
		const FEvoEraDefinition* What = Definition ? Definition->FindEra(Era->Id) : nullptr;
		Out.Kicker = LOCTEXT("KickerEra", "An era begins");
		Out.Title = What ? What->Title : FText::FromName(Era->Id);
		Out.Facts = FText::Format(LOCTEXT("GestureFacts", "{0}. {1}"), Where, What ? FText::Format(What->Reason, What->bShare ? Share(Era->Value) : Whole(Era->Value)) : FText::GetEmpty());
	}
	else
	{
		FEvoNews News;
		Say(Sim, *Event, News);
		Out.Kicker = UEvoJournalSubsystem::GetEventTitle(Sim, *Event);
		Out.Title = News.Title;
		// Its whole sentence, cause and consequence included.
		Out.Facts = FText::Format(LOCTEXT("GestureFacts", "{0}. {1}"), Where, UEvoJournalSubsystem::DescribeSimulationEvent(Sim, *Event));
	}
	if (Event)
	{
		TArray<FText> Who;
		for (const FEvoEventSpecies& One : Event->Species) { const FEvoSpecies* S = Sim.FindSpecies(One.SpeciesId); if (S && One.Count > 0) { Who.Add(FText::Format(LOCTEXT("Concerned", "{0}: {1}"), S->Name, One.Count)); } }
		if (Who.Num() > 1) { Out.Facts = FText::Format(LOCTEXT("FactsWho", "{0} {1}."), Out.Facts, EvoPageText::Commas(Who)); }
		// A first speaks of the event that made it: what led to that one, and what came out of it.
		const FEvoEvent* Origin = Event->Cause.EventId != INDEX_NONE ? Sim.FindEvent(Event->Cause.EventId) : nullptr;
		if (Origin) { FEvoNews News; Out.Cause = FindMoment(Sim, Origin->Id); Out.CauseTitle = Say(Sim, *Origin, News) ? News.Title : FText::GetEmpty(); if (Out.Cell == INDEX_NONE) { Out.Cell = Origin->Context.Cell; } if (Out.SpeciesId == INDEX_NONE) { Out.SpeciesId = Origin->GetSpecies(EEvoEventRole::Subject); } }
		Follow(Event->Id, Out.Time, 0, INDEX_NONE, 3);
		if (First && Origin) { Follow(Origin->Id, Out.Time, 0, INDEX_NONE, 3 - FMath::Min(3, Out.Cards.Num())); Out.Cards.RemoveAll([Id](const FEvoStoryCard& C) { return C.Moment == Id; }); }
		for (int32 Column = 0; Column < 2; ++Column)
		{
			const int32 Known = Out.Cards.Num();
			for (int32 I = 0; I < Known; ++I) { if (Out.Cards[I].Column == Column) { if (const int32 Which = EventOf(Out.Cards[I], Sim); Which != INDEX_NONE) { Follow(Which, Out.Time, Column + 1, I, 1); } } }
		}
	}
	if (Out.Cards.IsEmpty()) { Out.Note = LOCTEXT("NothingAfter", "Nothing else is known to come from it."); }
	return true;
}

TArray<FEvoHill> EvoChronicleTell::GetHills(const UEvoSimulationSubsystem& Sim, float From, float To, int32 Steps, int32 Most)
{
	TArray<FEvoHill> All;
	const float Step = (To - From) / FMath::Max(Steps - 1, 1);
	for (const FEvoSpecies& S : Sim.GetAllSpecies())
	{
		const TArray<FVector2f> Curve = EvoSpeciesTell::Curve(Sim, S);
		if (Curve.IsEmpty()) { continue; }
		FEvoHill Hill;
		Hill.SpeciesId = S.Id;
		Hill.Name = S.Name;
		Hill.Numbers.SetNumZeroed(Steps);
		const float End = S.bExtinct ? S.ExtinctTime : FMath::Max(Sim.GetSimTime(), To);
		int32 At = 0;
		for (int32 I = 0; I < Steps; ++I)
		{
			const float Time = From + Step * I;
			if (Time < S.FoundedTime - 0.5f * Step || Time > End + 0.5f * Step) { continue; }
			while (At + 1 < Curve.Num() && Curve[At + 1].X < Time) { ++At; }
			const FVector2f& A = Curve[At];
			const FVector2f& B = Curve[FMath::Min(At + 1, Curve.Num() - 1)];
			Hill.Numbers[I] = B.X > A.X ? FMath::Lerp(A.Y, B.Y, FMath::Clamp((Time - A.X) / (B.X - A.X), 0.f, 1.f)) : A.Y;
		}
		// One light smoothing: a count every two seconds trembles.
		TArray<float> Smooth = Hill.Numbers;
		for (int32 I = 1; I + 1 < Steps; ++I) { if (Hill.Numbers[I] > 0.f) { Smooth[I] = 0.25f * (Hill.Numbers[I - 1] + 2.f * Hill.Numbers[I] + Hill.Numbers[I + 1]); } }
		Hill.Numbers = MoveTemp(Smooth);
		for (const float Number : Hill.Numbers) { Hill.Most = FMath::Max(Hill.Most, Number); }
		if (Hill.Most > 0.f) { All.Add(MoveTemp(Hill)); }
	}
	if (All.Num() <= Most + 1) { return All; }
	// The largest keep their name and their place in time; the others make one band above.
	TArray<int32> Order;
	for (int32 I = 0; I < All.Num(); ++I) { Order.Add(I); }
	Order.StableSort([&All](int32 A, int32 B) { return All[A].Most > All[B].Most; });
	Order.SetNum(Most);
	TArray<FEvoHill> Out;
	FEvoHill Others;
	Others.Name = LOCTEXT("Others", "the others");
	Others.Numbers.SetNumZeroed(Steps);
	for (int32 I = 0; I < All.Num(); ++I)
	{
		if (Order.Contains(I)) { Out.Add(MoveTemp(All[I])); continue; }
		for (int32 K = 0; K < Steps; ++K) { Others.Numbers[K] += All[I].Numbers[K]; }
	}
	for (const float Number : Others.Numbers) { Others.Most = FMath::Max(Others.Most, Number); }
	Out.Add(MoveTemp(Others));
	return Out;
}

#undef LOCTEXT_NAMESPACE
