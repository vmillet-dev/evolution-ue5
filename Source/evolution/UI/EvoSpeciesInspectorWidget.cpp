// Evolution — species inspector.

#include "UI/EvoSpeciesInspectorWidget.h"
#include "UI/EvoGeneBarWidget.h"
#include "UI/EvoGraphWidget.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Core/EvoPlayerController.h"
#include "Components/TextBlock.h"
#include "Components/EditableTextBox.h"
#include "Components/Button.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"

#define LOCTEXT_NAMESPACE "EvoUI"

void UEvoSpeciesInspectorWidget::NativeConstruct()
{
	PreviousButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandlePrevious);
	NextButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleNext);
	GraphGeneButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleGraphGene);
	NameBox->OnTextCommitted.AddUniqueDynamic(this, &ThisClass::HandleNameCommitted);
	BuildGeneBars();
	Super::NativeConstruct();
}

void UEvoSpeciesInspectorWidget::BuildGeneBars()
{
	GeneList->ClearChildren();
	GeneBars.Reset();
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	const UEvoGenomeConfig* GenomeConfig = Simulation ? Simulation->GetGenomeConfig() : nullptr;
	if (!GeneBarClass || !GenomeConfig)
	{
		return;
	}
	for (const EEvoGene Gene : TEnumRange<EEvoGene>())
	{
		UEvoGeneBarWidget* Bar = CreateWidget<UEvoGeneBarWidget>(this, GeneBarClass);
		const FEvoGeneDefinition& Def = GenomeConfig->GetGene(Gene);
		Bar->Setup(Gene, Def.DisplayName, Def.Description, Def.UIColor);
		if (UVerticalBoxSlot* BoxSlot = GeneList->AddChildToVerticalBox(Bar))
		{
			BoxSlot->SetPadding(FMargin(0.f, 2.f));
		}
		GeneBars.Add(Bar);
	}
}

void UEvoSpeciesInspectorWidget::CycleSpecies(int32 Direction)
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	AEvoPlayerController* Controller = GetEvoController();
	if (!Simulation || !Controller)
	{
		return;
	}
	const TArray<int32> Ids = Simulation->GetSpeciesIds(true);
	if (Ids.Num() == 0)
	{
		return;
	}
	const int32 Current = FMath::Max(0, Ids.IndexOfByKey(Controller->GetInspectedSpecies()));
	Controller->SetInspectedSpecies(Ids[(Current + Direction + Ids.Num()) % Ids.Num()]);
	Refresh();
}

void UEvoSpeciesInspectorWidget::HandlePrevious() { CycleSpecies(-1); }
void UEvoSpeciesInspectorWidget::HandleNext() { CycleSpecies(1); }

void UEvoSpeciesInspectorWidget::HandleGraphGene()
{
	GraphGene = static_cast<EEvoGene>((static_cast<int32>(GraphGene) + 1) % EvoGeneCount);
	Refresh();
}

void UEvoSpeciesInspectorWidget::HandleNameCommitted(const FText& Text, ETextCommit::Type CommitMethod)
{
	UEvoSimulationSubsystem* Simulation = GetSimulation();
	if (Simulation && CommitMethod != ETextCommit::OnCleared && DisplayedSpecies != INDEX_NONE)
	{
		Simulation->RenameSpecies(DisplayedSpecies, Text);
	}
}

