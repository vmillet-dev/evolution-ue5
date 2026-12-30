// Evolution — root of the interface in play.

#include "UI/EvoHUDWidget.h"
#include "UI/EvoAnimalPageWidget.h"
#include "UI/EvoBannerWidget.h"
#include "UI/EvoBirthPageWidget.h"
#include "UI/EvoBottomLineWidget.h"
#include "UI/EvoCensusSubsystem.h"
#include "UI/EvoCollectionViewWidget.h"
#include "UI/EvoComparisonPageWidget.h"
#include "UI/EvoEndTell.h"
#include "UI/EvoFindTrayWidget.h"
#include "UI/EvoIdeasPageWidget.h"
#include "UI/EvoLensLegendWidget.h"
#include "UI/EvoLensTrayWidget.h"
#include "UI/EvoLineagePageWidget.h"
#include "UI/EvoMiniPlanetWidget.h"
#include "UI/EvoNewsSubsystem.h"
#include "UI/EvoNewsThreadWidget.h"
#include "UI/EvoObjectivePanelWidget.h"
#include "UI/EvoObserveWidget.h"
#include "UI/EvoOpenedPageWidget.h"
#include "UI/EvoPagesWidget.h"
#include "UI/EvoResearchTell.h"
#include "UI/EvoSilencePageWidget.h"
#include "UI/EvoSpeciesPageWidget.h"
#include "UI/EvoSpeciesStripWidget.h"
#include "UI/EvoTimePanelWidget.h"
#include "UI/EvoTipWidget.h"
#include "UI/EvoToolTrayWidget.h"
#include "UI/EvoVerdictPageWidget.h"
#include "UI/EvoWorldLayerWidget.h"
#include "Game/EvoPlayerController.h"
#include "Core/EvoInputSettings.h"
#include "Objectives/EvoObjectiveSubsystem.h"
#include "Planet/EvoOrbitCameraPawn.h"
#include "Powers/EvoPowerAction.h"
#include "Powers/EvoPowerDefinition.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Research/EvoResearchTree.h"
#include "Save/EvoSaveSubsystem.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Engine/GameInstance.h"
#include "Framework/Application/SlateApplication.h"

#define LOCTEXT_NAMESPACE "EvoUI"

void UEvoHUDWidget::DeclareLayout(FEvoLayoutReader& Layout)
{
	Layout.OnCanvas({ GET_MEMBER_NAME_CHECKED(ThisClass, Banner), GET_MEMBER_NAME_CHECKED(ThisClass, Tray), GET_MEMBER_NAME_CHECKED(ThisClass, FindTray),
		GET_MEMBER_NAME_CHECKED(ThisClass, LensTray), GET_MEMBER_NAME_CHECKED(ThisClass, HintPill), GET_MEMBER_NAME_CHECKED(ThisClass, StatusPill),
		GET_MEMBER_NAME_CHECKED(ThisClass, News), GET_MEMBER_NAME_CHECKED(ThisClass, Legend), GET_MEMBER_NAME_CHECKED(ThisClass, LensKey),
		GET_MEMBER_NAME_CHECKED(ThisClass, MiniPlanet), GET_MEMBER_NAME_CHECKED(ThisClass, ObjectivePanel), GET_MEMBER_NAME_CHECKED(ThisClass, Line),
		GET_MEMBER_NAME_CHECKED(ThisClass, Tip) });
}

void UEvoHUDWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	Rest.Read({ ObjectivePanel, Banner, Tray, FindTray, LensTray, HintPill, StatusPill, News, Legend, LensKey, MiniPlanet });
	NewsTop = Rest.Of(News).Y;
}

