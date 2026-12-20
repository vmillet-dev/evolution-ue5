// Evolution — species inspector.

#include "UI/EvoSpeciesInspectorWidget.h"
#include "UI/EvoGeneBarWidget.h"
#include "UI/EvoGraphWidget.h"
#include "UI/EvoHUDWidget.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Genetics/EvoInnovationDefinition.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Environment/EvoEnvironmentFactor.h"
#include "Ecology/EvoFoodResource.h"
#include "Creatures/EvoSpeciesArchetype.h"
#include "Core/EvoPlayerController.h"
#include "Components/TextBlock.h"
#include "Components/EditableTextBox.h"
#include "Components/Button.h"
#include "Components/PanelWidget.h"
#include "Components/ScrollBox.h"

#define LOCTEXT_NAMESPACE "EvoUI"

void UEvoSpeciesInspectorWidget::NativeConstruct()
{
	NeedsButton->OnClicked.AddUniqueDynamic(this, &ThisClass::ShowNeeds);
	BiologyButton->OnClicked.AddUniqueDynamic(this, &ThisClass::ShowBiology);
	GenesButton->OnClicked.AddUniqueDynamic(this, &ThisClass::ShowGenes);
	CompareButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleCompare);
	LineageButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleLineage);
	CodexButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleCodex);
	LifeButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleLife);
	PreviousButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandlePrevious);
	NextButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleNext);
	GraphGeneButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleGraphGene);
	NameBox->OnTextCommitted.AddUniqueDynamic(this, &ThisClass::HandleNameCommitted);
	DetailsText->SetVisibility(ESlateVisibility::Visible);
	BuildGeneBars();
	Super::NativeConstruct();
}

