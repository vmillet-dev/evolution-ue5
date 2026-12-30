// Evolution — the evolution director.

#include "Objectives/EvoDirectorSubsystem.h"
#include "Narrative/EvoJournalSubsystem.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Ecology/EvoFoodResource.h"
#include "Simulation/EvoLevelDefinition.h"
#include "Objectives/EvoObjective.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Narrative/EvoTell.h"
#include "Engine/World.h"

#define LOCTEXT_NAMESPACE "EvoDirector"

UEvoDirectorSubsystem* UEvoDirectorSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UEvoDirectorSubsystem>() : nullptr;
}

bool UEvoDirectorSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UEvoDirectorSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<UEvoSimulationSubsystem>();
	// From here and not from the first planet: whoever else listens comes after, in a new game as in one taken up again, and the journal keeps the same order.
	UEvoSimulation* Simulation = UEvoSimulation::Get(this);
	Simulation->OnSimulationStarted.AddUniqueDynamic(this, &ThisClass::HandlePlanetStarted);
	Simulation->OnStatisticsUpdated.AddUniqueDynamic(this, &ThisClass::HandleStatistics);
}

void UEvoDirectorSubsystem::HandleStatistics()
{
	const UEvoSimulation* Simulation = UEvoSimulation::Get(this);
	// A planet being made or read back counts its animals before it is announced: nothing is told of it yet.
	if (!Simulation || !Simulation->IsRunning() || !Simulation->GetLevel() || Simulation->GetLevel()->bIsBackgroundLevel || ObservedWorld != Simulation->GetWorldGeneration())
	{
		return;
	}
	UpdateChallenges();
	if (Simulation->GetSimTime() >= State.NextAnalysis)
	{
		State.NextAnalysis = Simulation->GetSimTime() + Simulation->GetConfig()->DirectorInterval;
		Analyse();
	}
}

void UEvoDirectorSubsystem::Reset(const FEvoDirectorState* Saved)
{
	const auto* Sim = UEvoSimulation::Get(this);
	if (!Sim || !Sim->GetLevel()) { return; }
	ObservedWorld = Sim->GetWorldGeneration();
	Signals = 0;
	State = Saved ? *Saved : FEvoDirectorState();
	if (!Saved)
	{
		State.LastEventfulTime = Sim->GetSimTime();
		State.NextAnalysis = Sim->GetSimTime() + Sim->GetConfig()->DirectorInterval;
	}
	Challenges.Reset();
	for (UEvoObjective* Source : Sim->GetLevel()->SecondaryObjectives)
	{
		UEvoObjective* Copy = Source ? DuplicateObject<UEvoObjective>(Source, this) : nullptr;
		const int32 Index = Challenges.Add(Copy);
		if (Copy && State.Started.Contains(Index))
		{
			Copy->Activate(Sim);
			Copy->StartTime = State.Started[Index];
			if (auto* Natural = Cast<UEvoObjective_NaturalSpeciation>(Copy))
			{
				Natural->SpeciesAtStart = State.SpeciesAtStart;
				Natural->BlessingsAtStart = State.BlessingsAtStart;
			}
		}
	}
}

void UEvoDirectorSubsystem::Signal(FName Key, float Cooldown, FName Sign, const FText& Title, const FText& Brief, const FText& Message, int32 Cell, int32 SpeciesId)
{
	const UEvoSimulation* Simulation = UEvoSimulation::Get(this);
	const float Now = Simulation ? Simulation->GetSimTime() : 0.f;
	if (const float* Last = State.LastSignal.Find(Key); Last && Now - *Last < Cooldown)
	{
		return;
	}
	State.LastSignal.Add(Key, Now);
	++Signals;
	if (UEvoJournalSubsystem* Journal = UEvoJournalSubsystem::Get(this))
	{
		FEvoJournalEntry Entry;
		Entry.Title = Title;
		Entry.Brief = Brief;
		Entry.Message = Message;
		Entry.Sign = Sign;
		Entry.Category = Sign.IsNone() ? EEvoJournalCategory::Danger : EEvoJournalCategory::Info;
		Entry.Cell = Cell;
		Entry.SpeciesId = SpeciesId;
		Journal->AddWritten(MoveTemp(Entry));
	}
	UE_LOG(LogEvolution, Display, TEXT("Director: %s"), *Message.ToString());
}

