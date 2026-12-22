// Evolution — root of the interface in play.

#include "UI/EvoHUDWidget.h"
#include "UI/EvoBannerWidget.h"
#include "UI/EvoBottomLineWidget.h"
#include "UI/EvoCensusSubsystem.h"
#include "UI/EvoHeatmapPanelWidget.h"
#include "UI/EvoLineageWidget.h"
#include "UI/EvoMiniPlanetWidget.h"
#include "UI/EvoObjectivePanelWidget.h"
#include "UI/EvoPowerBarWidget.h"
#include "UI/EvoSpeciesCardWidget.h"
#include "UI/EvoSpeciesStripWidget.h"
#include "UI/EvoTimePanelWidget.h"
#include "UI/EvoTipWidget.h"
#include "Core/EvoPlayerController.h"
#include "Core/EvoSettings.h"
#include "Ecology/EvoFoodResource.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Objectives/EvoObjectiveSubsystem.h"
#include "Planet/EvoPlanet.h"
#include "Powers/EvoPowerDefinition.h"
#include "Research/EvoResearchTree.h"
#include "Save/EvoSaveSubsystem.h"
#include "Simulation/EvoBiomeSet.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Engine/GameInstance.h"
#include "Framework/Application/SlateApplication.h"

#define LOCTEXT_NAMESPACE "EvoUI"

namespace
{
	void SetShown(UWidget* Widget, bool bShown, ESlateVisibility How = ESlateVisibility::SelfHitTestInvisible)
	{
		Widget->SetVisibility(bShown ? How : ESlateVisibility::Collapsed);
	}
}

void UEvoHUDWidget::NativeConstruct()
{
	ResearchButton->OnClicked.AddUniqueDynamic(this, &ThisClass::ToggleResearch);
	MenuButton->OnClicked.AddUniqueDynamic(this, &ThisClass::OpenMenu);
	Line->OnPressed.AddUniqueDynamic(this, &ThisClass::OpenShelf);
	Line->GetSpecies()->OnChosen.AddUniqueDynamic(this, &ThisClass::HandleSpecies);
	ComparisonClose->OnClicked.AddUniqueDynamic(this, &ThisClass::CloseComparison);
	GoA->OnClicked.AddUniqueDynamic(this, &ThisClass::FocusA);
	GoB->OnClicked.AddUniqueDynamic(this, &ThisClass::FocusB);
	for (UEvoUserWidget* Read : TArray<UEvoUserWidget*>{ ObjectivePanel, Line, Line->GetSpecies() }) { Read->FollowParent(); }
	CloseComparison();
	SetShown(ObservePill, false);
	ApplyShelf();
	Super::NativeConstruct();
	Lineage->CloseGallery();
	if (UEvoSimulationSubsystem* Simulation = GetSimulation()) { Simulation->OnSimulationStarted.AddUniqueDynamic(this, &ThisClass::HandleNewWorld); }
	if (UEvoJournalSubsystem* Journal = GetJournal()) { Journal->OnEntryAdded.AddUniqueDynamic(this, &ThisClass::HandleJournalEntry); }
	if (UEvoObjectiveSubsystem* Goals = GetObjectives()) { Goals->OnChallengeEnded.AddUniqueDynamic(this, &ThisClass::ShowReport); }
}

void UEvoHUDWidget::NativeDestruct()
{
	if (UEvoJournalSubsystem* Journal = GetJournal()) { Journal->OnEntryAdded.RemoveDynamic(this, &ThisClass::HandleJournalEntry); }
	if (UEvoSimulationSubsystem* Simulation = GetSimulation()) { Simulation->OnSimulationStarted.RemoveDynamic(this, &ThisClass::HandleNewWorld); }
	if (UEvoObjectiveSubsystem* Goals = GetObjectives()) { Goals->OnChallengeEnded.RemoveDynamic(this, &ThisClass::ShowReport); }
	Super::NativeDestruct();
}

