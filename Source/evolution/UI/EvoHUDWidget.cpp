// Evolution — root of the interface in play.

#include "UI/EvoHUDWidget.h"
#include "UI/EvoAimWidget.h"
#include "UI/EvoBannerWidget.h"
#include "UI/EvoBottomLineWidget.h"
#include "UI/EvoCensusSubsystem.h"
#include "UI/EvoHeatmapPanelWidget.h"
#include "UI/EvoLabCardWidget.h"
#include "UI/EvoLineageWidget.h"
#include "UI/EvoMiniPlanetWidget.h"
#include "UI/EvoObjectivePanelWidget.h"
#include "UI/EvoProjector.h"
#include "UI/EvoSpeciesCardWidget.h"
#include "UI/EvoSpeciesStripWidget.h"
#include "UI/EvoStakesCardWidget.h"
#include "UI/EvoTimePanelWidget.h"
#include "UI/EvoTipWidget.h"
#include "UI/EvoToolTrayWidget.h"
#include "UI/EvoUIStyle.h"
#include "UI/EvoYearCardWidget.h"
#include "Core/EvoOrbitCameraPawn.h"
#include "Core/EvoPlayerController.h"
#include "Core/EvoSettings.h"
#include "Ecology/EvoFoodResource.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Objectives/EvoObjectiveSubsystem.h"
#include "Planet/EvoHexGrid.h"
#include "Planet/EvoPlanet.h"
#include "Powers/EvoPowerDefinition.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Powers/EvoPowerWords.h"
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
	AxisHandle->OnDragged.AddUniqueDynamic(this, &ThisClass::HandleAxis);
	for (UWidget* Piece : { static_cast<UWidget*>(AxisHandle.Get()), AxisPill.Get() }) { SetShown(Piece, false); }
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
	if (Tool && Tool->GetShelf() != InShelf) { Controller->ClearPower(); }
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

void UEvoHUDWidget::PressDigit(int32 Digit)
{
	AEvoPlayerController* Controller = GetEvoController();
	const UEvoPowerSubsystem* Powers = GetPowers();
	if (!Controller || !Powers || IsDialogOpen()) { return; }
	const bool bHeld = Controller->GetSelectedPower() != nullptr;
	if (EvoShelf::IsFamily(Shelf) && !bHeld)
	{
		const TArray<int32> Tools = UEvoToolTrayWidget::GetTools(*Powers, Shelf);
		if (Tools.IsValidIndex(Digit)) { Controller->SelectPower(Tools[Digit]); Tray->RefreshNow(); }
		return;
	}
	if (Digit >= EvoShelf::Families) { return; }
	const EEvoShelf Wanted = static_cast<EEvoShelf>(static_cast<int32>(EEvoShelf::Land) + Digit);
	// The family of the tool in hand: back to its list.
	if (Wanted == Shelf) { Controller->ClearPower(); Tray->RefreshNow(); }
	else { OpenShelf(Wanted); }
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
	const AEvoPlayerController* Controller = GetEvoController();
	Line->SetOpen(Shelf, Controller && Controller->GetHeatmap() != 0);
	Line->GetSpecies()->SetChosen(Chosen);
	SpeciesCard->Show(Shelf == EEvoShelf::Species ? Chosen : INDEX_NONE);
	Tray->ShowFamily(Shelf);
	SetShown(HeatmapPanel, Shelf == EEvoShelf::Lenses);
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
	UpdateAim(Geometry, InDeltaTime);
	UpdateTip(Geometry, InDeltaTime);
}

// ------------------------------------------------------------------------------------------------ Zone of the tool in hand

