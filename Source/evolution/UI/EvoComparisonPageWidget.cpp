// Evolution — page of the comparison.

#include "UI/EvoComparisonPageWidget.h"
#include "UI/EvoHUDWidget.h"
#include "UI/EvoPortraitDisc.h"
#include "UI/EvoTrack.h"
#include "UI/EvoUIStyle.h"
#include "Core/EvoPhotoSubsystem.h"
#include "Core/EvoPlayerController.h"
#include "Creatures/EvoCreatureRendererComponent.h"
#include "Creatures/EvoPortraitSubsystem.h"
#include "Planet/EvoPlanet.h"
#include "Powers/EvoPowerAction.h"
#include "Powers/EvoPowerDefinition.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"

#define LOCTEXT_NAMESPACE "EvoCompare"

void UEvoComparisonPageWidget::NativeConstruct()
{
	FoldButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleFold);
	KeepButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleKeep);
	SettleButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleSettle);
	SeeAButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleSeeA);
	SeeBButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleSeeB);
	const FVector2f Stops[] = { { 0.f, 0.72f }, { 0.42f, 0.1f }, { 1.f, 0.55f } };
	FSlateBrush Brush;
	Brush.SetResourceObject(MakeFade(UEvoUIStyle::Get().Night, Stops));
	Shade->SetBrush(Brush);
	for (UWidget* Picture : { PictureA.Get(), PictureB.Get() }) { Picture->SetRenderOpacity(0.f); }
	Super::NativeConstruct();
}

FText UEvoComparisonPageWidget::GetPageName() const { return LOCTEXT("CompareName", "The comparison"); }

float UEvoComparisonPageWidget::GetBannerTop() const
{
	const UWidget* Top = Named<UWidget>(TEXT("TopFrame"));
	return 48.f + (Top ? float(Top->GetDesiredSize().Y) : 160.f) + 20.f;
}

void UEvoComparisonPageWidget::Show(int32 SpeciesId)
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	if (!Simulation || !Simulation->FindSpecies(SpeciesId)) { return; }
	Species = SpeciesId;
	bUnfolded = false;
	Kept.Reset();
	Clock = 0.;
	Shown[0] = Shown[1] = INDEX_NONE;
	Seen[0] = Seen[1] = EPicture::None;
	Open();
}

void UEvoComparisonPageWidget::OnClosed()
{
	// The camera of the player comes back at once, and the pictures are let go.
	++Round;
	if (UEvoPhotoSubsystem* Photos = UEvoPhotoSubsystem::Get(this)) { Photos->Cancel(); }
	Seen[0] = Seen[1] = EPicture::None;
	Shown[0] = Shown[1] = INDEX_NONE;
}

bool UEvoComparisonPageWidget::GoBack()
{
	if (!bUnfolded) { return false; }
	HandleFold();
	return true;
}

void UEvoComparisonPageWidget::HandleFold()
{
	bUnfolded = !bUnfolded;
	RefreshNow();
}

void UEvoComparisonPageWidget::Refresh()
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	const FEvoSpecies* S = Simulation && Simulation->HasWorld() ? Simulation->FindSpecies(Species) : nullptr;
	if (!IsOpen() || !S) { return; }
	// Every animal is read again: once a second is enough.
	const double Now = FPlatformTime::Seconds();
	if (Now - Clock >= 1.)
	{
		Clock = Now;
		bReady = EvoCompareTell::Read(*Simulation, Species, Reading);
		if (!bReady) { bUnfolded = false; }
	}
	if (S->bExtinct) { Portrait->ShowForm(FEvoForm(S->Archetype, S->TypeSpecimen.CreatureId != INDEX_NONE ? S->TypeSpecimen.Genome : S->FounderGenome)); }
	else { Portrait->ShowSpecies(Species); }
	Portrait->SetGone(S->bExtinct);
	SetShown(ReadyPart, bReady);
	SetShown(EmptyPart, !bReady);
	SetShown(Cover, bReady);
	const AEvoPlayerController* Controller = GetEvoController();
	SetShown(BackButton ? BackButton->GetParent() : nullptr, Controller && Controller->GetHUDWidget() && Controller->GetHUDWidget()->HasWayBack());
	if (bReady) { ReadPair(); TakePictures(); }
	else { ReadOffer(); }
}

