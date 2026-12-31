// Evolution — "My planets".

#include "UI/EvoPlanetsPageWidget.h"
#include "Engine/Texture2D.h"
#include "UI/Kit/EvoPane.h"
#include "UI/Kit/EvoLayout.h"
#include "UI/Kit/EvoRows.h"
#include "Core/EvoOptions.h"
#include "UI/EvoFaceSubsystem.h"
#include "UI/EvoGlobeDisc.h"
#include "UI/Kit/EvoIdButton.h"
#include "UI/EvoPortraitDisc.h"
#include "Narrative/EvoTell.h"
#include "UI/EvoUIStyle.h"
#include "Simulation/EvoLevelDefinition.h"
#include "Save/EvoPlanetSubsystem.h"
#include "Simulation/EvoSimulation.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/EditableTextBox.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"

#define LOCTEXT_NAMESPACE "EvoPlanetsPage"

namespace EvoPlanetsWords
{
	static const UEvoLevelDefinition* LevelOf(const FEvoPlanetEntry& Entry) { return Cast<UEvoLevelDefinition>(Entry.Level.TryLoad()); }
	static FText Living(const FEvoMomentCard& Card) { return FText::Format(LOCTEXT("Living", "year {0}, {1} {1}|plural(one=inhabitant,other=inhabitants)"), Card.Year, Card.Individuals); }
	static bool Turns(const FEvoMomentCard& Card) { return Card.Kind == EEvoMomentKind::Auto || Card.Kind == EEvoMomentKind::Left; }
}

// ------------------------------------------------------------------------------------------------ One planet

void UEvoPlanetTileWidget::InitializeNativeClassData()
{
	EvoRows::MakePieces(*this, Button, Globe, NamePart, NameText, LineText, RenameButton, NameBox, PortraitPart);
}

void UEvoPlanetTileWidget::DeclareLayout(FEvoLayoutReader& Layout)
{
	Layout.Rows(GET_MEMBER_NAME_CHECKED(ThisClass, PortraitPart), 5, Portraits);
}

