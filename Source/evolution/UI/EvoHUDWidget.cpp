// Evolution — root HUD.

#include "UI/EvoHUDWidget.h"
#include "UI/EvoSpeciesInspectorWidget.h"
#include "UI/EvoHeatmapPanelWidget.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/SizeBox.h"
#include "Components/VerticalBox.h"
#include "Components/ProgressBar.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Planet/EvoPlanet.h"
#include "UI/EvoLineageWidget.h"
#include "Research/EvoResearchTree.h"
#include "UI/EvoPowerBarWidget.h"
#include "UI/EvoJournalWidget.h"
#include "UI/EvoObjectivePanelWidget.h"
#include "UI/EvoTimePanelWidget.h"
#include "Components/CanvasPanel.h"
#include "Framework/Application/SlateApplication.h"
#include "UI/EvoBannerWidget.h"
#include "Objectives/EvoObjectiveSubsystem.h"
#include "Save/EvoSaveSubsystem.h"
#include "Engine/GameInstance.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Core/EvoPlayerController.h"
#include "Components/TextBlock.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Ecology/EvoFoodResource.h"
#include "Simulation/EvoBiomeSet.h"

#define LOCTEXT_NAMESPACE "EvoUI"

void UEvoHUDWidget::NativeConstruct()
{
	Movable = { ObjectivePanel.Get(), Journal.Get(), CellPanel.Get(), TimePanel.Get(), Inspector.Get(), HeatmapPanel.Get(), PowerBar.Get(), Census.Get() };
	LayoutButton->OnClicked.AddUniqueDynamic(this, &ThisClass::ToggleLayout);
	ResetButton->OnClicked.AddUniqueDynamic(this, &ThisClass::ResetLayout);
	ResetCensus();
	ResearchButton->OnClicked.AddUniqueDynamic(this, &ThisClass::ToggleResearch);
	CloseComparison();
	ComparisonClose->OnClicked.AddUniqueDynamic(this, &ThisClass::CloseComparison);
	GoA->OnClicked.AddUniqueDynamic(this, &ThisClass::FocusA);
	GoB->OnClicked.AddUniqueDynamic(this, &ThisClass::FocusB);
	Super::NativeConstruct();
	Lineage->CloseGallery();
	if (auto* Simulation = GetSimulation())
	{
		Simulation->OnStatisticsUpdated.AddUniqueDynamic(this, &ThisClass::SampleCensus);
		Simulation->OnSimulationStarted.AddUniqueDynamic(this, &ThisClass::ResetCensus);
		Simulation->OnSimulationStarted.AddUniqueDynamic(this, &ThisClass::CloseComparison);
		Simulation->OnSimulationStarted.AddUniqueDynamic(Lineage.Get(), &UEvoLineageWidget::CloseGallery);
		Simulation->OnSimulationStarted.AddUniqueDynamic(Book.Get(), &UEvoBookWidget::Close);
		Simulation->OnSimulationStarted.AddUniqueDynamic(Banner.Get(), &UEvoBannerWidget::Clear);
	}
	if (UEvoJournalSubsystem* JournalSubsystem = GetJournal())
	{
		JournalSubsystem->OnEntryAdded.AddUniqueDynamic(this, &ThisClass::HandleJournalEntry);
	}
	if (UEvoObjectiveSubsystem* Goals = GetObjectives()) { Goals->OnChallengeEnded.AddUniqueDynamic(this, &ThisClass::ShowReport); }
}

void UEvoHUDWidget::NativeDestruct()
{
	if (UEvoJournalSubsystem* JournalSubsystem = GetJournal())
	{
		JournalSubsystem->OnEntryAdded.RemoveDynamic(this, &ThisClass::HandleJournalEntry);
	}
	if (auto* Simulation = GetSimulation())
	{
		Simulation->OnStatisticsUpdated.RemoveDynamic(this, &ThisClass::SampleCensus);
		Simulation->OnSimulationStarted.RemoveDynamic(this, &ThisClass::ResetCensus);
		Simulation->OnSimulationStarted.RemoveDynamic(this, &ThisClass::CloseComparison);
		Simulation->OnSimulationStarted.RemoveDynamic(Lineage.Get(), &UEvoLineageWidget::CloseGallery);
		Simulation->OnSimulationStarted.RemoveDynamic(Book.Get(), &UEvoBookWidget::Close);
		Simulation->OnSimulationStarted.RemoveDynamic(Banner.Get(), &UEvoBannerWidget::Clear);
	}
	Super::NativeDestruct();
}