void UEvoSpeciesInspectorWidget::Refresh()
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	const AEvoPlayerController* Controller = GetEvoController();
	if (!Simulation || !Controller)
	{
		return;
	}
	if (GeneBars.Num() == 0)
	{
		BuildGeneBars();
	}

	FEvoSpecies Species;
	if (!Simulation->GetSpecies(Controller->GetInspectedSpecies(), Species))
	{
		SetText(PopulationText, LOCTEXT("NoSpecies", "No species yet: introduce life!"));
		return;
	}

	// Don't overwrite the name while the player is typing it.
	if (DisplayedSpecies != Species.Id || !NameBox->HasKeyboardFocus())
	{
		NameBox->SetText(Species.Name);
	}
	DisplayedSpecies = Species.Id;

	SetText(PopulationText, Species.bExtinct
		? FText::Format(LOCTEXT("Extinct", "Extinct  \u00B7  peak {0}"), FText::AsNumber(Species.PeakPopulation))
		: FText::Format(LOCTEXT("Population", "{0} individuals  \u00B7  generation {1}"), FText::AsNumber(Species.Population), FText::AsNumber(Species.MaxGeneration)));

	// Main cause of death explains the selection pressure.
	static const FText CauseNames[] = {
		LOCTEXT("CauseStarvation", "hunger"), LOCTEXT("CauseOldAge", "old age"), LOCTEXT("CauseCold", "cold"),
		LOCTEXT("CauseHeat", "heat"), LOCTEXT("CauseCatastrophe", "catastrophes") };
	int32 BestCause = INDEX_NONE;
	int32 BestCount = 0;
	for (int32 Cause = 0; Cause < Species.DeathsByCause.Num() && Cause < UE_ARRAY_COUNT(CauseNames); ++Cause)
	{
		if (Species.DeathsByCause[Cause] > BestCount)
		{
			BestCount = Species.DeathsByCause[Cause];
			BestCause = Cause;
		}
	}
	const FText Tolerance = FText::Format(LOCTEXT("Tolerance", "Comfortable from {0}\u00B0C to {1}\u00B0C (best: {2}\u00B0C)"),
		FText::AsNumber(FMath::RoundToInt(Species.MeanColdLimit)), FText::AsNumber(FMath::RoundToInt(Species.MeanHeatLimit)), FText::AsNumber(FMath::RoundToInt(Species.BestColdLimit)));
	const FText Diet = FText::Format(LOCTEXT("Diet", "Herbivore  \u00B7  {0} pairs of legs"), FText::AsNumber(FMath::RoundToInt(Species.MeanLegPairs)));
	const FText Cause = BestCause != INDEX_NONE ? FText::Format(LOCTEXT("MainCause", "Main cause of death: {0}"), CauseNames[BestCause]) : FText::GetEmpty();
	SetText(DetailsText, FText::Format(LOCTEXT("Details", "{0}\n{1}\n{2}"), Diet, Tolerance, Cause));

	// Followed individual marker.
	FEvoCreatureView Followed;
	const bool bHasFollowed = Simulation->GetCreatureView(Controller->GetFollowedCreature(), Followed) && Followed.SpeciesId == Species.Id;
	for (int32 Index = 0; Index < GeneBars.Num(); ++Index)
	{
		const EEvoGene Gene = static_cast<EEvoGene>(Index);
		GeneBars[Index]->SetValues(Species.GeneMean.Get(Gene), Species.GeneStdDev.Get(Gene), bHasFollowed ? Followed.Genome.Get(Gene) : -1.f);
	}
	SetText(FollowText, bHasFollowed
		? FText::Format(LOCTEXT("Following", "Following: generation {0}, energy {1}, age {2} s (white marks)"), FText::AsNumber(Followed.Generation), FText::AsPercent(Followed.EnergyRatio), FText::AsNumber(FMath::RoundToInt(Followed.Age)))
		: LOCTEXT("FollowHint", "Double-click a creature to follow it."));

	// Population curve with the chosen gene's mean.
	TArray<float> GeneCurve;
	GeneCurve.Reserve(Species.GeneHistory.Num());
	for (const FEvoGeneVector& Sample : Species.GeneHistory)
	{
		GeneCurve.Add(Sample.Get(GraphGene));
	}
	const UEvoGenomeConfig* GenomeConfig = Simulation->GetGenomeConfig();
	const FLinearColor GeneColor = GenomeConfig ? GenomeConfig->GetGeneColor(GraphGene) : FLinearColor::White;
	Graph->SetSeries(Species.PopulationHistory, GeneCurve, GeneColor);
	SetText(GraphLegendText, FText::Format(LOCTEXT("GraphLegend", "Population  +  {0}"), GenomeConfig ? GenomeConfig->GetGeneDisplayName(GraphGene) : FText::GetEmpty()));
}

#undef LOCTEXT_NAMESPACE