void UEvoHUDWidget::DrawRing(const FEvoProjector& View, TArray<FEvoAimLine>& Lines, int32 Cell, float Radius, const FLinearColor& Colour, bool bDotted, FBox2D& OutZone)
{
	const AEvoPlanet* Planet = GetEvoController()->GetPlanet();
	const FEvoHexGrid* Grid = Planet->GetGrid();
	if (RingsUsed >= UE_ARRAY_COUNT(Rings) || !Grid || !Grid->IsValidCell(Cell)) { return; }
	FRing& Ring = Rings[RingsUsed++];
	const FTransform& Place = Planet->GetActorTransform();
	if (Ring.Cell != Cell || Ring.Radius != Radius || Ring.Surface != Planet->GetSurfaceVersion())
	{
		Ring.Cell = Cell;
		Ring.Radius = Radius;
		Ring.Surface = Planet->GetSurfaceVersion();
		// A circle on the ground, following its hills: closed, one point more than its sides.
		const FVector Up(Grid->GetCellCenter(Cell));
		FVector Side, Ahead;
		Up.FindBestAxisVectors(Side, Ahead);
		const float Angle = Radius * Grid->GetMeanCellAngle();
		const int32 Sides = FMath::Clamp(FMath::RoundToInt(32.f + 32.f * Radius), 48, 224);
		Ring.Points.Reset(Sides + 1);
		int32 Near = Cell;
		for (int32 I = 0; I <= Sides; ++I)
		{
			const float Turn = 2.f * UE_PI * (I % Sides) / Sides;
			const FVector Direction = Up * FMath::Cos(Angle) + (Side * FMath::Cos(Turn) + Ahead * FMath::Sin(Turn)) * FMath::Sin(Angle);
			Near = Grid->FindNearestCell(FVector3f(Direction), Near);
			Ring.Points.Add(Place.TransformPosition(Direction * (Planet->GetGroundOrWaterRadius(Direction, Near) + 0.002 * Planet->PlanetRadius)));
		}
	}
	// Hidden behind the planet, a part of the circle is not drawn.
	const FVector Middle = Planet->GetPlanetCenter();
	FEvoAimLine Part;
	Part.Colour = Colour;
	Part.Thickness = bDotted ? 1.5f : 2.f;
	Part.Dash = bDotted ? 3.f : 0.f;
	Part.Gap = bDotted ? 7.f : 0.f;
	for (const FVector& Point : Ring.Points)
	{
		FVector2D On;
		if (((Point - Middle) | (View.GetCamera() - Point)) > 0. && View.Project(Point, On))
		{
			Part.Points.Add(FVector2f(On));
			OutZone += On;
		}
		else if (Part.Points.Num() > 0) { Lines.Add(Part); Part.Points.Reset(); }
	}
	if (Part.Points.Num() > 1) { Lines.Add(MoveTemp(Part)); }
}

void UEvoHUDWidget::PlaceBeside(UEvoUserWidget* Card, const FBox2D& Zone, const FVector2D& Screen, float InDeltaTime, TArray<FEvoAimLine>& Lines)
{
	const FVector2D Size = Card->GetDesiredSize();
	if (Size.X < 1. || !Zone.bIsValid) { return; }
	constexpr double Away = 100., Edge = 24.;
	const double Top = 104., Bottom = FMath::Max(Top, Screen.Y - 124. - 114. - 16. - (StatusPill->IsVisible() ? 64. : 0.) - Size.Y);
	const bool bRight = Zone.Max.X + Away + Size.X <= Screen.X - Edge, bLeft = Zone.Min.X - Away - Size.X >= Edge;
	// The side changes only when there is no room left on it.
	if (bCardOnLeft ? !bLeft && bRight : !bRight && bLeft) { bCardOnLeft = !bCardOnLeft; }
	const double Centre = Zone.GetCenter().Y;
	FVector2D Wanted(bCardOnLeft ? Zone.Min.X - Away - Size.X : Zone.Max.X + Away, Centre - FMath::Min(136., Size.Y * 0.5));
	Wanted.X = FMath::Clamp(Wanted.X, Edge, FMath::Max(Edge, Screen.X - Edge - Size.X));
	Wanted.Y = FMath::Clamp(Wanted.Y, Top, Bottom);
	auto* Frame = CastChecked<UCanvasPanelSlot>(Card->Slot);
	// It follows the zone without jumping from cell to cell; it appears where it must be.
	const FVector2D Place = Card->GetRenderOpacity() <= 0.05f ? Wanted : FMath::Vector2DInterpTo(Frame->GetPosition(), Wanted, InDeltaTime, 14.f);
	Frame->SetPosition(Place);
	// A thread from the edge of the zone to the card, when they stand apart.
	const double Y = FMath::Clamp(Centre, Place.Y + 24., Place.Y + Size.Y - 24.);
	const FVector2D From(bCardOnLeft ? Zone.Min.X : Zone.Max.X, Centre), To(bCardOnLeft ? Place.X + Size.X : Place.X, Y);
	if (bCardOnLeft ? To.X < From.X - 8. : To.X > From.X + 8.)
	{
		FEvoAimLine& Thread = Lines.AddDefaulted_GetRef();
		Thread.Points = { FVector2f(From), FVector2f(To) };
		Thread.Colour = UEvoUIStyle::WithAlpha(UEvoUIStyle::Get().Ivory, Card->GetRenderOpacity());
	}
}