void UEvoHUDWidget::HandleNewWorld()
{
	// What was open spoke of another planet.
	CloseDialogs();
	CloseShelf();
	Banner->Clear();
}

// ------------------------------------------------------------------------------------------------ What stands above the bottom line

void UEvoHUDWidget::OpenShelf(EEvoShelf InShelf)
{
	AEvoPlayerController* Controller = GetEvoController();
	if (InShelf == Shelf) { InShelf = EEvoShelf::None; }
	if (InShelf != EEvoShelf::None)
	{
		if (bObserving) { ToggleObservation(); }
		CloseDialogs();
	}
	const UEvoPowerDefinition* Tool = Controller ? Controller->GetSelectedPower() : nullptr;
	if (Tool && EvoShelf::Of(*Tool) != InShelf) { Controller->ClearPower(); }
	Shelf = InShelf;
	if (Shelf != EEvoShelf::Species) { Chosen = INDEX_NONE; }
	ApplyShelf();
}

bool UEvoHUDWidget::CloseShelf()
{
	if (Shelf == EEvoShelf::None) { return false; }
	OpenShelf(EEvoShelf::None);
	return true;
}

void UEvoHUDWidget::ChooseSpecies(int32 SpeciesId)
{
	if (SpeciesId == INDEX_NONE || SpeciesId == Chosen)
	{
		if (Shelf == EEvoShelf::Species) { CloseShelf(); }
		return;
	}
	if (AEvoPlayerController* Controller = GetEvoController()) { Controller->SetInspectedSpecies(SpeciesId); }
	Chosen = SpeciesId;
	if (Shelf == EEvoShelf::Species) { ApplyShelf(); }
	else { OpenShelf(EEvoShelf::Species); }
}

void UEvoHUDWidget::HandleSpecies(int32 SpeciesId)
{
	// "+ 4": every species is in the codex.
	if (SpeciesId == INDEX_NONE) { ShowBook(EEvoBookPage::Codex); }
	else { ChooseSpecies(SpeciesId); }
}

void UEvoHUDWidget::ApplyShelf()
{
	Line->SetOpen(Shelf);
	Line->GetSpecies()->SetChosen(Chosen);
	SpeciesCard->Show(Shelf == EEvoShelf::Species ? Chosen : INDEX_NONE);
	SetShown(PowerBar, EvoShelf::IsFamily(Shelf));
	SetShown(HeatmapPanel, Shelf == EEvoShelf::Lenses);
	if (EvoShelf::IsFamily(Shelf)) { PowerBar->ShowFamily(Shelf); }
	if (UEvoUserWidget* Species = Line->GetSpecies()) { Species->RefreshNow(); }
	Arrange();
}

// ------------------------------------------------------------------------------------------------ Dialogs

bool UEvoHUDWidget::IsDialogOpen() const { return Lineage->IsVisible() || ComparisonPanel->IsVisible() || Book->IsOpen(); }

void UEvoHUDWidget::CloseDialogs()
{
	CloseComparison();
	Book->Close();
	Lineage->CloseGallery();
}

void UEvoHUDWidget::ShowLineage(int32 SpeciesId, bool bDiscovery)
{
	if (bObserving) { ToggleObservation(); }
	CloseDialogs();
	CloseShelf();
	Lineage->Show(SpeciesId, bDiscovery);
}

void UEvoHUDWidget::ShowReport()
{
	if (UEvoSimulationSubsystem* Simulation = GetSimulation()) { Simulation->SetTimeSpeed(EEvoTimeSpeed::Paused); }
	if (const UGameInstance* Instance = GetGameInstance()) { Instance->GetSubsystem<UEvoSaveSubsystem>()->RecordGame(this); }
	ShowBook(EEvoBookPage::Game, 0);
}

void UEvoHUDWidget::ShowBook(EEvoBookPage Page, int32 Subject)
{
	if (bObserving) { ToggleObservation(); }
	CloseComparison();
	Lineage->CloseGallery();
	CloseShelf();
	if (AEvoPlayerController* Controller = GetEvoController()) { Controller->ClearPower(); }
	Book->Show(Page, Subject);
}

