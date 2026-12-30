// Evolution — the news.

#include "UI/EvoNewsSubsystem.h"
#include "UI/EvoBirthPageWidget.h"
#include "UI/EvoHUDWidget.h"
#include "Game/EvoPlayerController.h"
#include "Core/EvoOptions.h"
#include "Narrative/EvoNames.h"
#include "Narrative/EvoTell.h"
#include "UI/EvoUIStyle.h"
#include "UI/EvoPagesWidget.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Genetics/EvoInnovationDefinition.h"
#include "Simulation/EvoChronicleDefinition.h"
#include "Narrative/EvoJournalSubsystem.h"
#include "Simulation/EvoHexGrid.h"
#include "Powers/EvoPowerWords.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

#define LOCTEXT_NAMESPACE "EvoNews"

namespace
{
	/** Never cut between the number and the word. */
	FText AnimalCount(int32 Count) { return FText::Format(LOCTEXT("Animals", "{0}\u00A0{0}|plural(one=animal,other=animals)"), Count); }

	/** "Forest in the north, 14 animals": what is known of the two. */
	FText PlaceAndCount(const FText& Place, int32 Count)
	{
		return Count <= 0 ? Place : Place.IsEmpty() ? AnimalCount(Count) : FText::Format(LOCTEXT("PlaceCount", "{0}, {1}"), Place, AnimalCount(Count));
	}

	/** Why they died, in three words. */
	FText ShortCause(const UEvoSimulation& Simulation, const FEvoEvent& Event)
	{
		if (Event.Cause.Kind != EEvoEventCauseKind::Pressure) { return FText::GetEmpty(); }
		const int32 Hunter = Event.GetSpecies(EEvoEventRole::Cause);
		if (Event.Cause.Pressure == EEvoSelectionPressure::Predation && Hunter != INDEX_NONE) { return FText::Format(LOCTEXT("CauseHunters", "Prey of the {0}"), EvoJournalWords::SpeciesName(Simulation, Hunter)); }
		if (Event.Cause.Pressure == EEvoSelectionPressure::Reproduction) { return LOCTEXT("CauseBirths", "Too few births"); }
		const FText Name = Event.Cause.SourceName.IsEmpty() ? EvoJournalWords::PressureName(Simulation, Event.Cause) : Event.Cause.SourceName;
		return FText::Format(LOCTEXT("CauseDeaths", "{0}, {1} {1}|plural(one=death,other=deaths)"), EvoTell::Capital(Name), FMath::RoundToInt(Event.Cause.Value));
	}

	/** Beyond the kinds of events, for the messages without one. */
	constexpr int64 EntryTopics = int64(1) << 48;
}

UEvoNewsSubsystem* UEvoNewsSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	return World ? World->GetSubsystem<UEvoNewsSubsystem>() : nullptr;
}

bool UEvoNewsSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const { return WorldType == EWorldType::Game || WorldType == EWorldType::PIE; }

void UEvoNewsSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (auto* Journal = InWorld.GetSubsystem<UEvoJournalSubsystem>()) { Journal->OnEntryAdded.AddUniqueDynamic(this, &ThisClass::HandleEntry); }
	// The news of a planet do not follow into the next one.
	if (auto* Simulation = UEvoSimulation::Get(&InWorld)) { Simulation->OnSimulationStarted.AddUniqueDynamic(this, &ThisClass::Clear); }
}

void UEvoNewsSubsystem::Clear()
{
	Large = FEvoNews();
	for (TArray<FEvoNews>* List : { &Waiting, &Thread, &Arriving, &Lines }) { List->Reset(); }
	for (int32& Count : Told) { Count = 0; }
	Watched.Reset();
	++Serial;
}

TArray<FName> UEvoNewsSubsystem::GetSigns()
{
	return { TEXT("Star"), TEXT("Check"), TEXT("Thermometer"), TEXT("Carcass"), TEXT("Research"), TEXT("Steady"), TEXT("Room"), TEXT("Life"), TEXT("Genes"), TEXT("Lock") };
}

// ------------------------------------------------------------------------------------------------
// Words