void UEvoHUDWidget::DrawAxis(const FEvoProjector& View, TArray<FEvoAimLine>& Lines)
{
	const AEvoPlayerController* Controller = GetEvoController();
	const AEvoPlanet* Planet = Controller->GetPlanet();
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	const auto* Sky = Controller->GetSelectedPower()->FindAction<UEvoAction_SetSky>();
	const FVector Middle = Planet->GetPlanetCenter(), Towards = View.GetCamera() - Middle;
	const double Distance = Towards.Size(), Radius = Planet->PlanetRadius;
	FVector2D Rim;
	const FVector Front = Towards.GetSafeNormal(), Axis = Planet->GetActorTransform().TransformVectorNoScale(FVector(Simulation->GetWorldFields().SunAxis));
	// Edge of the planet as the camera sees it, whatever the height.
	const FVector Across = (Axis - Front * (Axis | Front)).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
	const FVector Edge = Middle + Front * (Radius * Radius / Distance) + Across * (Radius * FMath::Sqrt(FMath::Max(0., 1. - FMath::Square(Radius / Distance))));
	if (Distance <= Radius || !View.Project(Middle, AxisMiddle) || !View.Project(Edge, Rim) || Rim.Equals(AxisMiddle, 1.)) { return; }
	const double Size = FVector2D::Distance(Rim, AxisMiddle);
	AxisUp = (Rim - AxisMiddle).GetSafeNormal();
	float Tilt = 0.f, Day = 0.f, Year = 0.f;
	Sky->GetTargets(*Simulation, Tilt, Day, Year);
	const FVector2D Way = AxisUp.GetRotated(Tilt);
	const FLinearColor& Ivory = UEvoUIStyle::Get().Ivory;
	auto Draw = [&](const FVector2D& Direction, double From, double To, bool bDotted)
	{
		FEvoAimLine& Part = Lines.AddDefaulted_GetRef();
		Part.Points = { FVector2f(AxisMiddle + Direction * Size * From), FVector2f(AxisMiddle + Direction * Size * To) };
		Part.Colour = Ivory;
		Part.Thickness = bDotted ? 1.5f : 2.f;
		if (bDotted) { Part.Dash = 3.f; Part.Gap = 7.f; }
	};
	// Straight up, a year without seasons; tilted, the axis being prepared, and the equator that goes with it.
	Draw(AxisUp, 0.92, 1.24, true);
	Draw(Way, 1.06, 1.24, false);
	Draw(-Way, 1.02, 1.2, false);
	const FVector Turned = FQuat(Front, FMath::DegreesToRadians(-Tilt)).RotateVector(Across);
	const FVector East = FVector::CrossProduct(Turned, Front).GetSafeNormal();
	const FVector South = FVector::CrossProduct(Turned, East).GetSafeNormal();
	FEvoAimLine Equator;
	Equator.Colour = Ivory;
	Equator.Thickness = 1.5f;
	Equator.Dash = 2.f;
	Equator.Gap = 7.f;
	// The equator of an axis seen from its side is a line: leaned a little towards the eye, it reads as a circle.
	for (int32 I = 0; I <= 96; ++I)
	{
		const double Turn = 2. * UE_DOUBLE_PI * I / 96.;
		const FVector Direction = (East * FMath::Cos(Turn) + (South * FMath::Cos(0.42) + Turned * FMath::Sin(0.42)) * FMath::Sin(Turn)).GetSafeNormal();
		FVector2D On;
		if (View.Project(Middle + Direction * Radius * 1.004, On)) { Equator.Points.Add(FVector2f(On)); }
	}
	Lines.Add(MoveTemp(Equator));

	const FVector2D End = AxisMiddle + Way * Size * 1.06, Screen = View.GetSize();
	const bool bReach = End.X > 40. && End.X < Screen.X - 40. && End.Y > 40. && End.Y < Screen.Y - 300.;
	SetShown(AxisHandle, bReach, ESlateVisibility::Visible);
	SetShown(AxisPill, bReach, ESlateVisibility::HitTestInvisible);
	CastChecked<UCanvasPanelSlot>(AxisHandle->Slot)->SetPosition(End);
	SetText(AxisText, EvoPowerWords::Degrees(Tilt));
	// On the side where there is room before the year ahead.
	const double Wide = AxisPill->GetDesiredSize().X, Free = Screen.X - 48. - YearCard->GetDesiredSize().X - 16.;
	CastChecked<UCanvasPanelSlot>(AxisPill->Slot)->SetPosition(End + FVector2D(End.X + 34. + Wide <= Free ? 34. : -34. - Wide, 20.));
}