void UEvoHUDWidget::ShowComparison(int32 SpeciesId)
{
	if (SpeciesId == INDEX_NONE) { return; }
	if (bObserving) { ToggleObservation(); }
	CloseDialogs();
	CloseShelf();
	ComparedSpecies = SpeciesId;
	ComparisonPanel->SetVisibility(ESlateVisibility::Visible);
	RefreshComparison();
}

bool UEvoHUDWidget::CloseDialog()
{
	if (ComparedSpecies != INDEX_NONE) { CloseComparison(); return true; }
	if (Book->IsOpen()) { Book->Close(); return true; }
	if (bObserving) { ToggleObservation(); return true; }
	if (Lineage->GetVisibility() == ESlateVisibility::Collapsed) { return false; }
	Lineage->CloseGallery();
	return true;
}

void UEvoHUDWidget::ToggleResearch()
{
	// The same button gives access to the whole book. In free evolution there is no tree to look at: the chronicle comes first.
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	const EEvoBookPage Page = Simulation && Simulation->IsResearchActive() ? EEvoBookPage::Research : EEvoBookPage::Chronicle;
	if (Book->IsOpen()) { Book->Close(); }
	else { ShowBook(Page); }
}

void UEvoHUDWidget::OpenMenu()
{
	if (AEvoPlayerController* Controller = GetEvoController()) { Controller->TogglePauseMenu(); }
}

void UEvoHUDWidget::HandleJournalEntry(const FEvoJournalEntry& Entry)
{
	// Also while a dialog is open: the banner passes in front of it.
	if (Entry.bMajor) { Banner->ShowBanner(UEvoJournalSubsystem::GetEntryTitle(Entry), Entry.Message); }
}

void UEvoHUDWidget::ToggleObservation()
{
	bObserving = !bObserving;
	if (bObserving)
	{
		CloseDialogs();
		CloseShelf();
		if (AEvoPlayerController* Controller = GetEvoController()) { Controller->ClearPower(); }
	}
	for (UWidget* Piece : TArray<UWidget*>{ ObjectivePanel, TopRight, Line, MiniPlanet }) { SetShown(Piece, !bObserving); }
	SetShown(ObservePill, bObserving, ESlateVisibility::HitTestInvisible);
	Refresh();
}

// ------------------------------------------------------------------------------------------------ Mouse

TOptional<FVector2D> UEvoHUDWidget::GetMouse() const
{
	if (TestMouse.IsSet()) { return TestMouse; }
	// A game driven by a script runs without a window: where the mouse of the desktop is means nothing there.
	if (UEvoProjectSettings::IsScriptedRun() || !FSlateApplication::IsInitialized()) { return {}; }
	return FVector2D(FSlateApplication::Get().GetCursorPos());
}

bool UEvoHUDWidget::BlocksPlanetInput() const
{
	const TOptional<FVector2D> Mouse = GetMouse();
	return Mouse.IsSet() && BlocksPlanetAt(*Mouse);
}

bool UEvoHUDWidget::BlocksPlanetAt(const FVector2D& ScreenPoint) const
{
	const UCanvasPanel* Canvas = Cast<UCanvasPanel>(GetRootWidget());
	for (int32 I = 0; Canvas && I < Canvas->GetChildrenCount(); ++I)
	{
		const UWidget* Piece = Canvas->GetChildAt(I);
		const ESlateVisibility How = Piece->GetVisibility();
		if ((How != ESlateVisibility::Visible && How != ESlateVisibility::SelfHitTestInvisible) || Piece->GetRenderOpacity() <= 0.f) { continue; }
		const UEvoUserWidget* Panel = Cast<UEvoUserWidget>(Piece);
		if (Panel ? Panel->CoversPoint(ScreenPoint) : Piece->GetCachedGeometry().IsUnderLocation(ScreenPoint)) { return true; }
	}
	return false;
}