bool UEvoNewsSubsystem::Write(const UEvoSimulation& Simulation, const FEvoEvent& Event, FEvoNews& Out)
{
	using namespace EvoJournalWords;
	const FEvoEventCause& Cause = Event.Cause;
	const FEvoEventConsequence& Result = Event.Consequence;
	const int32 Subject = Event.GetSpecies(EEvoEventRole::Subject);
	const FText Who = SpeciesName(Simulation, Subject);
	auto PlaceOf = [&Simulation](int32 Cell) { return Simulation.HasWorld() && Simulation.GetGrid().IsValidCell(Cell) ? EvoTell::Place(Simulation, Cell) : FText::GetEmpty(); };
	const FText Place = PlaceOf(Event.Context.Cell);
	auto Whole = [](float Value) { return FText::AsNumber(FMath::RoundToInt(Value)); };
	auto Topic = [Subject](EEvoEventType Type) { return (int64(Type) + 1) << 32 | int64(uint32(Subject)); };

	Out = FEvoNews();
	Out.EventId = Event.Id;
	Out.SpeciesId = Subject;
	Out.Cell = Event.Context.Cell;
	Out.Size = Event.Importance == EEvoEventImportance::Major ? EEvoNewsSize::Large : Event.Importance == EEvoEventImportance::Notable ? EEvoNewsSize::Medium : EEvoNewsSize::Small;
	Out.Kicker = UEvoJournalSubsystem::GetEventTitle(Simulation, Event);
	Out.Sign = TEXT("Star");
	Out.Topic = Topic(Event.Type);

	switch (Event.Type)
	{
	case EEvoEventType::SpeciesIntroduced:
	{
		// The founders of the planet are what the player starts with, not a news.
		if (Event.Time < 1.f) { return false; }
		const FEvoSpecies* Species = Simulation.FindSpecies(Subject);
		Out.bDanger = Species && Species->Diet == EEvoDiet::Carnivore;
		Out.Title = FText::Format(Out.bDanger ? LOCTEXT("Hunters", "Hunters arrive: the {0}") : LOCTEXT("Arrive", "The {0} arrive"), Who);
		Out.Line = PlaceAndCount(Place, Result.Count);
		Out.Count = Result.Count;
		Out.Sign = TEXT("Life");
		return true;
	}
	case EEvoEventType::Speciation:
		// The tree of the species opens on it: here, a card to come back to them.
		Out.Size = EEvoNewsSize::Medium;
		Out.Title = FText::Format(LOCTEXT("Born", "Birth of the {0}"), Who);
		Out.Line = FText::Format(LOCTEXT("BornOf", "Descended from the {0}"), SpeciesName(Simulation, Event.GetSpecies(EEvoEventRole::Parent)));
		Out.Sign = TEXT("Genes");
		return true;
	case EEvoEventType::Innovation:
	{
		const UEvoInnovationDefinition* Gliding = Simulation.GetConfig()->Gliding;
		const FEvoAdaptationRule* Rule = Simulation.GetConfig()->Adaptations.FindByPredicate([&Result](const FEvoAdaptationRule& R) { return Result.Trait == StaticEnum<EEvoAdaptation>()->GetNameByValue(static_cast<int64>(R.Ability)); });
		if (Rule) { Out.Title = FText::Format(LOCTEXT("FirstAmong", "{0}: a first among the {1}"), Rule->Name, Who); }
		else if (Gliding && Result.Trait == Gliding->Id) { Out.Title = FText::Format(LOCTEXT("Glided", "The {0} have glided"), Who); }
		else { Out.Title = FText::Format(LOCTEXT("FirstAmong", "{0}: a first among the {1}"), TraitName(Simulation, Cause.Source), Who); }
		Out.Line = Place;
		return true;
	}
	case EEvoEventType::NewTrait:
	{
		Out.Title = FText::Format(LOCTEXT("LevelAmong", "{0}, level {1}: a first among the {2}"), TraitName(Simulation, Result.Trait), Whole(Result.After), Who);
		Out.bShape = true;
		// The first to carry it: the youngest of those that do, if it still lives.
		const int32 Module = Simulation.GetGenomeConfig()->FindModule(Result.Trait);
		for (const FEvoCreature& C : Simulation.GetCreatures())
		{
			if (C.bAlive && C.SpeciesId == Subject && Module != INDEX_NONE && C.Genome.GetModule(Module) == FMath::RoundToInt(Result.After) && C.Id > Out.CreatureId) { Out.CreatureId = C.Id; }
		}
		if (Out.CreatureId != INDEX_NONE) { Out.Line = FText::Format(LOCTEXT("BeforeOthers", "{0}, before all the others"), EvoNames::Of(Out.CreatureId)); }
		return true;
	}
	case EEvoEventType::BodyMilestone:
		Out.Title = FText::Format(Result.Count == 0 ? LOCTEXT("FirstAmong", "{0}: a first among the {1}") : Result.Count == 1 ? LOCTEXT("UsedAmong", "{0}: first use among the {1}") : LOCTEXT("HandedAmong", "{0}: handed down among the {1}"), FormName(Result.Trait), Who);
		if (const int32 Id = FMath::RoundToInt(Cause.Value); Id > 0) { Out.Line = FText::Format(Result.Count == 0 ? LOCTEXT("BeforeOthers", "{0}, before all the others") : Result.Count == 1 ? LOCTEXT("UsedBy", "By {0}") : LOCTEXT("HandedBy", "Thanks to {0}"), EvoNames::Of(Id)); }
		Out.Topic += int64(Result.Count + 1) << 44;
		Out.bShape = true;
		if (const FEvoCreature* One = Simulation.FindCreature(FMath::RoundToInt(Cause.Value)); One && One->bAlive) { Out.CreatureId = One->Id; }
		return true;
	case EEvoEventType::Adaptation:
		Out.Title = FText::Format(LOCTEXT("Changing", "The {0} are changing"), Who);
		Out.Line = FText::Format(LOCTEXT("ChangingBy", "{0}: {1} points"), TraitName(Simulation, Result.Trait), EvoPowerWords::Signed((Result.After - Result.Before) * 100.f));
		return true;
	case EEvoEventType::GenerationMilestone:
		Out.Title = FText::Format(LOCTEXT("Generation", "Generation {0} among the {1}"), Whole(Result.After), Who);
		return true;
	case EEvoEventType::PopulationMilestone:
		Out.Title = FText::Format(LOCTEXT("Alive", "{0} {1} alive"), Whole(Result.After), Who);
		Out.Topic = Topic(EEvoEventType::PopulationCrash);
		return true;
	case EEvoEventType::PopulationBoom:
		Out.Title = FText::Format(LOCTEXT("Multiply", "The {0} multiply"), Who);
		Out.Line = FText::Format(LOCTEXT("FromTo", "From {0} to {1} in {2}"), Whole(Result.Before), Whole(Result.After), UEvoJournalSubsystem::FormatDuration(Result.Duration));
		Out.Topic = Topic(EEvoEventType::PopulationCrash);
		return true;
	case EEvoEventType::PopulationCrash:
	{
		const bool bLast = Event.Importance == EEvoEventImportance::Major;
		const FText Fall = FText::Format(LOCTEXT("FromTo", "From {0} to {1} in {2}"), Whole(Result.Before), Whole(Result.After), UEvoJournalSubsystem::FormatDuration(Result.Duration)), Why = ShortCause(Simulation, Event);
		Out.Title = bLast ? FText::Format(LOCTEXT("OnlyLeft", "Only {0} {1} left"), Whole(Result.After), Who) : FText::Format(LOCTEXT("Collapsing", "The {0} are collapsing"), Who);
		Out.Line = Why.IsEmpty() ? Fall : bLast ? FText::Format(LOCTEXT("TwoFacts", "{0}. {1}"), Fall, Why) : Why;
		Out.bDanger = true;
		return true;
	}
	case EEvoEventType::PressureShift:
	{
		const int32 Hunter = Event.GetSpecies(EEvoEventRole::Cause);
		Out.bDanger = true;
		Out.Line = LOCTEXT("MainThreat", "Now their main threat");
		switch (Cause.Pressure)
		{
		case EEvoSelectionPressure::Food: Out.Title = FText::Format(LOCTEXT("GoHungry", "The {0} go hungry"), Who); break;
		case EEvoSelectionPressure::Predation:
			Out.Title = FText::Format(LOCTEXT("Hunted", "Hunters after the {0}"), Who);
			if (Hunter != INDEX_NONE) { Out.Line = FText::Format(LOCTEXT("CauseHunters", "Prey of the {0}"), SpeciesName(Simulation, Hunter)); }
			break;
		case EEvoSelectionPressure::Competition: Out.Title = FText::Format(LOCTEXT("Crowded", "The {0} lack room"), Who); break;
		case EEvoSelectionPressure::Reproduction: Out.Title = FText::Format(LOCTEXT("FewBirths", "Few births among the {0}"), Who); break;
		default:
			Out.Title = FText::Format(LOCTEXT("Struggle", "The {0} struggle"), Who);
			Out.Line = FText::Format(LOCTEXT("Threat", "Main threat: {0}"), EvoTell::Small(PressureName(Simulation, Cause)));
			break;
		}
		return true;
	}
	case EEvoEventType::Colonization:
		Out.Title = FText::Format(Result.Trait == FName(TEXT("Canopy")) ? LOCTEXT("InTrees", "The {0} settle in the trees") : LOCTEXT("Elsewhere", "The {0} settle elsewhere"), Who);
		Out.Line = PlaceAndCount(Place, Result.Count);
		Out.Count = Result.Count;
		return true;
	case EEvoEventType::Extinction:
	{
		const FText Lived = FText::Format(LOCTEXT("Generations", "After {0} generations"), FText::AsNumber(Event.Context.Generation)), Why = ShortCause(Simulation, Event);
		const bool bLast = Simulation.GetTotalPopulation() == 0;
		if (bLast) { Out.Kicker = LOCTEXT("LastKicker", "The last ones are gone"); }
		Out.Title = bLast ? LOCTEXT("Silence", "Nothing lives on the planet any more") : FText::Format(LOCTEXT("NoMore", "The {0} are no more"), Who);
		Out.Line = Why.IsEmpty() ? Lived : FText::Format(LOCTEXT("TwoFacts", "{0}. {1}"), Lived, Why);
		Out.bDanger = true;
		return true;
	}
	case EEvoEventType::DivinePower:
		if (Result.Count <= 0 && Out.Size == EEvoNewsSize::Small) { return false; }
		Out.Title = Cause.SourceName;
		Out.Line = Result.Count > 0 ? FText::Format(LOCTEXT("Victims", "{0} {0}|plural(one=animal has died,other=animals have died)"), Result.Count) : Event.Text;
		Out.SpeciesId = INDEX_NONE;
		Out.Sign = TEXT("Carcass");
		return true;
	case EEvoEventType::ClimateShift:
		Out.Title = Result.After < Result.Before ? LOCTEXT("Cools", "The climate cools") : LOCTEXT("Warms", "The climate warms");
		Out.Line = FText::Format(LOCTEXT("SinceStart", "{0} compared with the start"), EvoPowerWords::Degrees(Result.After, true));
		Out.Sign = TEXT("Thermometer");
		return true;
	case EEvoEventType::Migration:
		// Minor for the simulation; for the player it has a start, an end, and someone to go and see.
		Out.Size = EEvoNewsSize::Medium;
		Out.From = FMath::RoundToInt(Result.Before);
		Out.Cell = FMath::RoundToInt(Result.After);
		Out.Title = FText::Format(LOCTEXT("MovedOn", "The {0} have moved on"), Who);
		Out.Line = PlaceAndCount(PlaceOf(Out.Cell), Result.Count);
		Out.Count = Result.Count;
		return true;
	case EEvoEventType::Outbreak:
		Out.Title = FText::Format(LOCTEXT("Fever", "Fever among the {0}"), Who);
		Out.Line = FText::Format(LOCTEXT("Ill", "{0} {0}|plural(one=animal is ill,other=animals are ill)"), Result.Count);
		Out.bDanger = true;
		return true;
	case EEvoEventType::NewFood:
		if (Result.Trait == FName(TEXT("Hunting")))
		{
			Out.Title = FText::Format(LOCTEXT("Hunt", "The {0} hunt"), Who);
			Out.Line = FText::Format(LOCTEXT("HuntShare", "{0} of their energy"), FText::AsPercent(Result.After));
		}
		else
		{
			Out.Title = FText::Format(LOCTEXT("NewMeal", "The {0} eat something else"), Who);
			Out.Line = FText::Format(LOCTEXT("MealShare", "{0}: {1} of their energy"), EvoTell::Capital(FoodName(Simulation, Result.Trait)), FText::AsPercent(Result.After));
		}
		return true;
	case EEvoEventType::ResearchMilestone:
		Out.Title = Out.Kicker;
		Out.Line = Result.Count > 0 ? FText::Format(LOCTEXT("Choices", "{0}. {1} {1}|plural(one=choice waits,other=choices wait)"), Cause.SourceName, Result.Count) : Cause.SourceName;
		Out.bResearch = true;
		Out.Sign = TEXT("Research");
		return true;
	case EEvoEventType::ResearchNode:
		// The player has just chosen it.
		Out.Size = EEvoNewsSize::Small;
		Out.Title = FText::Format(LOCTEXT("Node", "Research: {0}"), Cause.SourceName);
		Out.bResearch = true;
		Out.Sign = TEXT("Research");
		return true;
	case EEvoEventType::TraitSpread:
		if (Result.Count <= 1)
		{
			// The very newborn that has it: the usual animal of its species would deny it.
			const FEvoTraitSpread* Spread = Simulation.GetResearch().Traits.FindByPredicate([&Result](const FEvoTraitSpread& T) { return T.Trait == Result.Trait; });
			const FEvoCreature* One = Spread ? Simulation.FindCreature(Spread->FirstCreature) : nullptr;
			Out.bShape = true;
			if (One && One->bAlive) { Out.CreatureId = One->Id; }
		}
		Out.Title = FText::Format(Result.Count <= 1 ? LOCTEXT("FirstCarrier", "{0}: a first carrier") : LOCTEXT("MoreCarriers", "{0}: more and more carriers"), TraitName(Simulation, Result.Trait));
		Out.Line = Result.Count <= 1 ? FText::Format(LOCTEXT("ByChance", "Among the {0}, by chance"), Who) : FText::Format(LOCTEXT("Carriers", "{0} carriers, {1} of the living"), FText::AsNumber(Result.Count), FText::AsPercent(Result.After));
		return true;
	case EEvoEventType::HistoricFirst:
	{
		const UEvoChronicleDefinition* Definition = Simulation.GetChronicleDefinition();
		const FEvoFirstDefinition* First = Definition ? Definition->FindFirst(Cause.Source) : nullptr;
		if (!First) { return false; }
		// The event behind it is on its way to the screen too: one announcement for both, with its species, and its own words when they say who did what.
		FEvoEvent Origin;
		FEvoNews Same;
		const bool bKnown = Cause.EventId != INDEX_NONE && Simulation.GetEvent(Cause.EventId, Origin) && Origin.Type != EEvoEventType::HistoricFirst && Write(Simulation, Origin, Same);
		const bool bSays = bKnown && (Origin.Type == EEvoEventType::Colonization || Origin.Type == EEvoEventType::NewFood || Origin.Type == EEvoEventType::Outbreak || Origin.Type == EEvoEventType::Extinction || Origin.Type == EEvoEventType::Speciation
			|| (Origin.Type == EEvoEventType::Innovation && Simulation.GetConfig()->Gliding && Origin.Consequence.Trait == Simulation.GetConfig()->Gliding->Id));
		if (bKnown)
		{
			Out.SpeciesId = Same.SpeciesId;
			Out.CreatureId = Same.CreatureId;
			Out.bShape = Same.bShape;
			Out.Cell = Same.Cell;
			Out.Count = Same.Count;
			Out.bDanger = Same.bDanger;
			Out.Topic = Same.Topic;
			Out.Source = Cause.EventId;
		}
		Out.Size = EEvoNewsSize::Large;
		Out.Kicker = LOCTEXT("FirstHere", "A first on this planet");
		Out.Title = bSays ? Same.Title : EvoTell::Capital(First->Title);
		Out.Line = First->Sentence;
		return true;
	}
	case EEvoEventType::Era:
	{
		// The first era begins with the planet: nothing has happened yet.
		const UEvoChronicleDefinition* Definition = Simulation.GetChronicleDefinition();
		const FEvoEraDefinition* Era = Definition ? Definition->FindEra(Cause.Source) : nullptr;
		if (!Era || Event.Importance == EEvoEventImportance::Minor) { return false; }
		Out.Size = EEvoNewsSize::Large;
		Out.Title = Era->Title;
		Out.Line = FText::Format(Era->Reason, Era->bShare ? FText::AsPercent(Result.After) : Whole(Result.After));
		Out.SpeciesId = INDEX_NONE;
		Out.Topic = Topic(EEvoEventType::Era);
		return true;
	}
	case EEvoEventType::Intervention:
		return false;
	default:
		// The player has just written it.
		if (Cause.Source == TEXT("Comparison")) { return false; }
		Out.Title = Event.Text.IsEmpty() ? Out.Kicker : Event.Text;
		return !Out.Title.IsEmpty();
	}
}