void UEvoComparisonPageWidget::ReadPair()
{
	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	SetText(HeadlineText, Reading.Headline);
	SetText(StoryText, Reading.Story);
	const FEvoPopulationGroup* Groups[2] = { &Reading.Pair.A, &Reading.Pair.B };
	for (int32 K = 0; K < 2; ++K)
	{
		// Where the letter leads: to those who live there, otherwise to the place itself.
		Places[K] = Groups[K]->CrowdCell != INDEX_NONE ? Groups[K]->CrowdCell : Groups[K]->HomeCell;
		SetText(Named<UTextBlock>(TEXT("PlaceName"), K), Reading.Names[K]);
		SetText(Named<UTextBlock>(TEXT("PlaceUnder"), K), Reading.Under[K]);
		SetText(Named<UTextBlock>(TEXT("SideName"), K), Reading.Names[K]);
		SetShown(Named<UWidget>(TEXT("SideBox"), K), bUnfolded);
		SetShown(Named<UWidget>(TEXT("PlaceBox"), K), !bUnfolded);
	}
	SetText(SinceText, Reading.Seconds <= 0.f ? FText::GetEmpty() : Reading.Seconds < 90.f ? FText::Format(LOCTEXT("SinceSeconds", "After {0} seconds"), FText::AsNumber(FMath::RoundToInt(Reading.Seconds)))
		: FText::Format(LOCTEXT("SinceMinutes", "After {0} minutes"), FText::AsNumber(FMath::RoundToInt(Reading.Seconds / 60.f))));

	// ---- The lines: those that say something, never fewer than three; all of them when unfolded
	const int32 All = FMath::Min(Reading.Lines.Num(), MaxLines);
	const int32 Few = FMath::Clamp(Reading.NumClear, FMath::Min(3, All), FMath::Min(MostShown, All));
	NumShown = bUnfolded ? All : Few;
	auto Say = [&](UTextBlock* Text, const FText& Value, bool bStrong)
	{
		if (!Text) { return; }
		SetText(Text, Value);
		Text->SetColorAndOpacity(FSlateColor(bStrong ? Style.Ivory : Style.Quiet));
		FSlateFontInfo Font = Text->GetFont();
		const FName Face = bStrong ? TEXT("Medium") : TEXT("Regular");
		if (Font.TypefaceFontName != Face) { Font.TypefaceFontName = Face; Text->SetFont(Font); }
	};
	for (int32 I = 0; I < MaxLines; ++I)
	{
		SetShown(Named<UWidget>(TEXT("LineBox"), I), I < NumShown);
		if (I >= NumShown) { continue; }
		const FEvoGapLine& L = Reading.Lines[I];
		SetText(Named<UTextBlock>(TEXT("LineName"), I), L.Name);
		Say(Named<UTextBlock>(TEXT("LineA"), I), L.Texts[0], L.Side == 0);
		Say(Named<UTextBlock>(TEXT("LineB"), I), L.Texts[1], L.Side == 1);
		// From the names outwards, on the side the line favours.
		if (UEvoTrack* Bar = Named<UEvoTrack>(TEXT("BarA"), I)) { Bar->SetRange(L.Side == 0 ? 1.f - L.Gap : 1.f, 1.f); }
		if (UEvoTrack* Bar = Named<UEvoTrack>(TEXT("BarB"), I)) { Bar->SetRange(0.f, L.Side == 1 ? L.Gap : 0.f); }
	}
	const int32 Rest = All - Few;
	SetShown(FoldButton->GetParent(), Rest > 0);
	SetText(FoldText, bUnfolded ? LOCTEXT("Fold", "Show less") : Reading.NumClear <= Few ? FText::Format(LOCTEXT("RestSame", "{0} {0}|plural(one=line,other=lines) almost the same"), Rest) : FText::Format(LOCTEXT("RestMore", "{0} more {0}|plural(one=line,other=lines)"), Rest));
	const bool bKept = !Kept.IsEmpty() && Kept == Reading.Headline.ToString();
	KeepButton->SetIsEnabled(!bKept);
	SetText(KeepText, bKept ? LOCTEXT("Kept", "Kept in the chronicle") : LOCTEXT("Keep", "Keep this result"));
}

// ------------------------------------------------------------------------------------------------ The two places