void UEvoHUDWidget::UpdateTip(const FGeometry& Geometry, float InDeltaTime)
{
	const TOptional<FVector2D> Mouse = GetMouse();
	const AEvoPlayerController* Controller = GetEvoController();
	FEvoTip Found;
	FGeometry Anchor;
	bool bFound = false;
	if (Mouse.IsSet() && Controller && !Controller->IsPauseMenuOpen())
	{
		const UPanelWidget* Canvas = Cast<UPanelWidget>(GetRootWidget());
		for (int32 I = Canvas ? Canvas->GetChildrenCount() - 1 : -1; I >= 0 && !bFound; --I)
		{
			const UEvoUserWidget* Piece = Cast<UEvoUserWidget>(Canvas->GetChildAt(I));
			bFound = Piece && Piece->IsVisible() && Piece->ReadTip(*Mouse, Found, Anchor);
		}
		if (!bFound && IsUnder(TopRight, *Mouse))
		{
			for (const UButton* Button : { ResearchButton.Get(), MenuButton.Get() }) { if (IsUnder(Button, *Mouse)) { bFound = true; Anchor = Button->GetCachedGeometry(); } }
			if (IsUnder(MenuButton, *Mouse))
			{
				Found.Title = LOCTEXT("MenuTip", "Menu");
				Found.Keys = { LOCTEXT("KeyEscape", "Esc") };
			}
			else if (bFound)
			{
				Found.Title = ResearchLabel->GetText();
				Found.Body = DescribeNextMilestone();
			}
		}
	}
	const FVector2D Place = Anchor.GetAbsolutePosition();
	if (!bFound) { TipRest = 0.f; Tip->Appear(false); return; }
	if (Place != TipPlace && !Tip->HasAppeared()) { TipRest = 0.f; }
	TipPlace = Place;
	TipRest += InDeltaTime;
	if (TipRest < TipDelay) { return; }
	Tip->Explain(Found);
	Tip->Appear(true);
	// Above a piece of the lower half, under one of the upper half, and never cut by an edge.
	const FVector2D A = Geometry.AbsoluteToLocal(Place), B = Geometry.AbsoluteToLocal(Anchor.LocalToAbsolute(Anchor.GetLocalSize())), Size = Geometry.GetLocalSize();
	const bool bAbove = (A.Y + B.Y) * 0.5 > Size.Y * 0.5;
	const double Half = Tip->GetDesiredSize().X * 0.5 + 16.;
	auto* Frame = CastChecked<UCanvasPanelSlot>(Tip->Slot);
	Frame->SetAlignment(FVector2D(0.5, bAbove ? 1. : 0.));
	Frame->SetPosition(FVector2D(FMath::Clamp((A.X + B.X) * 0.5, Half, FMath::Max(Half, Size.X - Half)), bAbove ? A.Y - 14. : B.Y + 14.));
}

// ------------------------------------------------------------------------------------------------ Refresh

void UEvoHUDWidget::NativeTick(const FGeometry& Geometry, float InDeltaTime)
{
	Super::NativeTick(Geometry, InDeltaTime);
	UpdateFollowBadge(Geometry);
	UpdateTip(Geometry, InDeltaTime);
}