FEvoNews UEvoNewsSubsystem::WriteEntry(const FEvoJournalEntry& Entry)
{
	FEvoNews Out;
	const FText Title = UEvoJournalSubsystem::GetEntryTitle(Entry), Brief = Entry.Brief.IsEmpty() ? Entry.Message : Entry.Brief;
	Out.Size = Entry.bMajor ? EEvoNewsSize::Large : EEvoNewsSize::Medium;
	// The large size has a line above: the kind of moment goes there, and what it is about becomes the title.
	if (Entry.bMajor) { Out.Kicker = Title; Out.Title = Brief; }
	else { Out.Title = Title; Out.Line = Brief; }
	Out.Cell = Entry.Cell;
	Out.SpeciesId = Entry.SpeciesId;
	Out.bDanger = Entry.Category == EEvoJournalCategory::Danger;
	Out.Sign = !Entry.Sign.IsNone() ? Entry.Sign : Entry.Category == EEvoJournalCategory::Objective ? FName(TEXT("Check")) : FName(TEXT("Star"));
	// How few are left and how fast they fall are the same news.
	Out.Topic = Entry.SpeciesId != INDEX_NONE && Out.bDanger ? (int64(EEvoEventType::PopulationCrash) + 1) << 32 | int64(uint32(Entry.SpeciesId)) : EntryTopics | int64(GetTypeHash(Title.ToString()));
	return Out;
}

