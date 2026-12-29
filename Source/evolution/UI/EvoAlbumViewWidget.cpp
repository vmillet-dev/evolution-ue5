// Evolution — the album.

#include "UI/EvoAlbumViewWidget.h"
#include "UI/EvoHUDWidget.h"
#include "UI/EvoIdButton.h"
#include "UI/EvoKeys.h"
#include "Narrative/EvoNames.h"
#include "UI/EvoPostcard.h"
#include "Narrative/EvoTell.h"
#include "UI/EvoUIStyle.h"
#include "Game/EvoPlayerController.h"
#include "Save/EvoAlbum.h"
#include "Save/EvoPlanetSubsystem.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Components/Button.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"

#define LOCTEXT_NAMESPACE "EvoAlbumView"

namespace EvoAlbumLayout
{
	/** Small pictures: from the edges, from the top, as wide as on the sheet of an animal, between two of them; their two lines; the lowest place they may reach. */
	constexpr float Edge = 40.f, Top = 128.f, Wide = 356.f, Gap = 14.f, Words = 62.f, Between = 20.f, Lowest = 1004.f, Shape = 16.f / 9.f;
	/** The large one: what the arrows take on each side, where it starts, what its orders take under it. */
	constexpr float Arrows = 104.f, High = 118.f, Orders = 94.f;
}

void UEvoAlbumViewWidget::NativeConstruct()
{
	FollowParent();
	for (int32 I = 0; I < MaxThumbs; ++I) { if (auto* One = Named<UEvoIdButton>(TEXT("Photo"), I)) { One->Id = I; One->OnPicked.AddUniqueDynamic(this, &ThisClass::HandlePhoto); } }
	ListBefore->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleListBefore);
	ListAfter->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleListAfter);
	LargeBefore->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleBefore);
	LargeAfter->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleAfter);
	LargeClose->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleClose);
	WhoButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleWho);
	FolderButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleFolder);
	DeleteButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleDelete);
	KeepButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleKeep);
	EraseButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleErase);
	WatchButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleWatch);
	if (!Night) { Night = EvoPostcard::MakeNight(); }
	FSlateBrush Dark = LargeNight->GetBrush();
	Dark.SetResourceObject(Night);
	LargeNight->SetBrush(Dark);
	Super::NativeConstruct();
}

// ------------------------------------------------------------------------------------------------ In and out

void UEvoAlbumViewWidget::Show(int32 Number, bool bInDirect)
{
	const UEvoAlbumSubsystem* Album = UEvoAlbumSubsystem::Get(this);
	const int32 Place = Album ? Album->GetPhotos().IndexOfByPredicate([Number](const FEvoPhotoCard& P) { return P.Number == Number; }) : INDEX_NONE;
	Shown = Place != INDEX_NONE ? Number : 0;
	bDirect = Shown > 0 && bInDirect;
	bAsking = bRefused = false;
	if (Place != INDEX_NONE) { Turned = Place / FMath::Max(Columns * Rows, 1); }
}

bool UEvoAlbumViewWidget::GoBack()
{
	if (bAsking) { bAsking = bRefused = false; return true; }
	if (Shown == 0) { return false; }
	const bool bWasDirect = bDirect;
	Show(0);
	return !bWasDirect;
}

void UEvoAlbumViewWidget::OnLeft()
{
	bAsking = bRefused = false;
	if (!bLeading) { Show(0); }
	bLeading = false;
}

