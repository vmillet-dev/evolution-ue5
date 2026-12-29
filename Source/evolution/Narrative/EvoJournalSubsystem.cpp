// Evolution — event journal: the structured events of the simulation told as short sentences.

#include "Narrative/EvoJournalSubsystem.h"
#include "Simulation/EvoChronicleDefinition.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Simulation/EvoBiomeSet.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Environment/EvoEnvironmentFactor.h"
#include "Ecology/EvoFoodResource.h"
#include "Narrative/EvoTell.h"
#include "Engine/World.h"

#define LOCTEXT_NAMESPACE "EvoJournal"

namespace EvoJournalWords
{
	FText SpeciesName(const UEvoSimulationSubsystem& Simulation, int32 SpeciesId)
	{
		const FEvoSpecies* Species = Simulation.FindSpecies(SpeciesId);
		return Species ? Species->Name : FText::FromString(TEXT("?"));
	}

	FText FoodName(const UEvoSimulationSubsystem& Simulation, FName Id)
	{
		const UEvoFoodResource* Food = Simulation.GetFood(Simulation.FindFood(Id));
		return Food ? Food->DisplayName : FText::FromName(Id);
	}

	FText TraitName(const UEvoSimulationSubsystem& Simulation, FName Id)
	{
		if (const UEvoGenomeConfig* Genome = Simulation.GetGenomeConfig())
		{
			const int32 Gene = Genome->FindGene(Id);
			if (Gene != INDEX_NONE)
			{
				return Genome->GetGeneDisplayName(Gene);
			}
			const int32 Module = Genome->FindModule(Id);
			if (Genome->Modules.IsValidIndex(Module))
			{
				return Genome->Modules[Module].DisplayName;
			}
		}
		if (const UEvoEnvironmentFactor* Factor = Simulation.GetFactor(Simulation.FindFactor(Id)))
		{
			return Factor->DisplayName;
		}
		return FText::FromName(Id);
	}

	static FText BiomeName(const UEvoSimulationSubsystem& Simulation, int32 Biome)
	{
		const UEvoBiomeSet* Biomes = Simulation.GetBiomeSet();
		return Biomes && Biome >= 0 && Biome < EvoBiomeCount ? Biomes->GetBiomeName(static_cast<EEvoBiome>(Biome)) : FText::AsNumber(Biome);
	}

	/** Same names as the selection report. */
	FText PressureName(const UEvoSimulationSubsystem& Simulation, const FEvoEventCause& Cause)
	{
		switch (Cause.Pressure)
		{
		case EEvoSelectionPressure::Food:			return NSLOCTEXT("EvoSelection", "Food", "Food");
		case EEvoSelectionPressure::Predation:		return NSLOCTEXT("EvoSelection", "Predation", "Predation");
		case EEvoSelectionPressure::Competition:	return NSLOCTEXT("EvoSelection", "Competition", "Competition");
		case EEvoSelectionPressure::Reproduction:	return NSLOCTEXT("EvoSelection", "Reproduction", "Reproduction");
		case EEvoSelectionPressure::Disease:		return NSLOCTEXT("EvoSelection", "Disease", "Disease");
		case EEvoSelectionPressure::Catastrophe:	return NSLOCTEXT("EvoSelection", "Catastrophes", "Catastrophes");
		case EEvoSelectionPressure::Development:	return NSLOCTEXT("EvoSelection", "Development", "Development");
		default:
			break;
		}
		const UEvoEnvironmentFactor* Factor = Simulation.GetFactor(Cause.FactorIndex);
		return Factor ? Factor->DisplayName : Cause.SourceName;
	}

	FText FormName(FName Id)
	{
		return Id == TEXT("RegainedLegs") ? LOCTEXT("FormRegainedLegs", "Legs regained") : Id == TEXT("Upright") ? LOCTEXT("FormUpright", "Upright posture") : LOCTEXT("FormHands", "Prehensile hands");
	}