void UEvoPlanetTileWidget::Show(uint32 InPlanet, bool bInChosen, bool bInNaming)
{
	const bool bOther = Planet != InPlanet;
	if (bOther) { Longitude = float(InPlanet % 360u); }
	const bool bStartNaming = bInNaming && !bNaming;
	Planet = InPlanet;
	bChosen = bInChosen;
	bNaming = bInNaming;
	SetVisibility(Planet != 0 ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	RefreshNow();
	if (bStartNaming)
	{
		NameBox->SetText(NameText->GetText());
		NameBox->SetKeyboardFocus();
	}
}

bool UEvoPlanetTileWidget::IsDressed() const
{
	const UEvoPlanetSubsystem* Planets = UEvoPlanetSubsystem::Get(this);
	const FEvoPlanetEntry* Entry = Planets ? Planets->Find(Planet) : nullptr;
	UEvoFaceSubsystem* Faces = UEvoFaceSubsystem::Get(this);
	return !Entry || !Faces || !Entry->GetNewest() || Faces->IsReady(Planet, Entry->GetNewest()->Number);
}

void UEvoPlanetTileWidget::Refresh()
{
	const UEvoPlanetSubsystem* Planets = UEvoPlanetSubsystem::Get(this);
	UEvoFaceSubsystem* Faces = UEvoFaceSubsystem::Get(this);
	const FEvoPlanetEntry* Entry = Planets ? Planets->Find(Planet) : nullptr;
	const FEvoMomentCard* Last = Entry ? Entry->GetNewest() : nullptr;
	if (!Last || !Faces) { return; }
	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	Globe->SetRing(bChosen ? 2.f : 1.f, bChosen ? 5.f : 0.f, bChosen ? Style.Ivory : Style.Line);
	Globe->SetDiameter(bChosen ? ChosenDiameter : OtherDiameter);
	Globe->SetMap(Faces->GetGlobe(Planet, Last->Number));
	SetText(NameText, UEvoPlanetsPageWidget::NameOf(*Planets, *Entry));
	if (bDressedChosen != bChosen || !bDressed)
	{
		bDressed = true;
		bDressedChosen = bChosen;
		NameText->SetFont(bChosen ? Style.MakeReadingFont(32.f, EEvoFontWeight::Medium) : Style.MakeReadingFont(26.f));
	}
	SetText(LineText, Entry->IsTrashed() ? FText::Format(LOCTEXT("Leaves", "leaves in {0} {0}|plural(one=day,other=days)"), FMath::Max(1, EvoRetention::TrashDays - FMath::FloorToInt32((FDateTime::UtcNow() - Entry->TrashedAt).GetTotalDays())))
		: UEvoPlanetsPageWidget::AgeOf(*Entry));
	SetShown(NamePart, !bNaming);
	NameBox->SetVisibility(bNaming ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	RenameButton->SetVisibility(bChosen && !Entry->IsTrashed() ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	const TArray<FEvoFaceForm>& Animals = Faces->GetAnimals(Planet, Last->Number);
	for (int32 I = 0; I < 5; ++I)
	{
		UEvoPortraitDisc* Disc = Portraits[I];
		if (!Disc) { continue; }
		Disc->SetVisibility(Animals.IsValidIndex(I) ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		if (Animals.IsValidIndex(I)) { Disc->ShowForm(Animals[I].Form); }
	}
}

void UEvoPlanetTileWidget::NativeTick(const FGeometry& Geometry, float InDeltaTime)
{
	Super::NativeTick(Geometry, InDeltaTime);
	if (Planet == 0) { return; }
	Longitude = FMath::Fmod(Longitude + (bChosen ? 7.f : 3.f) * FMath::Min(InDeltaTime, 0.1f), 360.f);
	Globe->SetView(Longitude, 16.f);
}

// ------------------------------------------------------------------------------------------------ Words

TArray<FName> UEvoPlanetsPageWidget::GetSigns()
{
	return { TEXT("Young"), TEXT("Research"), TEXT("Night"), TEXT("Wings"), TEXT("Play"), TEXT("Hourglass"), TEXT("Star"), TEXT("Sun"), TEXT("Sea"), TEXT("Undo"), TEXT("Heart"), TEXT("Globe") };
}

void UEvoPlanetsPageWidget::DeclareLayout(FEvoLayoutReader& Layout)
{
	Layout.Rows(GET_MEMBER_NAME_CHECKED(ThisClass, LineArea), MaxMarks, MarkRows);
	// At least one place for a planet, wherever the designer puts it.
	Layout.Rows(NAME_None, 1, TileWidgets);
}

void UEvoPlanetsPageWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	Tiles = TileWidgets.Num();
}

FText UEvoPlanetsPageWidget::NameOf(const UEvoPlanetSubsystem& Planets, const FEvoPlanetEntry& Entry)
{
	const UEvoLevelDefinition* Level = Entry.Name.IsEmpty() ? EvoPlanetsWords::LevelOf(Entry) : nullptr;
	return Level && Level->Challenge.bEnabled ? Level->Title : Planets.GetName(Entry);
}

FText UEvoPlanetsPageWidget::AgeOf(const FEvoPlanetEntry& Entry)
{
	const FEvoMomentCard* Last = Entry.GetNewest();
	if (!Last) { return FText::GetEmpty(); }
	const UEvoLevelDefinition* Level = EvoPlanetsWords::LevelOf(Entry);
	if (!Level || !Level->Challenge.bEnabled) { return EvoPlanetsWords::Living(*Last); }
	const int32 Minutes = FMath::RoundToInt32((Last->Setup.Outcome == EEvoGameOutcome::Running ? Last->Seconds : Last->Setup.EndTime) / 60.f);
	return FText::Format(Last->Setup.Outcome == EEvoGameOutcome::Won ? LOCTEXT("ChallengeWon", "challenge won in {0} {0}|plural(one=minute,other=minutes)")
		: Last->Setup.Outcome == EEvoGameOutcome::Lost ? LOCTEXT("ChallengeLost", "challenge lost after {0} {0}|plural(one=minute,other=minutes)") : LOCTEXT("Challenge", "challenge, {0} {0}|plural(one=minute,other=minutes)"), Minutes);
}

FText UEvoPlanetsPageWidget::Tell(const FEvoMomentCard& Card)
{
	switch (Card.Kind)
	{
	case EEvoMomentKind::Born: case EEvoMomentKind::First: case EEvoMomentKind::Era: case EEvoMomentKind::BeforeCold: return EvoTell::Capital(Card.Word);
	case EEvoMomentKind::BeforeChange: return LOCTEXT("BeforeChange", "Before the change");
	case EEvoMomentKind::BeforeRestart: return LOCTEXT("BeforeRestart", "Before starting again");
	case EEvoMomentKind::BeforeReturn: return LOCTEXT("BeforeReturn", "Before going back");
	case EEvoMomentKind::Imported: return LOCTEXT("Imported", "Your former game");
	default: return EvoTell::Capital(EvoTell::AgoFrom(Card.SavedAt));
	}
}

// ------------------------------------------------------------------------------------------------ The page

void UEvoPlanetsPageWidget::NativeConstruct()
{
	for (int32 I = 0; I < TileWidgets.Num(); ++I)
	{
		UEvoPlanetTileWidget* Tile = TileWidgets[I];
		Tile->FollowParent();
		Tile->GetButton()->Id = I;
		Tile->GetButton()->OnPicked.AddUniqueDynamic(this, &ThisClass::HandleTile);
		Tile->GetRenameButton()->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleRename);
		Tile->GetNameBox()->OnTextCommitted.AddUniqueDynamic(this, &ThisClass::HandleNamed);
	}
	for (int32 I = 0; I < MaxMarks; ++I)
	{
		MarkRows[I]->Button->Id = I;
		MarkRows[I]->Button->OnPicked.AddUniqueDynamic(this, &ThisClass::HandleMark);
	}
	EarlierButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleEarlier);
	LaterButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleLater);
	GoButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleGo);
	CopyButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleCopy);
	DeleteButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleDelete);
	KeepButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleKeep);
	TakeButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleTake);
	PutBackButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandlePutBack);
	UndoButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandlePutBack);
	TrashButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleTrash);
	Super::NativeConstruct();
}