void UEvoComparisonPageWidget::TakePictures()
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	const AEvoPlayerController* Controller = GetEvoController();
	const AEvoPlanet* Planet = Controller ? Controller->GetPlanet() : nullptr;
	UEvoPhotoSubsystem* Photos = UEvoPhotoSubsystem::Get(this);
	if (!Planet || !Photos || !Planet->GetGrid()) { return; }
	const FEvoPopulationGroup* Groups[2] = { &Reading.Pair.A, &Reading.Pair.B };
	const bool bColonies = Reading.Pair.By == EEvoComparedBy::Colonies;
	for (int32 K = 0; K < 2; ++K)
	{
		// A picture stays the one of the day the page was opened, unless the letter now stands for another land.
		const int32 Where = bColonies ? Groups[K]->HomeCell : Reading.Pair.By == EEvoComparedBy::Lands ? Simulation->GetLandId(Groups[K]->HomeCell) : K;
		if (Shown[K] == Where && Seen[K] != EPicture::None) { continue; }
		Shown[K] = Where;
		Seen[K] = EPicture::Asked;
		FVector Location;
		if (!Planet->GetCreatureLocation(Groups[K]->Someone, Location)) { Location = Planet->GetCellWorldPosition(Places[K]); }
		UEvoPhotoSubsystem::FShot Shot;
		Shot.Direction = (Location - Planet->GetPlanetCenter()).GetSafeNormal();
		Shot.Subject = Groups[K]->Someone;
		Shot.Stand = FVector2D(0.5, PictureStand);
		float Half = 0.f, Middle = 0.f;
		const bool bSized = Planet->GetCreatureRenderer()->GetCreatureSize(Groups[K]->Someone, Half, Middle);
		Shot.Altitude = bSized ? FMath::Clamp(PictureLengths * 2.f * Half / FMath::Max(Planet->PlanetRadius, 1.f), 0.06f, 0.4f) : PictureAltitude;
		Shot.Done = [Self = TWeakObjectPtr<UEvoComparisonPageWidget>(this), K, Ticket = Round](UTexture2D* Picture) { if (Self.IsValid()) { Self->ReceivePicture(K, Ticket, Picture); } };
		Photos->Take(MoveTemp(Shot));
	}
}

void UEvoComparisonPageWidget::ReceivePicture(int32 Side, int32 Ticket, UTexture2D* Picture)
{
	UImage* Image = Cast<UImage>(Side ? PictureB : PictureA);
	if (Ticket != Round || !IsOpen() || !Image || !Picture) { return; }
	FSlateBrush Brush;
	Brush.SetResourceObject(Picture);
	Brush.ImageSize = FVector2D(Picture->GetSizeX(), Picture->GetSizeY());
	// Half the screen for each place: the middle of what the camera saw.
	Brush.SetUVRegion(FBox2f(FVector2f(0.25f, 0.f), FVector2f(0.75f, 1.f)));
	Image->SetBrush(Brush);
	Image->SetRenderOpacity(0.f);
	Seen[Side] = EPicture::There;
}