void UEvoHUDWidget::UpdateFollowBadge(const FGeometry& Geometry)
{
	// Only the place of the badge follows the animal at each image; its words are read with the rest of the HUD.
	const AEvoPlayerController* Controller = GetEvoController();
	const int32 Id = Controller ? Controller->GetFollowedCreature() : INDEX_NONE;
	const AEvoPlanet* Planet = Id != INDEX_NONE ? Controller->GetPlanet() : nullptr;
	FVector Location;
	FVector2D Point = FVector2D::ZeroVector;
	const FVector2D Size = Geometry.GetLocalSize();
	const bool bShow = Planet && !Controller->IsPauseMenuOpen() && !IsDialogOpen() && !Banner->IsVisible() && !FollowState->GetText().IsEmpty()
		&& Planet->GetCreatureLocation(Id, Location)
		&& UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(const_cast<AEvoPlayerController*>(Controller), Location, Point, true)
		&& Point.X > Size.X * 0.33 && Point.X < Size.X * 0.67 && Point.Y > Size.Y * 0.36 && Point.Y < Size.Y * 0.7;
	SetShown(FollowBadge, bShow, ESlateVisibility::HitTestInvisible);
	if (bShow) { CastChecked<UCanvasPanelSlot>(FollowBadge->Slot)->SetPosition(FVector2D(Point.X, FMath::Max(Point.Y - 245., 260.))); }
}

void UEvoHUDWidget::Refresh()
{
	const AEvoPlayerController* Controller = GetEvoController();
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	if (!Controller || !Simulation) { return; }
	// A tool taken with a key opens its family.
	const UEvoPowerDefinition* Tool = Controller->GetSelectedPower();
	if (Tool && bObserving) { ToggleObservation(); }
	if (Tool && LastTool != Controller->GetSelectedPowerIndex() && EvoShelf::Of(*Tool) != Shelf)
	{
		Shelf = EvoShelf::Of(*Tool);
		Chosen = INDEX_NONE;
		ApplyShelf();
	}
	LastTool = Controller->GetSelectedPowerIndex();

	FEvoCreatureView Animal;
	if (Simulation->GetCreatureView(Controller->GetFollowedCreature(), Animal))
	{
		SetText(FollowState, FText::Format(LOCTEXT("AnimalState", "Gen. {0}   ·   Energy {1}   ·   {2} s"),
			FText::AsNumber(Animal.Generation), FText::AsPercent(Animal.EnergyRatio), FText::AsNumber(FMath::RoundToInt(Animal.Age))));
		FollowEnergy->SetPercent(FMath::Clamp(Animal.EnergyRatio, 0.f, 1.f));
	}
	else { SetText(FollowState, FText::GetEmpty()); }

	// The species and the goal are read at the same moment: they never give two numbers for the same herd.
	if (UEvoCensusSubsystem* Census = UEvoCensusSubsystem::Get(this)) { Census->Recount(); }
	Line->RefreshNow();
	ObjectivePanel->RefreshNow();
	const FEvoResearchState& Research = Simulation->GetResearch();
	SetText(ResearchLabel, Simulation->IsResearchActive() ? LOCTEXT("Research", "Research") : LOCTEXT("BookLabel", "Book of the planet"));
	SetShown(ResearchDot, Simulation->IsResearchActive() && Research.Choices > 0, ESlateVisibility::HitTestInvisible);
	if (ComparedSpecies != INDEX_NONE) { RefreshComparison(); }
	RefreshCell();

	const bool bDialog = IsDialogOpen() || Controller->IsPauseMenuOpen();
	const FText Status = Controller->GetStatusMessage();
	const UEvoObjectiveSubsystem* Objectives = GetObjectives();
	const FText Hint = Objectives ? Objectives->GetActiveHint() : FText::GetEmpty();
	SetText(StatusText, Status);
	SetText(HintText, Hint);
	SetShown(StatusPill, !Status.IsEmpty() && !bDialog, ESlateVisibility::HitTestInvisible);
	SetShown(HintPill, !Hint.IsEmpty() && Status.IsEmpty() && !bDialog && !bObserving && !Tool && FollowState->GetText().IsEmpty(), ESlateVisibility::HitTestInvisible);
	SetShown(PausedPill, Simulation->IsPaused() && !bDialog && !bObserving, ESlateVisibility::HitTestInvisible);
	Arrange();
}