	static FText Count(float Value)
	{
		return FText::AsNumber(FMath::RoundToInt(Value));
	}

	static FText Join(const FText& First, const FText& Second)
	{
		return Second.IsEmpty() ? First : FText::Format(LOCTEXT("TwoSentences", "{0} {1}"), First, Second);
	}

	/** Why individuals died (collapses, extinctions). */
	static FText DescribeDeathCause(const UEvoSimulationSubsystem& Simulation, const FEvoEvent& Event)
	{
		const FEvoEventCause& Cause = Event.Cause;
		if (Cause.Kind != EEvoEventCauseKind::Pressure)
		{
			return FText::GetEmpty();
		}
		const int32 PredatorId = Event.GetSpecies(EEvoEventRole::Cause);
		if (Cause.Pressure == EEvoSelectionPressure::Predation && PredatorId != INDEX_NONE)
		{
			return FText::Format(LOCTEXT("CauseHunted", "Main cause: predation by the {0}."), SpeciesName(Simulation, PredatorId));
		}
		if (Cause.Pressure == EEvoSelectionPressure::Reproduction)
		{
			return LOCTEXT("CauseBirths", "Too few births to replace the dead.");
		}
		return FText::Format(LOCTEXT("CauseDeaths", "Main cause: {0} ({1} deaths)."), Cause.SourceName.IsEmpty() ? PressureName(Simulation, Cause) : Cause.SourceName, Count(Cause.Value));
	}
}

UEvoJournalSubsystem* UEvoJournalSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UEvoJournalSubsystem>() : nullptr;
}

bool UEvoJournalSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UEvoJournalSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (UEvoSimulationSubsystem* Simulation = InWorld.GetSubsystem<UEvoSimulationSubsystem>(); Simulation && !bBound)
	{
		Simulation->OnEventRecorded.AddDynamic(this, &ThisClass::HandleEventRecorded);
		bBound = true;
	}
}

void UEvoJournalSubsystem::Reset()
{
	Entries.Reset();
}

void UEvoJournalSubsystem::AddEntry(const FText& Message, EEvoJournalCategory Category, int32 Cell, int32 SpeciesId, bool bMajor)
{
	AddTitledEntry(FText::GetEmpty(), Message, Category, Cell, SpeciesId, bMajor);
}

void UEvoJournalSubsystem::AddTitledEntry(const FText& Title, const FText& Message, EEvoJournalCategory Category, int32 Cell, int32 SpeciesId, bool bMajor)
{
	FEvoJournalEntry Entry;
	Entry.Title = Title;
	Entry.Message = Message;
	Entry.Category = Category;
	Entry.Cell = Cell;
	Entry.SpeciesId = SpeciesId;
	Entry.bMajor = bMajor;
	AddWritten(MoveTemp(Entry));
}

void UEvoJournalSubsystem::AddWritten(FEvoJournalEntry Entry)
{
	if (const UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(this))
	{
		Entry.SimTime = Simulation->GetSimTime();
	}
	PushEntry(Entry);
}

void UEvoJournalSubsystem::PushEntry(const FEvoJournalEntry& Entry)
{
	// A test playing with copies of the world leaves no trace in the journal of the game.
	if (const UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(this); Simulation && Simulation->IsExperiment()) { return; }
	Entries.Add(Entry);
	constexpr int32 MaxEntries = 200;
	if (Entries.Num() > MaxEntries)
	{
		Entries.RemoveAt(0, Entries.Num() - MaxEntries);
	}
	OnEntryAdded.Broadcast(Entries.Last());
}

