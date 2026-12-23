// Evolution — root of the interface in play.

#include "UI/EvoHUDWidget.h"
#include "UI/EvoAimWidget.h"
#include "UI/EvoAnimalCardWidget.h"
#include "UI/EvoAnimalPageWidget.h"
#include "UI/EvoSpeciesPageWidget.h"
#include "UI/EvoBannerWidget.h"
#include "UI/EvoNewsSubsystem.h"
#include "UI/EvoNewsThreadWidget.h"
#include "UI/EvoBottomLineWidget.h"
#include "UI/EvoCensusSubsystem.h"
#include "UI/EvoEdgeCardWidget.h"
#include "UI/EvoFindTrayWidget.h"
#include "UI/EvoHerdSubsystem.h"
#include "UI/EvoLabCardWidget.h"
#include "UI/EvoLensLegendWidget.h"
#include "UI/EvoLensTrayWidget.h"
#include "UI/EvoLineageWidget.h"
#include "UI/EvoMarksWidget.h"
#include "UI/EvoMiniPlanetWidget.h"
#include "UI/EvoNames.h"
#include "UI/EvoObjectivePanelWidget.h"
#include "UI/EvoPlaceCardWidget.h"
#include "UI/EvoProjector.h"
#include "UI/EvoSpeciesStripWidget.h"
#include "UI/EvoStakesCardWidget.h"
#include "UI/EvoTell.h"
#include "UI/EvoTimePanelWidget.h"
#include "UI/EvoTipWidget.h"
#include "UI/EvoToolTrayWidget.h"
#include "UI/EvoUIStyle.h"
#include "UI/EvoYearCardWidget.h"
#include "Core/EvoOrbitCameraPawn.h"
#include "Core/EvoPlayerController.h"
#include "Core/EvoSettings.h"
#include "Creatures/EvoCreatureRendererComponent.h"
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
#include "Camera/PlayerCameraManager.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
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
	EdgeCard->OnPressed.AddUniqueDynamic(this, &ThisClass::HandleEdge);
	News->OnPicked.AddUniqueDynamic(this, &ThisClass::HandleNews);
	Banner->OnGo.AddUniqueDynamic(this, &ThisClass::HandleNews);
	Banner->OnWhy.AddUniqueDynamic(this, &ThisClass::HandleWhy);
	Banner->OnClosed.AddUniqueDynamic(this, &ThisClass::HandleNewsClosed);
	for (UWidget* Piece : { static_cast<UWidget*>(AxisHandle.Get()), AxisPill.Get() }) { SetShown(Piece, false); }
	for (UEvoUserWidget* Read : TArray<UEvoUserWidget*>{ ObjectivePanel, Line, Line->GetSpecies() }) { Read->FollowParent(); }
	CloseComparison();
	SetShown(ObservePill, false);
	ApplyShelf();
	Super::NativeConstruct();
	Lineage->CloseGallery();
	for (UEvoPageWidget* Page : GetPages()) { Page->OnChanged.AddUniqueDynamic(this, &ThisClass::ApplyEdges); }
	if (UEvoSimulationSubsystem* Simulation = GetSimulation()) { Simulation->OnSimulationStarted.AddUniqueDynamic(this, &ThisClass::HandleNewWorld); }
	if (UEvoObjectiveSubsystem* Goals = GetObjectives()) { Goals->OnChallengeEnded.AddUniqueDynamic(this, &ThisClass::ShowReport); }
}

void UEvoHUDWidget::NativeDestruct()
{
	if (UEvoSimulationSubsystem* Simulation = GetSimulation()) { Simulation->OnSimulationStarted.RemoveDynamic(this, &ThisClass::HandleNewWorld); }
	if (UEvoObjectiveSubsystem* Goals = GetObjectives()) { Goals->OnChallengeEnded.RemoveDynamic(this, &ThisClass::ShowReport); }
	Super::NativeDestruct();
}

void UEvoHUDWidget::HandleNewWorld()
{
	// What was open spoke of another planet.
	CloseDialogs();
	CloseShelf();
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
	AEvoPlayerController* Controller = GetEvoController();
	if (SpeciesId == INDEX_NONE)
	{
		if (Shelf == EEvoShelf::Species) { CloseShelf(); }
	}
	else if (SpeciesId == Chosen && Shelf == EEvoShelf::Species) { FindTray->GoOn(); }
	else if (Controller)
	{
		// Another subject than the animal met.
		Controller->SelectCreature(INDEX_NONE);
		LightSpecies(SpeciesId);
	}
}

void UEvoHUDWidget::LightSpecies(int32 SpeciesId)
{
	if (AEvoPlayerController* Controller = GetEvoController()) { Controller->SetInspectedSpecies(SpeciesId); }
	Chosen = SpeciesId;
	if (Shelf == EEvoShelf::Species) { ApplyShelf(); }
	else { OpenShelf(EEvoShelf::Species); }
}

void UEvoHUDWidget::NextHerd()
{
	AEvoPlayerController* Controller = GetEvoController();
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	UEvoCensusSubsystem* Census = UEvoCensusSubsystem::Get(this);
	if (!Controller || !Simulation || !Census || IsDialogOpen()) { return; }
	if (Shelf != EEvoShelf::Species)
	{
		// Beside an animal: the herds of its species, from the one it lives in.
		const FEvoCreature* Animal = Simulation->FindCreature(Controller->GetSelectedCreature());
		if (!Animal && Census->GetLiving().IsEmpty()) { return; }
		const int32 Cell = Animal ? Animal->Cell : INDEX_NONE;
		ChooseSpecies(Animal ? Animal->SpeciesId : Census->GetLiving()[0].SpeciesId);
		if (Cell != INDEX_NONE) { FindTray->StandAt(Cell); }
	}
	FindTray->GoOn();
}

bool UEvoHUDWidget::PressMark()
{
	const TOptional<FVector2D> Mouse = GetMouse();
	if (!Mouse.IsSet() || BlocksPlanetAt(*Mouse)) { return false; }
	if (const int32 Herd = Marks->GetHerdAt(*Mouse); Herd != INDEX_NONE) { FindTray->GoTo(Herd); return true; }
	if (const int32 One = Signs->GetHerdAt(*Mouse); One != INDEX_NONE) { HandleNews(One); return true; }
	return false;
}

void UEvoHUDWidget::HandleEdge() { FindTray->GoTo(EdgeHerd); }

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
	// The portrait of the animal met is lit too.
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	const FEvoCreature* Animal = Simulation && Controller ? Simulation->FindCreature(Controller->GetSelectedCreature()) : nullptr;
	Line->GetSpecies()->SetChosen(Chosen != INDEX_NONE ? Chosen : Animal ? Animal->SpeciesId : INDEX_NONE);
	FindTray->Show(Shelf == EEvoShelf::Species ? Chosen : INDEX_NONE);
	MiniPlanet->SetChosen(Chosen);
	Tray->ShowFamily(Shelf);
	LensTray->Show(Shelf == EEvoShelf::Lenses);
	RefreshLegends();
	if (UEvoUserWidget* Species = Line->GetSpecies()) { Species->RefreshNow(); }
	Arrange();
}

// ------------------------------------------------------------------------------------------------ Dialogs

bool UEvoHUDWidget::IsDialogOpen() const { return Lineage->IsVisible() || ComparisonPanel->IsVisible() || Book->IsOpen() || IsPageOpen(); }

TArray<UEvoPageWidget*> UEvoHUDWidget::GetPages() const { return { AnimalPage, SpeciesPage }; }