FEvoNews UEvoNewsSubsystem::WriteRefusal(const FText& Why)
{
	FEvoNews Out;
	Out.Title = LOCTEXT("NotKept", "Your planet is no longer being saved");
	Out.Line = FText::Format(LOCTEXT("NotKeptWhy", "{0} The game will go on trying."), Why);
	Out.Sign = TEXT("Lock");
	Out.bDanger = true;
	Out.Topic = EntryTopics | int64(GetTypeHash(FString(TEXT("Refusal"))));
	return Out;
}

FEvoNews UEvoNewsSubsystem::WriteInterruption(const FDateTime& KeptAt)
{
	FEvoNews Out;
	Out.Title = LOCTEXT("EndMissing", "The end of your last game is missing");
	Out.Line = FText::Format(LOCTEXT("EndMissingWhy", "The game closed before your planet could be saved. It is as it was {0}."), EvoTell::AgoFrom(KeptAt));
	Out.Sign = TEXT("Lock");
	Out.bDanger = true;
	Out.Topic = EntryTopics | int64(GetTypeHash(FString(TEXT("Interruption"))));
	return Out;
}

// ------------------------------------------------------------------------------------------------
// The screen

void UEvoNewsSubsystem::HandleEntry(const FEvoJournalEntry& Entry)
{
	const UEvoSimulation* Simulation = UEvoSimulation::Get(this);
	FEvoEvent Event;
	if (Simulation && Entry.EventId != INDEX_NONE && Simulation->GetEvent(Entry.EventId, Event)) { TellEvent(Event); }
	else { Tell(WriteEntry(Entry)); }
}