// Section shortcuts scroll the same document. No data disappears when changing sections.
void UEvoSpeciesInspectorWidget::ShowNeeds() { InspectorScroll->ScrollToStart(); }
void UEvoSpeciesInspectorWidget::ShowBiology() { InspectorScroll->ScrollWidgetIntoView(BiologyHeading, false, EDescendantScrollDestination::TopOrLeft); }
void UEvoSpeciesInspectorWidget::ShowGenes() { InspectorScroll->ScrollWidgetIntoView(GeneHeading, false, EDescendantScrollDestination::TopOrLeft); }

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
	for (int32 Gene = 0; Gene < GenomeConfig->NumGenes(); ++Gene)
	{
		UEvoGeneBarWidget* Bar = CreateWidget<UEvoGeneBarWidget>(this, GeneBarClass);
		const FEvoGeneDefinition& Def = GenomeConfig->Genes[Gene];
		Bar->Setup(Gene, Def.DisplayName, Def.Description, Def.UIColor);
		GeneList->AddChild(Bar);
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

void UEvoSpeciesInspectorWidget::HandleLineage()
{
	auto* Controller = GetEvoController();
	if (Controller && Controller->GetHUDWidget()) { Controller->GetHUDWidget()->ShowLineage(DisplayedSpecies); }
}

void UEvoSpeciesInspectorWidget::HandleCodex()
{
	auto* Controller = GetEvoController();
	if (Controller && Controller->GetHUDWidget()) { Controller->GetHUDWidget()->ShowBook(EEvoBookPage::Codex, DisplayedSpecies); }
}

void UEvoSpeciesInspectorWidget::HandleLife()
{
	auto* Controller = GetEvoController();
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	if (!Controller || !Simulation || !Controller->GetHUDWidget()) { return; }
	const FEvoCreature* Subject = Simulation->FindCreature(Controller->GetFollowedCreature());
	if (!Subject || Subject->SpeciesId != DisplayedSpecies)
	{
		Subject = Simulation->GetCreatures().FindByPredicate([this](const FEvoCreature& C) { return C.bAlive && C.SpeciesId == DisplayedSpecies; });
	}
	if (Subject) { Controller->GetHUDWidget()->ShowBook(EEvoBookPage::Life, Subject->Id); }
}

void UEvoSpeciesInspectorWidget::HandleCompare()
{
	auto* Controller = GetEvoController();
	if (Controller && Controller->GetHUDWidget()) { Controller->GetHUDWidget()->ShowComparison(DisplayedSpecies); }
}

void UEvoSpeciesInspectorWidget::HandlePrevious() { CycleSpecies(-1); }
void UEvoSpeciesInspectorWidget::HandleNext() { CycleSpecies(1); }

void UEvoSpeciesInspectorWidget::HandleGraphGene()
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	const int32 NumGenes = (Simulation && Simulation->GetGenomeConfig()) ? FMath::Max(1, Simulation->GetGenomeConfig()->NumGenes()) : 1;
	GraphGene = (GraphGene + 1) % NumGenes;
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
		InspectorScroll->SetVisibility(ESlateVisibility::Collapsed);
		SetText(SpeciesName, FText::GetEmpty());
		NameBox->SetText(FText::GetEmpty());
		SetText(PopulationText, LOCTEXT("NoSpecies", "No species yet: introduce life!"));
		return;
	}

	InspectorScroll->SetVisibility(ESlateVisibility::Visible);
	// Don't overwrite the name while the player is typing it.
	const bool bEditingName = NameBox->HasKeyboardFocus() || NameBox->HasFocusedDescendants();
	SpeciesName->SetRenderOpacity(bEditingName ? 0.f : 1.f);
	NameBox->SetRenderOpacity(bEditingName ? 1.f : 0.f);
	SetText(SpeciesName, Species.Name);
	if (DisplayedSpecies != Species.Id || (!bEditingName && !NameBox->GetText().EqualTo(Species.Name)))
	{
		NameBox->SetText(Species.Name);
	}
	DisplayedSpecies = Species.Id;

	// Main cause of death explains the selection pressure (old age is not a pressure).
	int32 BestCause = INDEX_NONE;
	int32 BestCount = 0;
	for (int32 Cause = 0; Cause < Species.DeathsByCause.Num(); ++Cause)
	{
		if (Cause != static_cast<int32>(EEvoDeathCause::OldAge) && Species.DeathsByCause[Cause] > BestCount)
		{
			BestCount = Species.DeathsByCause[Cause];
			BestCause = Cause;
		}
	}

	// Comfort range for every environment factor ("-12 to 27 °C  ·  humidity > 18 %").
	TArray<FText> Ranges;
	for (int32 F = 0; F < Simulation->GetNumFactors() && F < Species.MeanToleranceLow.Num(); ++F)
	{
		const UEvoEnvironmentFactor* Factor = Simulation->GetFactor(F);
		if (!Factor)
		{
			continue;
		}
		if (Factor->bHasLowLimit && Factor->bHasHighLimit)
		{
			Ranges.Add(FText::Format(LOCTEXT("RangeBoth", "{0} {1} to {2}"), Factor->DisplayName, Factor->FormatValue(Species.MeanToleranceLow[F]), Factor->FormatValue(Species.MeanToleranceHigh[F])));
		}
		else if (Factor->bHasLowLimit)
		{
			Ranges.Add(FText::Format(LOCTEXT("RangeLow", "{0} > {1}"), Factor->DisplayName, Factor->FormatValue(Species.MeanToleranceLow[F])));
		}
		else if (Factor->bHasHighLimit)
		{
			Ranges.Add(FText::Format(LOCTEXT("RangeHigh", "{0} < {1}"), Factor->DisplayName, Factor->FormatValue(Species.MeanToleranceHigh[F])));
		}
	}
	const FText Tolerance = FText::Format(LOCTEXT("Tolerance", "Comfort: {0}"), FText::Join(LOCTEXT("RangeSeparator", "  \u00B7  "), Ranges));

	const FText DietName = Species.Diet == EEvoDiet::Carnivore ? LOCTEXT("Carnivore", "Carnivore") : (Species.Diet == EEvoDiet::Omnivore ? LOCTEXT("Omnivore", "Omnivore") : LOCTEXT("Herbivore", "Herbivore"));
	const FEvoSpecies* Parent = Simulation->FindSpecies(Species.ParentSpeciesId);
	const FText Lineage = Parent ? FText::Format(LOCTEXT("Lineage", "  \u00B7  descends from the {0}"), Parent->Name) : FText::GetEmpty();
	const FText Diet = FText::Format(LOCTEXT("Diet", "{0}  \u00B7  {1} pairs of legs  \u00B7  {2} young per birth{3}"), DietName,
		FText::AsNumber(FMath::RoundToInt(Species.MeanLegPairs)), FText::AsNumber(FMath::RoundToInt(Species.MeanLitterSize)), Lineage);
	const FText Cause = BestCause != INDEX_NONE ? FText::Format(LOCTEXT("MainCause", "Main cause of death: {0}"), Simulation->GetDeathCauseName(BestCause)) : FText::GetEmpty();

	// What the species really ate over its last selection report: share of the energy from each food (5 % or more).
	const FEvoSelectionReport& Report = Species.SelectionReport;
	TArray<TPair<float, FText>> Foods;
	float Eaten = Report.MeatEnergy;
	for (int32 F = 0; F < Report.FoodSources.Num(); ++F)
	{
		Eaten += Report.FoodSources[F];
	}
	if (Eaten > 0.f)
	{
		for (int32 F = 0; F < Report.FoodSources.Num(); ++F)
		{
			const UEvoFoodResource* Food = Simulation->GetFood(F);
			if (Food && Report.FoodSources[F] >= 0.05f * Eaten)
			{
				Foods.Emplace(Report.FoodSources[F] / Eaten, Food->DisplayName);
			}
		}
		if (Report.MeatEnergy >= 0.05f * Eaten)
		{
			Foods.Emplace(Report.MeatEnergy / Eaten, LOCTEXT("FoodHunting", "Hunting"));
		}
		Foods.Sort([](const TPair<float, FText>& A, const TPair<float, FText>& B) { return A.Key > B.Key; });
	}
	TArray<FText> FoodTexts;
	for (const TPair<float, FText>& Food : Foods)
	{
		FoodTexts.Add(FText::Format(LOCTEXT("FoodShare", "{0} {1}"), Food.Value, FText::AsPercent(Food.Key)));
	}
	const FText FoodLine = FoodTexts.Num() > 0
		? FText::Format(LOCTEXT("FoodLine", "Food: {0}"), FText::Join(LOCTEXT("FoodSeparator", "  \u00B7  "), FoodTexts))
		: LOCTEXT("FoodUnknown", "Food: measured after the first minute");
	const FEvoEcologyRecord& E = Species.Ecology;
	const float FruitShare = Eaten > 0.f ? Report.FruitEnergy / Eaten : 0.f;
	// Count residents directly. The last statistics tick may predate a birth or release in pause.
	int32 Living = 0, Sick = 0, Carriers = 0;
	int32 Residents[EvoLayerCount] = {};
	int32 Ready[static_cast<int32>(EEvoAdaptation::Shell) + 1] = {};
	for (const FEvoCreature& C : Simulation->GetCreatures())
	{
		if (C.SpeciesId != Species.Id) { continue; }
		Sick += C.Ecology.Fever > 0.f;
		Carriers += C.Ecology.Parasite > 0.f;
		++Living;
		++Residents[C.Layer];
		for (const auto& Rule : Simulation->GetConfig()->Adaptations)
		{
			Ready[static_cast<int32>(Rule.Ability)] += Simulation->HasAbility(C, Rule.Ability);
		}
	}
	SetText(PopulationText, Species.bExtinct
		? FText::Format(LOCTEXT("Extinct", "Extinct  \u00B7  peak {0}"), FText::AsNumber(Species.PeakPopulation))
		: FText::Format(LOCTEXT("Population", "{0} individuals  \u00B7  generation {1}"), FText::AsNumber(Living), FText::AsNumber(Species.MaxGeneration)));

	const FText Dependency = Eaten > 0.f ? FText::AsPercent(FruitShare) : FText::FromString(TEXT("—"));
	const FText Ecology = FText::Format(LOCTEXT("EcoSummaryFruit", "Fruit {0} of the energy · fever {1} · parasites {2}"),
		Dependency, FText::AsNumber(Sick), FText::AsNumber(Carriers));
	// Hunting as observed during the last report (attempts and catches), or what the prey went through.
	FText Hunting;
	const UEvoSpeciesArchetype* Archetype = Simulation->GetArchetype(Species.Archetype);
	if (Species.Diet != EEvoDiet::Herbivore)
	{
		Hunting = Report.Hunts > 0
			? FText::Format(LOCTEXT("HuntLine", "Hunting: {0} catches out of {1} attempts ({2}) · prey up to {3}x its mass"), FText::AsNumber(Report.Kills), FText::AsNumber(Report.Hunts),
				FText::AsPercent(static_cast<float>(Report.Kills) / Report.Hunts), FText::AsNumber(Archetype ? Archetype->MaxPreyMassRatio : 1.f))
			: LOCTEXT("HuntNone", "Hunting: no attempt during the last minute");
	}
	else
	{
		Hunting = Report.AttacksSuffered > 0
			? FText::Format(LOCTEXT("PreyLine", "Does not hunt · attacked {0} times, escaped {1} ({2})"), FText::AsNumber(Report.AttacksSuffered), FText::AsNumber(Report.Escapes),
				FText::AsPercent(static_cast<float>(Report.Escapes) / Report.AttacksSuffered))
			: LOCTEXT("PreyNone", "Does not hunt · no attack during the last minute");
	}
	const FText NewLine = FText::FromString(TEXT("\n"));
	TArray<FText> Details = { FoodLine };
	SetText(PressureText, Cause);
	PressureText->SetVisibility(Cause.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	SetText(ComfortText, Tolerance);
	SetText(BiologyText, FText::Join(NewLine, TArray<FText>{Diet, Hunting, Ecology}));
	for (const FEvoBlessing& B : Simulation->GetBlessings())
	{
		if (B.LineageId != Species.LineageId) { continue; }
		const auto* Config = Simulation->GetGenomeConfig();
		const int32 Index = Config->FindGene(B.Gene);
		if (Index != INDEX_NONE)
		{
			Details.Insert(FText::Format(LOCTEXT("BlessingActive", "Blessing · {0} · {1} s left"), Config->Genes[Index].DisplayName, FText::AsNumber(FMath::CeilToInt(B.Remaining))), 0);
		}
	}
	SetText(DetailsText, FText::Join(NewLine, Details));
	TArray<FText> Notes;
	Notes.Add(FText::Format(LOCTEXT("TreeLink", "Fruit share of energy last minute · {0} successful seed deposits since founding"), FText::AsNumber(E.Dispersals)));
	Notes.Add(FText::Format(LOCTEXT("Links", "Energy from hunting scraps {0} · lost to rivals {1} · drained by parasites {2}"),
		FText::AsNumber(FMath::RoundToInt(E.SharedRemains)), FText::AsNumber(FMath::RoundToInt(E.ContestedEnergy)), FText::AsNumber(FMath::RoundToInt(E.Drained))));
	Notes.Add(FText::Format(LOCTEXT("Groups", "Group hunts {0} · attacks under watch {1} · recoveries {2}"),
		FText::AsNumber(E.PackHunts), FText::AsNumber(E.Watches), FText::AsNumber(E.Recoveries)));
	Notes.Add(FText::Format(LOCTEXT("Islands", "Arrivals on another land {0} · matings between natives of different lands {1} · their young {2}"),
		FText::AsNumber(E.Crossings), FText::AsNumber(E.IslandMatings), FText::AsNumber(E.IslandOffspring)));
	TArray<FText> Places;
	for (uint8 I = 0; I < EvoLayerCount; ++I)
	{
		const FEvoHabitat* H = Simulation->Habitat(I);
		if (H && Residents[I]) { Places.Add(FText::Format(LOCTEXT("Residents", "{0} ({1})"), H->Name, FText::AsNumber(Residents[I]))); }
	}
	Notes.Add(FText::Join(FText::FromString(TEXT(" · ")), Places));
	for (const auto& Rule : Simulation->GetConfig()->Adaptations)
	{
		const int32 Bit = static_cast<int32>(Rule.Ability);
		const FText Status = (E.Discoveries & (1 << Bit)) ? LOCTEXT("Seen", "observed") : LOCTEXT("Potential", "potential");
		Notes.Add(FText::Format(LOCTEXT("AbilityCount", "{0} · {1} · {2} equipped"), Rule.Name, Status, FText::AsNumber(Ready[Bit])));
	}
	for (int32 I = E.Routes.Num() - 1; I >= 0; --I)
	{
		const FEvoRoute& Route = E.Routes[I];
		if (Route.Cells.IsEmpty()) { continue; }
		Notes.Add(FText::Format(LOCTEXT("Trail", "Generation {0} · {1} migrants · cell {2} → {3}"), FText::AsNumber(Route.Generation),
			FText::AsNumber(Route.Group), FText::AsNumber(Route.Cells[0]), FText::AsNumber(Route.Cells.Last())));
	}
	SetText(NotesText, FText::Join(FText::FromString(TEXT("\n\n")), Notes));

	// Each count is a real group. Only the intersection can launch, never a fictional average animal.
	const UEvoSimulationConfig* Config = Simulation->GetConfig();
	const UEvoInnovationDefinition* Glide = Config ? Config->Gliding.Get() : nullptr;
	const UEvoGenomeConfig* GenomeConfig = Simulation->GetGenomeConfig();
	const int32 Module = Glide && GenomeConfig ? GenomeConfig->FindModule(Glide->RequiredModule) : INDEX_NONE;
	const int32 Trait = Glide && GenomeConfig ? GenomeConfig->FindTrait(Glide->RequiredTrait) : INDEX_NONE;
	const bool bShowGlide = Module != INDEX_NONE && Trait != INDEX_NONE && !Species.bExtinct;
	GlidingText->SetVisibility(bShowGlide ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	if (bShowGlide)
	{
		const FEvoGlidingPotential P = Simulation->GetGlidingPotential(Species.Id);
		const FText Status = Species.Glides > 0
			? FText::Format(LOCTEXT("GlideObserved", "{0} observed  ·  {1} landings"), Glide->DisplayName, FText::AsNumber(Species.Glides))
			: FText::Format(LOCTEXT("GlidePotential", "{0} potential  ·  {1} ready"), Glide->DisplayName, FText::AsNumber(P.Ready));
		SetText(GlidingText, FText::Format(LOCTEXT("GlideCounts", "{0}\n{1} {2}  ·  {3} {4}  ·  Canopy {5}"), Status,
			GenomeConfig->Modules[Module].DisplayName, FText::AsNumber(P.WithModule),
			GenomeConfig->Traits[Trait].DisplayName, FText::AsNumber(P.WithTrait), FText::AsNumber(P.InHabitat)));
		const float MinTrait = Glide->RequiredTrait == GenomeConfig->ClimbingTrait ? FMath::Max(Glide->MinTrait, Config->MinClimbAbility) : Glide->MinTrait;
		GlidingText->SetToolTipText(FText::Format(LOCTEXT("GlideTip", "Individuals meeting each condition\n{0} · level {1} or higher (best {2})\n{3} · at least {4}\nIn the canopy · tree cover at least {5}\nAll three together · {6}\nGliders evade hunters in the air. Membranes cost energy even on the ground."),
			GenomeConfig->Modules[Module].DisplayName, FText::AsNumber(Glide->MinLevel), FText::AsNumber(P.BestLevel),
			GenomeConfig->Traits[Trait].DisplayName, FText::AsPercent(MinTrait), FText::AsPercent(FMath::Max(Glide->MinTreeCover, Config->MinCanopyCover)), FText::AsNumber(P.Ready)));
	}

	// Followed individual marker.
	FEvoCreatureView Followed;
	const bool bHasFollowed = Simulation->GetCreatureView(Controller->GetFollowedCreature(), Followed) && Followed.SpeciesId == Species.Id;
	for (int32 Index = 0; Index < GeneBars.Num(); ++Index)
	{
		GeneBars[Index]->SetValues(Species.GeneMean.Get(Index), Species.GeneStdDev.Get(Index), bHasFollowed ? Followed.Genome.Get(Index) : -1.f);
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
	const FLinearColor GeneColor = GenomeConfig ? GenomeConfig->GetGeneColor(GraphGene) : FLinearColor::White;
	Graph->SetSeries(Species.PopulationHistory, GeneCurve, GeneColor);
	SetText(GraphLegendText, FText::Format(LOCTEXT("GraphLegend", "Population  +  {0}"), GenomeConfig ? GenomeConfig->GetGeneDisplayName(GraphGene) : FText::GetEmpty()));
}

#undef LOCTEXT_NAMESPACE