void UEvoHUDWidget::NativeConstruct()
{
	ResearchButton->OnClicked.AddUniqueDynamic(this, &ThisClass::ToggleResearch);
	MenuButton->OnClicked.AddUniqueDynamic(this, &ThisClass::OpenMenu);
	Line->OnPressed.AddUniqueDynamic(this, &ThisClass::OpenShelf);
	Line->GetSpecies()->OnChosen.AddUniqueDynamic(this, &ThisClass::HandleSpecies);
	Line->GetSpecies()->OnAsked.AddUniqueDynamic(this, &ThisClass::ShowSilence);
	Layer->OnMet.BindUObject(this, &ThisClass::HandleMet);
	Layer->OnHerd.BindWeakLambda(this, [this](int32 Herd) { FindTray->GoTo(Herd); });
	Layer->OnAxisMoved.BindWeakLambda(this, [this]() { Tray->RefreshNow(); });
	Pages->OnOpening.BindUObject(this, &ThisClass::MakeRoom);
	Pages->OnChanged.BindUObject(this, &ThisClass::ApplyEdges);
	News->OnPicked.AddUniqueDynamic(this, &ThisClass::HandleNews);
	Banner->OnGo.AddUniqueDynamic(this, &ThisClass::HandleNews);
	Banner->OnWhy.AddUniqueDynamic(this, &ThisClass::HandleWhy);
	Banner->OnClosed.AddUniqueDynamic(this, &ThisClass::HandleNewsClosed);
	for (UEvoUserWidget* Read : TArray<UEvoUserWidget*>{ ObjectivePanel, Line, Line->GetSpecies() }) { Read->FollowParent(); }
	Observe->OnLeave.AddUniqueDynamic(this, &ThisClass::LeaveObservation);
	Observe->OnAlbum.AddUniqueDynamic(this, &ThisClass::HandleAlbum);
	ApplyShelf();
	Super::NativeConstruct();
	if (UEvoSimulation* Simulation = GetSimulation()) { Simulation->OnSimulationStarted.AddUniqueDynamic(this, &ThisClass::HandleNewWorld); }
	if (UEvoObjectiveSubsystem* Goals = GetObjectives()) { Goals->OnChallengeEnded.AddUniqueDynamic(this, &ThisClass::ShowReport); }
}

void UEvoHUDWidget::NativeDestruct()
{
	if (UEvoSimulation* Simulation = GetSimulation()) { Simulation->OnSimulationStarted.RemoveDynamic(this, &ThisClass::HandleNewWorld); }
	if (UEvoObjectiveSubsystem* Goals = GetObjectives()) { Goals->OnChallengeEnded.RemoveDynamic(this, &ThisClass::ShowReport); }
	Super::NativeDestruct();
}

void UEvoHUDWidget::HandleNewWorld()
{
	// What was open spoke of another planet.
	if (auto* Page = Pages->Find<UEvoBirthPageWidget>()) { Page->Forget(); }
	if (auto* Page = Pages->Find<UEvoSilencePageWidget>()) { Page->Forget(); }
	bObserveAgain = false;
	LeaveObservation();
	ClosePages();
	if (auto* Page = Pages->Find<UEvoIdeasPageWidget>()) { Page->Forget(); }
	CloseShelf();
	PutOff = INDEX_NONE;
}

// ------------------------------------------------------------------------------------------------ What stands above the bottom line