void UEvoDirectorSubsystem::Analyse()
{
	const UEvoSimulation* Simulation = UEvoSimulation::Get(this);
	if (!Simulation || !Simulation->HasWorld())
	{
		return;
	}
	const UEvoSimulationConfig* Config = Simulation->GetConfig();
	const float Now = Simulation->GetSimTime();

	// 1) Close to extinction: an informative alert, never a rescue.
	for (const FEvoSpecies& S : Simulation->GetAllSpecies())
	{
		if (!S.bExtinct && S.Population > 0 && S.Population <= Config->NearExtinctionPopulation && S.PeakPopulation >= 3 * Config->NearExtinctionPopulation)
		{
			Signal(FName(*FString::Printf(TEXT("Rare%d"), S.Id)), 240.f, NAME_None,
				FText::Format(LOCTEXT("NearExtinctionTitle", "Only {0} {1} left"), FText::AsNumber(S.Population), S.Name), FText::Format(LOCTEXT("NearExtinctionBrief", "Once {0}"), FText::AsNumber(S.PeakPopulation)),
				FText::Format(LOCTEXT("NearExtinction", "Alert: only {0} {1} are left (once {2}). Their refuges and their food are on the maps."),
					FText::AsNumber(S.Population), S.Name, FText::AsNumber(S.PeakPopulation)), INDEX_NONE, S.Id);
		}
	}

	// 2) Isolated populations: their divergence is worth following (comparison in the inspector).
	for (const FEvoSpecies& S : Simulation->GetAllSpecies())
	{
		FEvoPopulationComparison Comparison;
		if (!S.bExtinct && S.Population >= 10 && Simulation->ComparePopulations(S.Id, Comparison) && !Comparison.A.History.Founders && Simulation->GetLands().Of(Comparison.A.HomeCell) != Simulation->GetLands().Of(Comparison.B.HomeCell))
		{
			Signal(FName(*FString::Printf(TEXT("Isolated%d"), S.Id)), 900.f, TEXT("Genes"),
				FText::Format(LOCTEXT("IsolatedTitle", "The {0} live in two places"), S.Name), FText::Format(LOCTEXT("IsolatedBrief", "{0}; {1}"), EvoTell::Place(*Simulation, Comparison.A.HomeCell), EvoTell::Small(EvoTell::Place(*Simulation, Comparison.B.HomeCell))),
				FText::Format(LOCTEXT("Isolated", "The {0} live in two separate places ({1}: {2}, {3}: {4}). Their divergence can be followed from the page of the species."),
					S.Name, Comparison.A.Place, FText::AsNumber(Comparison.A.Count), Comparison.B.Place, FText::AsNumber(Comparison.B.Count)), Comparison.B.HomeCell, S.Id);
		}
	}

	// 3) Opportunities: food waiting in a habitat layer that nobody occupies (vision 13.1). A possibility, not a promise.
	// At most one habitat suggestion per analysis, even on a new planet with many vacant niches.
	const float* LastTip = State.LastSignal.Find(TEXT("LastOpportunity"));
	const bool bSuggest = !LastTip || Now - *LastTip >= 120.f;
	for (uint8 Layer = 0; bSuggest && Layer < EvoLayerCount; ++Layer)
	{
		const FName Key(*FString::Printf(TEXT("Opportunity%d"), Layer));
		if (const float* Last = State.LastSignal.Find(Key); Last && Now - *Last < 600.f) { continue; }
		const TConstArrayView<int32> LayerFoods = Simulation->GetLayerFoods(Layer);
		if (LayerFoods.IsEmpty()) { continue; }
		double Energy = 0.0;
		int32 Occupants = 0, BestCell = INDEX_NONE, BestFood = INDEX_NONE;
		float BestEnergy = 0.f;
		for (int32 Cell = 0; Cell < Simulation->GetNumCells(); ++Cell)
		{
			if (!Simulation->IsCellLayerOpen(Cell, Layer)) { continue; }
			Occupants += Simulation->GetLayerCount(Cell, Layer);
			float Here = 0.f;
			float Peak = 0.f;
			int32 LocalFood = INDEX_NONE;
			for (const int32 F : LayerFoods)
			{
				const float Yield = Simulation->GetFoodAmount(F, Cell) * Simulation->GetFood(F)->EnergyValue;
				Here += Yield;
				if (Yield > Peak) { Peak = Yield; LocalFood = F; }
			}
			Energy += Here;
			if (Here > BestEnergy) { BestEnergy = Here; BestCell = Cell; BestFood = LocalFood; }
		}
		if (BestFood != INDEX_NONE && Occupants == 0 && Energy >= Config->OpportunityEnergy)
		{
			const FEvoHabitat* Habitat = Simulation->Habitat(Layer);
			const UEvoFoodResource* Food = Simulation->GetFood(BestFood);
			State.LastSignal.Add(TEXT("LastOpportunity"), Now);
			Signal(Key, 600.f, TEXT("Room"),
				LOCTEXT("OpportunityTitle", "Food nobody eats"), FText::Format(LOCTEXT("OpportunityBrief", "{0}, {1}"), Food ? EvoTell::Capital(Food->DisplayName) : FText::GetEmpty(), Habitat ? EvoTell::Small(Habitat->Name) : FText::GetEmpty()),
				FText::Format(LOCTEXT("Opportunity", "Opportunity: the {0} hold {1} that no animal uses yet. A body able to reach them would find room there (Potentials map)."),
					Habitat ? Habitat->Name : FText::GetEmpty(), Food ? Food->DisplayName : FText::GetEmpty()), BestCell, INDEX_NONE);
			break;
		}
	}

	// 4) A long stable period: new pressures would open new paths (it is not a failure to watch a stable world).
	const TArray<FEvoEvent>& Events = Simulation->GetEvents();
	for (int32 Index = Events.Num() - 1; Index >= 0 && Events[Index].Id > State.LastEventId; --Index)
	{
		switch (Events[Index].Type)
		{
		case EEvoEventType::Adaptation: case EEvoEventType::Speciation: case EEvoEventType::NewTrait: case EEvoEventType::Innovation: case EEvoEventType::BodyMilestone:
		case EEvoEventType::NewFood: case EEvoEventType::Colonization: case EEvoEventType::Extinction:
			State.LastEventfulTime = FMath::Max(State.LastEventfulTime, static_cast<double>(Events[Index].Time));
			break;
		default:
			break;
		}
	}
	if (!Events.IsEmpty()) { State.LastEventId = Events.Last().Id; }
	if (Now - State.LastEventfulTime >= Config->StagnationSeconds && Simulation->GetTotalPopulation() > 0)
	{
		Signal(TEXT("Stable"), Config->StagnationSeconds, TEXT("Steady"),
			LOCTEXT("StableTitle", "A long calm"), FText::Format(LOCTEXT("StableBrief", "{0} min without anything new"), FText::AsNumber(FMath::RoundToInt((Now - State.LastEventfulTime) / 60.f))),
			FText::Format(LOCTEXT("Stable", "The world has been stable for {0} minutes. A change of climate, relief or vegetation would bring new pressures; the Potentials map shows the unused habitats."),
				FText::AsNumber(FMath::RoundToInt((Now - State.LastEventfulTime) / 60.f))), INDEX_NONE, INDEX_NONE);
	}

	// 5) Propose the secondary challenges that the ecosystem made relevant.
	for (int32 Index = 0; Index < Challenges.Num(); ++Index)
	{
		// The order in the level prioritises short-lived opportunities (a glaciation, new hunters).
		int32 Replace = INDEX_NONE;
		if (State.Started.Num() >= Config->MaxActiveChallenges)
		{
			for (const auto& Entry : State.Started) { Replace = FMath::Max(Replace, Entry.Key); }
			if (Replace <= Index) { break; }
		}
		auto* Objective = Challenges[Index].Get();
		if (!Objective || State.Completed.Contains(Index) || State.Started.Contains(Index) || !Objective->IsRelevant(Simulation)) { continue; }
		Objective->Activate(Simulation);
		if (Objective->EvaluateProgress(Simulation) >= 1.f) { continue; }
		if (Replace != INDEX_NONE) { State.Started.Remove(Replace); }
		State.Started.Add(Index, Objective->StartTime);
		if (const auto* Natural = Cast<UEvoObjective_NaturalSpeciation>(Objective))
		{
			State.SpeciesAtStart = Natural->SpeciesAtStart;
			State.BlessingsAtStart = Natural->BlessingsAtStart;
		}
		Signal(FName(*FString::Printf(TEXT("Challenge%d"), Index)), 120.f, TEXT("Star"),
			LOCTEXT("ChallengeProposedTitle", "An optional goal"), Objective->Description,
			FText::Format(LOCTEXT("ChallengeProposed", "Challenge proposed: {0}."), Objective->Description), INDEX_NONE, INDEX_NONE);
	}
}