bool UEvoHUDWidget::IsPageOpen() const { return GetPages().ContainsByPredicate([](const UEvoPageWidget* Page) { return Page->IsOpen(); }); }

void UEvoHUDWidget::MakeRoom()
{
	if (bObserving) { ToggleObservation(); }
	CloseShelf();
	if (AEvoPlayerController* Controller = GetEvoController()) { Controller->ClearPower(); }
}

void UEvoHUDWidget::ApplyEdges()
{
	const bool bPage = IsPageOpen();
	for (UWidget* Piece : TArray<UWidget*>{ ObjectivePanel, TopRight, Line, MiniPlanet }) { SetShown(Piece, !bObserving && !bPage); }
	SetShown(TimePanel, !bPage);
	SetShown(ObservePill, bObserving, ESlateVisibility::HitTestInvisible);
	Refresh();
}

void UEvoHUDWidget::ShowAnimal(int32 CreatureId)
{
	if (CreatureId != INDEX_NONE) { OpenPage(*AnimalPage, CreatureId); }
}

void UEvoHUDWidget::ShowSpecies(int32 SpeciesId)
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	if (Simulation && Simulation->FindSpecies(SpeciesId)) { OpenPage(*SpeciesPage, SpeciesId); }
}

void UEvoHUDWidget::OpenPage(UEvoPageWidget& Page, int32 Subject)
{
	UEvoPageWidget* const* Behind = nullptr;
	const TArray<UEvoPageWidget*> Pages = GetPages();
	Behind = Pages.FindByPredicate([](const UEvoPageWidget* One) { return One->IsOpen(); });
	MakeRoom();
	CloseComparison();
	Book->Close();
	Lineage->CloseGallery();
	if (!Behind) { Trail.Reset(); }
	else if (*Behind != &Page)
	{
		// A page already on the way back: the way made since then is forgotten, never a loop.
		const int32 Known = Trail.IndexOfByPredicate([&Page](const FPageStep& Step) { return Step.Page == &Page; });
		if (Known != INDEX_NONE) { Trail.SetNum(Known); }
		else { Trail.Add({ *Behind, (*Behind)->GetSubject() }); }
		(*Behind)->Close();
	}
	Page.ShowSubject(Subject);
}

FText UEvoHUDWidget::GetBackName() const { return Trail.IsEmpty() || !Trail.Last().Page.IsValid() ? LOCTEXT("BackPlanet", "The planet") : Trail.Last().Page->GetPageName(); }

void UEvoHUDWidget::ClosePages()
{
	Trail.Reset();
	for (UEvoPageWidget* Page : GetPages()) { Page->Close(); }
}