void UEvoNewsSubsystem::TellEvent(const FEvoEvent& Event)
{
	const UEvoSimulation* Simulation = UEvoSimulation::Get(this);
	FEvoNews News;
	if (!Simulation || !Write(*Simulation, Event, News)) { return; }
	// It has its own scene (UEvoBirthPageWidget): a card would say it twice.
	const auto* Player = Cast<AEvoPlayerController>(GetWorld()->GetFirstPlayerController());
	if (Event.Type == EEvoEventType::Speciation && Event.Importance == EEvoEventImportance::Major && Player && Player->GetHUDWidget() && Player->GetHUDWidget()->GetPages()->Make<UEvoBirthPageWidget>()->Shows(News.SpeciesId)) { return; }
	// So does the silence of a whole planet (UEvoSilencePageWidget, or the end of a challenge), unless a page is being read.
	if (Event.Type == EEvoEventType::Extinction && Simulation->GetTotalPopulation() == 0 && !UEvoSimulationSubsystem::Get(this)->IsBackdrop() && Player && Player->GetHUDWidget() && !Player->GetHUDWidget()->IsPageOpen()) { return; }
	const bool bFirst = (Event.Type == EEvoEventType::TraitSpread && Event.Consequence.Count <= 1) || (Event.Type == EEvoEventType::BodyMilestone && Event.Consequence.Count == 0);
	if (bFirst && Watched.Remove(Event.Consequence.Trait) > 0)
	{
		News.Size = EEvoNewsSize::Large;
		News.Kicker = LOCTEXT("YouAsked", "You asked to be told");
	}
	Tell(MoveTemp(News));
}