uint32 UEvoPlanetsPageWidget::GetPlayed() const
{
	const UEvoPlanetSubsystem* Planets = UEvoPlanetSubsystem::Get(this);
	return !IsInMenu() && Planets && Planets->CanKeep(this) && Planets->GetCurrent() ? Planets->GetCurrent()->Id : 0;
}

TArray<uint32> UEvoPlanetsPageWidget::GetList() const
{
	TArray<uint32> Out;
	if (const UEvoPlanetSubsystem* Planets = UEvoPlanetSubsystem::Get(this)) { for (const FEvoPlanetEntry* P : Planets->GetPlanets(bTrash)) { Out.Add(P->Id); } }
	// The one being played comes first, whatever was kept since.
	const uint32 Played = GetPlayed();
	if (Out.Remove(Played) > 0) { Out.Insert(Played, 0); }
	return Out;
}

int32 UEvoPlanetsPageWidget::CountTiles() const
{
	const float Width = GetCachedGeometry().GetLocalSize().X;
	return Width < 100.f ? TileWidgets.Num() : FMath::Clamp(FMath::FloorToInt32((Width - 36.f) / 460.f), 1, TileWidgets.Num());
}

void UEvoPlanetsPageWidget::OnOpened()
{
	bAsking = bTrash = bNaming = false;
	Removed = 0;
	First = 0;
	SetText(StatusText, FText::GetEmpty());
	const TArray<uint32> List = GetList();
	Choose(List.IsEmpty() ? 0 : List[0]);
}

void UEvoPlanetsPageWidget::OnClosed() { EndNaming(); }

void UEvoPlanetsPageWidget::Choose(uint32 Planet)
{
	EndNaming();
	Chosen = Planet;
	const UEvoPlanetSubsystem* Planets = UEvoPlanetSubsystem::Get(this);
	const FEvoPlanetEntry* Entry = Planets ? Planets->Find(Planet) : nullptr;
	Moment = Entry && Planet == GetPlayed() ? FEvoWayBack::Now : Entry && Entry->GetNewest() ? Entry->GetNewest()->Number : FEvoWayBack::FirstDay;
	const int32 At = GetList().Find(Planet);
	if (At != INDEX_NONE) { First = FMath::Clamp(First, FMath::Max(0, At - Tiles + 1), At); }
	if (IsOpen()) { RefreshNow(); }
}