UEvoAlbumViewWidget::ELead UEvoAlbumViewWidget::FindLead(const FEvoPhotoCard& Card, uint32& OutPlanet) const
{
	OutPlanet = 0;
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	const UEvoPlanetSubsystem* Planets = UEvoPlanetSubsystem::Get(this);
	if (!Simulation || !Simulation->HasWorld()) { return ELead::None; }
	if (Card.GameId == Simulation->GetSetup().GameId)
	{
		return IsKnown(*Simulation, Card) ? ELead::Animal : Card.Creature != INDEX_NONE && Simulation->FindSpecies(Card.SpeciesId) ? ELead::Species : ELead::None;
	}
	// A young planet may have had no entry of its own yet when the picture was taken: its game tells it too.
	for (const FEvoPlanetEntry* Entry : Planets ? Planets->GetPlanets() : TArray<const FEvoPlanetEntry*>())
	{
		if (Entry->Id != Card.Planet && Entry->Setup.GameId != Card.GameId && !Entry->Moments.ContainsByPredicate([&Card](const FEvoMomentCard& M) { return M.Setup.GameId == Card.GameId; })) { continue; }
		if (Entry == Planets->GetCurrent()) { return ELead::None; }
		OutPlanet = Entry->Id;
		return ELead::Planet;
	}
	return ELead::None;
}

void UEvoAlbumViewWidget::RunAction(FName Command, int32 Value)
{
	UEvoAlbumSubsystem* Album = UEvoAlbumSubsystem::Get(this);
	AEvoPlayerController* Controller = GetEvoController();
	UEvoHUDWidget* Hud = Controller ? Controller->GetHUDWidget() : nullptr;
	if (!Album) { return; }
	const TArray<FEvoPhotoCard>& All = Album->GetPhotos();
	const int32 Place = All.IndexOfByPredicate([this](const FEvoPhotoCard& P) { return P.Number == Shown; });
	if (Command == TEXT("Photo")) { if (Listed.IsValidIndex(Value)) { Show(Listed[Value]); } }
	else if (Command == TEXT("Turn")) { Turned = FMath::Clamp(Turned + Value, 0, GetNumPages() - 1); }
	else if (Command == TEXT("Next")) { if (All.IsValidIndex(Place) && All.IsValidIndex(Place + Value)) { Show(All[Place + Value].Number, bDirect); } }
	else if (Command == TEXT("Close"))
	{
		// As Escape: back to the album, or to where it was asked for.
		if (Hud && bDirect) { bAsking = false; Hud->CloseDialog(); return; }
		Show(0);
	}
	else if (Command == TEXT("Folder")) { Album->OpenFolder(); }
	else if (Command == TEXT("Watch")) { if (Hud) { Hud->ToggleObservation(); return; } }
	else if (Command == TEXT("Delete")) { bAsking = Shown > 0; bRefused = false; }
	else if (Command == TEXT("Keep")) { bAsking = bRefused = false; }
	else if (Command == TEXT("Erase") && bAsking && Place != INDEX_NONE)
	{
		// The one after it takes its place.
		bRefused = !Album->Delete(Shown);
		if (!bRefused) { Show(All.IsEmpty() ? 0 : All[FMath::Min(Place, All.Num() - 1)].Number, bDirect); }
	}
	else if (Command == TEXT("Who") && Hud && All.IsValidIndex(Place))
	{
		const FEvoPhotoCard Card = All[Place];
		uint32 Planet = 0;
		const ELead Lead = FindLead(Card, Planet);
		bLeading = Lead != ELead::None;
		// The observation it came from is over: the player goes and sees somebody.
		if (bLeading) { Hud->ForgetObservation(); }
		if (Lead == ELead::Animal) { Hud->ShowAnimal(Card.Creature); }
		else if (Lead == ELead::Species) { Hud->ShowSpecies(Card.SpeciesId); }
		else if (Lead == ELead::Planet) { Controller->OpenPlanets(Planet); }
		return;
	}
	RefreshNow();
}

// ------------------------------------------------------------------------------------------------ Whose they are