void UEvoComparisonPageWidget::NativeTick(const FGeometry& Geometry, float InDeltaTime)
{
	Super::NativeTick(Geometry, InDeltaTime);
	if (!IsOpen()) { return; }
	for (int32 K = 0; K < 2; ++K)
	{
		UWidget* Image = K ? PictureB : PictureA;
		const float Target = Seen[K] == EPicture::There ? 1.f : 0.f;
		if (Image->GetRenderOpacity() != Target) { Image->SetRenderOpacity(FMath::FInterpConstantTo(Image->GetRenderOpacity(), Target, FMath::Min(InDeltaTime, 0.05f), Target > 0.f ? 2.5f : 100.f)); }
	}
	const FVector2D Size = Geometry.GetLocalSize();
	if (Size.X <= 1. || Size.Y <= 1.) { return; }
	const float Wide = FMath::Min(1400.f, float(Size.X) - 80.f);
	USizeBox* Top = Named<USizeBox>(TEXT("TopFrame"));
	USizeBox* Low = Named<USizeBox>(TEXT("LowFrame"));
	USizeBox* List = Named<USizeBox>(TEXT("ListFrame"));
	if (!Top || !Low || !List) { return; }
	if (Top->GetWidthOverride() != Wide) { Top->SetWidthOverride(Wide); Low->SetWidthOverride(Wide); }
	const float Words = Wide - 32.f - 100.f - 26.f - 26.f - 52.f - 28.f - (BackButton && BackButton->IsVisible() ? 60.f : 0.f);
	for (UTextBlock* Text : { HeadlineText.Get(), StoryText.Get() }) { if (Text->GetWrapTextAt() != Words) { Text->SetWrapTextAt(Words); } }
	// The lines take what the result above leaves them, then they scroll.
	const float Upper = 48.f + float(Top->GetDesiredSize().Y), Around = float(Low->GetDesiredSize().Y - List->GetDesiredSize().Y);
	const float Most = FMath::Max(150.f, float(Size.Y) - Upper - 24.f - 54.f - Around);
	if (bReady && FMath::Abs(List->GetMaxDesiredHeight() - Most) > 1.f) { List->SetMaxDesiredHeight(Most); }
	// The names of the places, in the middle of what is left between the two panes.
	const float Lower = float(Size.Y) - 54.f - float(Low->GetDesiredSize().Y);
	for (int32 K = 0; K < 2; ++K)
	{
		UWidget* Box = Named<UWidget>(TEXT("PlaceBox"), K);
		auto* Frame = Box ? Cast<UCanvasPanelSlot>(Box->Slot) : nullptr;
		if (!Frame) { continue; }
		const float Tall = float(Box->GetDesiredSize().Y), At = FMath::Min(341.f, FMath::Max(Upper + 12.f, 0.5f * (Upper + Lower - Tall)));
		if (FMath::Abs(Frame->GetPosition().Y - At) > 0.5) { Frame->SetPosition(FVector2D(Frame->GetPosition().X, At)); }
	}
}

void UEvoComparisonPageWidget::See(int32 Side)
{
	AEvoPlayerController* Controller = GetEvoController();
	const int32 Cell = Places[Side];
	if (!Controller || !Controller->GetHUDWidget() || Cell == INDEX_NONE) { return; }
	// First the camera comes back from its pictures, then it goes there.
	Controller->GetHUDWidget()->ClosePages();
	Controller->FocusCell(Cell);
}

void UEvoComparisonPageWidget::HandleKeep()
{
	UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(this);
	const FString Said = Reading.Headline.ToString();
	if (!bReady || !Simulation || Kept == Said) { return; }
	FEvoEvent Event;
	Event.Type = EEvoEventType::Custom;
	Event.Category = EEvoEventCategory::Ecological;
	Event.Importance = EEvoEventImportance::Notable;
	Event.Species.Emplace(Species, EEvoEventRole::Subject, Reading.Pair.A.Count + Reading.Pair.B.Count);
	Event.Context.Cell = Places[Reading.Winner == INDEX_NONE ? 0 : Reading.Winner];
	Event.Cause.Source = TEXT("Comparison");
	Event.Cause.SourceName = LOCTEXT("KeptTitle", "Two populations compared");
	Event.Text = FText::Format(LOCTEXT("KeptText", "{0}. {1}"), Reading.Headline, Reading.Story);
	Simulation->RecordEvent(Event);
	Kept = Said;
	RefreshNow();
}

// ------------------------------------------------------------------------------------------------ Nothing to compare yet

int32 UEvoComparisonPageWidget::FindTool() const
{
	const UEvoPowerSubsystem* Powers = UEvoPowerSubsystem::Get(this);
	return Powers ? Powers->GetAvailablePowers().IndexOfByPredicate([](const UEvoPowerDefinition* One) { return One && One->FindAction<UEvoAction_PairedRelease>(); }) : INDEX_NONE;
}

