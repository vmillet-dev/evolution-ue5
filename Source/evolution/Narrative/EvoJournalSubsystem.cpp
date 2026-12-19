// Evolution — event journal and emergent narration.

#include "Narrative/EvoJournalSubsystem.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Engine/World.h"

#define LOCTEXT_NAMESPACE "EvoJournal"

namespace EvoJournalPrivate
{
	static const int32 PopulationMilestones[] = { 50, 100, 200, 300, 500, 1000, 1500 };
	static const int32 GenerationMilestones[] = { 10, 25, 50, 100, 200, 400 };
	static constexpr float AdaptationThreshold = 0.08f;
	static constexpr float WatchInterval = 0.5f;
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

TStatId UEvoJournalSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UEvoJournalSubsystem, STATGROUP_Tickables);
}

void UEvoJournalSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (UEvoSimulationSubsystem* Simulation = InWorld.GetSubsystem<UEvoSimulationSubsystem>(); Simulation && !bBound)
	{
		Simulation->OnSimulationStarted.AddDynamic(this, &ThisClass::HandleSimulationStarted);
		Simulation->OnSpeciesAppeared.AddDynamic(this, &ThisClass::HandleSpeciesAppeared);
		Simulation->OnSpeciesExtinct.AddDynamic(this, &ThisClass::HandleSpeciesExtinct);
		bBound = true;
	}
}

void UEvoJournalSubsystem::Reset()
{
	Entries.Reset();
	Watches.Reset();
}

void UEvoJournalSubsystem::AddEntry(const FText& Message, EEvoJournalCategory Category, int32 Cell, int32 SpeciesId, bool bMajor)
{
	FEvoJournalEntry& Entry = Entries.AddDefaulted_GetRef();
	Entry.Message = Message;
	Entry.Category = Category;
	Entry.Cell = Cell;
	Entry.SpeciesId = SpeciesId;
	Entry.bMajor = bMajor;
	if (const UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(this))
	{
		Entry.SimTime = Simulation->GetSimTime();
	}

	constexpr int32 MaxEntries = 200;
	if (Entries.Num() > MaxEntries)
	{
		Entries.RemoveAt(0, Entries.Num() - MaxEntries);
	}
	OnEntryAdded.Broadcast(Entries.Last());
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

void UEvoJournalSubsystem::HandleSimulationStarted()
{
	Watches.Reset();
	WatchTimer = 0.f;
}

int32 UEvoJournalSubsystem::FindSpeciesCell(const UEvoSimulationSubsystem& Simulation, int32 SpeciesId) const
{
	for (const FEvoCreature& C : Simulation.GetCreatures())
	{
		if (C.SpeciesId == SpeciesId && C.bAlive)
		{
			return C.Cell;
		}
	}
	return INDEX_NONE;
}

void UEvoJournalSubsystem::HandleSpeciesAppeared(int32 SpeciesId)
{
	const UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(this);
	const FEvoSpecies* Species = Simulation ? Simulation->FindSpecies(SpeciesId) : nullptr;
	if (!Species)
	{
		return;
	}
	const FEvoSpecies* Parent = Simulation->FindSpecies(Species->ParentSpeciesId);
	if (Parent)
	{
		// Speciation: the most telling moment of evolution, worth a pause.
		AddEntry(FText::Format(LOCTEXT("Speciation", "Speciation! A population of {1} has drifted so far that it forms a new species: the {0}."), Species->Name, Parent->Name),
			EEvoJournalCategory::Milestone, INDEX_NONE, SpeciesId, true);
	}
	else if (Species->Diet == EEvoDiet::Carnivore)
	{
		AddEntry(FText::Format(LOCTEXT("PredatorsAppeared", "Predators appear: the {0} hunt the herbivores. Speed, vision and horns will be selected."), Species->Name),
			EEvoJournalCategory::Danger, INDEX_NONE, SpeciesId, false);
	}
	else
	{
		AddEntry(FText::Format(LOCTEXT("SpeciesAppeared", "A new species appears: the {0}."), Species->Name), EEvoJournalCategory::Milestone, INDEX_NONE, SpeciesId, false);
	}
}

void UEvoJournalSubsystem::HandleSpeciesExtinct(int32 SpeciesId)
{
	const UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(this);
	const FEvoSpecies* Species = Simulation ? Simulation->FindSpecies(SpeciesId) : nullptr;
	if (!Species)
	{
		return;
	}
	AddEntry(FText::Format(LOCTEXT("SpeciesExtinct", "The {0} lineage dies out after {1} generations."), Species->Name, FText::AsNumber(Species->MaxGeneration)),
		EEvoJournalCategory::Danger, INDEX_NONE, SpeciesId, true);
	Watches.Remove(SpeciesId);
}

void UEvoJournalSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	WatchTimer -= DeltaTime;
	if (WatchTimer > 0.f)
	{
		return;
	}
	WatchTimer = EvoJournalPrivate::WatchInterval;

	if (const UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(this); Simulation && Simulation->IsRunning())
	{
		WatchSpecies(*Simulation);
	}
}