bool UEvoAlbumViewWidget::IsKnown(const UEvoSimulationSubsystem& Simulation, const FEvoPhotoCard& Card)
{
	if (Card.Creature == INDEX_NONE || Card.GameId != Simulation.GetSetup().GameId) { return false; }
	const FEvoLifeRegistry& Life = Simulation.GetLifeRegistry();
	const int32 Record = Life.Find(Card.Creature);
	// Born before the picture, and not dead yet.
	return Record != INDEX_NONE && Life.Born[Record] <= Card.Seconds + 1.f && (Life.Died[Record] < 0.f || Life.Died[Record] >= Card.Seconds - 1.f) && Card.Seconds <= Simulation.GetSimTime() + 1.f;
}

TArray<int32> UEvoAlbumViewWidget::FindOf(const UWidget& Context, int32 Creature, int32 Most)
{
	TArray<int32> Out;
	const UEvoAlbumSubsystem* Album = UEvoAlbumSubsystem::Get(&Context);
	const UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(&Context);
	if (!Album || !Simulation || !Simulation->HasWorld()) { return Out; }
	for (const FEvoPhotoCard& Card : Album->GetPhotos())
	{
		if (Out.Num() < Most && Card.Creature == Creature && IsKnown(*Simulation, Card)) { Out.Add(Card.Number); }
	}
	Out.Sort([Album](int32 A, int32 B) { const FEvoPhotoCard &One = *Album->Find(A), &Other = *Album->Find(B); return One.Seconds != Other.Seconds ? One.Seconds < Other.Seconds : A < B; });
	return Out;
}