void UEvoJournalSubsystem::HandleEventRecorded(const FEvoEvent& Event)
{
	const UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(this);
	// Gestures of the player are told by the chronicle, with what followed: the journal keeps to the living world.
	if (!Simulation || Event.Type == EEvoEventType::Intervention)
	{
		return;
	}
	FEvoJournalEntry Entry;
	Entry.Message = DescribeSimulationEvent(*Simulation, Event);
	Entry.Category = GetEventJournalCategory(*Simulation, Event);
	Entry.SimTime = Event.Time;
	Entry.Cell = Event.Context.Cell;
	Entry.SpeciesId = Event.GetSpecies(EEvoEventRole::Subject);
	if (Entry.SpeciesId == INDEX_NONE && Event.Species.Num() > 0)
	{
		Entry.SpeciesId = Event.Species[0].SpeciesId;
	}
	Entry.bMajor = Event.Importance == EEvoEventImportance::Major;
	Entry.EventId = Event.Id;
	Entry.Title = GetEventTitle(*Simulation, Event);
	PushEntry(Entry);
}

FText UEvoJournalSubsystem::FormatSimTime(float Seconds)
{
	const int32 Total = FMath::Max(0, FMath::FloorToInt(Seconds));
	const int32 Hours = Total / 3600;
	const int32 Minutes = (Total / 60) % 60;
	const int32 Secs = Total % 60;
	if (Hours > 0)
	{
		return FText::FromString(FString::Printf(TEXT("%d:%02d:%02d"), Hours, Minutes, Secs));
	}
	return FText::FromString(FString::Printf(TEXT("%02d:%02d"), Minutes, Secs));
}

FText UEvoJournalSubsystem::FormatDuration(float Seconds)
{
	if (Seconds < 90.f)
	{
		return FText::Format(LOCTEXT("DurationSeconds", "{0} s"), FText::AsNumber(FMath::RoundToInt(Seconds)));
	}
	const float Minutes = Seconds / 60.f;
	FNumberFormattingOptions Options;
	Options.MaximumFractionalDigits = Minutes < 10.f ? 1 : 0;
	return FText::Format(LOCTEXT("DurationMinutes", "{0} min"), FText::AsNumber(Minutes, &Options));
}

FText UEvoJournalSubsystem::GetEntryTitle(const FEvoJournalEntry& Entry)
{
	if (!Entry.Title.IsEmpty()) { return Entry.Title; }
	switch (Entry.Category)
	{
	case EEvoJournalCategory::Objective:	return LOCTEXT("TitleObjective", "Objective reached");
	case EEvoJournalCategory::Milestone:	return LOCTEXT("TitleFirst", "A first");
	case EEvoJournalCategory::Adaptation:	return LOCTEXT("TitleAdaptation", "A species is changing");
	case EEvoJournalCategory::Danger:		return LOCTEXT("TitleAlert", "Alert");
	case EEvoJournalCategory::Power:		return LOCTEXT("TitleGesture", "Your gesture");
	default:								return LOCTEXT("TitleNews", "Something new");
	}
}

