// Evolution — the book of the planet, page of a species: its name, what it lives on and what wears it down, how it moves about, its genes.

#include "UI/EvoBookWidget.h"
#include "UI/EvoBookText.h"
#include "UI/EvoGeneBarWidget.h"
#include "UI/EvoGraphWidget.h"
#include "UI/EvoTell.h"
#include "Core/EvoPlayerController.h"
#include "Creatures/EvoSpeciesArchetype.h"
#include "Ecology/EvoFoodResource.h"
#include "Environment/EvoEnvironmentFactor.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Genetics/EvoInnovationDefinition.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Components/EditableTextBox.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Components/WrapBox.h"

#define LOCTEXT_NAMESPACE "EvoBook"

using namespace EvoBookText;

void UEvoBookWidget::ReadBiology(const FEvoSpecies& S)
{
	const UEvoSimulationSubsystem* Sim = GetSimulation();
	const UEvoSimulationConfig* Config = Sim->GetConfig();
	const UEvoGenomeConfig* Genome = Sim->GetGenomeConfig();
	const FEvoSelectionReport& Report = S.SelectionReport;
	const FEvoEcologyRecord& E = S.Ecology;

	// Counted on the living themselves: the last statistics can be older than a birth, or than a release during a pause.
	int32 Sick = 0, Carriers = 0;
	int32 Residents[EvoLayerCount] = {};
	int32 Ready[static_cast<int32>(EEvoAdaptation::Shell) + 1] = {};
	for (const FEvoCreature& C : Sim->GetCreatures())
	{
		if (C.SpeciesId != S.Id) { continue; }
		Sick += C.Ecology.Fever > 0.f;
		Carriers += C.Ecology.Parasite > 0.f;
		++Residents[C.Layer];
		for (const FEvoAdaptationRule& Rule : Config->Adaptations) { Ready[static_cast<int32>(Rule.Ability)] += Sim->HasAbility(C, Rule.Ability); }
	}

	Write(ELine::Title, LOCTEXT("SheetNeeds", "Needs"));
	// Old age is not a pressure: what kills besides it tells what weighs on the species.
	int32 Worst = INDEX_NONE;
	for (int32 Cause = 0; Cause < S.DeathsByCause.Num(); ++Cause)
	{
		if (Cause != EvoDeath::Fixed(EEvoDeathCause::OldAge) && Cause != EvoDeath::Development() && S.DeathsByCause[Cause] > (Worst == INDEX_NONE ? 0 : S.DeathsByCause[Worst])) { Worst = Cause; }
	}
	if (Worst != INDEX_NONE) { Write(ELine::Warning, FText::Format(LOCTEXT("SheetThreat", "Main threat since its beginning: {0} ({1} {1}|plural(one=death,other=deaths))"), Sim->GetDeathCauseName(Worst), S.DeathsByCause[Worst])); }
	for (const FEvoBlessing& B : Sim->GetBlessings())
	{
		const int32 Gene = B.LineageId == S.LineageId ? Genome->FindGene(B.Gene) : INDEX_NONE;
		if (Gene != INDEX_NONE) { Write(ELine::Accent, FText::Format(LOCTEXT("SheetBlessing", "Blessing · {0} · {1} s left"), Genome->Genes[Gene].DisplayName, FText::AsNumber(FMath::CeilToInt(B.Remaining)))); }
	}
	// Comfort range for every factor of the environment.
	TArray<FText> Ranges;
	for (int32 F = 0; F < Sim->GetNumFactors() && F < S.MeanToleranceLow.Num(); ++F)
	{
		const UEvoEnvironmentFactor* Factor = Sim->GetFactor(F);
		if (!Factor) { continue; }
		const FText Low = Factor->FormatValue(S.MeanToleranceLow[F]), High = Factor->FormatValue(S.MeanToleranceHigh[F]);
		if (Factor->bHasLowLimit && Factor->bHasHighLimit) { Ranges.Add(FText::Format(LOCTEXT("RangeBoth", "{0} {1} to {2}"), Factor->DisplayName, Low, High)); }
		else if (Factor->bHasLowLimit) { Ranges.Add(FText::Format(LOCTEXT("RangeLow", "{0} > {1}"), Factor->DisplayName, Low)); }
		else if (Factor->bHasHighLimit) { Ranges.Add(FText::Format(LOCTEXT("RangeHigh", "{0} < {1}"), Factor->DisplayName, High)); }
	}
	if (!Ranges.IsEmpty()) { Write(ELine::Body, FText::Format(LOCTEXT("SheetComfort", "At ease with: {0}"), Joined(Ranges))); }

	// What it really ate over its last report: share of the energy from each food (5 % or more).
	float Eaten = Report.MeatEnergy;
	for (const float Energy : Report.FoodSources) { Eaten += Energy; }
	TArray<TPair<float, FText>> Foods;
	for (int32 F = 0; F < Report.FoodSources.Num(); ++F)
	{
		if (const UEvoFoodResource* Food = Sim->GetFood(F); Food && Report.FoodSources[F] >= 0.05f * Eaten && Report.FoodSources[F] > 0.f) { Foods.Emplace(Report.FoodSources[F] / Eaten, Food->DisplayName); }
	}
	if (Report.MeatEnergy > 0.f && Report.MeatEnergy >= 0.05f * Eaten) { Foods.Emplace(Report.MeatEnergy / Eaten, LOCTEXT("CodexHunting", "Hunting")); }
	Foods.Sort([](const TPair<float, FText>& A, const TPair<float, FText>& B) { return A.Key > B.Key; });
	TArray<FText> Shares;
	for (const TPair<float, FText>& Food : Foods) { Shares.Add(FText::Format(LOCTEXT("SheetFoodShare", "{0} {1}"), Food.Value, FText::AsPercent(Food.Key))); }
	Write(ELine::Body, Shares.IsEmpty() ? LOCTEXT("SheetFoodUnknown", "Food: measured after the first minute") : FText::Format(LOCTEXT("SheetFood", "Eats now: {0}"), Joined(Shares)));

	// Hunting as observed during the last report, or what the prey went through.
	if (S.Diet != EEvoDiet::Herbivore)
	{
		const UEvoSpeciesArchetype* Kind = Sim->GetArchetype(S.Archetype);
		Write(ELine::Body, Report.Hunts > 0
			? FText::Format(LOCTEXT("SheetHunts", "Hunting: {0} catches out of {1} attempts ({2}) · prey up to {3}x its mass"), FText::AsNumber(Report.Kills), FText::AsNumber(Report.Hunts),
				FText::AsPercent(static_cast<float>(Report.Kills) / Report.Hunts), FText::AsNumber(Kind ? Kind->MaxPreyMassRatio : 1.f))
			: LOCTEXT("SheetNoHunt", "Hunting: no attempt during the last minute"));
	}
	else
	{
		Write(ELine::Body, Report.AttacksSuffered > 0
			? FText::Format(LOCTEXT("SheetPrey", "Does not hunt · attacked {0} times, escaped {1} ({2})"), FText::AsNumber(Report.AttacksSuffered), FText::AsNumber(Report.Escapes),
				FText::AsPercent(static_cast<float>(Report.Escapes) / Report.AttacksSuffered))
			: LOCTEXT("SheetNoAttack", "Does not hunt · no attack during the last minute"));
	}

	Write(ELine::Title, LOCTEXT("SheetBiology", "Life & health"));
	const FText Diet = S.Diet == EEvoDiet::Carnivore ? LOCTEXT("DietCarnivore", "Carnivore") : S.Diet == EEvoDiet::Omnivore ? LOCTEXT("DietOmnivore", "Omnivore") : LOCTEXT("DietHerbivore", "Herbivore");
	Write(ELine::Body, FText::Format(LOCTEXT("SheetBody", "{0} · {1} {1}|plural(one=pair of legs,other=pairs of legs) · {2} young per birth"), Diet, FMath::RoundToInt(S.MeanLegPairs), FMath::RoundToInt(S.MeanLitterSize)));
	Write(ELine::Body, FText::Format(LOCTEXT("SheetHealth", "Fever {0} · parasites {1}"), FText::AsNumber(Sick), FText::AsNumber(Carriers)));
	// Each count is a real group: only the animals that meet the three conditions together can launch.
	const UEvoInnovationDefinition* Glide = Config->Gliding;
	const int32 Module = Glide ? Genome->FindModule(Glide->RequiredModule) : INDEX_NONE, Trait = Glide ? Genome->FindTrait(Glide->RequiredTrait) : INDEX_NONE;
	if (Module != INDEX_NONE && Trait != INDEX_NONE && !S.bExtinct)
	{
		const FEvoGlidingPotential P = Sim->GetGlidingPotential(S.Id);
		const float MinTrait = Glide->RequiredTrait == Genome->ClimbingTrait ? FMath::Max(Glide->MinTrait, Config->MinClimbAbility) : Glide->MinTrait;
		Write(S.Glides > 0 ? ELine::Accent : ELine::Body, S.Glides > 0 ? FText::Format(LOCTEXT("SheetGlides", "{0} observed  ·  {1} landings"), Glide->DisplayName, FText::AsNumber(S.Glides))
			: FText::Format(LOCTEXT("SheetGlideReady", "{0} potential  ·  {1} ready"), Glide->DisplayName, FText::AsNumber(P.Ready)));
		Write(ELine::Dim, FText::Format(LOCTEXT("SheetGlideNeeds", "Together: {0} at level {1} (best {2}, {3} have it), {4} of {5} at least ({6}), and trees over {7} of the place ({8} live there)."),
			Genome->Modules[Module].DisplayName, Glide->MinLevel, P.BestLevel, FText::AsNumber(P.WithModule), Genome->Traits[Trait].DisplayName, FText::AsPercent(MinTrait), FText::AsNumber(P.WithTrait),
			FText::AsPercent(FMath::Max(Glide->MinTreeCover, Config->MinCanopyCover)), FText::AsNumber(P.InHabitat)));
	}

	Write(ELine::Title, LOCTEXT("SheetEcology", "Ecology & migrations"));
	TArray<FText> Places;
	for (uint8 Layer = 0; Layer < EvoLayerCount; ++Layer)
	{
		const FEvoHabitat* Habitat = Sim->Habitat(Layer);
		if (Habitat && Residents[Layer]) { Places.Add(FText::Format(LOCTEXT("SheetResidents", "{0} ({1})"), Habitat->Name, FText::AsNumber(Residents[Layer]))); }
	}
	if (!Places.IsEmpty()) { Write(ELine::Body, FText::Format(LOCTEXT("SheetLayers", "Lives now in: {0}"), Joined(Places))); }
	Write(ELine::Body, FText::Format(LOCTEXT("SheetSeeds", "Fruit {0} of its energy last minute · {1} successful seed deposits since founding"), FText::AsPercent(Eaten > 0.f ? Report.FruitEnergy / Eaten : 0.f), FText::AsNumber(E.Dispersals)));
	Write(ELine::Body, FText::Format(LOCTEXT("SheetLinks", "Energy from hunting scraps {0} · lost to rivals {1} · drained by parasites {2}"),
		FText::AsNumber(FMath::RoundToInt(E.SharedRemains)), FText::AsNumber(FMath::RoundToInt(E.ContestedEnergy)), FText::AsNumber(FMath::RoundToInt(E.Drained))));
	Write(ELine::Body, FText::Format(LOCTEXT("SheetGroups", "Group hunts {0} · attacks under watch {1} · recoveries {2}"), FText::AsNumber(E.PackHunts), FText::AsNumber(E.Watches), FText::AsNumber(E.Recoveries)));
	Write(ELine::Body, FText::Format(LOCTEXT("SheetIslands", "Arrivals on another land {0} · matings between natives of different lands {1} · their young {2}"),
		FText::AsNumber(E.Crossings), FText::AsNumber(E.IslandMatings), FText::AsNumber(E.IslandOffspring)));
	for (const FEvoAdaptationRule& Rule : Config->Adaptations)
	{
		const int32 Bit = static_cast<int32>(Rule.Ability);
		const bool bSeen = (E.Discoveries & (1 << Bit)) != 0;
		if (!bSeen && Ready[Bit] == 0) { continue; }
		Write(bSeen ? ELine::Accent : ELine::Body, FText::Format(LOCTEXT("SheetAbility", "{0} · {1} · {2} equipped"), Rule.Name, bSeen ? LOCTEXT("SheetSeen", "observed") : LOCTEXT("SheetPotential", "potential"), FText::AsNumber(Ready[Bit])));
	}
	for (int32 I = E.Routes.Num() - 1; I >= 0; --I)
	{
		const FEvoRoute& Route = E.Routes[I];
		if (Route.Cells.IsEmpty()) { continue; }
		Write(ELine::Dim, FText::Format(LOCTEXT("SheetRoute", "Generation {0} · {1} migrants · {2} → {3}"), FText::AsNumber(Route.Generation), FText::AsNumber(Route.Group),
			EvoTell::Place(*Sim, Route.Cells[0]), EvoTell::Place(*Sim, Route.Cells.Last())));
	}
}