void UEvoHUDWidget::RefreshCell()
{
	// Read when the player looks for something: under a lens, or with a tool in hand.
	const AEvoPlayerController* Controller = GetEvoController();
	const bool bRead = !bObserving && !IsDialogOpen() && Shelf != EEvoShelf::Species && (Shelf == EEvoShelf::Lenses || Controller->GetSelectedPower() || Controller->GetHeatmap() != 0 || HeatmapPanel->HasPreview());
	SetShown(CellPanel, bRead, ESlateVisibility::Visible);
	if (!bRead) { return; }
	const FEvoCellReadout Cell = HeatmapPanel->DescribeHover();
	SetText(CellTitle, Cell.Title);
	SetText(CellInfoText, Cell.Conditions);
	SetText(CellStocks, Cell.Stocks);
	SetText(CellEffects, Cell.Effects);
	SetShown(CellStocks, !Cell.Stocks.IsEmpty(), ESlateVisibility::HitTestInvisible);
	SetShown(CellEffects, !Cell.Effects.IsEmpty(), ESlateVisibility::HitTestInvisible);
}

void UEvoHUDWidget::Arrange()
{
	auto Place = [](UWidget* Widget, float Y)
	{
		auto* Frame = CastChecked<UCanvasPanelSlot>(Widget->Slot);
		Frame->SetPosition(FVector2D(Frame->GetPosition().X, Y));
	};
	// Announcements: under the season, or at the very top when a dialog fills the middle.
	const AEvoPlayerController* Controller = GetEvoController();
	const bool bDialog = IsDialogOpen() || (Controller && Controller->IsPauseMenuOpen());
	Place(Banner, bDialog ? 24.f : PausedPill->IsVisible() ? 208.f : 124.f);
	// Advice and answers: above the line, or above the tools.
	const float Above = -140.f - (PowerBar->IsVisible() ? PowerBar->GetDesiredSize().Y + 12.f : 0.f);
	const float Width = GetCachedGeometry().GetLocalSize().X;
	for (UWidget* Words : { HintPill.Get(), StatusPill.Get() })
	{
		// On a narrow screen the card of the species reaches the middle: the words pass over it.
		const FVector2D Card = SpeciesCard->IsVisible() ? FVector2D(SpeciesCard->GetDesiredSize()) + FVector2D(CastChecked<UCanvasPanelSlot>(SpeciesCard->Slot)->GetPosition().X, 0.) : FVector2D::ZeroVector;
		Place(Words, (Width - Words->GetDesiredSize().X) * 0.5 < Card.X + 8. ? Above - float(Card.Y) - 16.f : Above);
	}
	Place(ObservePill, -40.f);
}

FText UEvoHUDWidget::DescribeNextMilestone() const
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	const UEvoResearchTree* Tree = Simulation ? Simulation->GetResearchTree() : nullptr;
	if (!Tree || !Simulation->IsResearchActive()) { return LOCTEXT("BookTip", "Chronicle, species, life of an animal, records. Every gene is possible here."); }
	const FEvoResearchState& State = Simulation->GetResearch();
	if (State.Choices > 0) { return FText::Format(LOCTEXT("ResearchWaits", "{0} {0}|plural(one=choice waits,other=choices wait) for you in the tree."), State.Choices); }
	// The milestone closest to being reached, counted the way the research does.
	const FEvoLifeCensus& Life = Simulation->GetCensus();
	const FEvoResearchMilestone* Best = nullptr;
	float BestShare = -1.f;
	for (const FEvoResearchMilestone& M : Tree->Milestones)
	{
		if (State.Milestones.Contains(M.Id)) { continue; }
		float Share = 1.f;
		if (M.Individuals > 0) { Share = FMath::Min(Share, float(Life.Individuals) / M.Individuals); }
		if (M.Species > 0) { Share = FMath::Min(Share, float(Life.CountedSpecies) / M.Species); }
		if (M.EvolvedSpecies > 0) { Share = FMath::Min(Share, (Life.CountedEvolved + 0.5f) / (M.EvolvedSpecies + 0.5f)); }
		if (Share > BestShare) { BestShare = Share; Best = &M; }
	}
	if (!Best) { return LOCTEXT("MilestonesDone", "Every milestone reached · the records go on"); }
	const float* Held = State.Held.Find(Best->Id);
	const FText Progress = Held ? FText::Format(LOCTEXT("MilestoneHeld", "held {0} of {1} s"), FMath::FloorToInt(*Held), FMath::RoundToInt(Best->HoldSeconds))
		: Best->Species > 0 && Life.CountedSpecies < Best->Species ? FText::Format(LOCTEXT("MilestoneSpecies", "species {0}/{1}"), Life.CountedSpecies, Best->Species)
		: Best->EvolvedSpecies > Life.CountedEvolved ? FText::Format(LOCTEXT("MilestoneBorn", "born here {0}/{1}"), Life.CountedEvolved, Best->EvolvedSpecies)
		: Life.Individuals < Best->Individuals ? FText::Format(LOCTEXT("MilestoneCount", "individuals {0}/{1}"), FText::AsNumber(Life.Individuals), FText::AsNumber(Best->Individuals))
		: LOCTEXT("MilestoneNatives", "more animals must be born here");
	return FText::Format(LOCTEXT("NextMilestone", "Next milestone · {0}\n{1}"), Best->DisplayName, Progress);
}