FText UEvoJournalSubsystem::GetEventTitle(const UEvoSimulationSubsystem& Simulation, const FEvoEvent& Event)
{
	switch (Event.Type)
	{
	case EEvoEventType::SpeciesIntroduced:
	{
		const FEvoSpecies* Species = Simulation.FindSpecies(Event.GetSpecies(EEvoEventRole::Subject));
		return Species && Species->Diet == EEvoDiet::Carnivore ? LOCTEXT("TitleHunters", "Hunters arrive") : LOCTEXT("TitleArrival", "New arrivals");
	}
	case EEvoEventType::Speciation:				return LOCTEXT("TitleSpeciation", "A species is born");
	case EEvoEventType::Custom:					return Event.Cause.SourceName.IsEmpty() ? LOCTEXT("TitleNews", "Something new") : Event.Cause.SourceName;
	case EEvoEventType::Innovation:
	case EEvoEventType::NewTrait:
	case EEvoEventType::BodyMilestone:
	case EEvoEventType::HistoricFirst:			return LOCTEXT("TitleFirst", "A first");
	case EEvoEventType::NewFood:				return LOCTEXT("TitleFood", "A new food");
	case EEvoEventType::Adaptation:				return LOCTEXT("TitleAdaptation", "A species is changing");
	case EEvoEventType::TraitSpread:			return LOCTEXT("TitleTrait", "A new trait");
	case EEvoEventType::GenerationMilestone:	return LOCTEXT("TitleGeneration", "Generation after generation");
	case EEvoEventType::PopulationMilestone:	return LOCTEXT("TitleHerd", "The herd is growing");
	case EEvoEventType::PopulationBoom:			return LOCTEXT("TitleBoom", "Population boom");
	case EEvoEventType::PopulationCrash:
		return Event.Importance == EEvoEventImportance::Major ? LOCTEXT("TitleEndangered", "A species is in danger") : LOCTEXT("TitleCrash", "Population collapse");
	case EEvoEventType::PressureShift:			return LOCTEXT("TitleThreat", "A new threat");
	case EEvoEventType::Colonization:			return LOCTEXT("TitleHome", "A new home");
	case EEvoEventType::Migration:				return LOCTEXT("TitleMigration", "A herd is leaving");
	case EEvoEventType::Outbreak:				return LOCTEXT("TitleOutbreak", "An epidemic");
	case EEvoEventType::Extinction:
		// The last animal of the planet is not one lineage among others.
		return Simulation.GetTotalPopulation() == 0 ? LOCTEXT("TitleSilence", "Nothing lives on the planet any more") : LOCTEXT("TitleExtinction", "A species has died out");
	case EEvoEventType::DivinePower:
	case EEvoEventType::Intervention:			return LOCTEXT("TitleGesture", "Your gesture");
	case EEvoEventType::ClimateShift:			return LOCTEXT("TitleClimate", "The climate is changing");
	case EEvoEventType::ResearchMilestone:		return LOCTEXT("TitleMilestone", "Milestone reached");
	case EEvoEventType::ResearchNode:			return LOCTEXT("TitleNode", "A new path is open");
	case EEvoEventType::Era:					return LOCTEXT("TitleEra", "A new era");
	default:									return LOCTEXT("TitleNews", "Something new");
	}
}

EEvoJournalCategory UEvoJournalSubsystem::GetEventJournalCategory(const UEvoSimulationSubsystem& Simulation, const FEvoEvent& Event)
{
	switch (Event.Type)
	{
	case EEvoEventType::SpeciesIntroduced:
	{
		const FEvoSpecies* Species = Simulation.FindSpecies(Event.GetSpecies(EEvoEventRole::Subject));
		return Species && Species->Diet == EEvoDiet::Carnivore ? EEvoJournalCategory::Danger : EEvoJournalCategory::Milestone;
	}
	case EEvoEventType::Speciation:
	case EEvoEventType::Innovation:
	case EEvoEventType::NewTrait:
	case EEvoEventType::BodyMilestone:
	case EEvoEventType::PopulationMilestone:
	case EEvoEventType::PopulationBoom:
	case EEvoEventType::Migration:
	case EEvoEventType::Colonization:
	case EEvoEventType::NewFood:
	case EEvoEventType::ResearchMilestone:
	case EEvoEventType::ResearchNode:
	case EEvoEventType::HistoricFirst:
	case EEvoEventType::Era:
		return EEvoJournalCategory::Milestone;
	case EEvoEventType::TraitSpread:
		return EEvoJournalCategory::Adaptation;
	case EEvoEventType::Intervention:
		return EEvoJournalCategory::Power;
	case EEvoEventType::Adaptation:
		return EEvoJournalCategory::Adaptation;
	case EEvoEventType::Outbreak:
	case EEvoEventType::PopulationCrash:
	case EEvoEventType::PressureShift:
	case EEvoEventType::Extinction:
	case EEvoEventType::ClimateShift:
		return EEvoJournalCategory::Danger;
	case EEvoEventType::DivinePower:
		return EEvoJournalCategory::Power;
	default:
		return EEvoJournalCategory::Info;
	}
}