void UEvoNewsSubsystem::Tell(FEvoNews&& News)
{
	// Options: fewer announcements. What is not told stays in the chronicle; a danger for the saved planet always is.
	const EEvoTold Wanted = UEvoOptions::Values().Told;
	const bool bRefusal = News.Sign == TEXT("Lock") && News.bDanger;
	if (!bRefusal && ((Wanted == EEvoTold::Major && News.Size != EEvoNewsSize::Large) || (Wanted == EEvoTold::Notable && News.Size == EEvoNewsSize::Small))) { return; }
	const FEvoNewsTiming& Timing = UEvoUIStyle::Get().News;
	++Told[static_cast<int32>(News.Size)];
	++Serial;
	News.Id = ++LastId;
	News.Age = 0.f;
	// What it speaks of was on its way too: this one says it all.
	if (News.Source != INDEX_NONE)
	{
		auto Same = [&News](const FEvoNews& Other) { return Other.EventId == News.Source; };
		for (TArray<FEvoNews>* List : { &Waiting, &Thread, &Arriving, &Lines }) { List->RemoveAll(Same); }
		if (Large.Id != INDEX_NONE && Same(Large))
		{
			News.Id = Large.Id;
			News.Age = Large.Age;
			Large = MoveTemp(News);
			return;
		}
	}
	switch (News.Size)
	{
	case EEvoNewsSize::Large:
		if (Large.Id == INDEX_NONE) { Large = MoveTemp(News); break; }
		Waiting.Add(MoveTemp(News));
		// A rush: those that would wait too long are told by a card.
		while (Waiting.Num() > Timing.MaxWaiting) { Arriving.Add(MoveTemp(Waiting[0])); Waiting.RemoveAt(0); }
		break;
	case EEvoNewsSize::Medium:
		Arriving.Add(MoveTemp(News));
		break;
	default:
		if (News.Topic != 0) { Lines.RemoveAll([&News](const FEvoNews& Other) { return Other.Topic == News.Topic; }); }
		Lines.Add(MoveTemp(News));
		// The latest are the ones worth reading.
		while (Lines.Num() > 2) { Lines.RemoveAt(Lines[0].Age > 1.f ? 0 : 1); }
		break;
	}
}