// ------------------------------------------------------------------------------------------------ Comparison of two populations

void UEvoHUDWidget::CloseComparison()
{
	ComparedSpecies = INDEX_NONE;
	ComparisonPanel->SetVisibility(ESlateVisibility::Collapsed);
}

void UEvoHUDWidget::FocusA() { if (GetEvoController()) { GetEvoController()->FocusCell(SiteA); } CloseComparison(); }
void UEvoHUDWidget::FocusB() { if (GetEvoController()) { GetEvoController()->FocusCell(SiteB); } CloseComparison(); }

void UEvoHUDWidget::RefreshComparison()
{
	const auto* Sim = GetSimulation();
	const auto* Species = Sim ? Sim->FindSpecies(ComparedSpecies) : nullptr;
	if (!Species) { CloseComparison(); return; }
	FEvoPopulationComparison Pair;
	const bool bReady = Sim->ComparePopulations(ComparedSpecies, Pair);
	GoA->SetVisibility(bReady ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	GoB->SetVisibility(GoA->GetVisibility());
	SetText(ComparisonTitle, FText::Format(LOCTEXT("CompareSpecies", "Populations of {0}"), Species->Name));
	if (!bReady)
	{
		SetText(ComparisonA, FText::GetEmpty());
		SetText(ComparisonB, FText::GetEmpty());
		SetText(ComparisonNotes, LOCTEXT("CompareHelp", "Select Twin colonies in the Lab and click two shores. Or find three members of this species on each of two lands, or inside and outside an experimental zone."));
		return;
	}
	SiteA = Pair.A.HomeCell;
	SiteB = Pair.B.HomeCell;
	const float Minutes = (Sim->GetSimTime() - Pair.A.History.Start) / 60.f;
	auto Describe = [&](const FEvoPopulationGroup& G)
	{
		const auto& H = G.History;
		TArray<FText> Lines;
		Lines.Add(FText::Format(LOCTEXT("Colony", "{0}  ·  {1} alive"), G.Place, FText::AsNumber(G.Count)));
		if (G.Count)
		{
			Lines.Add(FText::Format(LOCTEXT("LocalClimate", "{0} · {1} °C · moisture {2}"), Sim->GetBiomeSet()->GetBiomeName(G.Biome),
				FText::AsNumber(FMath::RoundToInt(G.Temperature)), FText::AsPercent(G.Humidity)));
			Lines.Add(FText::Format(LOCTEXT("Condition", "Mean age {0} s · energy {1} · sick {2}"), FText::AsNumber(FMath::RoundToInt(G.MeanAge)), FText::AsPercent(G.EnergyRatio), FText::AsPercent(G.SickShare)));
			Lines.Add(FText::Format(LOCTEXT("Demographics", "Generation {0} · {1} young per adult"), FText::AsNumber(FMath::RoundToInt(G.MeanGeneration)), FText::AsNumber(FMath::RoundToFloat(10.f * G.YoungPerAdult) / 10.f)));
		}
		if (H.Founders > 0)
		{
			if (H.Lived > 0.0)
			{
				Lines.Add(FText::Format(LOCTEXT("Experienced", "Mean exposure {0} °C · moisture {1}"),
					FText::AsNumber(FMath::RoundToInt(H.TemperatureSeconds / H.Lived)), FText::AsPercent(H.HumiditySeconds / H.Lived)));
			}
			Lines.Add(FText::Format(LOCTEXT("Survival", "Founders alive {0}/{1} · deaths {2}"), FText::AsNumber(G.SurvivingFounders), FText::AsNumber(H.Founders), FText::AsNumber(H.Deaths)));
			int32 Cause = INDEX_NONE, Peak = 0;
			for (const auto& Item : H.DeathsByCause)
			{
				if (Item.Value > Peak) { Peak = Item.Value; Cause = Item.Key; }
			}
			if (Peak > 0)
			{
				Lines.Add(FText::Format(LOCTEXT("LocalMortality", "Main cause · {0} ({1})"), Sim->GetDeathCauseName(Cause), FText::AsNumber(Peak)));
			}
			Lines.Add(FText::Format(LOCTEXT("LocalBirths", "Births {0} · {1} per minute"), FText::AsNumber(H.Births), FText::AsNumber(FMath::RoundToFloat(10.f * H.Births / FMath::Max(Minutes, 0.001f)) / 10.f)));
			float Sum = 0.f;
			for (const auto& Meal : H.Meals) { Sum += Meal.Value; }
			TArray<FText> Foods;
			for (const auto& Meal : H.Meals)
			{
				if (Sum <= 0.f || Meal.Value < 0.05f * Sum) { continue; }
				const auto* Food = Sim->GetFood(Sim->FindFood(Meal.Key));
				Foods.Add(FText::Format(LOCTEXT("FoodShare", "{0} {1}"), Food ? Food->DisplayName : LOCTEXT("FoodHunting", "Hunting"), FText::AsPercent(Meal.Value / Sum)));
			}
			Lines.Add(Foods.IsEmpty() ? LOCTEXT("NoMeals", "No meals recorded yet") : FText::Join(FText::FromString(TEXT(" · ")), Foods));
		}
		const auto* Genome = Sim->GetGenomeConfig();
		for (FName Id : Pair.TopGenes)
		{
			const int32 Gene = Genome->FindGene(Id);
			Lines.Add(FText::Format(LOCTEXT("CompareGene", "{0}  {1}"), Genome->Genes[Gene].DisplayName, FText::AsPercent(G.Genes.Values[Gene])));
		}
		return FText::Join(FText::FromString(TEXT("\n")), Lines);
	};
	SetText(ComparisonA, Describe(Pair.A));
	SetText(ComparisonB, Describe(Pair.B));
	const FText Distance = Pair.A.Count && Pair.B.Count ? FText::Format(LOCTEXT("GeneDistance", "Genetic distance {0} · largest differences shown."), FText::AsNumber(Pair.Divergence))
		: LOCTEXT("LostColony", "One or both colonies have died out.");
	const FText Source = Pair.A.History.Founders > 0 ? FText::Format(LOCTEXT("PairNotes", "Since release ({0}) · Energy shares ≥ 5%. Offspring follow the parent giving birth, even after dispersal."), UEvoJournalSubsystem::FormatSimTime(Minutes * 60.f))
		: LOCTEXT("LocalNotes", "Current residents. Use Twin colonies to track survival, births and diet over time.");
	SetText(ComparisonNotes, FText::Join(FText::FromString(TEXT("\n")), TArray<FText>{ Distance, Source }));
}

#undef LOCTEXT_NAMESPACE