void UEvoHUDWidget::ShowLineage(int32 SpeciesId, bool bDiscovery)
{
	if (bObserving) { ToggleObservation(); }
	CloseComparison();
	Book->Close();
	Lineage->Show(SpeciesId, bDiscovery);
}

void UEvoHUDWidget::ShowReport()
{
	if (auto* Sim = GetSimulation()) { Sim->SetTimeSpeed(EEvoTimeSpeed::Paused); }
	if (const auto* Instance = GetGameInstance()) { Instance->GetSubsystem<UEvoSaveSubsystem>()->RecordGame(this); }
	ShowBook(EEvoBookPage::Game, 0);
}

void UEvoHUDWidget::ShowBook(EEvoBookPage Page, int32 Subject)
{
	if (bObserving) { ToggleObservation(); }
	if (bEditing) { ToggleLayout(); }
	CloseComparison();
	Lineage->CloseGallery();
	if (auto* C = GetEvoController()) { C->ClearPower(); }
	Book->Show(Page, Subject);
}

bool UEvoHUDWidget::CloseLineage()
{
	if (ComparedSpecies != INDEX_NONE) { CloseComparison(); return true; }
	if (Book->IsOpen()) { Book->Close(); return true; }
	if (bEditing) { ToggleLayout(); return true; }
	if (bObserving) { ToggleObservation(); return true; }
	if (Lineage->GetVisibility() == ESlateVisibility::Collapsed) { return false; }
	Lineage->CloseGallery();
	return true;
}

void UEvoHUDWidget::HandleJournalEntry(const FEvoJournalEntry& Entry)
{
	// Also while a dialog is open: the banner passes in front of it (its place in WBP_HUD), in the lane of the census (ArrangePanels).
	if (Entry.bMajor && Banner)
	{
		Banner->ShowBanner(UEvoJournalSubsystem::GetEntryTitle(Entry), Entry.Message);
	}
}