void UEvoHUDWidget::CloseDialogs()
{
	ClosePages();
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
	MakeRoom();
	CloseComparison();
	Lineage->CloseGallery();
	ClosePages();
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
	for (UEvoPageWidget* Page : GetPages())
	{
		if (!Page->IsOpen()) { continue; }
		if (Page->GoBack()) { return true; }
		// One step back: the page that led here, or the world.
		const FPageStep Step = Trail.IsEmpty() ? FPageStep() : Trail.Pop();
		Page->Close();
		if (Step.Page.IsValid()) { Step.Page->ShowSubject(Step.Subject); }
		return true;
	}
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

// ------------------------------------------------------------------------------------------------ News

void UEvoHUDWidget::HandleNews(int32 NewsId)
{
	UEvoNewsSubsystem* All = UEvoNewsSubsystem::Get(this);
	AEvoPlayerController* Controller = GetEvoController();
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	if (!All || !Controller || !Simulation) { return; }
	if (NewsId == UEvoNewsThreadWidget::Births) { ShowBook(EEvoBookPage::Game); return; }
	if (NewsId == UEvoNewsThreadWidget::Folded) { ShowBook(EEvoBookPage::Chronicle); return; }
	const FEvoNews* Found = All->Find(NewsId);
	if (!Found) { return; }
	const FEvoNews Told = *Found;
	if (All->GetLarge() == Found) { All->DismissLarge(); }
	const FEvoSpecies* Species = Simulation->FindSpecies(Told.SpeciesId);
	if (Told.bResearch) { ShowBook(EEvoBookPage::Research); }
	else if (const FEvoCreature* One = Simulation->FindCreature(Told.CreatureId); One && One->bAlive)
	{
		// The very animal it speaks of.
		CloseDialogs();
		Controller->VisitCreature(One->Id);
	}
	else if (Told.Cell != INDEX_NONE)
	{
		CloseDialogs();
		Controller->FocusCell(Told.Cell);
	}
	else if (Species && !Species->bExtinct) { ChooseSpecies(Told.SpeciesId); }
	else if (Told.EventId != INDEX_NONE) { ShowBook(EEvoBookPage::Chronicle, Told.EventId); }
}

void UEvoHUDWidget::HandleWhy(int32 NewsId)
{
	UEvoNewsSubsystem* All = UEvoNewsSubsystem::Get(this);
	const FEvoNews* Found = All ? All->Find(NewsId) : nullptr;
	if (!Found) { return; }
	const int32 EventId = Found->EventId;
	if (All->GetLarge() == Found) { All->DismissLarge(); }
	ShowBook(EEvoBookPage::Chronicle, EventId);
}

void UEvoHUDWidget::HandleNewsClosed(int32 NewsId)
{
	if (UEvoNewsSubsystem* All = UEvoNewsSubsystem::Get(this)) { All->DismissLarge(); }
}

void UEvoHUDWidget::UpdateNews()
{
	UEvoNewsSubsystem* All = UEvoNewsSubsystem::Get(this);
	const AEvoPlayerController* Controller = GetEvoController();
	if (!All || !Controller) { return; }
	const double Now = FPlatformTime::Seconds();
	const float Seconds = NewsClock > 0. ? FMath::Min(float(Now - NewsClock), 1.f) : 0.f;
	NewsClock = Now;
	// Behind the pause menu nothing moves, announcements included.
	if (GetWorld()->IsPaused()) { return; }
	const bool bDialog = IsDialogOpen();
	const UEvoPowerDefinition* Tool = Controller->GetSelectedPower();
	// A tool that holds the whole planet speaks at the same place: the cards wait, and come back as they were.
	const bool bThread = !bDialog && !bObserving && !(Tool && Tool->IsGlobalTool());
	const TOptional<FVector2D> Mouse = GetMouse();
	const bool bHeld = Mouse.IsSet() && ((News->HasAppeared() && News->CoversPoint(*Mouse)) || (Banner->HasAppeared() && Banner->CoversPoint(*Mouse)));
	All->Advance(Seconds, bHeld, bThread);
	Banner->Tell(All->GetLarge(), IsBusy());
	// The card of a tool or of an animal needs the place more than what happens elsewhere.
	// On a narrow screen, so does the reading of a place under a map.
	const bool bFolded = Tool || Controller->GetSelectedCreature() != INDEX_NONE || (ReadsGround() && GetCachedGeometry().GetLocalSize().X < 1760.);
	News->Show(bThread, bFolded, GetNewsFloor() - NewsTop);
}

float UEvoHUDWidget::GetNewsFloor() const
{
	return GetCachedGeometry().GetLocalSize().Y - (LensKey->HasAppeared() ? 272.f + float(LensKey->GetDesiredSize().Y) : 27.f + 218.f) - 12.f;
}

bool UEvoHUDWidget::IsBusy() const
{
	const AEvoPlayerController* Controller = GetEvoController();
	return bObserving || IsDialogOpen() || (Controller && (Controller->GetSelectedPower() || Controller->GetSelectedCreature() != INDEX_NONE || Controller->GetHeatmap() != 0));
}

TArray<FBox2D> UEvoHUDWidget::GetEdges() const
{
	TArray<FBox2D> Out;
	for (const UWidget* Piece : TArray<const UWidget*>{ ObjectivePanel, TimePanel, TopRight, PausedPill, MiniPlanet, Banner, News, Legend, LensKey }) { if (const FBox2D Rect = RectOf(Piece); Rect.bIsValid && Rect.GetSize().Y > 1.) { Out.Add(Rect); } }
	return Out;
}

bool UEvoHUDWidget::LocateGround(const FEvoProjector& View, const FVector3f& Direction, int32 Cell, TConstArrayView<FBox2D> Edges, FVector2D& Out) const
{
	const AEvoPlanet* Planet = GetEvoController()->GetPlanet();
	const FVector World = Planet->GetActorTransform().TransformPosition(FVector(Direction) * Planet->GetGroundOrWaterRadius(FVector(Direction), GetSimulation()->GetGrid().FindNearestCell(Direction, Cell)));
	// On the very rim of the planet a place is seen from its side: it counts as hidden.
	const FBox2D Room(FVector2D(12., 96.), FVector2D(View.GetSize().X - 12., View.GetSize().Y - 124. - 114. - 8.));
	if (((World - Planet->GetPlanetCenter()).GetSafeNormal() | (View.GetCamera() - World).GetSafeNormal()) <= 0.08 || !View.Project(World, Out) || !Room.IsInside(Out)) { return false; }
	const FBox2D Whole(Out - FVector2D(44., 108.), Out + FVector2D(44., 4.));
	return !Edges.ContainsByPredicate([&Whole](const FBox2D& Edge) { return Edge.Intersect(Whole); });
}

void UEvoHUDWidget::UpdateSigns(const FEvoProjector& View, TArray<FEvoAimLine>& Lines)
{
	const UEvoNewsSubsystem* All = UEvoNewsSubsystem::Get(this);
	const AEvoPlayerController* Controller = GetEvoController();
	const AEvoPlanet* Planet = Controller->GetPlanet();
	const FEvoHexGrid& Grid = GetSimulation()->GetGrid();
	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	TArray<FEvoHerdMark> List;
	TArray<FBox2D> Kept;
	// Beside an animal or with a tool in hand, the subject is there.
	if (All && View.IsReady() && News->HasAppeared() && !Controller->GetSelectedPower() && Controller->GetSelectedCreature() == INDEX_NONE)
	{
		const TArray<FBox2D> Edges = GetEdges();
		auto Plant = [&](const FEvoNews& One)
		{
			FVector2D On;
			if (!Grid.IsValidCell(One.Cell)) { return; }
			const FVector3f End = Grid.GetCellCenter(One.Cell);
			if (Grid.IsValidCell(One.From) && One.From != One.Cell)
			{
				// The way they went: a dotted arc a little above the ground, an arrow before its end.
				constexpr int32 Steps = 28;
				const FVector3f Start = Grid.GetCellCenter(One.From);
				const float Angle = FMath::Acos(FMath::Clamp(Start | End, -1.f, 1.f)), Sine = FMath::Max(FMath::Sin(Angle), 1.e-3f);
				FEvoAimLine Part;
				Part.Colour = Style.Ivory;
				Part.Thickness = 3.f;
				Part.Dash = 4.f;
				Part.Gap = 10.f;
				FVector2D Foot;
				const bool bFoot = LocateGround(View, End, One.Cell, {}, Foot);
				bool bWhole = false;
				for (int32 I = 0; I <= Steps; ++I)
				{
					const float T = float(I) / Steps;
					const FVector3f Way = (Start * FMath::Sin((1.f - T) * Angle) + End * FMath::Sin(T * Angle)) / Sine;
					const FVector World = Planet->GetActorTransform().TransformPosition(FVector(Way) * Planet->GetGroundOrWaterRadius(FVector(Way), Grid.FindNearestCell(Way, One.Cell)) * (1. + 0.12 * Angle * FMath::Sin(T * UE_PI)));
					FVector2D Point;
					bWhole = ((World - Planet->GetPlanetCenter()).GetSafeNormal() | (View.GetCamera() - World).GetSafeNormal()) > 0. && View.Project(World, Point);
					// The point of the arrow touches the foot of the mark without covering it.
					if (bWhole && bFoot && FVector2D::Distance(Point, Foot) < 14.) { break; }
					if (bWhole) { Part.Points.Add(FVector2f(Point)); }
					else if (Part.Points.Num() > 1) { Lines.Add(Part); Part.Points.Reset(); }
					else { Part.Points.Reset(); }
				}
				if (bWhole && Part.Points.Num() > 2)
				{
					const FVector2f Tip = Part.Points.Last(), Ahead = (Tip - Part.Points.Last(2)).GetSafeNormal(), Aside(-Ahead.Y, Ahead.X);
					FEvoAimLine Head;
					Head.Colour = Style.Ivory;
					Head.Thickness = 3.f;
					Head.Points = { Tip - Ahead * 15.f + Aside * 10.f, Tip, Tip - Ahead * 15.f - Aside * 10.f };
					Lines.Add(MoveTemp(Head));
				}
				if (Part.Points.Num() > 1) { Lines.Add(MoveTemp(Part)); }
			}
			if (!LocateGround(View, End, One.Cell, Edges, On)) { return; }
			FEvoHerdMark& Mark = List.AddDefaulted_GetRef();
			Mark.Foot = On;
			Mark.Herd = One.Id;
			Mark.bDanger = One.bDanger;
			Mark.SpeciesId = One.SpeciesId;
			if (One.SpeciesId == INDEX_NONE) { Mark.Sign = Style.FindSign(One.Sign); }
			else if (One.Count > 0) { Mark.Number = FText::AsNumber(One.Count); }
		};
		if (const FEvoNews* Large = All->GetLarge()) { Plant(*Large); }
		for (const UEvoNewsCardWidget* Card : News->GetCards()) { if (const FEvoNews* One = All->Find(Card->GetNews())) { Plant(*One); } }
		for (const FEvoHerdMark& Herd : Marks->GetMarks()) { Kept.Add(Herd.Pill); }
		if (EdgeCard->HasAppeared()) { Kept.Add(RectOf(EdgeCard)); }
	}
	Signs->SetMarks(INDEX_NONE, MoveTemp(List), {}, MoveTemp(Kept));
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
	ApplyEdges();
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

bool UEvoHUDWidget::GetTestPixel(FVector2D& Out) const
{
	const UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr;
	const FVector2D Size = GetCachedGeometry().GetLocalSize();
	if (!TestMouse.IsSet() || !Viewport || Size.X < 1.) { return false; }
	FVector2D Pixels;
	Viewport->GetViewportSize(Pixels);
	Out = GetCachedGeometry().AbsoluteToLocal(*TestMouse) / Size * Pixels;
	return true;
}

bool UEvoHUDWidget::LocateAnimal(const FEvoProjector& View, int32 CreatureId, FVector2D& OutBody, float& OutReach) const
{
	const AEvoPlayerController* Controller = GetEvoController();
	const AEvoPlanet* Planet = Controller ? Controller->GetPlanet() : nullptr;
	FVector Feet;
	float Half = 1.f, Middle = 1.f;
	if (!Planet || !View.IsReady() || !Planet->GetCreatureLocation(CreatureId, Feet) || !Planet->GetCreatureRenderer()->GetCreatureSize(CreatureId, Half, Middle)) { return false; }
	const FVector Up = (Feet - Planet->GetPlanetCenter()).GetSafeNormal(), Body = Feet + Up * Middle;
	const FVector Side = FRotationMatrix(Controller->PlayerCameraManager->GetCameraRotation()).GetUnitAxis(EAxis::Y);
	FVector2D End;
	if ((Up | (View.GetCamera() - Feet)) <= 0. || !View.Project(Body, OutBody) || !View.Project(Body + Side * Half, End)) { return false; }
	OutReach = float(FVector2D::Distance(OutBody, End));
	return true;
}

int32 UEvoHUDWidget::FindAnimal(int32 Cell) const
{
	const TOptional<FVector2D> Mouse = GetMouse();
	const AEvoPlayerController* Controller = GetEvoController();
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	if (!Mouse.IsSet() || !Controller || !Simulation || !Simulation->HasWorld() || !Simulation->GetGrid().IsValidCell(Cell)) { return INDEX_NONE; }
	const FEvoProjector View(*Controller, GetCachedGeometry());
	const FVector2D Point = GetCachedGeometry().AbsoluteToLocal(*Mouse);
	const FEvoHexGrid& Grid = Simulation->GetGrid();
	// Seen at an angle, the ground under the mouse lies behind the animal.
	const FVector3f Under = Grid.GetCellCenter(Cell);
	const float Close = FMath::Cos(4.f * Grid.GetMeanCellAngle());
	int32 Best = INDEX_NONE;
	double Nearest = 1.;
	for (const FEvoCreature& C : Simulation->GetCreatures())
	{
		FVector2D Body;
		float Reach = 0.f;
		if (!C.bAlive || (Grid.GetCellCenter(C.Cell) | Under) < Close || !LocateAnimal(View, C.Id, Body, Reach)) { continue; }
		// In lengths of its own body; a small one still answers a little around it.
		const double Away = FVector2D::Distance(Body, Point) / FMath::Max(Reach * 1.1f, 18.f);
		if (Away < Nearest) { Nearest = Away; Best = C.Id; }
	}
	return Best;
}

FString UEvoHUDWidget::DescribeHover() const
{
	const TOptional<FVector2D> Mouse = GetMouse();
	const FVector2D Point = Mouse.IsSet() ? GetCachedGeometry().AbsoluteToLocal(*Mouse) : FVector2D(-1.);
	return FString::Printf(TEXT("mouse %.0f %.0f (%s), cell %d, animal %d, herd %d, rests for %.2f s"), Point.X, Point.Y, !Mouse.IsSet() ? TEXT("none") : BlocksPlanetAt(*Mouse) ? TEXT("on the interface") : TEXT("on the world"),
		GetEvoController()->GetHoveredCell(), HotAnimal, HotHerd, TipSince > 0. ? FPlatformTime::Seconds() - TipSince : 0.);
}

bool UEvoHUDWidget::ReadWorld(const FGeometry& Geometry, const FVector2D& Mouse, FEvoTip& OutTip, FGeometry& OutAnchor)
{
	AEvoPlayerController* Controller = GetEvoController();
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	const bool bFree = Simulation && !Controller->GetSelectedPower() && !IsDialogOpen() && !BlocksPlanetAt(Mouse);
	HotHerd = bFree ? Marks->GetHerdAt(Mouse) : INDEX_NONE;
	HotNews = bFree && HotHerd == INDEX_NONE ? Signs->GetHerdAt(Mouse) : INDEX_NONE;
	if (!bFree || HotHerd != INDEX_NONE || HotNews != INDEX_NONE) { HotAnimal = INDEX_NONE; }
	else if (const double Now = FPlatformTime::Seconds(); Now >= NextLook)
	{
		NextLook = Now + 0.12;
		HotAnimal = FindAnimal(Controller->GetHoveredCell());
	}
	Controller->CurrentMouseCursor = HotHerd != INDEX_NONE || HotNews != INDEX_NONE || HotAnimal != INDEX_NONE ? EMouseCursor::Hand : Controller->DefaultMouseCursor.GetValue();
	auto Anchor = [&](const FBox2D& Zone) { OutAnchor = Geometry.MakeChild(FVector2f(Zone.GetSize()), FSlateLayoutTransform(FVector2f(Zone.Min))); };
	if (HotHerd != INDEX_NONE)
	{
		const FEvoHerdMark* Mark = Marks->GetMarks().FindByPredicate([this](const FEvoHerdMark& M) { return M.Herd == HotHerd; });
		const TConstArrayView<FEvoHerd> Herds = UEvoHerdSubsystem::Get(this)->GetHerds(Chosen);
		if (!Mark || !Herds.IsValidIndex(HotHerd)) { return false; }
		OutTip.Title = EvoTell::Place(*Simulation, Herds[HotHerd].Cell);
		Anchor(Mark->Pill);
		return true;
	}
	if (HotNews != INDEX_NONE)
	{
		const FEvoHerdMark* Mark = Signs->GetMarks().FindByPredicate([this](const FEvoHerdMark& M) { return M.Herd == HotNews; });
		const FEvoNews* One = UEvoNewsSubsystem::Get(this)->Find(HotNews);
		if (!Mark || !One) { return false; }
		OutTip.Title = One->Title;
		OutTip.Body = One->Line;
		Anchor(Mark->Pill);
		return true;
	}
	const FEvoCreature* C = Simulation ? Simulation->FindCreature(HotAnimal) : nullptr;
	FVector2D Body;
	float Reach = 0.f;
	if (!C || HotAnimal == Controller->GetSelectedCreature() || !LocateAnimal(FEvoProjector(*Controller, Geometry), HotAnimal, Body, Reach)) { return false; }
	OutTip.Title = FText::Format(LOCTEXT("AnimalTip", "{0} · {1}"), EvoNames::Of(HotAnimal), EvoTell::Who(*Simulation, *C));
	const FVector2D Around(FMath::Max(Reach, 14.f), FMath::Max(Reach * 0.9f, 14.f));
	Anchor(FBox2D(Body - Around, Body + Around));
	return true;
}

void UEvoHUDWidget::UpdateTip(const FGeometry& Geometry)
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
	// Then the world: an animal walks, it stays the same thing under the mouse.
	const bool bPiece = bFound;
	if (Mouse.IsSet() && Controller && !Controller->IsPauseMenuOpen())
	{
		FEvoTip Alive;
		FGeometry Around;
		if (ReadWorld(Geometry, *Mouse, Alive, Around) && !bFound) { bFound = true; Found = Alive; Anchor = Around; }
	}
	const FVector2D Place = Anchor.GetAbsolutePosition(), Thing = bPiece ? Place : FVector2D(-1.e6 - HotAnimal, -1.e6 - HotHerd - 1000. * HotNews);
	if (!bFound) { TipSince = 0.; Tip->Appear(false); return; }
	const double Now = FPlatformTime::Seconds();
	if (TipSince == 0. || (Thing != TipPlace && !Tip->HasAppeared())) { TipSince = Now; }
	TipPlace = Thing;
	if (Now - TipSince < TipDelay) { return; }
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
	UpdateNews();
	UpdateWorld(Geometry, InDeltaTime);
	UpdateTip(Geometry);
}

void UEvoHUDWidget::UpdateWorld(const FGeometry& Geometry, float InDeltaTime)
{
	const AEvoPlayerController* Controller = GetEvoController();
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	TArray<FEvoAimLine> Lines;
	if (Controller && Controller->GetPlanet() && Controller->GetPlanet()->GetGrid() && Simulation && Simulation->HasWorld())
	{
		const FEvoProjector View(*Controller, Geometry);
		UpdateAim(View, InDeltaTime, Lines);
		UpdateAnimal(View, InDeltaTime, Lines);
		UpdatePlace(View, InDeltaTime, Lines);
		UpdateMarks(View, InDeltaTime);
		UpdateSigns(View, Lines);
	}
	Aim->SetLines(MoveTemp(Lines));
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

void UEvoHUDWidget::PlaceBeside(UEvoUserWidget* Card, const FBox2D& Zone, const FVector2D& Screen, float InDeltaTime, TArray<FEvoAimLine>& Lines, const FVector2D* Body)
{
	const FVector2D Size = Card->GetDesiredSize();
	if (Size.X < 1. || !Zone.bIsValid) { return; }
	constexpr double Away = 100., Edge = 24.;
	constexpr double Top = 104.;
	const double Centre = Zone.GetCenter().Y;
	// Above the tray, and above the advice or the answer it would cover.
	const FBox2D Said = RectOf(StatusPill->IsVisible() ? StatusPill : HintPill);
	auto Lowest = [&](double X)
	{
		const bool bOverWords = Said.bIsValid && X < Said.Max.X + 12. && X + Size.X > Said.Min.X - 12.;
		return FMath::Max(Top, FMath::Min(Screen.Y - 124. - 114. - 16., bOverWords ? Said.Min.Y - 12. : Screen.Y) - Size.Y);
	};
	// What is already there keeps its place: this card goes above or under it, or to the other side.
	TArray<FBox2D> Kept;
	if (const FBox2D Goal = RectOf(ObjectivePanel); Goal.bIsValid) { Kept.Add(Goal.ExpandBy(12.)); }
	for (const UEvoUserWidget* Other : TArray<const UEvoUserWidget*>{ Legend, LensKey, EdgeCard }) { if (Other->HasAppeared()) { Kept.Add(RectOf(Other).ExpandBy(12.)); } }
	for (const UWidget* Told : TArray<const UWidget*>{ Banner, News, PausedPill }) { if (const FBox2D Rect = RectOf(Told); Rect.bIsValid && Rect.GetSize().Y > 1.) { Kept.Add(Rect.ExpandBy(12.)); } }
	auto Hits = [&](const FVector2D& At) { return Kept.ContainsByPredicate([&](const FBox2D& Other) { return Other.Intersect(FBox2D(At, At + Size)); }); };
	auto Spot = [&](bool bLeftSide)
	{
		FVector2D At(bLeftSide ? Zone.Min.X - Away - Size.X : Zone.Max.X + Away, 0.);
		At.X = FMath::Clamp(At.X, Edge, FMath::Max(Edge, Screen.X - Edge - Size.X));
		const double Bottom = Lowest(At.X);
		const double Wish = FMath::Clamp(Centre - FMath::Min(136., Size.Y * 0.5), Top, Bottom);
		At.Y = Wish;
		if (!Hits(At)) { return At; }
		// The free height closest to the wish.
		double Best = TNumericLimits<double>::Max();
		for (const FBox2D& Other : Kept)
		{
			for (const double Y : { Other.Min.Y - Size.Y - 1., Other.Max.Y + 1. })
			{
				if (Y >= Top && Y <= Bottom && FMath::Abs(Y - Wish) < FMath::Abs(Best - Wish) && !Hits(FVector2D(At.X, Y))) { Best = Y; }
			}
		}
		if (Best <= Bottom) { At.Y = Best; }
		return At;
	};
	auto Fits = [&](bool bLeftSide, const FVector2D& At) { return (bLeftSide ? Zone.Min.X - Away - Size.X >= Edge : Zone.Max.X + Away + Size.X <= Screen.X - Edge) && !Hits(At); };
	const FVector2D Right = Spot(false), Left = Spot(true);
	// On the right at first; the side changes only when there is no room left on it.
	const bool bNew = Card->GetRenderOpacity() <= 0.05f;
	if (bNew) { bCardOnLeft = false; }
	if (!Fits(bCardOnLeft, bCardOnLeft ? Left : Right) && Fits(!bCardOnLeft, bCardOnLeft ? Right : Left)) { bCardOnLeft = !bCardOnLeft; }
	const FVector2D Wanted = bCardOnLeft ? Left : Right;
	auto* Frame = CastChecked<UCanvasPanelSlot>(Card->Slot);
	// It follows the zone without jumping from cell to cell; it appears where it must be.
	const FVector2D Place = bNew ? Wanted : FMath::Vector2DInterpTo(Frame->GetPosition(), Wanted, InDeltaTime, 14.f);
	Frame->SetPosition(Place);
	const FLinearColor Ink = UEvoUIStyle::WithAlpha(UEvoUIStyle::Get().Ivory, Card->GetRenderOpacity());
	if (Body)
	{
		// From the animal at an angle, then straight to the card at the height of its title.
		const double Way = bCardOnLeft ? -1. : 1., End = bCardOnLeft ? Place.X + Size.X : Place.X, Level = Place.Y + FMath::Min(94., Size.Y * 0.5);
		const double Turn = Body->X + Way * FMath::Clamp(FMath::Abs(Level - Body->Y) * 1.1, 18., FMath::Max(18., Way * (End - Body->X) - 24.));
		const FVector2D Elbow(Turn, Level), Leave = *Body + (Elbow - *Body).GetSafeNormal() * 13.;
		if (Way * (End - Body->X) < 30.) { return; }
		FEvoAimLine& Thread = Lines.AddDefaulted_GetRef();
		Thread.Points = { FVector2f(Leave), FVector2f(Elbow), FVector2f(End, Level) };
		Thread.Colour = Ink;
		return;
	}
	// A thread from the edge of the zone to the card, when they stand apart.
	const double Y = FMath::Clamp(Centre, Place.Y + 24., Place.Y + Size.Y - 24.);
	const FVector2D From(bCardOnLeft ? Zone.Min.X : Zone.Max.X, Centre), To(bCardOnLeft ? Place.X + Size.X : Place.X, Y);
	if (bCardOnLeft ? To.X < From.X - 8. : To.X > From.X + 8.)
	{
		FEvoAimLine& Thread = Lines.AddDefaulted_GetRef();
		Thread.Points = { FVector2f(From), FVector2f(To) };
		Thread.Colour = Ink;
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

void UEvoHUDWidget::UpdateAim(const FEvoProjector& View, float InDeltaTime, TArray<FEvoAimLine>& Lines)
{
	const AEvoPlayerController* Controller = GetEvoController();
	const UEvoPowerSubsystem* Powers = GetPowers();
	const UEvoPowerDefinition* Tool = Powers && !IsDialogOpen() && !Controller->IsPauseMenuOpen() ? Controller->GetSelectedPower() : nullptr;
	const bool bGlobal = Tool && Tool->IsGlobalTool(), bSky = Tool && Tool->FindAction<UEvoAction_SetSky>();
	const bool bPlaced = Tool && Controller->GetPlacedCell() != INDEX_NONE;
	const int32 Cell = Tool && !bGlobal && Controller->HasStakes() ? Controller->GetAimCell() : INDEX_NONE;
	const FEvoStakes* Stakes = Tool && Controller->HasStakes() ? &Controller->GetStakes() : nullptr;
	// The sea says what it does only once another level is chosen.
	const bool bTells = Stakes && !bPlaced && !bSky && (bGlobal ? !Stakes->Cells.IsEmpty() : Cell != INDEX_NONE);
	LabCard->Appear(bPlaced);
	YearCard->Appear(bSky);
	bool bInView = true;
	if (AEvoOrbitCameraPawn* Camera = Controller->GetCameraPawn()) { Camera->SetWholeView(bSky); }
	if (bTells && ToldStakes != Controller->GetStakesSerial())
	{
		ToldStakes = Controller->GetStakesSerial();
		StakesCard->Tell(*Stakes, Controller->IsAwaitingConfirmation() ? Controller->GetWarning() : FText::GetEmpty());
	}

	RingsUsed = 0;
	if (View.IsReady() && (bSky || Cell != INDEX_NONE))
	{
		const UEvoUIStyle& Style = UEvoUIStyle::Get();
		if (bSky) { DrawAxis(View, Lines); }
		else
		{
			const FLinearColor Ink = Controller->IsAwaitingConfirmation() ? Style.Ember : Style.Ivory;
			const float Radius = FMath::Max(0.f, Tool->UsesSharedBrush() ? Powers->GetBrush(Tool).Radius : Tool->RadiusCells) + 0.5f;
			FBox2D Zone(ForceInit), Inside(ForceInit);
			DrawRing(View, Lines, Cell, Radius, Ink, bPlaced, Zone);
			// Turned to the other side of the planet: nothing to stand beside.
			bInView = Zone.bIsValid;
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
	StakesCard->Appear(bTells && bInView);
	if (!bSky)
	{
		SetShown(AxisHandle, false);
		SetShown(AxisPill, false);
	}
	if (bGlobal && bTells)
	{
		// No zone to stand beside: always at the right, above the small planet.
		CastChecked<UCanvasPanelSlot>(StakesCard->Slot)->SetPosition(FVector2D(View.GetSize().X - 48. - StakesCard->GetDesiredSize().X, 190.));
	}
}

// ------------------------------------------------------------------------------------------------ Animals

void UEvoHUDWidget::UpdateAnimal(const FEvoProjector& View, float InDeltaTime, TArray<FEvoAimLine>& Lines)
{
	AEvoPlayerController* Controller = GetEvoController();
	const AEvoPlanet* Planet = Controller->GetPlanet();
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	const int32 Selected = Controller->GetSelectedCreature();
	const FEvoCreature* Animal = Simulation->FindCreature(Selected);
	if (Selected != INDEX_NONE && !Animal)
	{
		// It has just died: its card closes, and the game says why.
		const FEvoLifeRegistry& Life = Simulation->GetLifeRegistry();
		const int32 Entry = Life.Find(Selected);
		const FText Cause = Entry != INDEX_NONE ? Simulation->GetDeathCauseName(Life.Causes[Entry]) : FText::GetEmpty();
		const FText Who = AnimalCard->GetCreature() == Selected ? AnimalCard->GetWho() : FText::GetEmpty();
		if (!Who.IsEmpty()) { Controller->ShowStatus(Cause.IsEmpty() ? FText::Format(LOCTEXT("AnimalDied", "{0} has just died."), Who) : FText::Format(LOCTEXT("AnimalDiedOf", "{0} has just died. Cause: {1}."), Who, Cause), 6.f); }
		Controller->SelectCreature(INDEX_NONE);
	}
	if (const int32 Id = Animal ? Selected : INDEX_NONE; Id != INDEX_NONE && Id != Met.Id)
	{
		Met = FMet();
		Met.Id = Id;
		// The tray speaks of the same animals as the card.
		if (Shelf == EEvoShelf::Species) { LightSpecies(Animal->SpeciesId); FindTray->StandAt(Animal->Cell); }
		else { ApplyShelf(); }
	}
	else if (!Animal && Met.Id != INDEX_NONE && !AnimalCard->IsVisible())
	{
		Met = FMet();
		ApplyShelf();
	}
	if (Met.Id == INDEX_NONE) { AnimalCard->Appear(false); return; }

	// ---- Where it stands; for one that has just died, where it stood
	FVector Feet;
	if (Planet->GetCreatureLocation(Met.Id, Feet))
	{
		Met.Feet = Feet;
		Planet->GetCreatureRenderer()->GetCreatureSize(Met.Id, Met.HalfLength, Met.Middle);
	}
	const FVector Up = (Met.Feet - Planet->GetPlanetCenter()).GetSafeNormal();
	const FVector2D Screen = View.GetSize();
	FVector2D Body = FVector2D::ZeroVector, Top;
	const bool bFront = View.IsReady() && (Up | (View.GetCamera() - Met.Feet)) > 0. && View.Project(Met.Feet + Up * Met.Middle, Body) && View.Project(Met.Feet + Up * (2. * Met.Middle), Top);
	const bool bInside = bFront && Body.X > 0. && Body.X < Screen.X && Body.Y > 0. && Body.Y < Screen.Y - 124.;
	// On the way to it, the card waits for the camera to arrive.
	const AEvoOrbitCameraPawn* Camera = Controller->GetCameraPawn();
	Met.bSeen |= bInside && !(Camera && Camera->IsFlying());
	Met.Unseen = bInside ? 0.f : Met.Unseen + (Controller->IsPauseMenuOpen() ? 0.f : InDeltaTime);
	// It has walked out of the frame: the card stays a moment at the edge, on its side. Behind the planet, it closes.
	const float Patience = !Met.bSeen ? 8.f : bFront ? 5.f : 1.2f;
	if (Animal && Met.Unseen > Patience && Controller->GetFollowedCreature() != Met.Id) { Controller->SelectCreature(INDEX_NONE); }
	AnimalCard->Show(Animal && bFront && Met.bSeen && !IsDialogOpen() && !Controller->GetSelectedPower() ? Met.Id : INDEX_NONE);
	if (!bFront) { return; }

	// ---- A ring at its feet, a dot on its body, a thread to its card
	const float Fade = AnimalCard->IsVisible() ? AnimalCard->GetRenderOpacity() : 0.f;
	const FLinearColor Ink = UEvoUIStyle::WithAlpha(UEvoUIStyle::Get().Ivory, Animal && !IsDialogOpen() ? 1.f : Fade), Thin = UEvoUIStyle::WithAlpha(Ink, Fade);
	FVector Side, Ahead;
	Up.FindBestAxisVectors(Side, Ahead);
	const FVector Across = FRotationMatrix(Controller->PlayerCameraManager->GetCameraRotation()).GetUnitAxis(EAxis::Y);
	FVector2D Edge;
	const double Radius = Met.HalfLength * 1.25, Pixels = View.Project(Met.Feet + Across * Radius, Edge) ? FVector2D::Distance(Body, Edge) : 0.;
	const double Wide = Radius * FMath::Max(1., 16. / FMath::Max(Pixels, 0.5));
	FBox2D Zone(ForceInit);
	FEvoAimLine Ring;
	Ring.Colour = Ink;
	for (int32 I = 0; I <= 56; ++I)
	{
		const double Turn = 2. * UE_DOUBLE_PI * (I % 56) / 56.;
		FVector2D On;
		if (View.Project(Met.Feet + (Side * FMath::Cos(Turn) + Ahead * FMath::Sin(Turn)) * Wide, On)) { Ring.Points.Add(FVector2f(On)); Zone += On; }
	}
	Lines.Add(MoveTemp(Ring));
	Zone += Top;
	if (!AnimalCard->IsVisible()) { return; }
	if (!bInside)
	{
		Body = FVector2D(FMath::Clamp(Body.X, 0., Screen.X), FMath::Clamp(Body.Y, 0., Screen.Y - 124.));
		PlaceBeside(AnimalCard, FBox2D(Body, Body), Screen, InDeltaTime, Lines, &Body);
		return;
	}
	PlaceBeside(AnimalCard, Zone, Screen, InDeltaTime, Lines, &Body);
	Lines.Add(MakeCircle(Body, 13., Thin, 1.5f));
	FEvoAimLine& Dot = Lines.AddDefaulted_GetRef();
	Dot.Points = { FVector2f(Body) };
	Dot.Colour = Thin;
	Dot.Disc = 5.f;
}

FEvoAimLine UEvoHUDWidget::MakeCircle(const FVector2D& Centre, double Radius, const FLinearColor& Colour, float Thickness)
{
	FEvoAimLine Out;
	Out.Colour = Colour;
	Out.Thickness = Thickness;
	constexpr int32 Sides = 40;
	for (int32 I = 0; I <= Sides; ++I) { const double Turn = 2. * UE_DOUBLE_PI * (I % Sides) / Sides; Out.Points.Add(FVector2f(Centre + FVector2D(FMath::Cos(Turn), FMath::Sin(Turn)) * Radius)); }
	return Out;
}

FBox2D UEvoHUDWidget::RectOf(const UWidget* Piece) const
{
	const FGeometry &Place = Piece->GetCachedGeometry(), &Whole = GetCachedGeometry();
	return Piece->IsVisible() ? FBox2D(Whole.AbsoluteToLocal(Place.GetAbsolutePosition()), Whole.AbsoluteToLocal(Place.LocalToAbsolute(Place.GetLocalSize()))) : FBox2D(ForceInit);
}

void UEvoHUDWidget::UpdatePlace(const FEvoProjector& View, float InDeltaTime, TArray<FEvoAimLine>& Lines)
{
	const AEvoPlayerController* Controller = GetEvoController();
	const AEvoPlanet* Planet = Controller->GetPlanet();
	const int32 Cell = ReadsGround() && View.IsReady() && !Controller->IsPauseMenuOpen() ? Controller->GetHoveredCell() : INDEX_NONE;
	if (Cell == INDEX_NONE)
	{
		PlaceSince = 0.;
		PlaceCard->Tell(INDEX_NONE);
		return;
	}
	// Under the mouse; without one (checks), on the middle of the cell.
	const TOptional<FVector2D> Mouse = GetMouse();
	FVector2D On = Mouse.IsSet() ? FVector2D(GetCachedGeometry().AbsoluteToLocal(*Mouse)) : FVector2D::ZeroVector;
	if (!Mouse.IsSet() && !View.Project(Planet->GetCellWorldPosition(Cell), On)) { return; }
	const double Now = FPlatformTime::Seconds();
	if (PlaceSince == 0.) { PlaceSince = Now; }
	constexpr double Around = 26.;
	Lines.Add(MakeCircle(On, Around, UEvoUIStyle::Get().Ivory, 2.f));
	// Crossing the planet opens nothing: the mouse has to stay a moment. Then the card goes with it.
	if (Now - PlaceSince < 0.25) { return; }
	PlaceCard->Tell(Cell);
	PlaceBeside(PlaceCard, FBox2D(On - FVector2D(Around), On + FVector2D(Around)), View.GetSize(), InDeltaTime, Lines);
}

void UEvoHUDWidget::UpdateMarks(const FEvoProjector& View, float InDeltaTime)
{
	const AEvoPlayerController* Controller = GetEvoController();
	const AEvoPlanet* Planet = Controller->GetPlanet();
	const FEvoHexGrid& Grid = GetSimulation()->GetGrid();
	const UEvoHerdSubsystem* All = UEvoHerdSubsystem::Get(this);
	TArray<FEvoHerdMark> List;
	TArray<FVector2D> Dots;
	TArray<FBox2D> Kept;
	int32 Hidden = 0;
	bool bBehind = true;
	EdgeHerd = INDEX_NONE;
	if (MarkedSpecies != Chosen) { MarkedSpecies = Chosen; MarkPlaces.Reset(); }
	// Beside an animal, its card is the subject.
	if (Shelf == EEvoShelf::Species && Chosen != INDEX_NONE && Controller->GetSelectedCreature() == INDEX_NONE && All && View.IsReady())
	{
		const FTransform& Globe = Planet->GetActorTransform();
		const FVector Centre = Planet->GetPlanetCenter();
		// Under a piece of the edges or a card, a mark could not be read: this herd counts as hidden.
		const TArray<FBox2D> Edges = GetEdges();
		if (EdgeCard->HasAppeared()) { Kept.Add(RectOf(EdgeCard)); }
		auto Locate = [&](const FVector3f& Direction, int32 Cell, FVector2D& On) { return LocateGround(View, Direction, Cell, Edges, On); };
		const FVector3f Towards = FVector3f(Globe.InverseTransformVectorNoScale((View.GetCamera() - Centre).GetSafeNormal()));
		const TConstArrayView<FEvoHerd> Herds = All->GetHerds(Chosen);
		const float Smooth = 1.f - FMath::Exp(-5.f * InDeltaTime);
		TArray<FVector3f> Places;
		for (int32 I = 0; I < Herds.Num(); ++I)
		{
			// The mark glides from where this herd was seen last.
			FVector3f Place = Herds[I].Middle;
			float Best = FMath::Cos(5.f * Grid.GetMeanCellAngle());
			for (const FVector3f& Before : MarkPlaces)
			{
				if (const float Near = Before | Herds[I].Middle; Near > Best) { Best = Near; Place = FMath::Lerp(Before, Herds[I].Middle, Smooth).GetSafeNormal(); }
			}
			Places.Add(Place);
			FVector2D On;
			if (!Locate(Place, Herds[I].Cell, On))
			{
				Hidden += Herds[I].Count;
				bBehind &= (Place | Towards) < 0.f;
				if (EdgeHerd == INDEX_NONE) { EdgeHerd = I; }
			}
			else if (List.Num() < MaxMarks || I == FindTray->GetHerd())
			{
				FEvoHerdMark& Mark = List.AddDefaulted_GetRef();
				Mark.Foot = On;
				Mark.Number = FText::AsNumber(Herds[I].Count);
				Mark.Herd = I;
				Mark.bChosen = I == FindTray->GetHerd();
				Mark.Stem = Mark.bChosen ? 60.f : 34.f;
			}
			else { Dots.Add(On); }
		}
		MarkPlaces = MoveTemp(Places);
		for (const TPair<int32, TArray<FEvoHerd>>& Item : All->GetAll())
		{
			FVector2D On;
			if (Item.Key != Chosen) { for (const FEvoHerd& Herd : Item.Value) { if (Locate(Herd.Middle, Herd.Cell, On)) { Dots.Add(On); } } }
		}
		if (EdgeHerd != INDEX_NONE)
		{
			// The way to the largest of those out of sight. Right behind the planet either side leads there: the card stays where it is.
			const FVector Way = Globe.TransformVectorNoScale(FVector(Herds[EdgeHerd].Middle));
			const double Aside = Way | FRotationMatrix(Controller->PlayerCameraManager->GetCameraRotation()).GetUnitAxis(EAxis::Y);
			if (FMath::Abs(Aside) > 0.15 || !EdgeCard->HasAppeared()) { bEdgeLeft = Aside < 0.; }
			auto* Frame = CastChecked<UCanvasPanelSlot>(EdgeCard->Slot);
			Frame->SetAnchors(FAnchors(bEdgeLeft ? 0.f : 1.f, 0.f));
			Frame->SetAlignment(FVector2D(bEdgeLeft ? 0. : 1., 0.));
			// On the right, above the news.
			const FBox2D Thread = RectOf(News);
			const bool bNews = !bEdgeLeft && Thread.bIsValid && Thread.GetSize().Y > 1.;
			Frame->SetPosition(FVector2D(bEdgeLeft ? 56. : -56., bNews ? Thread.Min.Y - 12. - EdgeCard->GetDesiredSize().Y : 420.));
		}
	}
	EdgeCard->Tell(Chosen, Hidden, bBehind, bEdgeLeft);
	Marks->SetMarks(Chosen, MoveTemp(List), MoveTemp(Dots), MoveTemp(Kept));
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

	// The species and the goal are read at the same moment: they never give two numbers for the same herd.
	if (UEvoCensusSubsystem* Census = UEvoCensusSubsystem::Get(this)) { Census->Recount(); }
	Line->RefreshNow();
	ObjectivePanel->RefreshNow();
	const FEvoResearchState& Research = Simulation->GetResearch();
	SetText(ResearchLabel, Simulation->IsResearchActive() ? LOCTEXT("Research", "Research") : LOCTEXT("BookLabel", "Book of the planet"));
	SetShown(ResearchDot, Simulation->IsResearchActive() && Research.Choices > 0, ESlateVisibility::HitTestInvisible);
	if (ComparedSpecies != INDEX_NONE) { RefreshComparison(); }
	RefreshLegends();

	const bool bDialog = IsDialogOpen() || Controller->IsPauseMenuOpen();
	const FText Status = Controller->GetStatusMessage();
	const UEvoObjectiveSubsystem* Objectives = GetObjectives();
	const FText Hint = Objectives ? Objectives->GetActiveHint() : FText::GetEmpty();
	SetText(StatusText, Status);
	SetText(HintText, Hint);
	SetShown(StatusPill, !Status.IsEmpty() && !bDialog, ESlateVisibility::HitTestInvisible);
	SetShown(HintPill, !Hint.IsEmpty() && Status.IsEmpty() && !bDialog && !bObserving && !Tool && Controller->GetSelectedCreature() == INDEX_NONE, ESlateVisibility::HitTestInvisible);
	SetShown(StopFrame, Simulation->IsPaused() && !bObserving, ESlateVisibility::HitTestInvisible);
	// An announcement takes the place of the reminder.
	SetShown(PausedPill, Simulation->IsPaused() && !bDialog && !bObserving && !Banner->IsVisible(), ESlateVisibility::HitTestInvisible);
	Arrange();
}

bool UEvoHUDWidget::ReadsGround() const
{
	// With a tool in hand, the card of the stakes speaks; beside an animal, its own.
	const AEvoPlayerController* Controller = GetEvoController();
	return Controller && !bObserving && !IsDialogOpen() && !Controller->GetSelectedPower() && Controller->GetSelectedCreature() == INDEX_NONE
		&& (Shelf == EEvoShelf::Lenses || (Shelf == EEvoShelf::None && Controller->GetHeatmap() != 0));
}

void UEvoHUDWidget::RefreshLegends()
{
	const AEvoPlayerController* Controller = GetEvoController();
	const bool bMap = Controller && Controller->GetHeatmap() != 0 && !bObserving && !IsDialogOpen();
	Legend->SetSpecies(Line->GetSpecies()->GetShown());
	Legend->Show(bMap && Shelf == EEvoShelf::Lenses);
	LensKey->Show(bMap && Shelf != EEvoShelf::Lenses);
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
	const bool bPage = IsPageOpen();
	Place(Banner, bPage ? 24.f : IsBusy() ? 108.f : 150.f);
	// Advice and answers: above the line, or above the tools.
	const float Above = -140.f - (Shelf != EEvoShelf::None ? 114.f : 0.f);
	const float Width = GetCachedGeometry().GetLocalSize().X;
	// Beside the legend of a map when the screen is too narrow for both.
	auto* Lane = CastChecked<UCanvasPanelSlot>(Banner->Slot);
	const float Spread = (Width - float(Banner->GetDesiredSize().X)) * 0.5f;
	// Over a page: above the animal, on the left.
	if (bPage)
	{
		const TArray<UEvoPageWidget*> Pages = GetPages();
		UEvoPageWidget* const* Open = Pages.FindByPredicate([](const UEvoPageWidget* One) { return One->IsOpen(); });
		Lane->SetPosition(FVector2D(FMath::Min(0.f, (Open ? (*Open)->GetBannerLeft() : 24.f) - Spread), Lane->GetPosition().Y));
	}
	else { Lane->SetPosition(FVector2D(Legend->HasAppeared() ? FMath::Clamp(40.f + float(Legend->GetDesiredSize().X) + 16.f - Spread, 0.f, FMath::Max(0.f, Spread - 24.f)) : 0.f, Lane->GetPosition().Y)); }
	// On a narrow screen the trays and the dialogs give way to the small planet.
	for (const UWidget* One : TArray<const UWidget*>{ Tray, FindTray, LensTray, Book, Lineage, ComparisonPanel })
	{
		auto* Frame = CastChecked<UCanvasPanelSlot>(One->Slot);
		const float Wide = Frame->GetAutoSize() ? float(One->GetDesiredSize().X) : float(Frame->GetSize().X);
		const float Spare = (Width - Wide) * 0.5f - (218.f + 29.f + 12.f);
		if (Width > 1.f) { Frame->SetPosition(FVector2D(FMath::Max(FMath::Min(0.f, Spare), FMath::Min(0.f, (Wide - Width) * 0.5f + 8.f)), Frame->GetPosition().Y)); }
	}
	for (UWidget* Words : { HintPill.Get(), StatusPill.Get() })
	{
		Place(Words, Above);
		// The year ahead reaches low on the right: the words leave it its place.
		auto* Frame = CastChecked<UCanvasPanelSlot>(Words->Slot);
		const FBox2D Cards = RectOf(News);
		const float Limit = YearCard->HasAppeared() ? Width - 48.f - YearCard->GetDesiredSize().X - 16.f
			: Cards.bIsValid && Cards.Max.Y > GetCachedGeometry().GetLocalSize().Y + Above - Words->GetDesiredSize().Y - 8.f ? float(Cards.Min.X) - 16.f : Width;
		Frame->SetPosition(FVector2D(FMath::Min(0.f, Limit - 0.5f * (Width + Words->GetDesiredSize().X)), Frame->GetPosition().Y));
	}
	// The news under the announcement when a narrow screen brings them together.
	const FVector2D Said = Banner->GetDesiredSize(), At = Lane->GetPosition();
	const bool bUnder = Banner->IsVisible() && !IsBusy() && 0.5f * (Width + float(Said.X)) + float(At.X) > Width - 36.f - 390.f - 12.f;
	NewsTop = bUnder ? FMath::Max(430.f, float(At.Y + Said.Y) + 12.f) : 430.f;
	// Folded, at the lowest: the cards of the tools and of the animals have the whole height above it.
	Place(News, News->IsFolded() ? GetNewsFloor() - float(News->GetDesiredSize().Y) : NewsTop);
	Place(ObservePill, -40.f);
	// Under the goal, however many lines it takes.
	Place(Legend, FMath::Max(190.f, 33.f + float(ObjectivePanel->GetDesiredSize().Y)));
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