void UEvoHUDWidget::HandleAxis(FVector2D ScreenPoint)
{
	const AEvoPlayerController* Controller = GetEvoController();
	const UEvoPowerDefinition* Tool = Controller ? Controller->GetSelectedPower() : nullptr;
	auto* Sky = Tool ? Tool->FindAction<UEvoAction_SetSky>() : nullptr;
	const FVector2D Arm = GetCachedGeometry().AbsoluteToLocal(ScreenPoint) - AxisMiddle;
	if (!Sky || Arm.IsNearlyZero()) { return; }
	const double Turn = FMath::RadiansToDegrees(FMath::Atan2(FVector2D::CrossProduct(AxisUp, Arm), AxisUp | Arm));
	Sky->ChangeSetting(GetPowers(), 0, FMath::Clamp(FMath::RoundToFloat(float(Turn)), 0.f, Sky->MaxTilt));
	GetPowers()->TouchSettings();
	Tray->RefreshNow();
	YearCard->RefreshNow();
}

void UEvoHUDWidget::UpdateAim(const FGeometry& Geometry, float InDeltaTime)
{
	const AEvoPlayerController* Controller = GetEvoController();
	const UEvoPowerSubsystem* Powers = GetPowers();
	const AEvoPlanet* Planet = Controller ? Controller->GetPlanet() : nullptr;
	const UEvoPowerDefinition* Tool = Controller && Powers && Planet && Planet->GetGrid() && !IsDialogOpen() && !Controller->IsPauseMenuOpen() ? Controller->GetSelectedPower() : nullptr;
	const bool bGlobal = Tool && Tool->IsGlobalTool(), bSky = Tool && Tool->FindAction<UEvoAction_SetSky>();
	const bool bPlaced = Tool && Controller->GetPlacedCell() != INDEX_NONE;
	const int32 Cell = Tool && !bGlobal && Controller->HasStakes() ? Controller->GetAimCell() : INDEX_NONE;
	const FEvoStakes* Stakes = Tool && Controller->HasStakes() ? &Controller->GetStakes() : nullptr;
	// The sea says what it does only once another level is chosen.
	const bool bTells = Stakes && !bPlaced && !bSky && (bGlobal ? !Stakes->Cells.IsEmpty() : Cell != INDEX_NONE);
	LabCard->Appear(bPlaced);
	YearCard->Appear(bSky);
	StakesCard->Appear(bTells);
	if (AEvoOrbitCameraPawn* Camera = Controller ? Controller->GetCameraPawn() : nullptr) { Camera->SetWholeView(bSky); }
	if (bTells && ToldStakes != Controller->GetStakesSerial())
	{
		ToldStakes = Controller->GetStakesSerial();
		StakesCard->Tell(*Stakes, Controller->IsAwaitingConfirmation() ? Controller->GetWarning() : FText::GetEmpty());
	}

	TArray<FEvoAimLine> Lines;
	RingsUsed = 0;
	if (bSky || Cell != INDEX_NONE)
	{
		const FEvoProjector View(*Controller, Geometry);
		const UEvoUIStyle& Style = UEvoUIStyle::Get();
		if (View.IsReady() && bSky) { DrawAxis(View, Lines); }
		else if (View.IsReady())
		{
			const FLinearColor Ink = Controller->IsAwaitingConfirmation() ? Style.Ember : Style.Ivory;
			const float Radius = FMath::Max(0.f, Tool->UsesSharedBrush() ? Powers->GetBrush(Tool).Radius : Tool->RadiusCells) + 0.5f;
			FBox2D Zone(ForceInit), Inside(ForceInit);
			DrawRing(View, Lines, Cell, Radius, Ink, bPlaced, Zone);
			if (Tool->HasBrushForce() && Radius >= 1.4f)
			{
				// Where the effect is whole, and where it is half gone.
				const float Core = Radius * (1.f - Powers->GetBrush(Tool).Softness);
				if (Core > 0.5f && Core < Radius - 0.3f) { DrawRing(View, Lines, Cell, Core, UEvoUIStyle::WithAlpha(Ink, 0.8f), true, Inside); }
				if (Core < Radius - 0.6f) { DrawRing(View, Lines, Cell, 0.5f * (Core + Radius), UEvoUIStyle::WithAlpha(Ink, 0.8f), true, Inside); }
			}
			if (Powers->FirstSite != INDEX_NONE) { DrawRing(View, Lines, Powers->FirstSite, 0.5f, Style.Glacier, false, Inside); }
			if (bPlaced) { PlaceBeside(LabCard, Zone, View.GetSize(), InDeltaTime, Lines); }
			else if (bTells) { PlaceBeside(StakesCard, Zone, View.GetSize(), InDeltaTime, Lines); }
		}
	}
	if (!bSky)
	{
		SetShown(AxisHandle, false);
		SetShown(AxisPill, false);
	}
	if (bGlobal && bTells)
	{
		// No zone to stand beside: always at the right, above the small planet.
		const FVector2D Screen = Geometry.GetLocalSize();
		CastChecked<UCanvasPanelSlot>(StakesCard->Slot)->SetPosition(FVector2D(Screen.X - 48. - StakesCard->GetDesiredSize().X, 190.));
	}
	Aim->SetLines(MoveTemp(Lines));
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
	if (Tool && LastTool != Controller->GetSelectedPowerIndex() && Tool->GetShelf() != Shelf)
	{
		Shelf = Tool->GetShelf();
		Chosen = INDEX_NONE;
		ApplyShelf();
	}
	LastTool = Controller->GetSelectedPowerIndex();
	Line->SetOpen(Shelf, Controller->GetHeatmap() != 0);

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
	// Read when the player looks for something, under a lens. With a tool in hand, the card of the stakes speaks.
	const AEvoPlayerController* Controller = GetEvoController();
	const bool bRead = !bObserving && !IsDialogOpen() && Shelf != EEvoShelf::Species && !EvoShelf::IsFamily(Shelf) && (Shelf == EEvoShelf::Lenses || Controller->GetHeatmap() != 0 || HeatmapPanel->HasPreview());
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
	const float Above = -140.f - (EvoShelf::IsFamily(Shelf) ? 114.f : 0.f);
	const float Width = GetCachedGeometry().GetLocalSize().X;
	// On a narrow screen the tray gives way to the small planet.
	auto* TrayFrame = CastChecked<UCanvasPanelSlot>(Tray->Slot);
	const float Spare = Width * 0.5f - TrayFrame->GetSize().X * 0.5f - (218.f + 29.f + 12.f);
	if (Width > 1.f) { TrayFrame->SetPosition(FVector2D(FMath::Min(0.f, Spare), TrayFrame->GetPosition().Y)); }
	for (UWidget* Words : { HintPill.Get(), StatusPill.Get() })
	{
		// On a narrow screen the card of the species reaches the middle: the words pass over it.
		const FVector2D Card = SpeciesCard->IsVisible() ? FVector2D(SpeciesCard->GetDesiredSize()) + FVector2D(CastChecked<UCanvasPanelSlot>(SpeciesCard->Slot)->GetPosition().X, 0.) : FVector2D::ZeroVector;
		Place(Words, (Width - Words->GetDesiredSize().X) * 0.5 < Card.X + 8. ? Above - float(Card.Y) - 16.f : Above);
		// The year ahead reaches low on the right: the words leave it its place.
		auto* Frame = CastChecked<UCanvasPanelSlot>(Words->Slot);
		const float Limit = YearCard->HasAppeared() ? Width - 48.f - YearCard->GetDesiredSize().X - 16.f : Width;
		Frame->SetPosition(FVector2D(FMath::Min(0.f, Limit - 0.5f * (Width + Words->GetDesiredSize().X)), Frame->GetPosition().Y));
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