void UEvoDirectorSubsystem::UpdateChallenges()
{
	const UEvoSimulation* Simulation = UEvoSimulation::Get(this);
	for (auto It = State.Started.CreateIterator(); It; ++It)
	{
		const int32 Index = It.Key();
		UEvoObjective* Objective = Challenges.IsValidIndex(Index) ? Challenges[Index].Get() : nullptr;
		if (!Objective || !Objective->IsRelevant(Simulation)
			|| (Objective->IsA<UEvoObjective_NaturalSpeciation>() && Simulation->GetBlessingsGranted() != State.BlessingsAtStart))
		{
			It.RemoveCurrent();
			continue;
		}
		if (Objective->EvaluateProgress(Simulation) >= 1.f && Simulation->GetSimTime() - Objective->StartTime >= Objective->MinActiveSeconds)
		{
			It.RemoveCurrent();
			State.Completed.Add(Index);
			if (UEvoPowerSubsystem* Powers = UEvoPowerSubsystem::Get(this)) { Powers->AddEnergy(Objective->EnergyReward); }
			if (UEvoJournalSubsystem* Journal = UEvoJournalSubsystem::Get(this))
			{
				FEvoJournalEntry Entry;
				Entry.Title = LOCTEXT("ChallengeDoneTitle", "Optional goal reached");
				Entry.Brief = Objective->Description;
				Entry.Message = FText::Format(LOCTEXT("ChallengeDone", "Challenge met: {0}."), Objective->Description);
				Entry.Category = EEvoJournalCategory::Objective;
				Journal->AddWritten(MoveTemp(Entry));
			}
			UE_LOG(LogEvolution, Display, TEXT("Director: challenge met: %s"), *Objective->Description.ToString());
		}
	}
}

TArray<FEvoChallengeView> UEvoDirectorSubsystem::GetActiveChallenges() const
{
	TArray<FEvoChallengeView> Views;
	const UEvoSimulation* Simulation = UEvoSimulation::Get(this);
	for (const auto& Pair : State.Started)
	{
		if (const UEvoObjective* Objective = Challenges.IsValidIndex(Pair.Key) ? Challenges[Pair.Key].Get() : nullptr)
		{
			FEvoChallengeView& View = Views.AddDefaulted_GetRef();
			View.Description = Objective->Description;
			View.Progress = Objective->GetProgressText(Simulation);
			View.Fraction = Objective->EvaluateProgress(Simulation);
		}
	}
	return Views;
}

#undef LOCTEXT_NAMESPACE