void UEvoAlbumViewWidget::Fill(UImage& Image, UTexture2D* Picture, float Shape)
{
	Image.SetVisibility(Picture ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	if (!Picture) { return; }
	const float Own = float(Picture->GetSizeX()) / FMath::Max(Picture->GetSizeY(), 1);
	const FVector2f Part(FMath::Min(1.f, Shape / Own), FMath::Min(1.f, Own / Shape));
	FSlateBrush Brush = Image.GetBrush();
	Brush.SetResourceObject(Picture);
	Brush.SetUVRegion(FBox2f(0.5f * (FVector2f(1.f, 1.f) - Part), 0.5f * (FVector2f(1.f, 1.f) + Part)));
	Image.SetBrush(Brush);
}

// ------------------------------------------------------------------------------------------------ On the screen

int32 UEvoAlbumViewWidget::GetNumPages() const
{
	const UEvoAlbumSubsystem* Album = UEvoAlbumSubsystem::Get(this);
	return FMath::Max(1, FMath::DivideAndRoundUp(Album ? Album->GetPhotos().Num() : 0, Columns * Rows));
}

FText UEvoAlbumViewWidget::GetSummary() const
{
	const UEvoAlbumSubsystem* Album = UEvoAlbumSubsystem::Get(this);
	if (!Album || Album->GetPhotos().IsEmpty()) { return FText::GetEmpty(); }
	const int32 Num = Album->GetPhotos().Num();
	if (Shown > 0) { return FText::Format(LOCTEXT("PageOf", "{0} of {1}"), Album->GetPhotos().IndexOfByPredicate([this](const FEvoPhotoCard& P) { return P.Number == Shown; }) + 1, Num); }
	return Album->IsFull() ? FText::Format(LOCTEXT("FullAlbum", "{0} photographs, the album is full"), Num) : FText::Format(LOCTEXT("SomePhotos", "{0} {0}|plural(one=photograph,other=photographs)"), Num);
}

void UEvoAlbumViewWidget::NativeTick(const FGeometry& Geometry, float InDeltaTime)
{
	Super::NativeTick(Geometry, InDeltaTime);
	const FVector2D Now = Geometry.GetLocalSize();
	if (Now.X <= 1. || Now.Equals(Room, 0.5)) { return; }
	const int32 First = Turned * Columns * Rows;
	Room = Now;
	PlaceList();
	// The same first picture at the top left, whatever the shape of the screen.
	Turned = First / FMath::Max(Columns * Rows, 1);
	RefreshNow();
}

void UEvoAlbumViewWidget::PlaceList()
{
	using namespace EvoAlbumLayout;
	const float Across = float(Room.X) - 2.f * Edge;
	Columns = FMath::Clamp(FMath::RoundToInt((Across + Gap) / (Wide + Gap)), 2, MaxThumbs / 3);
	const float Width = (Across - Gap * (Columns - 1)) / Columns, Height = Width / Shape, Step = Height + Words + Between;
	Rows = FMath::Clamp(FMath::FloorToInt((Lowest - Top + Between) / Step), 1, 3);
	for (int32 I = 0; I < MaxThumbs; ++I)
	{
		auto* Box = Named<USizeBox>(TEXT("PhotoBox"), I);
		auto* Plate = Named<USizeBox>(TEXT("PhotoPlate"), I);
		auto* Place = Box ? Cast<UCanvasPanelSlot>(Box->Slot) : nullptr;
		if (!Place || !Plate) { continue; }
		Box->SetWidthOverride(Width);
		Box->SetHeightOverride(Height + Words);
		Plate->SetHeightOverride(Height);
		Place->SetPosition(FVector2D(Edge + (Width + Gap) * (I % Columns), Top + Step * (I / Columns)));
	}
}

void UEvoAlbumViewWidget::PlaceLarge(const FEvoPhotoCard& Card)
{
	using namespace EvoAlbumLayout;
	auto* Place = Cast<UCanvasPanelSlot>(LargeFrame->Slot);
	if (!Place || Room.X <= 1.) { return; }
	const FVector2D Most(Room.X - 2. * Arrows, Room.Y - High - Orders), Own(FMath::Max(Card.Width, 1), FMath::Max(Card.Height, 1));
	const FVector2D Size = Own * FMath::Min(Most.X / Own.X, Most.Y / Own.Y);
	Place->SetSize(Size);
	Place->SetPosition(FVector2D(0., High + 0.5 * (Most.Y - Size.Y)));
	// The same shares as on the postcard that is on the disk.
	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	const float Tall = float(Size.Y), Side = EvoPostcard::Margin * Tall, Wrap = float(Size.X) - 2.f * Side;
	LargeTitle->SetFont(Style.MakeFont(EvoPostcard::Title * Tall));
	LargeTitle->SetWrapTextAt(Wrap);
	LargeLine->SetFont(Style.MakeFont(EvoPostcard::Line * Tall));
	LargeLine->SetWrapTextAt(Wrap);
	if (auto* Foot = Cast<UOverlaySlot>(LargeWords->Slot)) { Foot->SetPadding(FMargin(Side, 0.f, 0.f, Side)); }
}

void UEvoAlbumViewWidget::Refresh()
{
	UEvoAlbumSubsystem* Album = UEvoAlbumSubsystem::Get(this);
	if (!Album) { return; }
	if (Shown > 0 && !Album->Find(Shown)) { Show(0); }
	const bool bNone = Album->GetPhotos().IsEmpty();
	SetShown(EmptyPart, bNone);
	SetShown(ListPart, !bNone && Shown == 0);
	SetShown(LargePart, Shown > 0);
	SetText(WatchKeyText, EvoKeys::Word(TEXT("Observe")));
	if (!bNone) { ShowList(*Album); }
	if (Shown > 0) { ShowLarge(*Album); }
}

void UEvoAlbumViewWidget::ShowList(UEvoAlbumSubsystem& Album)
{
	const TArray<FEvoPhotoCard>& All = Album.GetPhotos();
	const int32 PerPage = Columns * Rows, Pages = GetNumPages();
	Turned = FMath::Clamp(Turned, 0, Pages - 1);
	Listed.Reset();
	for (int32 I = Turned * PerPage; I < FMath::Min((Turned + 1) * PerPage, All.Num()); ++I) { Listed.Add(All[I].Number); }
	for (int32 I = 0; I < MaxThumbs; ++I)
	{
		SetShown(Named<UWidget>(TEXT("PhotoBox"), I), Listed.IsValidIndex(I));
		if (!Listed.IsValidIndex(I)) { continue; }
		const FEvoPhotoCard& Card = All[Turned * PerPage + I];
		if (UImage* Picture = Named<UImage>(TEXT("PhotoPicture"), I)) { Fill(*Picture, Album.GetPicture(Card.Number, false), EvoAlbumLayout::Shape); }
		SetText(Named<UTextBlock>(TEXT("PhotoTitle"), I), Card.Title);
		SetText(Named<UTextBlock>(TEXT("PhotoLine"), I), Card.Line);
	}
	SetShown(ListPager, Pages > 1);
	SetText(ListPage, FText::Format(LOCTEXT("PageOf", "{0} of {1}"), Turned + 1, Pages));
	ListBefore->SetIsEnabled(Turned > 0);
	ListAfter->SetIsEnabled(Turned < Pages - 1);
}

void UEvoAlbumViewWidget::ShowLarge(UEvoAlbumSubsystem& Album)
{
	const TArray<FEvoPhotoCard>& All = Album.GetPhotos();
	const int32 Place = All.IndexOfByPredicate([this](const FEvoPhotoCard& P) { return P.Number == Shown; });
	const FEvoPhotoCard& Card = All[Place];
	// The small one, stretched, for the few frames it takes to read the whole one.
	UTexture2D* Whole = Album.GetPicture(Shown, true);
	Fill(*LargePicture, Whole ? Whole : Album.GetPicture(Shown, false), float(Card.Width) / FMath::Max(Card.Height, 1));
	PlaceLarge(Card);
	SetText(LargeTitle, Card.Title);
	SetText(LargeLine, Card.Line);
	LargeBefore->SetIsEnabled(Place > 0);
	LargeAfter->SetIsEnabled(Place < All.Num() - 1);
	const FText When = EvoTell::AgoFrom(Card.TakenAt);
	SetText(WhereText, Card.PlanetName.IsEmpty() ? EvoTell::Capital(When) : FText::Format(LOCTEXT("PlanetAndWhen", "{0}, {1}"), Card.PlanetName, When));
	uint32 Planet = 0;
	const ELead Lead = FindLead(Card, Planet);
	SetShown(WhoPart, Lead != ELead::None);
	SetText(WhoText, FText::Format(LOCTEXT("SeeWho", "See {0}"), Lead == ELead::Animal ? EvoNames::Of(Card.Creature) : Lead == ELead::Species ? Card.Species : Card.PlanetName));
	SetShown(ActionPart, !bAsking);
	SetShown(QuestionPart, bAsking);
	SetText(QuestionText, bRefused ? LOCTEXT("NotErased", "This file could not be removed: is it open somewhere else?") : LOCTEXT("Sure", "Take it away for good, with its postcard?"));
}

bool UEvoAlbumViewWidget::ReadTip(const FVector2D& ScreenPoint, FEvoTip& OutTip, FGeometry& OutAnchor) const
{
	const UEvoAlbumSubsystem* Album = UEvoAlbumSubsystem::Get(this);
	if (!Album || Shown > 0 || Album->GetPhotos().IsEmpty()) { return false; }
	for (int32 I = 0; I < Listed.Num(); ++I)
	{
		const UWidget* Box = Named<UWidget>(TEXT("PhotoBox"), I);
		const FEvoPhotoCard* Card = IsUnder(Box, ScreenPoint) ? Album->Find(Listed[I]) : nullptr;
		if (!Card) { continue; }
		OutAnchor = Box->GetCachedGeometry();
		OutTip.Title = Card->PlanetName.IsEmpty() ? Card->Title : Card->PlanetName;
		OutTip.Body = EvoTell::Capital(EvoTell::AgoFrom(Card->TakenAt));
		OutTip.Note = LOCTEXT("OpensLarge", "A click shows it in large");
		return true;
	}
	return false;
}

#undef LOCTEXT_NAMESPACE