void UEvoNewsSubsystem::NextLarge()
{
	Large = FEvoNews();
	if (!Waiting.IsEmpty()) { Large = MoveTemp(Waiting[0]); Waiting.RemoveAt(0); }
	++Serial;
}

void UEvoNewsSubsystem::DismissLarge()
{
	if (Large.Id == INDEX_NONE) { return; }
	// A goal reached or a page of history leads nowhere on the planet: once read, it is over.
	if (Large.Cell != INDEX_NONE || Large.SpeciesId != INDEX_NONE)
	{
		Large.Age = 0.f;
		if (Large.Line.IsEmpty()) { Large.Line = Large.Kicker; }
		Arriving.Add(Large);
	}
	NextLarge();
}

void UEvoNewsSubsystem::Settle()
{
	const FEvoNewsTiming& Timing = UEvoUIStyle::Get().News;
	while (!Arriving.IsEmpty())
	{
		const int64 Topic = Arriving[0].Topic;
		const int32 Same = Topic != 0 ? Thread.IndexOfByPredicate([Topic](const FEvoNews& Other) { return Other.Topic == Topic; }) : INDEX_NONE;
		if (Same != INDEX_NONE) { Thread[Same] = MoveTemp(Arriving[0]); }
		else
		{
			// The oldest gives way, once it had the time to be read.
			if (Thread.Num() >= Timing.MaxCards)
			{
				if (Thread.Last().Age < Timing.MinCardSeconds) { break; }
				Thread.Pop();
			}
			Thread.Insert(MoveTemp(Arriving[0]), 0);
		}
		Arriving.RemoveAt(0);
		++Serial;
	}
	// At x100 more happens than can be read: danger first, then the latest. The chronicle keeps everything.
	while (Arriving.Num() > 2 * Timing.MaxCards)
	{
		const int32 Quiet = Arriving.IndexOfByPredicate([](const FEvoNews& News) { return !News.bDanger; });
		Arriving.RemoveAt(FMath::Max(Quiet, 0));
	}
}