void UEvoHUDWidget::OpenShelf(EEvoShelf InShelf)
{
	AEvoPlayerController* Controller = GetEvoController();
	if (InShelf == Shelf) { InShelf = EEvoShelf::None; }
	if (InShelf != EEvoShelf::None)
	{
		if (bObserving) { ToggleObservation(); }
		ClosePages();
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
	if (!Controller || !Powers || IsPageOpen()) { return; }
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
	const UEvoSimulation* Simulation = GetSimulation();
	UEvoCensusSubsystem* Census = UEvoCensusSubsystem::Get(this);
	if (!Controller || !Simulation || !Census || IsPageOpen()) { return; }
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
	if (const int32 Herd = Layer->GetHerdAt(*Mouse); Herd != INDEX_NONE) { FindTray->GoTo(Herd); return true; }
	if (const int32 One = Layer->GetNewsAt(*Mouse); One != INDEX_NONE) { HandleNews(One); return true; }
	return false;
}

void UEvoHUDWidget::HandleMet(const FEvoCreature* Animal)
{
	// The tray speaks of the same animals as the card.
	if (Animal && Shelf == EEvoShelf::Species) { LightSpecies(Animal->SpeciesId); FindTray->StandAt(Animal->Cell); }
	else { ApplyShelf(); }
}

void UEvoHUDWidget::HandleSpecies(int32 SpeciesId)
{
	// "+ 4": every species is in the codex.
	if (SpeciesId == INDEX_NONE) { ShowBook(EEvoBookPage::Collection); }
	else { ChooseSpecies(SpeciesId); }
}

void UEvoHUDWidget::ApplyShelf()
{
	const AEvoPlayerController* Controller = GetEvoController();
	Line->SetOpen(Shelf, Controller && Controller->GetHeatmap() != 0);
	// The portrait of the animal met is lit too.
	const UEvoSimulation* Simulation = GetSimulation();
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

bool UEvoHUDWidget::IsPageOpen() const { return Pages->GetOpen() != nullptr; }

void UEvoHUDWidget::MakeRoom()
{
	if (bObserving) { ToggleObservation(); }
	CloseShelf();
	if (AEvoPlayerController* Controller = GetEvoController()) { Controller->ClearPower(); }
}

bool UEvoHUDWidget::IsSilent() const { return bObserving || (IsPageOpen() && Pages->GetOpen()->HoldsNews()); }

void UEvoHUDWidget::ApplyEdges()
{
	const bool bPage = IsPageOpen();
	for (UWidget* Piece : TArray<UWidget*>{ ObjectivePanel, TopRight, Line }) { ShowAs(Piece, !bObserving && !bPage); }
	ShowAs(MiniPlanet, !bObserving && !bPage, ESlateVisibility::Visible);
	ShowAs(TimePanel, !bObserving && !bPage);
	Refresh();
}

void UEvoHUDWidget::ShowAnimal(int32 CreatureId)
{
	if (CreatureId != INDEX_NONE)
	{
		Pages->Open(Pages->Make<UEvoAnimalPageWidget>(), CreatureId);
	}
}

void UEvoHUDWidget::ShowSpecies(int32 SpeciesId)
{
	const UEvoSimulation* Simulation = GetSimulation();
	if (Simulation && Simulation->FindSpecies(SpeciesId))
	{
		Pages->Open(Pages->Make<UEvoSpeciesPageWidget>(), SpeciesId);
	}
}

void UEvoHUDWidget::ClosePages() { Pages->CloseAll(); }

void UEvoHUDWidget::ShowLineage(int32 SpeciesId, bool bBirth)
{
	const UEvoSimulation* Simulation = GetSimulation();
	if (!Simulation || !Simulation->FindSpecies(SpeciesId)) { return; }
	UEvoLineagePageWidget* Page = Pages->Make<UEvoLineagePageWidget>();
	Pages->Open(Page, SpeciesId);
	if (Page && bBirth)
	{
		Page->Show(SpeciesId, true);
	}
}

void UEvoHUDWidget::ShowBirth(int32 SpeciesId, int32 Cell)
{
	const UEvoSimulation* Simulation = GetSimulation();
	if (!Simulation || !Simulation->FindSpecies(SpeciesId)) { return; }
	UEvoBirthPageWidget* Page = Pages->Make<UEvoBirthPageWidget>();
	if (!Page)
	{
		return;
	}
	if (Page->Shows(SpeciesId) && !Page->IsOpen()) { bObserveAgain |= bObserving; MakeRoom(); }
	Page->Present(SpeciesId, Cell);
}

void UEvoHUDWidget::ShowSilence()
{
	MakeRoom();
	ClosePages();
	if (UEvoSilencePageWidget* Page = Pages->Make<UEvoSilencePageWidget>())
	{
		Page->Present();
	}
}

void UEvoHUDWidget::ShowReport()
{
	if (UEvoSimulationSubsystem* Clock = GetClock()) { Clock->SetTimeSpeed(EEvoTimeSpeed::Paused); }
	if (const UGameInstance* Instance = GetGameInstance()) { Instance->GetSubsystem<UEvoSaveSubsystem>()->RecordGame(this); }
	// Whatever was being read, a challenge ends only once.
	MakeRoom();
	ClosePages();
	if (UEvoVerdictPageWidget* Page = Pages->Make<UEvoVerdictPageWidget>())
	{
		Page->Present();
	}
}

void UEvoHUDWidget::ShowBook(EEvoBookPage Page, int32 Subject)
{
	UEvoBookWidget* Book = Pages->Make<UEvoBookWidget>();
	Pages->Open(Book, static_cast<int32>(Page));
	if (Book && Subject != INDEX_NONE)
	{
		Book->Show(Page, Subject);
	}
}

bool UEvoHUDWidget::ShowIdeas(bool bAnyway)
{
	const UEvoSimulation* Simulation = GetSimulation();
	if (!Simulation || !Simulation->IsResearchActive() || Simulation->GetResearch().Choices <= 0) { return false; }
	const int32 Reached = Simulation->GetResearch().Milestones.Num();
	if (!bAnyway && PutOff == Reached) { return false; }
	FEvoReasonReader Reader;
	if (EvoResearchTell::GetIdeas(*Simulation, Reader, 1).IsEmpty()) { return false; }
	return Pages->Open(Pages->Make<UEvoIdeasPageWidget>(), INDEX_NONE);
}

void UEvoHUDWidget::PutIdeasOff()
{
	const UEvoSimulation* Simulation = GetSimulation();
	PutOff = Simulation ? Simulation->GetResearch().Milestones.Num() : INDEX_NONE;
	ClosePages();
}

void UEvoHUDWidget::ShowOpened(int32 Node)
{
	// The way back does not go through a choice already made.
	ClosePages();
	Pages->Open(Pages->Make<UEvoOpenedPageWidget>(), Node);
}

void UEvoHUDWidget::TakeTool(int32 PowerIndex)
{
	AEvoPlayerController* Controller = GetEvoController();
	const UEvoPowerSubsystem* Powers = GetPowers();
	const UEvoPowerDefinition* Tool = Powers && Powers->GetAvailablePowers().IsValidIndex(PowerIndex) ? Powers->GetAvailablePowers()[PowerIndex] : nullptr;
	if (!Controller || !Tool) { return; }
	ClosePages();
	// The same family asked for again would close it, the same tool would put it down.
	if (GetShelf() != Tool->GetShelf()) { OpenShelf(Tool->GetShelf()); }
	if (Controller->GetSelectedPowerIndex() != PowerIndex) { Controller->SelectPower(PowerIndex); }
}

void UEvoHUDWidget::ShowComparison(int32 SpeciesId)
{
	const UEvoSimulation* Simulation = GetSimulation();
	if (Simulation && Simulation->FindSpecies(SpeciesId))
	{
		Pages->Open(Pages->Make<UEvoComparisonPageWidget>(), SpeciesId);
	}
}

bool UEvoHUDWidget::CloseDialog(bool bWholePage)
{
	if (Pages->StepBack(bWholePage)) { return true; }
	if (bObserving) { ToggleObservation(); return true; }
	return false;
}

void UEvoHUDWidget::ToggleResearch()
{
	// A choice waits, and has not been put off: the ideas first. The same button gives access to the whole book.
	const UEvoSimulation* Simulation = GetSimulation();
	const auto* Book = Pages->Find<UEvoBookWidget>();
	const bool bOpen = Book && Book->IsOpen();
	if (Simulation && !bOpen && ShowIdeas()) { return; }
	// In free evolution there is nothing to choose: the chronicle comes first.
	const EEvoBookPage Page = Simulation && Simulation->IsResearchActive() ? EEvoBookPage::Research : EEvoBookPage::Chronicle;
	if (bOpen) { ClosePages(); }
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
	const UEvoSimulation* Simulation = GetSimulation();
	if (!All || !Controller || !Simulation) { return; }
	if (NewsId == UEvoNewsThreadWidget::Births) { ShowBook(EEvoBookPage::Planet); return; }
	if (NewsId == UEvoNewsThreadWidget::Folded) { ShowBook(EEvoBookPage::Chronicle); return; }
	const FEvoNews* Found = All->Find(NewsId);
	if (!Found) { return; }
	const FEvoNews Told = *Found;
	if (All->GetLarge() == Found) { All->DismissLarge(); }
	const FEvoSpecies* Species = Simulation->FindSpecies(Told.SpeciesId);
	if (Told.bResearch) { if (!ShowIdeas()) { ShowBook(EEvoBookPage::Research); } }
	else if (const FEvoCreature* One = Simulation->FindCreature(Told.CreatureId); One && One->bAlive)
	{
		// The very animal it speaks of.
		ClosePages();
		Controller->VisitCreature(One->Id);
	}
	else if (Told.Cell != INDEX_NONE)
	{
		ClosePages();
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
	const bool bDialog = IsPageOpen();
	const UEvoPowerDefinition* Tool = Controller->GetSelectedPower();
	// A tool that holds the whole planet speaks at the same place: the cards wait, and come back as they were.
	const bool bThread = !bDialog && !bObserving && !(Tool && Tool->IsGlobalTool());
	const TOptional<FVector2D> Mouse = GetMouse();
	const bool bSilent = IsSilent();
	const bool bHeld = bSilent || Mouse.IsSet() && ((News->HasAppeared() && News->CoversPoint(*Mouse)) || (Banner->HasAppeared() && Banner->CoversPoint(*Mouse)));
	All->Advance(Seconds, bHeld, bThread);
	Banner->Tell(bSilent ? nullptr : All->GetLarge(), IsBusy());
	// The card of a tool or of an animal needs the place more than what happens elsewhere.
	// On a narrow screen, so does the reading of a place under a map.
	const bool bFolded = Tool || Controller->GetSelectedCreature() != INDEX_NONE || (ReadsGround() && GetCachedGeometry().GetLocalSize().X < 1760.);
	News->Show(bThread, bFolded, GetNewsFloor() - NewsTop);
}

bool UEvoHUDWidget::IsBusy() const
{
	const AEvoPlayerController* Controller = GetEvoController();
	return bObserving || IsPageOpen() || (Controller && (Controller->GetSelectedPower() || Controller->GetSelectedCreature() != INDEX_NONE || Controller->GetHeatmap() != 0));
}

FEvoLayerState UEvoHUDWidget::ReadState() const
{
	FEvoLayerState Out;
	Out.bPage = IsPageOpen();
	Out.bObserving = bObserving;
	Out.bGround = ReadsGround();
	Out.Species = Shelf == EEvoShelf::Species ? Chosen : INDEX_NONE;
	Out.Herd = FindTray->GetHerd();
	Out.bNews = News->HasAppeared();
	for (const UEvoNewsCardWidget* Card : News->GetCards()) { Out.News.Add(Card->GetNews()); }
	Out.Words = RectOf(StatusPill->IsVisible() ? StatusPill : HintPill);
	Out.Thread = RectOf(News);
	Out.Mouse = GetMouse();
	const double Bottom = GetCachedGeometry().GetLocalSize().Y;
	Out.LineTop = Bottom + EvoCanvas::GetPlace(Line).Y - EvoCanvas::GetSize(Line).Y;
	Out.TrayTop = Bottom + Rest.Of(Tray).Y - EvoCanvas::GetSize(Tray).Y;
	auto Keep = [this](TArray<FBox2D>& List, std::initializer_list<const UWidget*> Pieces) { for (const UWidget* Piece : Pieces) { if (const FBox2D Rect = RectOf(Piece); Rect.bIsValid && Rect.GetSize().Y > 1.) { List.Add(Rect); } } };
	Keep(Out.Edges, { ObjectivePanel, TimePanel, TopRight, PausedPill, MiniPlanet, Banner, News, Legend, LensKey });
	Keep(Out.Kept, { ObjectivePanel, Banner, News, PausedPill });
	for (const UEvoUserWidget* Map : { Legend.Get(), LensKey.Get() }) { if (Map->HasAppeared()) { Out.Kept.Add(RectOf(Map)); } }
	return Out;
}

void UEvoHUDWidget::UpdateView()
{
	// Behind the page that names the planet, and above the tool that moves its sky.
	const AEvoPlayerController* Controller = GetEvoController();
	AEvoOrbitCameraPawn* Camera = Controller ? Controller->GetCameraPawn() : nullptr;
	if (!Camera) { return; }
	const UEvoPowerDefinition* Tool = !IsPageOpen() && !Controller->IsPauseMenuOpen() ? Controller->GetSelectedPower() : nullptr;
	float Altitude = 0.f, Lift = -1.f;
	const bool bPage = IsPageOpen() && Pages->GetOpen()->ReadWholeView(Altitude, Lift);
	Camera->SetWholeView(bPage || (Tool && Tool->FindAction<UEvoAction_SetSky>()), bPage ? Altitude : 0.f, bPage ? Lift : -1.f);
}

void UEvoHUDWidget::ToggleObservation()
{
	const bool bAgain = bObserveAgain;
	bObserving = !bObserving;
	if (bObserving)
	{
		bObserveAgain = false;
		ClosePages();
		CloseShelf();
		if (AEvoPlayerController* Controller = GetEvoController()) { Controller->ClearPower(); }
		Observe->Enter(bAgain);
	}
	else { Observe->Leave(); }
	ApplyEdges();
}

void UEvoHUDWidget::HandleAlbum() { ShowPhotos(Observe->GetLastPhoto()); }

void UEvoHUDWidget::ShowPhotos(int32 Number)
{
	const bool bWatching = bObserving;
	LeaveObservation();
	ShowBook(EEvoBookPage::Collection);
	if (UEvoBookWidget* Book = Pages->Make<UEvoBookWidget>())
	{
		Book->GetCollection()->ShowPhotos(Number);
		Book->RefreshNow();
	}
	bObserveAgain |= bWatching;
}

// ------------------------------------------------------------------------------------------------ Mouse

TOptional<FVector2D> UEvoHUDWidget::GetMouse() const
{
	if (!FSlateApplication::IsInitialized()) { return {}; }
	return FVector2D(FSlateApplication::Get().GetCursorPos());
}

bool UEvoHUDWidget::BlocksPlanetInput() const
{
	const TOptional<FVector2D> Mouse = GetMouse();
	return Mouse.IsSet() && BlocksPlanetAt(*Mouse);
}

bool UEvoHUDWidget::BlocksPlanetAt(const FVector2D& ScreenPoint) const { return CoversAny(ScreenPoint); }

void UEvoHUDWidget::UpdateTip()
{
	const TOptional<FVector2D> Mouse = GetMouse();
	const AEvoPlayerController* Controller = GetEvoController();
	FEvoTip Found, Alive;
	FGeometry Anchor, Around;
	if (!Mouse.IsSet() || !Controller || Controller->IsPauseMenuOpen()) { Tip->Leave(); return; }
	const bool bPiece = ReadAnyTip(*Mouse, Found, Anchor) || ReadCornerTip(*Mouse, Found, Anchor);
	// Then the world: read in any case, the cursor says what a click would do there.
	const bool bWorld = Layer->ReadWorld(*Mouse, !BlocksPlanetAt(*Mouse), Alive, Around);
	// An animal walks: it stays the same thing under the mouse.
	const FIntVector Hot = Layer->GetHot();
	if (bPiece) { Tip->Follow(Found, Anchor, Anchor.GetAbsolutePosition(), GetCachedGeometry()); }
	else if (bWorld) { Tip->Follow(Alive, Around, FVector2D(-1.e6 - Hot.X, -1.e6 - Hot.Y - 1000. * Hot.Z), GetCachedGeometry()); }
	else { Tip->Leave(); }
}

bool UEvoHUDWidget::ReadCornerTip(const FVector2D& Mouse, FEvoTip& OutTip, FGeometry& OutAnchor) const
{
	if (IsUnder(MenuButton, Mouse))
	{
		OutTip.Title = LOCTEXT("MenuTip", "Menu");
		OutTip.Keys = { LOCTEXT("KeyEscape", "Esc") };
		OutAnchor = MenuButton->GetCachedGeometry();
		return true;
	}
	if (!IsUnder(ResearchButton, Mouse)) { return false; }
	OutTip.Title = ResearchLabel->GetText();
	OutTip.Body = DescribeNextMilestone();
	OutAnchor = ResearchButton->GetCachedGeometry();
	return true;
}

// ------------------------------------------------------------------------------------------------ Refresh

void UEvoHUDWidget::NativeTick(const FGeometry& Geometry, float InDeltaTime)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Evo_HUD);
	Super::NativeTick(Geometry, InDeltaTime);
	// The great moments wait for the world to be on screen, one after the other.
	auto* Birth = Pages->Find<UEvoBirthPageWidget>();
	if (!IsPageOpen() && Birth && Birth->IsPending()) { Birth->Settle(); }
	const UEvoSimulation* Simulation = GetSimulation();
	auto* Silence = Simulation && EvoEndTell::IsSilent(*Simulation) ? Pages->Make<UEvoSilencePageWidget>() : Pages->Find<UEvoSilencePageWidget>();
	if (!IsPageOpen() && Silence && Silence->IsDue()) { ShowSilence(); }
	if (bObserveAgain && !IsPageOpen() && !(Birth && Birth->IsPending())) { if (!bObserving) { ToggleObservation(); } bObserveAgain = false; }
	if (const AEvoPlayerController* Controller = bObserving ? GetEvoController() : nullptr) { Observe->Watch(GetMouse(), Controller->IsInputKeyDown(EKeys::RightMouseButton) || Controller->IsInputKeyDown(EKeys::MiddleMouseButton) || Controller->IsInputKeyDown(EKeys::LeftMouseButton)); }
	UpdateNews();
	UpdateView();
	Layer->Update(ReadState(), InDeltaTime);
	UpdateTip();
}

// ------------------------------------------------------------------------------------------------ Zone of the tool in hand

// ------------------------------------------------------------------------------------------------ Animals

void UEvoHUDWidget::Refresh()
{
	const AEvoPlayerController* Controller = GetEvoController();
	const UEvoSimulation* Simulation = GetSimulation();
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
	ShowAs(ResearchDot, Simulation->IsResearchActive() && Research.Choices > 0, ESlateVisibility::HitTestInvisible);
	RefreshLegends();

	const bool bDialog = IsPageOpen() || Controller->IsPauseMenuOpen();
	const FText Status = Controller->GetStatusMessage();
	const UEvoObjectiveSubsystem* Objectives = GetObjectives();
	const FText Hint = Objectives ? Objectives->GetActiveHint() : FText::GetEmpty();
	SetText(StatusText, Status);
	SetText(HintText, Hint);
	ShowAs(StatusPill, !Status.IsEmpty() && !bDialog && !bObserving, ESlateVisibility::HitTestInvisible);
	ShowAs(HintPill, !Hint.IsEmpty() && Status.IsEmpty() && !bDialog && !bObserving && !Tool && Controller->GetSelectedCreature() == INDEX_NONE, ESlateVisibility::HitTestInvisible);
	const bool bStopped = GetClock()->IsPaused();
	ShowAs(StopFrame, bStopped && !bObserving && !IsSilent(), ESlateVisibility::HitTestInvisible);
	// An announcement takes the place of the reminder.
	SetText(PausedKeyText, UEvoInputSettings::Word(this, TEXT("TogglePause")));
	ShowAs(PausedPill, bStopped && !bDialog && !bObserving && !Banner->IsVisible(), ESlateVisibility::HitTestInvisible);
	Arrange();
}

bool UEvoHUDWidget::ReadsGround() const
{
	// With a tool in hand, the card of the stakes speaks; beside an animal, its own.
	const AEvoPlayerController* Controller = GetEvoController();
	return Controller && !bObserving && !IsPageOpen() && !Controller->GetSelectedPower() && Controller->GetSelectedCreature() == INDEX_NONE
		&& (Shelf == EEvoShelf::Lenses || (Shelf == EEvoShelf::None && Controller->GetHeatmap() != 0));
}

void UEvoHUDWidget::RefreshLegends()
{
	const AEvoPlayerController* Controller = GetEvoController();
	const bool bMap = Controller && Controller->GetHeatmap() != 0 && !bObserving && !IsPageOpen();
	Legend->SetSpecies(Line->GetSpecies()->GetShown());
	Legend->Show(bMap && Shelf == EEvoShelf::Lenses);
	LensKey->Show(bMap && Shelf != EEvoShelf::Lenses);
}

// ------------------------------------------------------------------------------------------------ Where each piece stands

void UEvoHUDWidget::Arrange()
{
	const FVector2D Screen = GetCachedGeometry().GetLocalSize();
	PlaceBanner(Screen);
	PlaceTrays(Screen);
	PlaceWords(Screen);
	PlaceNews(Screen);
	// Under the goal, however many lines it takes.
	const double UnderGoal = Rest.Of(ObjectivePanel).Y + ObjectivePanel->GetDesiredSize().Y + GapAbove;
	EvoCanvas::Move(Legend, FVector2D(Rest.Of(Legend).X, FMath::Max(Rest.Of(Legend).Y, UnderGoal)));
}

void UEvoHUDWidget::PlaceBanner(const FVector2D& Screen)
{
	// Never closer to the right edge of the screen.
	constexpr double Margin = 24.;
	const FVector2D Home = Rest.Of(Banner);
	const double Side = 0.5 * (Screen.X - Banner->GetDesiredSize().X);
	FVector2D Place = Home;
	if (const UEvoPageWidget* Page = Pages->GetOpen())
	{
		// Beside the way back of the page, above the animal it shows.
		EvoCanvas::Move(Banner, FVector2D(FMath::Min(Home.X, Page->GetBannerLeft() - Side), Page->GetBannerTop()));
		return;
	}
	if (Legend->HasAppeared())
	{
		// Beside the legend of a map when the screen is too narrow for both.
		const double AfterLegend = Rest.Of(Legend).X + Legend->GetDesiredSize().X + GapBeside;
		Place.X = FMath::Clamp(AfterLegend - Side, Home.X, FMath::Max(Home.X, Side - Margin));
	}
	if (IsBusy())
	{
		Place.Y -= BusyRise;
	}
	else if (Banner->IsVisible() && ObjectivePanel->IsVisible())
	{
		// Under a long goal which, in a large text on a narrow screen, reaches as low as the announcement and as far as its edge.
		const FBox2D Goal = RectOf(ObjectivePanel);
		if (Goal.bIsValid && Goal.Max.X > Side + Place.X && Goal.Max.Y > Home.Y - 8.)
		{
			Place.Y = Goal.Max.Y + GapAbove;
		}
	}
	EvoCanvas::Move(Banner, Place);
}

void UEvoHUDWidget::PlaceTrays(const FVector2D& Screen)
{
	// Not laid out yet: nothing is known of the screen.
	if (Screen.X <= 1.)
	{
		return;
	}
	// On a narrow screen they give way to the small planet, without leaving the screen on the other side.
	constexpr double Margin = 8.;
	const double Corner = EvoCanvas::GetSize(MiniPlanet).X - Rest.Of(MiniPlanet).X + GapBeside;
	for (UWidget* One : TArray<UWidget*>{ Tray, FindTray, LensTray })
	{
		const FVector2D Home = Rest.Of(One);
		const double Side = 0.5 * (Screen.X - EvoCanvas::GetSize(One).X);
		EvoCanvas::Move(One, FVector2D(FMath::Max(FMath::Min(Home.X, Side - Corner), FMath::Min(Home.X, Margin - Side)), Home.Y));
	}
}

const UWidget* UEvoHUDWidget::GetOpenTray() const
{
	switch (Shelf)
	{
	case EEvoShelf::None: return nullptr;
	case EEvoShelf::Species: return FindTray;
	case EEvoShelf::Lenses: return LensTray;
	default: return Tray;
	}
}

void UEvoHUDWidget::PlaceWords(const FVector2D& Screen)
{
	const UWidget* Open = GetOpenTray();
	const TOptional<double> Year = Layer->GetYearLeft();
	const FBox2D Cards = RectOf(News);
	for (UWidget* Words : TArray<UWidget*>{ HintPill, StatusPill })
	{
		const FVector2D Size = Words->GetDesiredSize();
		FVector2D Place = Rest.Of(Words);
		// Above the bottom line, or above the tray.
		Place.Y -= Open ? EvoCanvas::GetSize(Open).Y : 0.;
		// The year ahead reaches low on the right, and so do the news sometimes: the words leave them their place.
		double Limit = Screen.X;
		if (Year.IsSet())
		{
			Limit = *Year - GapBeside;
		}
		else if (Cards.bIsValid && Cards.Max.Y > Screen.Y + Place.Y - Size.Y - 8.)
		{
			Limit = Cards.Min.X - GapBeside;
		}
		Place.X = FMath::Min(Place.X, Limit - 0.5 * (Screen.X + Size.X));
		EvoCanvas::Move(Words, Place);
	}
}

void UEvoHUDWidget::PlaceNews(const FVector2D& Screen)
{
	const FVector2D Home = Rest.Of(News);
	NewsTop = Home.Y;
	if (Banner->IsVisible() && !IsBusy())
	{
		// Under the announcement when a narrow screen brings them together.
		const FVector2D At = EvoCanvas::GetPlace(Banner), Size = Banner->GetDesiredSize();
		const double BannerRight = 0.5 * (Screen.X + Size.X) + At.X, NewsLeft = Screen.X + Home.X - News->GetWidth();
		if (BannerRight + GapBeside > NewsLeft)
		{
			NewsTop = FMath::Max(Home.Y, At.Y + Size.Y + GapAbove);
		}
	}
	// Folded, at the lowest: the cards of the tools and of the animals have the whole height above it.
	EvoCanvas::Move(News, FVector2D(Home.X, News->IsFolded() ? GetNewsFloor() - News->GetDesiredSize().Y : NewsTop));
}

double UEvoHUDWidget::GetNewsFloor() const
{
	const UWidget* Under = LensKey->HasAppeared() ? static_cast<const UWidget*>(LensKey) : MiniPlanet;
	return GetCachedGeometry().GetLocalSize().Y + Rest.Of(Under).Y - EvoCanvas::GetSize(Under).Y - GapAbove;
}

// ------------------------------------------------------------------------------------------------ Research

FText UEvoHUDWidget::DescribeNextMilestone() const
{
	const UEvoSimulation* Simulation = GetSimulation();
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

#undef LOCTEXT_NAMESPACE