void UEvoBookWidget::ShowSheet()
{
	// Name and genes belong to the page of a species, not to that of one of its remarkable animals.
	const UEvoSimulationSubsystem* Sim = GetSimulation();
	const FEvoSpecies* S = Page == EEvoBookPage::Codex && SpecimenShown == INDEX_NONE ? Sim->FindSpecies(GetSubject()) : nullptr;
	const ESlateVisibility Shown = S ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed;
	NameFrame->SetVisibility(Shown);
	GenePart->SetVisibility(Shown);
	if (!S) { return; }
	// Never written over while the player types.
	if (!NameBox->HasKeyboardFocus() && !NameBox->HasFocusedDescendants() && !NameBox->GetText().EqualTo(S->Name)) { NameBox->SetText(S->Name); }

	const UEvoGenomeConfig* Genome = Sim->GetGenomeConfig();
	if (GeneBars.Num() != Genome->NumGenes() && GeneBarClass)
	{
		GeneBox->ClearChildren();
		GeneBars.Reset();
		for (int32 Gene = 0; Gene < Genome->NumGenes(); ++Gene)
		{
			UEvoGeneBarWidget* Bar = CreateWidget<UEvoGeneBarWidget>(this, GeneBarClass);
			const FEvoGeneDefinition& Def = Genome->Genes[Gene];
			Bar->Setup(Gene, Def.DisplayName, Def.Description, Def.UIColor);
			GeneBox->AddChildToWrapBox(Bar);
			GeneBars.Add(Bar);
		}
	}
	// The animal followed, when it is one of them, has its mark on each bar.
	const AEvoPlayerController* Controller = GetEvoController();
	const FEvoCreature* Followed = Controller ? Sim->FindCreature(Controller->GetFollowedCreature()) : nullptr;
	const bool bMarked = Followed && Followed->SpeciesId == S->Id;
	for (int32 Gene = 0; Gene < GeneBars.Num(); ++Gene) { GeneBars[Gene]->SetValues(S->GeneMean.Get(Gene), S->GeneStdDev.Get(Gene), bMarked ? Followed->Genome.Get(Gene) : -1.f); }

	CurveGene = FMath::Clamp(CurveGene, 0, FMath::Max(0, Genome->NumGenes() - 1));
	TArray<float> Curve;
	Curve.Reserve(S->GeneHistory.Num());
	for (const FEvoGeneVector& Point : S->GeneHistory) { Curve.Add(Point.Get(CurveGene)); }
	Graph->SetSeries(S->PopulationHistory, Curve, Genome->GetGeneColor(CurveGene));
	SetText(GeneLegend, FText::Format(bMarked ? LOCTEXT("CurveLegendMarked", "Population  +  {0}. White marks: the animal followed.") : LOCTEXT("CurveLegend", "Population  +  {0}"), Genome->GetGeneDisplayName(CurveGene)));
}

void UEvoBookWidget::HandleNextGene()
{
	const UEvoGenomeConfig* Genome = GetSimulation() ? GetSimulation()->GetGenomeConfig() : nullptr;
	CurveGene = Genome ? (CurveGene + 1) % FMath::Max(1, Genome->NumGenes()) : 0;
	Refresh();
}

void UEvoBookWidget::HandleNameCommitted(const FText& Text, ETextCommit::Type Method)
{
	UEvoSimulationSubsystem* Sim = GetSimulation();
	if (Sim && Page == EEvoBookPage::Codex && Method != ETextCommit::OnCleared && Sim->FindSpecies(GetSubject())) { Sim->RenameSpecies(GetSubject(), Text); }
	Refresh();
}

void UEvoBookWidget::ShowGenes() { DetailScroll->ScrollWidgetIntoView(GenePart, false, EDescendantScrollDestination::TopOrLeft); }

#undef LOCTEXT_NAMESPACE