void UEvoJournalSubsystem::WatchSpecies(const UEvoSimulationSubsystem& Simulation)
{
	using namespace EvoJournalPrivate;
	const UEvoGenomeConfig* GenomeConfig = Simulation.GetGenomeConfig();

	for (const FEvoSpecies& S : Simulation.GetAllSpecies())
	{
		if (S.bExtinct || S.Population == 0)
		{
			continue;
		}

		FSpeciesWatch* Watch = Watches.Find(S.Id);
		if (!Watch)
		{
			// First sight: skip milestones already passed (loaded games).
			Watch = &Watches.Add(S.Id);
			Watch->ReferenceGenes = S.GeneMean;
			Watch->ReferenceTime = Simulation.GetSimTime();
			while (Watch->NextPopulationMilestone < UE_ARRAY_COUNT(PopulationMilestones) && S.PeakPopulation >= PopulationMilestones[Watch->NextPopulationMilestone])
			{
				++Watch->NextPopulationMilestone;
			}
			while (Watch->NextGenerationMilestone < UE_ARRAY_COUNT(GenerationMilestones) && S.MaxGeneration >= GenerationMilestones[Watch->NextGenerationMilestone])
			{
				++Watch->NextGenerationMilestone;
			}
			continue;
		}

		if (Watch->NextPopulationMilestone < UE_ARRAY_COUNT(PopulationMilestones) && S.Population >= PopulationMilestones[Watch->NextPopulationMilestone])
		{
			const int32 Milestone = PopulationMilestones[Watch->NextPopulationMilestone++];
			AddEntry(FText::Format(LOCTEXT("PopulationMilestone", "The {0} now number {1}."), S.Name, FText::AsNumber(Milestone)),
				EEvoJournalCategory::Milestone, FindSpeciesCell(Simulation, S.Id), S.Id, false);
		}

		if (Watch->NextGenerationMilestone < UE_ARRAY_COUNT(GenerationMilestones) && S.MaxGeneration >= GenerationMilestones[Watch->NextGenerationMilestone])
		{
			const int32 Milestone = GenerationMilestones[Watch->NextGenerationMilestone++];
			AddEntry(FText::Format(LOCTEXT("GenerationMilestone", "{0}: generation {1} is born."), S.Name, FText::AsNumber(Milestone)),
				EEvoJournalCategory::Info, FindSpeciesCell(Simulation, S.Id), S.Id, false);
		}

		// Adaptation: explain which gene moved, so the player always knows why a species changed.
		if (GenomeConfig && S.Population >= 8)
		{
			int32 BestGene = INDEX_NONE;
			float BestDelta = 0.f;
			for (int32 G = 0; G < GenomeConfig->NumGenes(); ++G)
			{
				const float Delta = S.GeneMean.Values[G] - Watch->ReferenceGenes.Values[G];
				if (FMath::Abs(Delta) > FMath::Abs(BestDelta))
				{
					BestDelta = Delta;
					BestGene = G;
				}
			}
			if (BestGene != INDEX_NONE && FMath::Abs(BestDelta) >= AdaptationThreshold)
			{
				const FText GeneName = GenomeConfig->GetGeneDisplayName(BestGene);
				const FText Change = FText::AsPercent(FMath::Abs(BestDelta));
				const FText Message = BestDelta > 0.f
					? FText::Format(LOCTEXT("AdaptationUp", "The {0} adapt: {1} +{2}."), S.Name, GeneName, Change)
					: FText::Format(LOCTEXT("AdaptationDown", "The {0} adapt: {1} -{2}."), S.Name, GeneName, Change);
				AddEntry(Message, EEvoJournalCategory::Adaptation, FindSpeciesCell(Simulation, S.Id), S.Id, false);
				Watch->ReferenceGenes = S.GeneMean;
				Watch->ReferenceTime = Simulation.GetSimTime();
			}
		}

		// Endangered species alert (once until it recovers).
		const bool bEndangered = S.PeakPopulation >= 20 && S.Population < FMath::Max(8, S.PeakPopulation / 5);
		if (bEndangered && !Watch->bDangerAnnounced)
		{
			Watch->bDangerAnnounced = true;
			AddEntry(FText::Format(LOCTEXT("Endangered", "The {0} are endangered: only {1} left."), S.Name, FText::AsNumber(S.Population)),
				EEvoJournalCategory::Danger, FindSpeciesCell(Simulation, S.Id), S.Id, true);
		}
		else if (!bEndangered && S.Population > FMath::Max(16, S.PeakPopulation / 3))
		{
			Watch->bDangerAnnounced = false;
		}
	}
}

#undef LOCTEXT_NAMESPACE