FText FEvoSpecies::DescribeSplit() const
{
	switch (SplitKind)
	{
	case EEvoSplitKind::Geographic: return LOCTEXT("SplitGeographic", "Geographic · A barrier separated the breeding grounds.");
	case EEvoSplitKind::Island: return LOCTEXT("SplitIsland", "Island · A small island isolated one group.");
	case EEvoSplitKind::Climatic: return LOCTEXT("SplitClimatic", "Climatic · Thermal tolerances diverged across climates.");
	case EEvoSplitKind::Ecological: return LOCTEXT("SplitEcological", "Ecological · The two groups live or feed in different ways.");
	case EEvoSplitKind::Behavioural: return LOCTEXT("SplitBehavioural", "Behavioural · Mating preferences diverged.");
	default: return FText::GetEmpty();
	}
}

FText UEvoJournalSubsystem::DescribeEvent(const FEvoEvent& Event) const
{
	const UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(this);
	return Simulation ? DescribeSimulationEvent(*Simulation, Event) : Event.Text;
}

FText UEvoJournalSubsystem::DescribeSimulationEvent(const UEvoSimulationSubsystem& Simulation, const FEvoEvent& Event)
{
	using namespace EvoJournalWords;
	if (!Event.Text.IsEmpty())
	{
		return Event.Text;
	}
	const FEvoEventCause& Cause = Event.Cause;
	const FEvoEventConsequence& Result = Event.Consequence;
	const int32 SubjectId = Event.GetSpecies(EEvoEventRole::Subject);
	const FText Subject = SpeciesName(Simulation, SubjectId);

	switch (Event.Type)
	{
	case EEvoEventType::SpeciesIntroduced:
	{
		const FEvoSpecies* Species = Simulation.FindSpecies(SubjectId);
		if (Species && Species->Diet == EEvoDiet::Carnivore)
		{
			return FText::Format(LOCTEXT("PredatorsAppeared", "Predators appear: the {0} hunt the herbivores. Speed, vision and horns will be selected."), Subject);
		}
		if (Event.Context.Biome != INDEX_NONE && Result.Count > 0)
		{
			return FText::Format(LOCTEXT("SpeciesIntroduced", "A new species appears: the {0} ({1} individuals, {2})."), Subject, FText::AsNumber(Result.Count), BiomeName(Simulation, Event.Context.Biome));
		}
		return FText::Format(LOCTEXT("SpeciesAppeared", "A new species appears: the {0}."), Subject);
	}
	case EEvoEventType::Speciation:
	{
		// Speciation: the most telling moment of evolution, with what tells the two species apart.
		FText Main = FText::Format(LOCTEXT("Speciation", "Speciation! A population of {1} has drifted so far that it forms a new species: the {0}."),
			Subject, SpeciesName(Simulation, Event.GetSpecies(EEvoEventRole::Parent)));
		if (const FEvoSpecies* Daughter = Simulation.FindSpecies(SubjectId); Daughter && Daughter->SplitKind != EEvoSplitKind::Unknown)
		{
			Main = Join(Main, Daughter->DescribeSplit());
		}
		if (Result.Trait.IsNone())
		{
			return Main;
		}
		return Join(Main, FText::Format(LOCTEXT("SpeciationTrait", "Main difference: {0} {1} → {2}."),
			TraitName(Simulation, Result.Trait), FText::AsPercent(Result.Before), FText::AsPercent(Result.After)));
	}
	case EEvoEventType::Innovation:
		for (const FEvoAdaptationRule& Rule : Simulation.GetConfig()->Adaptations)
		{
			if (Result.Trait == StaticEnum<EEvoAdaptation>()->GetNameByValue(static_cast<int64>(Rule.Ability)))
			{
				return FText::Format(LOCTEXT("Observed", "{0} · {1} observed for the first time with {2} at level {3}."), Subject, Rule.Name, TraitName(Simulation, Cause.Source), Count(Cause.Value));
			}
		}
		return FText::Format(LOCTEXT("FirstGlide", "First glide for the {0}! A climber spread its level {1} membrane and glided from the canopy to a nearby cell."),
			Subject, Count(Cause.Value));
	case EEvoEventType::Migration:
		return FText::Format(LOCTEXT("Migration", "The {0} moved on: {1} animals left one place for another ({2} → {3})."),
			Subject, FText::AsNumber(Result.Count), EvoTell::Place(Simulation, FMath::RoundToInt(Result.Before)), EvoTell::Place(Simulation, FMath::RoundToInt(Result.After)));
	case EEvoEventType::Outbreak:
		return FText::Format(LOCTEXT("Outbreak", "Fever is spreading among the {0}. {1} are ill."), Subject, FText::AsNumber(Result.Count));
	case EEvoEventType::NewTrait:
		return FText::Format(LOCTEXT("NewTrait", "{0}: first individual with {1} at level {2} (its parent: {3})."),
			Subject, TraitName(Simulation, Result.Trait), Count(Result.After), Count(Result.Before));
	case EEvoEventType::BodyMilestone:
	{
		// Milestones of body forms (phase 7D-2): appearance, first use, first transmission, each with what was measured.
		const bool bLegs = Result.Trait == TEXT("RegainedLegs"), bUpright = Result.Trait == TEXT("Upright");
		const FText Form = FormName(Result.Trait);
		FNumberFormattingOptions Two;
		Two.MaximumFractionalDigits = 2;
		const FText Measures = bLegs ? FText::Format(LOCTEXT("MeasureLegs", "a pair that lay dormant bears {0} of the body again"), FText::AsPercent(Result.Before))
			: bUpright ? FText::Format(LOCTEXT("MeasureUpright", "uprightness {0}, balance {1}"), FText::AsNumber(Result.Before, &Two), FText::AsNumber(Result.After, &Two))
			: FText::Format(LOCTEXT("MeasureHands", "grasp {0}, thumb {1}"), FText::AsNumber(Result.Before, &Two), FText::AsNumber(Result.After, &Two));
		switch (Result.Count)
		{
		case 0: return FText::Format(LOCTEXT("MilestoneAppears", "{0} · {1}: first individual ({2})."), Subject, Form, Measures);
		case 1: return FText::Format(LOCTEXT("MilestoneUsed", "{0} · {1}: first use ({2})."), Subject, Form, Measures);
		default: return FText::Format(LOCTEXT("MilestoneHanded", "{0} · {1}: handed down from a parent to its young ({2})."), Subject, Form, Measures);
		}
	}
	case EEvoEventType::Adaptation:
	{
		// Explain which gene moved, so the player always knows why a species changed.
		const float Delta = Result.After - Result.Before;
		const FText Change = FText::AsPercent(FMath::Abs(Delta));
		const FText Main = Delta > 0.f
			? FText::Format(LOCTEXT("AdaptationUp", "The {0} adapt: {1} +{2}."), Subject, TraitName(Simulation, Result.Trait), Change)
			: FText::Format(LOCTEXT("AdaptationDown", "The {0} adapt: {1} -{2}."), Subject, TraitName(Simulation, Result.Trait), Change);
		const FText WithPressure = Cause.Kind == EEvoEventCauseKind::Pressure
			? Join(Main, FText::Format(LOCTEXT("AdaptationPressure", "Linked pressure: {0}."), PressureName(Simulation, Cause)))
			: Main;
		// Variation, possible drift or probable advantage: the player can tell chance from selection.
		switch (static_cast<EEvoChangeReading>(Result.Reading))
		{
		case EEvoChangeReading::Variation: return Join(WithPressure, LOCTEXT("ReadingVariation", "Within the usual variation of the population."));
		case EEvoChangeReading::Drift: return Join(WithPressure, LOCTEXT("ReadingDrift", "Possibly drift: chance alone could explain it."));
		case EEvoChangeReading::Advantage: return Join(WithPressure, LOCTEXT("ReadingAdvantage", "Probable advantage: well beyond chance, in line with the pressure."));
		default: return WithPressure;
		}
	}
	case EEvoEventType::GenerationMilestone:
		return FText::Format(LOCTEXT("GenerationMilestone", "{0}: generation {1} is born."), Subject, Count(Result.After));
	case EEvoEventType::PopulationMilestone:
		return FText::Format(LOCTEXT("PopulationMilestone", "The {0} now number {1}."), Subject, Count(Result.After));
	case EEvoEventType::PopulationBoom:
	{
		FNumberFormattingOptions OneDecimal;
		OneDecimal.MaximumFractionalDigits = 1;
		return FText::Format(LOCTEXT("PopulationBoom", "Population boom: the {0} grow from {1} to {2} in {3} ({4} offspring per lifetime)."),
			Subject, Count(Result.Before), Count(Result.After), FormatDuration(Result.Duration), FText::AsNumber(Cause.Value, &OneDecimal));
	}
	case EEvoEventType::PopulationCrash:
	{
		FText Text = FText::Format(LOCTEXT("PopulationCrash", "The {0} collapse: from {1} to {2} in {3}."),
			Subject, Count(Result.Before), Count(Result.After), FormatDuration(Result.Duration));
		Text = Join(Text, DescribeDeathCause(Simulation, Event));
		if (Event.Importance == EEvoEventImportance::Major)
		{
			Text = Join(Text, FText::Format(LOCTEXT("CrashEndangered", "Only {0} are left: the species is endangered."), Count(Result.After)));
		}
		return Text;
	}
	case EEvoEventType::PressureShift:
		switch (Cause.Pressure)
		{
		case EEvoSelectionPressure::Food:
			return FText::Format(LOCTEXT("PressureFood", "Food runs short for the {0}: starvation becomes their main threat."), Subject);
		case EEvoSelectionPressure::Predation:
		{
			const int32 PredatorId = Event.GetSpecies(EEvoEventRole::Cause);
			return PredatorId != INDEX_NONE
				? FText::Format(LOCTEXT("PressurePredator", "Predation becomes the main threat for the {0}: the {1} hunt them."), Subject, SpeciesName(Simulation, PredatorId))
				: FText::Format(LOCTEXT("PressurePredation", "Predation becomes the main threat for the {0}."), Subject);
		}
		case EEvoSelectionPressure::Competition:
			return FText::Format(LOCTEXT("PressureCompetition", "The {0} are crowded: competition becomes their main pressure."), Subject);
		case EEvoSelectionPressure::Reproduction:
			return FText::Format(LOCTEXT("PressureReproduction", "The {0} no longer renew themselves: too few births."), Subject);
		default:
			return FText::Format(LOCTEXT("PressureOther", "New main threat for the {0}: {1}."), Subject, PressureName(Simulation, Cause));
		}
	case EEvoEventType::NewFood:
		if (Result.Trait == FName(TEXT("Hunting")))
		{
			return FText::Format(LOCTEXT("FirstHunting", "Hunting first reaches 10% of the energy of the {0} ({1} this period)."), Subject, FText::AsPercent(Result.After));
		}
		return FText::Format(LOCTEXT("FirstFood", "For the {0}, {1} first reaches 10% of their energy ({2} this period)."), Subject, FoodName(Simulation, Result.Trait), FText::AsPercent(Result.After));
	case EEvoEventType::Colonization:
		if (Result.Trait == FName(TEXT("Canopy")))
		{
			return FText::Format(LOCTEXT("ColonizationCanopy", "The {0} settle in the canopy: {1} individuals now live in the trees, out of reach of the predators that cannot climb."),
				Subject, FText::AsNumber(Result.Count));
		}
		return FText::Format(LOCTEXT("Colonization", "The {0} settle in a new biome: {1} ({2} individuals)."),
			Subject, BiomeName(Simulation, Event.Context.Biome), FText::AsNumber(Result.Count));
	case EEvoEventType::Extinction:
	{
		FText Text = FText::Format(LOCTEXT("SpeciesExtinct", "The {0} lineage dies out after {1} generations."), Subject, FText::AsNumber(Event.Context.Generation));
		Text = Join(Text, DescribeDeathCause(Simulation, Event));
		if (Result.Count > 0)
		{
			Text = Join(Text, FText::Format(LOCTEXT("ExtinctDescendants", "Its descendants live on in {0} {0}|plural(one=species,other=species)."), FText::AsNumber(Result.Count)));
		}
		return Text;
	}
	case EEvoEventType::ResearchMilestone:
		if (Result.Count == 0) { return FText::Format(LOCTEXT("ResearchMilestoneOnly", "Milestone held: {0}. This challenge gives no more choices."), Cause.SourceName); }
		return FText::Format(LOCTEXT("ResearchMilestone", "Milestone held: {0}. {1} {1}|plural(one=choice,other=choices) to make in the research tree."), Cause.SourceName, Result.Count);
	case EEvoEventType::ResearchNode:
		return FText::Format(LOCTEXT("ResearchNode", "Research: {0}. The planet can now carry {1} individuals."), Cause.SourceName, Count(Result.After));
	case EEvoEventType::TraitSpread:
		return Result.Count <= 1
			? FText::Format(LOCTEXT("TraitAppeared", "First appearance: {1} among the {0}, by a chance mutation. Only its descendants can spread it."), Subject, TraitName(Simulation, Result.Trait))
			: FText::Format(LOCTEXT("TraitSpreads", "{0} is spreading: {1} animals carry it ({2} of the living), most of them {3}."), TraitName(Simulation, Result.Trait), FText::AsNumber(Result.Count), FText::AsPercent(Result.After), Subject);
	case EEvoEventType::Intervention:
		return FText::Format(LOCTEXT("Intervention", "Your gesture: {0}, {1} {1}|plural(one=cell,other=cells) ({2})."), Cause.SourceName, Result.Count, BiomeName(Simulation, Event.Context.Biome));
	case EEvoEventType::HistoricFirst:
	{
		const UEvoChronicleDefinition* Definition = Simulation.GetChronicleDefinition();
		const FEvoFirstDefinition* First = Definition ? Definition->FindFirst(Cause.Source) : nullptr;
		return First ? FText::Format(LOCTEXT("HistoricFirst", "A first for this planet: {0}. {1}"), First->Title, First->Sentence) : Cause.SourceName;
	}
	case EEvoEventType::Era:
	{
		const UEvoChronicleDefinition* Definition = Simulation.GetChronicleDefinition();
		const FEvoEraDefinition* Era = Definition ? Definition->FindEra(Cause.Source) : nullptr;
		const float Value = Result.After;
		return Era ? FText::Format(LOCTEXT("EraBegins", "{0} begins. {1}"), Era->Title, FText::Format(Era->Reason, Era->bShare ? FText::AsPercent(Value) : FText::AsNumber(FMath::RoundToInt(Value)))) : Cause.SourceName;
	}
	case EEvoEventType::DivinePower:
		return FText::Format(LOCTEXT("DivinePower", "{0}: {1} creatures perish."), Cause.SourceName, FText::AsNumber(Result.Count));
	case EEvoEventType::ClimateShift:
	{
		FNumberFormattingOptions Whole;
		Whole.MaximumFractionalDigits = 0;
		const FText Drift = Result.After >= 0.f
			? FText::Format(LOCTEXT("PositiveDegrees", "+{0}"), FText::AsNumber(Result.After, &Whole))
			: FText::AsNumber(Result.After, &Whole);
		return Result.After < Result.Before
			? FText::Format(LOCTEXT("ClimateCools", "The climate cools: {0} °C compared with the start."), Drift)
			: FText::Format(LOCTEXT("ClimateWarms", "The climate warms: {0} °C compared with the start."), Drift);
	}
	default:
		return StaticEnum<EEvoEventType>()->GetDisplayNameTextByValue(static_cast<int64>(Event.Type));
	}
}

#undef LOCTEXT_NAMESPACE