namespace EvoHUDPrivate
{
	/** Shows or hides a text and, when it sits in a decorative pill, the pill itself. */
	static void SetShown(UWidget* Widget, bool bShown)
	{
		if (!Widget)
		{
			return;
		}
		UWidget* Target = Widget->GetParent() && Widget->GetParent()->IsA<UBorder>() ? Cast<UWidget>(Widget->GetParent()) : Widget;
		Target->SetVisibility(bShown ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
}

void UEvoHUDWidget::ToggleObservation()
{
	bObserving = !bObserving;
	if (bObserving)
	{
		if (bEditing) { ToggleLayout(); }
		Book->Close();
		Lineage->CloseGallery();
		CloseComparison();
		if (auto* C = GetEvoController()) { C->ClearPower(); }
	}
	// Keep the clock and live totals. Preserve each panel's scroll position and transform.
	for (UWidget* Panel : Movable)
	{
		if (Panel != Census && Panel != TimePanel && Panel != PowerBar)
		{
			Panel->SetVisibility(bObserving ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
		}
	}
	LayoutPanel->SetVisibility(bObserving ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
	ResearchColumn->GetParent()->SetVisibility(bObserving ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
	for (UTextBlock* Label : { Records.Get(), PopulationRecord.Get(), Balance.Get() })
	{
		Label->SetVisibility(bObserving ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
	PowerBar->SetObservation(bObserving);
	RefreshCensus();
	ArrangePanels();
}

void UEvoHUDWidget::NativeTick(const FGeometry& Geometry, float InDeltaTime)
{
	Super::NativeTick(Geometry, InDeltaTime);
	// Project the followed creature every frame, including while the camera catches up.
	// Only the visual anchor moves at frame rate. The values use the regular HUD refresh.
	auto* C = GetEvoController();
	const int32 Id = C ? C->GetFollowedCreature() : INDEX_NONE;
	const auto* Planet = Id != INDEX_NONE ? C->GetPlanet() : nullptr;
	FVector Location;
	FVector2D Point = FVector2D::ZeroVector;
	const FVector2D Size = Geometry.GetLocalSize();
	const bool bShow = Planet && !C->IsPauseMenuOpen() && !Lineage->IsVisible() && !ComparisonPanel->IsVisible()
		&& !bEditing && !Book->IsOpen() && !Banner->IsVisible() && !FollowState->GetText().IsEmpty()
		&& Planet->GetCreatureLocation(Id, Location)
		&& UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(C, Location, Point, true)
		&& Point.X > Size.X * 0.33 && Point.X < Size.X * 0.67 && Point.Y > Size.Y * 0.36 && Point.Y < Size.Y * 0.7;
	FollowBadge->SetVisibility(bShow ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	if (bShow)
	{
		Point.Y = FMath::Max(Point.Y - 245., 260.);
		CastChecked<UCanvasPanelSlot>(FollowBadge->Slot)->SetPosition(Point);
	}
}

void UEvoHUDWidget::Refresh()
{
	const auto* C = GetEvoController();
	if (bObserving && C && C->GetSelectedPower()) { ToggleObservation(); }
	FEvoCreatureView Animal;
	const auto* Sim = GetSimulation();
	if (C && Sim && Sim->GetCreatureView(C->GetFollowedCreature(), Animal))
	{
		SetText(FollowState, FText::Format(LOCTEXT("AnimalState", "Gen. {0}   ·   Energy {1}   ·   {2} s"),
			FText::AsNumber(Animal.Generation), FText::AsPercent(Animal.EnergyRatio), FText::AsNumber(FMath::RoundToInt(Animal.Age))));
		FollowEnergy->SetPercent(FMath::Clamp(Animal.EnergyRatio, 0.f, 1.f));
	}
	else { SetText(FollowState, FText::GetEmpty()); }
	RefreshCensus();
	// The goal and the census are read at the same moment: they never give two numbers for the same herd.
	ObjectivePanel->RefreshNow();
	if (ComparedSpecies != INDEX_NONE) { RefreshComparison(); }
	const auto Cell = HeatmapPanel->DescribeHover();
	SetText(CellTitle, Cell.Title);
	SetText(CellInfoText, Cell.Conditions);
	SetText(CellStocks, Cell.Stocks);
	SetText(CellEffects, Cell.Effects);
	CellStocks->SetVisibility(Cell.Stocks.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	CellEffects->SetVisibility(Cell.Effects.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	ArrangePanels();
	if (const UEvoObjectiveSubsystem* Objectives = GetObjectives())
	{
		const FText Hint = Objectives->GetActiveHint();
		SetText(HintText, Hint);
		EvoHUDPrivate::SetShown(HintText, !Hint.IsEmpty() && !bObserving && FollowState->GetText().IsEmpty()
			&& C && !C->GetSelectedPower() && C->GetStatusMessage().IsEmpty());
	}
	if (const AEvoPlayerController* Controller = GetEvoController())
	{
		const FText Status = Controller->GetStatusMessage();
		SetText(StatusText, Status);
		EvoHUDPrivate::SetShown(StatusText, !Status.IsEmpty());
	}
	if (PausedText)
	{
		const UEvoSimulationSubsystem* Simulation = GetSimulation();
		EvoHUDPrivate::SetShown(PausedText, Simulation && Simulation->IsPaused() && !Book->IsOpen());
	}
}

bool UEvoHUDWidget::BlocksPlanetInput() const
{
	if (bEditing) { return true; }
	const auto* Canvas = Cast<UCanvasPanel>(GetRootWidget());
	if (!Canvas || !FSlateApplication::IsInitialized()) { return false; }
	const FVector2D CursorPos = FSlateApplication::Get().GetCursorPos();
	for (int32 I = 0; I < Canvas->GetChildrenCount(); ++I)
	{
		const auto* Panel = Canvas->GetChildAt(I);
		if (Panel != FollowBadge && Panel->IsVisible() && Panel->GetRenderOpacity() > 0.f && Panel->GetCachedGeometry().IsUnderLocation(CursorPos)) { return true; }
	}
	return false;
}

void UEvoHUDWidget::ArrangePanels()
{
	const float Height = GetCachedGeometry().GetLocalSize().Y;
	if (Height <= 0.f) { return; }
	// Anchor the two scrolling lists between their neighbours, including multiline challenges.
	const float Top = 36.f + ObjectivePanel->GetDesiredSize().Y;
	auto* Feed = CastChecked<UCanvasPanelSlot>(Journal->Slot);
	const float Bottom = 46 + CellPanel->GetDesiredSize().Y + LayoutPanel->GetDesiredSize().Y;
	const float FeedHeight = Journal->IsExpanded() ? 292.f : 62.f;
	Feed->SetOffsets(FMargin(24, Top, 380, FMath::Max(Bottom, Height - Top - FeedHeight)));
	CastChecked<UCanvasPanelSlot>(CellPanel->Slot)->SetPosition(FVector2D(24, -34 - LayoutPanel->GetDesiredSize().Y));
	const float InspectorTop = 36 + TimePanel->GetDesiredSize().Y;
	CastChecked<UCanvasPanelSlot>(Inspector->Slot)->SetPosition(FVector2D(-24, InspectorTop));
	CastChecked<USizeBox>(Inspector->GetRootWidget())->SetMaxDesiredHeight(
		FMath::Clamp(Height - InspectorTop - HeatmapPanel->GetDesiredSize().Y - 36, 120.f, 420.f));

	const auto* Controller = GetEvoController();
	const bool bMenu = Controller && Controller->IsPauseMenuOpen();
	const bool bDialog = bMenu || Lineage->IsVisible() || ComparisonPanel->IsVisible() || Book->IsOpen();
	PausedText->GetParent()->SetRenderOpacity(bMenu ? 0.f : 1.f);
	const float BelowCensus = 35 + Census->GetDesiredSize().Y;
	auto Position = [](UWidget* Panel, float Y)
	{
		CastChecked<UCanvasPanelSlot>(Panel->Slot)->SetPosition(FVector2D(0, Y));
	};
	Position(PausedText->GetParent(), BelowCensus);
	Position(Banner, bDialog ? 24.f : BelowCensus + (PausedText->GetParent()->IsVisible() ? 46 : 0));
	auto* Hint = HintText->GetParent();
	const float AboveTools = -34 - PowerBar->GetDesiredSize().Y;
	Position(Hint, AboveTools);
	Position(StatusText->GetParent(), AboveTools - (Hint->IsVisible() ? Hint->GetDesiredSize().Y + 8 : 0));
	// Dialogs have their own close controls. Keep the central notifications out of their text.
	Hint->SetRenderOpacity(bDialog ? 0.f : 1.f);
	StatusText->GetParent()->SetRenderOpacity(bDialog ? 0.f : 1.f);
	LayoutHelp->SetVisibility(bEditing ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	SetText(LayoutText, bEditing ? LOCTEXT("FinishLayout", "Done") : LOCTEXT("EditLayout", "Layout"));
}

void UEvoHUDWidget::ToggleLayout()
{
	bEditing = !bEditing;
	Dragged = nullptr;
	ArrangePanels();
}

void UEvoHUDWidget::ResetLayout()
{
	Pinned.Reset();
	Dragged = nullptr;
	for (UWidget* Panel : Movable)
	{
		Panel->SetRenderTranslation(FVector2D::ZeroVector);
		Panel->SetRenderScale(FVector2D(1,1));
	}
	ArrangePanels();
}

FReply UEvoHUDWidget::NativeOnPreviewMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	const FVector2D CursorPos = Event.GetScreenSpacePosition();
	if (!bEditing || LayoutPanel->GetCachedGeometry().IsUnderLocation(CursorPos))
	{
		return Super::NativeOnPreviewMouseButtonDown(Geometry, Event);
	}
	for (int32 I = Movable.Num() - 1; I >= 0; --I)
	{
		UWidget* Panel = Movable[I];
		if (!Panel->IsVisible() || !Panel->GetCachedGeometry().IsUnderLocation(CursorPos)) { continue; }
		if (Event.GetEffectingButton() == EKeys::RightMouseButton)
		{
			if (!Pinned.Remove(Panel)) { Pinned.Add(Panel); }
			if (auto* C = GetEvoController())
			{
				C->ShowStatus(Pinned.Contains(Panel) ? LOCTEXT("PanelPinned", "Panel pinned") : LOCTEXT("PanelFree", "Panel unpinned"));
			}
			return FReply::Handled();
		}
		if (Pinned.Contains(Panel)) { return FReply::Handled(); }
		if (Event.GetEffectingButton() != EKeys::LeftMouseButton) { break; }
		Dragged = Panel;
		StartPoint = Geometry.AbsoluteToLocal(CursorPos);
		StartOffset = Panel->GetRenderTransform().Translation;
		StartScale = Panel->GetRenderTransform().Scale.X;
		bSizing = Event.IsShiftDown();
		return FReply::Handled().CaptureMouse(TakeWidget());
	}
	return FReply::Handled();
}

FReply UEvoHUDWidget::NativeOnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (!Dragged) { return Super::NativeOnMouseMove(Geometry, Event); }
	const FVector2D Delta = Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition()) - StartPoint;
	const float Scale = bSizing ? FMath::Clamp(StartScale + float(Delta.X) / 400.f, 0.75f, 1.4f) : StartScale;
	const auto& PanelGeometry = Dragged->GetCachedGeometry();
	const FVector2D Size = PanelGeometry.GetLocalSize();
	const FVector2D Centre = Geometry.AbsoluteToLocal(PanelGeometry.LocalToAbsolute(Size * 0.5)) - FVector2D(Dragged->GetRenderTransform().Translation);
	const FVector2D Half = Size * (0.5 * Scale);
	const FVector2D Limit = Geometry.GetLocalSize() - Half;
	FVector2D Target = Centre + StartOffset + (bSizing ? FVector2D::ZeroVector : Delta);
	Target.X = FMath::Clamp(Target.X, Half.X, Limit.X);
	Target.Y = FMath::Clamp(Target.Y, Half.Y, Limit.Y);
	Dragged->SetRenderScale(FVector2D(Scale,Scale));
	Dragged->SetRenderTranslation(Target - Centre);
	return FReply::Handled();
}

FReply UEvoHUDWidget::NativeOnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (!Dragged) { return Super::NativeOnMouseButtonUp(Geometry, Event); }
	Dragged = nullptr;
	return FReply::Handled().ReleaseMouseCapture();
}

void UEvoHUDWidget::NativeOnMouseCaptureLost(const FCaptureLostEvent& Event)
{
	Dragged = nullptr;
	Super::NativeOnMouseCaptureLost(Event);
}

void UEvoHUDWidget::ResetCensus()
{
	Samples.Reset();
	BestIndividuals = BestSpecies = 0;
	SampleCensus();
}

void UEvoHUDWidget::SampleCensus()
{
	const auto* Sim = GetSimulation();
	if (!Sim || !Sim->HasWorld()) { return; }
	FCensus Current;
	Current.Time = Sim->GetSimTime();
	Current.Individuals = Sim->GetTotalPopulation();
	// The cached species populations can be stale during a pause, e.g. after a release.
	TBitArray<> Living(false, Sim->GetAllSpecies().Num());
	for (const auto& C : Sim->GetCreatures()) { Living[C.SpeciesId] = true; }
	Current.Species = Living.CountSetBits();
	BestSpecies = FMath::Max(BestSpecies, Current.Species);
	BestIndividuals = FMath::Max(BestIndividuals, Current.Individuals);
	for (const auto& S : Sim->GetAllSpecies())
	{
		Current.Extinctions += S.bExtinct;
		// Conceptions that did not develop are not deaths of the living (phase 7B).
		for (int32 Cause = 0; Cause < S.DeathsByCause.Num(); ++Cause) { Current.Deaths += Cause == EvoDeath::Development() ? 0 : S.DeathsByCause[Cause]; }
	}
	// TotalBirths includes founders. Biome births count only offspring with a parent.
	for (int32 Births : Sim->GetHabitatMeasures().BiomeBirths) { Current.Births += Births; }
	for (float Stock : Sim->GetBiomass()) { Current.Grass += Stock; }

	// Keep the initial reading during pause, plus at most one sample per simulated second.
	if (Samples.IsEmpty() || Current.Time < Samples[0].Time)
	{
		Samples.Reset();
		Samples.Add(Current);
	}
	if (Samples.Num() > 1 && FMath::FloorToInt(Samples.Last().Time) == FMath::FloorToInt(Current.Time))
	{
		Samples.Last() = Current;
	}
	else { Samples.Add(Current); }
	while (Samples.Num() > 2 && Samples[0].Time < Current.Time - 60.f)
	{
		Samples.RemoveAt(0, 1, EAllowShrinking::No);
	}
}

void UEvoHUDWidget::ToggleResearch()
{
	if (Book->IsOpen() && Book->GetPage() == EEvoBookPage::Research) { Book->Close(); }
	else { ShowBook(EEvoBookPage::Research); }
}

void UEvoHUDWidget::RefreshCensus()
{
	const auto* Sim = GetSimulation();
	if (!Sim || !Sim->HasWorld()) { return; }
	SampleCensus();
	const auto& Now = Samples.Last();
	const auto& Was = Samples[0];
	const FText Seconds = FText::AsNumber(FMath::RoundToInt(Now.Time - Was.Time));
	auto Trend = [&Seconds](UTextBlock* Label, int32 Delta)
	{
		const FText Amount = Delta > 0 ? FText::Format(LOCTEXT("Increase", "+{0}"), FText::AsNumber(Delta)) : FText::AsNumber(Delta);
		SetText(Label, Delta ? FText::Format(LOCTEXT("ChangeOver", "{0} in {1} s"), Amount, Seconds) : LOCTEXT("Unchanged", "Stable"));
		Label->SetColorAndOpacity(FSlateColor(Delta < 0 ? FLinearColor(1.f,0.54f,0.32f)
			: Delta > 0 ? FLinearColor(0.37f,0.95f,0.70f) : FLinearColor(0.70f,0.83f,0.79f)));
	};
	SetText(SpeciesCount, FText::AsNumber(Now.Species));
	SetText(IndividualCount, FText::AsNumber(Now.Individuals));
	Trend(SpeciesTrend, Now.Species - Was.Species);
	Trend(IndividualTrend, Now.Individuals - Was.Individuals);
	if (Now.Individuals == 0)
	{
		// The gravest state of a planet is not a calm one: nothing is "stable" here.
		const bool bLived = !Sim->GetAllSpecies().IsEmpty();
		SetText(SpeciesTrend, bLived ? LOCTEXT("AllDiedOut", "All died out") : FText::GetEmpty());
		SetText(IndividualTrend, bLived ? LOCTEXT("NothingLives", "Nothing lives any more") : LOCTEXT("NoLifeYet", "No life yet"));
		const FSlateColor Tone(bLived ? FLinearColor(1.f, 0.54f, 0.32f) : FLinearColor(0.70f, 0.83f, 0.79f));
		SpeciesTrend->SetColorAndOpacity(Tone);
		IndividualTrend->SetColorAndOpacity(Tone);
	}
	SetText(Records, FText::Format(LOCTEXT("SpeciesRecordBorn", "Best {0} · known {1} · born here {2}"),
		FText::AsNumber(FMath::Max(BestSpecies, Sim->GetResearch().BestSpecies)), FText::AsNumber(Sim->GetAllSpecies().Num()), FText::AsNumber(Sim->GetCensus().EvolvedSpecies)));
	SetText(PopulationRecord, FText::Format(LOCTEXT("PopulationRoom", "Best {0} · capacity {1}"),
		FText::AsNumber(FMath::Max(BestIndividuals, Sim->GetResearch().BestIndividuals)), FText::AsNumber(Sim->GetCapacity())));
	const int32 Births = Now.Births - Was.Births;
	const int32 Deaths = Now.Deaths - Was.Deaths;
	const int32 Released = Now.Individuals - Was.Individuals - Births + Deaths;
	SetText(Balance, FText::Format(LOCTEXT("CensusWindow", "{0} s   ·   Births {1}   ·   Releases {2}   ·   Deaths {3}   ·   Extinctions {4}   ·   Grass {5} → {6}"),
		FText::AsNumber(FMath::RoundToInt(Now.Time - Was.Time)), FText::AsNumber(Births), FText::AsNumber(Released),
		FText::AsNumber(Deaths), FText::AsNumber(Now.Extinctions - Was.Extinctions),
		FText::AsNumber(FMath::RoundToInt(Was.Grass)), FText::AsNumber(FMath::RoundToInt(Now.Grass))));

	RefreshResearch();
}

void UEvoHUDWidget::RefreshResearch()
{
	const auto* Sim = GetSimulation();
	const UEvoResearchTree* Tree = Sim->GetResearchTree();
	const FEvoResearchState& State = Sim->GetResearch();
	if (!Tree || !State.bActive)
	{
		SetText(ResearchLabel, LOCTEXT("BookLabel", "Book of the planet"));
		SetText(NextMilestone, LOCTEXT("FreeEvolution", "Free evolution · every gene is possible"));
		return;
	}
	SetText(ResearchLabel, State.Choices > 0 ? FText::Format(LOCTEXT("ResearchWaiting", "Research · {0} {0}|plural(one=choice,other=choices) to make"), State.Choices) : LOCTEXT("Research", "Research"));
	// The milestone closest to being reached, counted the way the research does.
	const FEvoLifeCensus& Life = Sim->GetCensus();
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
	if (!Best) { SetText(NextMilestone, LOCTEXT("MilestonesDone", "Every milestone reached · the records go on")); return; }
	const float* Held = State.Held.Find(Best->Id);
	const FText Progress = Held ? FText::Format(LOCTEXT("MilestoneHeld", "held {0} of {1} s"), FMath::FloorToInt(*Held), FMath::RoundToInt(Best->HoldSeconds))
		: Best->Species > 0 && Life.CountedSpecies < Best->Species ? FText::Format(LOCTEXT("MilestoneSpecies", "species {0}/{1}"), Life.CountedSpecies, Best->Species)
		: Best->EvolvedSpecies > Life.CountedEvolved ? FText::Format(LOCTEXT("MilestoneBorn", "born here {0}/{1}"), Life.CountedEvolved, Best->EvolvedSpecies)
		: Life.Individuals < Best->Individuals ? FText::Format(LOCTEXT("MilestoneCount", "individuals {0}/{1}"), FText::AsNumber(Life.Individuals), FText::AsNumber(Best->Individuals))
		: LOCTEXT("MilestoneNatives", "more animals must be born here");
	SetText(NextMilestone, FText::Format(LOCTEXT("NextMilestone", "Next milestone · {0}\n{1}"), Best->DisplayName, Progress));
}

void UEvoHUDWidget::ShowComparison(int32 SpeciesId)
{
	if (SpeciesId == INDEX_NONE) { return; }
	if (bObserving) { ToggleObservation(); }
	Lineage->CloseGallery();
	Book->Close();
	ComparedSpecies = SpeciesId;
	ComparisonPanel->SetVisibility(ESlateVisibility::Visible);
	RefreshComparison();
}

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