void UEvoComparisonPageWidget::ReadOffer()
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	const UEvoPowerSubsystem* Powers = UEvoPowerSubsystem::Get(this);
	const FEvoSpecies* S = Simulation->FindSpecies(Species);
	const int32 Index = FindTool();
	const UEvoPowerDefinition* Tool = Index != INDEX_NONE ? Powers->GetAvailablePowers()[Index] : nullptr;
	const UEvoAction_PairedRelease* Release = Tool ? Tool->FindAction<UEvoAction_PairedRelease>() : nullptr;
	FText Node, Reason;
	if (S->bExtinct) { Reason = FText::Format(LOCTEXT("NobodyLeft", "The {0} are gone: there is nobody left to settle."), S->Name); }
	else if (!Tool) { Reason = LOCTEXT("NoTool", "This challenge does not offer twin colonies."); }
	else if (Powers->IsToolLocked(Tool, &Node)) { Reason = FText::Format(LOCTEXT("LockedTool", "Twin colonies open with \"{0}\" in the research."), Node); }
	else if (Powers->UsesDivineEnergy() && !Powers->CanAfford(Tool)) { Reason = FText::Format(LOCTEXT("EnergyShort", "{0} energy: {1} missing"), FMath::CeilToInt(Powers->GetCost(Tool)), FMath::CeilToInt(Powers->GetCost(Tool) - Powers->GetEnergy())); }
	SetText(HeadlineText, S->bExtinct ? FText::Format(LOCTEXT("GoneTitle", "The {0} are gone"), S->Name) : FText::Format(LOCTEXT("OneTitle", "Only one population of {0} for now"), S->Name));
	SetText(StoryText, LOCTEXT("OneStory", "Settle twin colonies: the same animals in two places, and see what each place makes of them."));
	const FText Number = FText::AsNumber(Release ? Release->GroupSize : 10);
	SetText(Named<UTextBlock>(TEXT("OfferUnder"), 0), FText::Format(LOCTEXT("TenHere", "{0} animals here"), Number));
	SetText(Named<UTextBlock>(TEXT("OfferUnder"), 1), FText::Format(LOCTEXT("TenThere", "the same {0} there"), Number));
	if (UEvoPortraitDisc* Twin = Named<UEvoPortraitDisc>(TEXT("OfferDisc"), 0)) { if (S->bExtinct) { Twin->ShowForm(FEvoForm(S->Archetype, S->FounderGenome)); } else { Twin->ShowSpecies(Species); } }
	if (UEvoPortraitDisc* Twin = Named<UEvoPortraitDisc>(TEXT("OfferDisc"), 1)) { if (S->bExtinct) { Twin->ShowForm(FEvoForm(S->Archetype, S->FounderGenome)); } else { Twin->ShowSpecies(Species); } }
	SettleButton->SetIsEnabled(Reason.IsEmpty());
	// A pair already followed belongs to another species, or this page would show it.
	SetText(SettleNote, !Reason.IsEmpty() ? Reason : Simulation->GetColonies().IsEmpty() ? LOCTEXT("OtherWays", "Two lands where three of them live, or an experiment zone and its surroundings, are compared too.")
		: LOCTEXT("PairLost", "The two colonies followed until now will no longer be."));
}

void UEvoComparisonPageWidget::HandleSettle()
{
	AEvoPlayerController* Controller = GetEvoController();
	UEvoHUDWidget* Hud = Controller ? Controller->GetHUDWidget() : nullptr;
	const int32 Index = FindTool();
	if (!Hud || Index == INDEX_NONE) { return; }
	const int32 Which = Species;
	Hud->ClosePages();
	// The colonies are taken from the species the player looks at.
	Controller->SetInspectedSpecies(Which);
	if (Hud->GetShelf() != EEvoShelf::Lab) { Hud->OpenShelf(EEvoShelf::Lab); }
	if (Controller->GetSelectedPowerIndex() != Index) { Controller->SelectPower(Index); }
}

bool UEvoComparisonPageWidget::ReadTip(const FVector2D& ScreenPoint, FEvoTip& OutTip, FGeometry& OutAnchor) const
{
	if (!IsOpen() || !bReady) { return false; }
	const UWidget* List = Named<UWidget>(TEXT("ListFrame"));
	if (!List || !List->GetCachedGeometry().IsUnderLocation(ScreenPoint)) { return false; }
	for (int32 I = 0; I < NumShown; ++I)
	{
		const UWidget* Box = Named<UWidget>(TEXT("LineBox"), I);
		if (!Box || !Reading.Lines.IsValidIndex(I) || !Box->GetCachedGeometry().IsUnderLocation(ScreenPoint)) { continue; }
		const FEvoGapLine& L = Reading.Lines[I];
		OutAnchor = Box->GetCachedGeometry();
		OutTip.Title = L.Name;
		OutTip.Body = L.Tip;
		return true;
	}
	return false;
}

#undef LOCTEXT_NAMESPACE