void UEvoPlanetsPageWidget::ChooseMoment(int32 Number)
{
	Moment = Number;
	RefreshNow();
}

void UEvoPlanetsPageWidget::Say(const FText& Text, bool bFailed)
{
	SetText(StatusText, Text);
	EvoKit::SetTone(StatusText, bFailed ? EEvoTone::Ember : EEvoTone::Ivory);
	SaidAt = FPlatformTime::Seconds();
}

void UEvoPlanetsPageWidget::Refresh()
{
	const UEvoPlanetSubsystem* Planets = UEvoPlanetSubsystem::Get(this);
	if (!IsOpen() || !Planets) { return; }
	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	const TArray<uint32> List = GetList();
	const int32 Away = Planets->GetPlanets(true).Num();
	Tiles = CountTiles();
	if (!List.Contains(Chosen)) { Chosen = List.IsEmpty() ? 0 : List[0]; Moment = 0; if (Chosen != 0) { Choose(Chosen); return; } }
	First = FMath::Clamp(First, 0, FMath::Max(0, List.Num() - Tiles));
	for (int32 I = 0; I < TileWidgets.Num(); ++I)
	{
		const uint32 Who = I < Tiles && List.IsValidIndex(First + I) ? List[First + I] : 0;
		TileWidgets[I]->Show(Who, Who != 0 && Who == Chosen, bNaming && Who == Chosen);
	}
	EarlierButton->SetVisibility(First > 0 ? ESlateVisibility::Visible : ESlateVisibility::Hidden);
	LaterButton->SetVisibility(First + Tiles < List.Num() ? ESlateVisibility::Visible : ESlateVisibility::Hidden);

	SetText(TitleText, bTrash ? LOCTEXT("TrashTitle", "Taken away") : LOCTEXT("Title", "My planets"));
	SetText(BackText, WayBack);
	SetText(EmptyText, LOCTEXT("Empty", "No planet is kept yet. The one you play keeps itself every two minutes."));
	EmptyText->SetVisibility(List.IsEmpty() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	SetText(TrashText, bTrash ? LOCTEXT("BackToKept", "Back to my planets") : FText::Format(LOCTEXT("TrashCount", "Taken away: {0}"), Away));
	SetShown(TrashButton, bTrash || Away > 0);
	const bool bUndo = Removed != 0 && Planets->Find(Removed) && Planets->Find(Removed)->IsTrashed() && !bTrash;
	SetShown(UndoPart, bUndo);
	if (!bUndo) { Removed = 0; }
	if (!StatusText->GetText().IsEmpty() && !bUndo && FPlatformTime::Seconds() - SaidAt > 9.) { SetText(StatusText, FText::GetEmpty()); }

	const FEvoPlanetEntry* Entry = Planets->Find(Chosen);
	SetShown(LinePane, Entry != nullptr);
	SetShown(QuestionPart, bAsking);
	if (!Entry) { return; }
	const bool bPlayed = Chosen == GetPlayed();
	SetShown(KeptOrders, !bTrash);
	SetShown(TrashOrders, bTrash);
	SetText(LineTitle, bTrash ? LOCTEXT("TrashedLine", "Its moments") : LOCTEXT("LineTitle", "Go back in time"));

	// ---- The line: its first day, what it was kept for, now
	const float Room = LineArea->GetCachedGeometry().GetLocalSize().X;
	const UEvoLevelDefinition* Level = EvoPlanetsWords::LevelOf(*Entry);
	const FEvoMomentCard* Newest = Entry->GetNewest();
	// All of them, always: one that is not shown could never be gone back to.
	Marks.Reset();
	if (Level) { Marks.Add(FEvoWayBack::FirstDay); }
	for (const FEvoMomentCard& M : Entry->Moments) { if (Marks.Num() < MaxMarks - 1) { Marks.Add(M.Number); } }
	if (bPlayed) { Marks.Add(FEvoWayBack::Now); }
	if (!Marks.Contains(Moment)) { Moment = Marks.IsEmpty() ? 0 : Marks.Last(); }
	for (int32 I = 0; I < MaxMarks; ++I)
	{
		SetShown(MarkRows[I], Marks.IsValidIndex(I));
		MarkRows[I]->Button->SetVisibility(bTrash ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Visible);
		if (!Marks.IsValidIndex(I)) { continue; }
		const FEvoMomentCard* Card = Entry->FindMoment(Marks[I]);
		const bool bNow = Marks[I] == FEvoWayBack::Now || (!bPlayed && Card == Newest), bOn = Marks[I] == Moment;
		SetText(MarkRows[I]->TitleText, bNow ? LOCTEXT("Now", "Now") : Card ? Tell(*Card) : LOCTEXT("FirstDay", "First day"));
		if (UTextBlock* Word = MarkRows[I]->TitleText) { EvoKit::SetTone(Word, bOn ? EEvoTone::Ivory : EEvoTone::Quiet); }
		const FName Icon = bNow ? FName(TEXT("Play")) : !Card ? FName(TEXT("Young")) : !Card->Sign.IsNone() ? Card->Sign : Card->Kind == EEvoMomentKind::Kept ? FName(TEXT("Star")) : Card->Kind == EEvoMomentKind::Imported ? FName(TEXT("Heart"))
			: Card->Kind == EEvoMomentKind::BeforeChange ? FName(TEXT("Sea")) : FEvoPlanetEntry::IsBefore(Card->Kind) ? FName(TEXT("Undo")) : FName(TEXT("Hourglass"));
		if (UImage* Sign = MarkRows[I]->Sign)
		{
			UTexture2D* Picture = Style.FindSign(Icon);
			if (Sign->GetBrush().GetResourceObject() != Picture) { FSlateBrush Brush = Sign->GetBrush(); Brush.SetResourceObject(Picture); Sign->SetBrush(Brush); }
			EvoKit::SetTone(Sign, bOn ? EEvoTone::Night : EEvoTone::Ivory);
		}
		if (UEvoPane* Disc = Cast<UEvoPane>(MarkRows[I]->Disc)) { Disc->SetShape(FEvoShape(bOn ? EEvoTone::Ivory : EEvoTone::Night, 1.f, 24.f, EEvoTone::Ivory, bOn ? 1.f : 0.75f, 1.5f)); }
	}
	LayLine(Room);

	// ---- What is chosen
	const FEvoMomentCard* Card = Entry->FindMoment(Moment);
	const FText Facts = Moment == FEvoWayBack::FirstDay ? LOCTEXT("FirstDayFacts", "The same planet, the same first animals, another story.")
		: Moment == FEvoWayBack::Now && Newest ? FText::Format(LOCTEXT("NowFacts", "The world you are playing. Kept {0}."), EvoTell::AgoFrom(Newest->SavedAt))
		: Card ? FText::Format(LOCTEXT("MomentFacts", "{0}, {1} species. Kept {2}."), EvoTell::Capital(EvoPlanetsWords::Living(*Card)), Card->Species, EvoTell::AgoFrom(Card->SavedAt)) : FText::GetEmpty();
	SetText(FactsText, Level ? Facts : LOCTEXT("NoLevel", "The world this planet was made from no longer exists."));
	SetText(GoText, Moment == FEvoWayBack::Now ? LOCTEXT("GoOn", "Go on") : Moment == FEvoWayBack::FirstDay ? LOCTEXT("StartHere", "Start again") : LOCTEXT("ResumeHere", "Resume here"));
	GoButton->SetIsEnabled(Level != nullptr);
	CopyButton->SetIsEnabled(Card != nullptr);
	// The world on the screen cannot leave from under the player.
	DeleteButton->SetIsEnabled(!bPlayed);
	if (bAsking)
	{
		SetText(QuestionTitle, FText::Format(LOCTEXT("DeleteTitle", "Take {0} away?"), NameOf(*Planets, *Entry)));
		SetText(QuestionText, FText::Format(LOCTEXT("DeleteText", "It stays for {0} days under “Taken away”, on this page, where it can be put back."), EvoRetention::TrashDays));
	}
}

void UEvoPlanetsPageWidget::LayLine(float Width)
{
	const int32 N = Marks.Num();
	if (Width < 100.f || N == 0) { return; }
	constexpr float Widest = 174.f;
	// Too close for a word each: the ends come nearer to the edges, and only the one chosen has its word.
	const bool bClose = N > 1 && (Width - Widest) / (N - 1) < (UEvoOptions::Values().bLargeText ? 126.f : 114.f);
	const float Side = bClose ? 56.f : Widest, Step = N > 1 ? (Width - Side) / (N - 1) : 0.f, Each = N > 1 ? FMath::Min(Side, Step - 6.f) : Side;
	SetShown(CloseText, bClose);
	for (int32 I = 0; I < N; ++I)
	{
		auto* Frame = Cast<UCanvasPanelSlot>(MarkRows[I]->Slot);
		if (!Frame) { continue; }
		// The last one at the end of the line, as on a road.
		const float Centre = Width - 0.5f * Side - Step * (N - 1 - I);
		Frame->SetPosition(FVector2D(Centre - 0.5f * Each, Frame->GetPosition().Y));
		Frame->SetSize(FVector2D(Each, Frame->GetSize().Y));
		UTextBlock* Word = MarkRows[I]->TitleText;
		if (!Word) { continue; }
		Word->SetWrapTextAt(Each - 8.f);
		SetShown(Word, !bClose);
		if (!bClose || Marks[I] != Moment) { continue; }
		SetText(CloseText, Word->GetText());
		const float Half = 0.5f * CloseText->GetDesiredSize().X;
		if (auto* Under = Cast<UCanvasPanelSlot>(CloseText->Slot)) { Under->SetPosition(FVector2D(FMath::Clamp(Centre, Half, FMath::Max(Half, Width - Half)), Under->GetPosition().Y)); }
	}
	if (auto* Frame = Cast<UCanvasPanelSlot>(LineBar->Slot))
	{
		Frame->SetPosition(FVector2D(Width - 0.5f * Side - Step * (N - 1), Frame->GetPosition().Y));
		Frame->SetSize(FVector2D(Step * (N - 1), Frame->GetSize().Y));
	}
}

void UEvoPlanetsPageWidget::NativeTick(const FGeometry& Geometry, float InDeltaTime)
{
	Super::NativeTick(Geometry, InDeltaTime);
	if (IsOpen() && CountTiles() != Tiles) { RefreshNow(); }
}

// ------------------------------------------------------------------------------------------------ Gestures

bool UEvoPlanetsPageWidget::GoBack()
{
	if (bNaming) { EndNaming(); RefreshNow(); return true; }
	if (bAsking) { Ask(false); return true; }
	if (bTrash) { HandleTrash(); return true; }
	return false;
}

void UEvoPlanetsPageWidget::Turn(int32 Step)
{
	First += Step * Tiles;
	EndNaming();
	const TArray<uint32> List = GetList();
	First = FMath::Clamp(First, 0, FMath::Max(0, List.Num() - Tiles));
	// The one chosen stays under the eyes.
	if (const int32 At = List.Find(Chosen); At < First || At >= First + Tiles) { if (List.IsValidIndex(First)) { Choose(List[First]); return; } }
	RefreshNow();
}

void UEvoPlanetsPageWidget::HandleTile(int32 Index)
{
	const uint32 Planet = TileWidgets[Index]->GetPlanet();
	if (Planet != 0 && Planet != Chosen) { Choose(Planet); }
}

void UEvoPlanetsPageWidget::HandleMark(int32 Index) { if (Marks.IsValidIndex(Index)) { ChooseMoment(Marks[Index]); } }

void UEvoPlanetsPageWidget::HandleGo()
{
	EndNaming();
	if (OnGo && Chosen != 0) { FEvoWayBack Way; Way.Planet = Chosen; Way.Moment = Moment; OnGo(Way); }
}

void UEvoPlanetsPageWidget::HandleCopy()
{
	UEvoPlanetSubsystem* Planets = UEvoPlanetSubsystem::Get(this);
	const uint32 Made = Planets && Moment > 0 ? Planets->Copy(Chosen, Moment) : 0;
	if (Made != 0) { Say(FText::Format(LOCTEXT("Copied", "{0} is a planet of its own from now on."), Planets->GetName(*Planets->Find(Made))), false); Choose(Made); }
	else { Say(FText::Format(LOCTEXT("CopyRefused", "{0} Nothing was copied."), Planets ? Planets->GetRefusal() : FText::GetEmpty()), true); }
}

void UEvoPlanetsPageWidget::Ask(bool bAsked)
{
	bAsking = bAsked;
	RefreshNow();
}

void UEvoPlanetsPageWidget::HandleDelete() { EndNaming(); if (Chosen != 0 && Chosen != GetPlayed()) { Ask(true); } }
void UEvoPlanetsPageWidget::HandleKeep() { Ask(false); }

void UEvoPlanetsPageWidget::HandleTake()
{
	UEvoPlanetSubsystem* Planets = UEvoPlanetSubsystem::Get(this);
	const FEvoPlanetEntry* Entry = Planets ? Planets->Find(Chosen) : nullptr;
	bAsking = false;
	if (!Entry) { return; }
	const FText Name = NameOf(*Planets, *Entry);
	const uint32 Gone = Chosen;
	const int32 At = GetList().Find(Chosen);
	if (Planets->Trash(Gone))
	{
		Removed = Gone;
		Say(FText::Format(LOCTEXT("TakenAway", "{0} is taken away."), Name), false);
		const TArray<uint32> List = GetList();
		Choose(List.IsEmpty() ? 0 : List[FMath::Clamp(At, 0, List.Num() - 1)]);
	}
	else { Say(FText::Format(LOCTEXT("TakeRefused", "{0} Nothing was deleted."), Planets->GetRefusal()), true); }
	RefreshNow();
}

void UEvoPlanetsPageWidget::HandlePutBack()
{
	UEvoPlanetSubsystem* Planets = UEvoPlanetSubsystem::Get(this);
	const uint32 Who = bTrash ? Chosen : Removed;
	if (!Planets || !Planets->Find(Who)) { return; }
	if (!Planets->Restore(Who))
	{
		Say(FText::Format(LOCTEXT("RestoreRefused", "{0} The planet is still among the deleted ones."), Planets->GetRefusal()), true);
		RefreshNow();
		return;
	}
	Removed = 0;
	bTrash = false;
	Say(FText::Format(LOCTEXT("Restored", "{0} is back."), NameOf(*Planets, *Planets->Find(Who))), false);
	Choose(Who);
	RefreshNow();
}

void UEvoPlanetsPageWidget::HandleTrash()
{
	bTrash = !bTrash;
	First = 0;
	const TArray<uint32> List = GetList();
	Choose(List.IsEmpty() ? 0 : List[0]);
	RefreshNow();
}

void UEvoPlanetsPageWidget::HandleRename()
{
	bNaming = Chosen != 0 && !bTrash;
	RefreshNow();
}

void UEvoPlanetsPageWidget::HandleNamed(const FText& Text, ETextCommit::Type Method)
{
	if (!bNaming) { return; }
	if (UEvoPlanetSubsystem* Planets = UEvoPlanetSubsystem::Get(this); Planets && Method != ETextCommit::OnCleared && !Text.IsEmptyOrWhitespace())
	{
		// Its own name, typed again or left as it was, is not a chosen one: it goes on following the language.
		const FEvoPlanetEntry* Entry = Planets->Find(Chosen);
		if (Entry && !Text.ToString().TrimStartAndEnd().Equals(NameOf(*Planets, *Entry).ToString()) && !Planets->NamePlanet(Chosen, Text.ToString()))
		{
			Say(FText::Format(LOCTEXT("NameRefused", "{0} The name has not changed."), Planets->GetRefusal()), true);
		}
	}
	EndNaming();
	RefreshNow();
}

void UEvoPlanetsPageWidget::EndNaming()
{
	if (bNaming && IsOpen()) { TakeFocus(); }
	bNaming = false;
}

#undef LOCTEXT_NAMESPACE