void UEvoNewsSubsystem::Advance(float Seconds, bool bHeld, bool bThread)
{
	const FEvoNewsTiming& Timing = UEvoUIStyle::Get().News;
	const UEvoSimulationSubsystem* Clock = UEvoSimulationSubsystem::Get(this);
	const bool bStopped = Clock && Clock->IsPaused();
	if (bHeld) { return; }
	if (Large.Id != INDEX_NONE)
	{
		Large.Age += Seconds;
		// The game may have stopped because of it: longer then.
		if (Large.Age > (!Waiting.IsEmpty() ? Timing.LargeBusySeconds : bStopped ? Timing.LargeStoppedSeconds : Timing.LargeSeconds)) { DismissLarge(); }
	}
	if (!Lines.IsEmpty() && (Lines[0].Age += Seconds) > Timing.LineSeconds) { Lines.RemoveAt(0); ++Serial; }
	if (!bThread) { return; }
	for (FEvoNews& Card : Thread) { Card.Age += bStopped ? FMath::Min(Seconds, FMath::Max(0.f, Timing.MinCardSeconds - Card.Age)) : Seconds; }
	if (Thread.RemoveAll([&Timing](const FEvoNews& Card) { return Card.Age > Timing.CardSeconds; }) > 0) { ++Serial; }
	Settle();
}

const FEvoNews* UEvoNewsSubsystem::Find(int32 Id) const
{
	if (Id == INDEX_NONE) { return nullptr; }
	if (Large.Id == Id) { return &Large; }
	for (const TArray<FEvoNews>* List : { &Thread, &Lines, &Waiting, &Arriving }) { if (const FEvoNews* Found = List->FindByPredicate([Id](const FEvoNews& News) { return News.Id == Id; })) { return Found; } }
	return nullptr;
}

#undef LOCTEXT_NAMESPACE
