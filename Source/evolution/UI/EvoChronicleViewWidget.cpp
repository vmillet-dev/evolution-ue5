// Evolution — the chronicle.

#include "UI/EvoChronicleViewWidget.h"
#include "UI/EvoAimWidget.h"
#include "UI/EvoFigure.h"
#include "UI/EvoHUDWidget.h"
#include "UI/EvoIdButton.h"
#include "UI/EvoPageText.h"
#include "UI/EvoPageWidget.h"
#include "UI/EvoPortraitDisc.h"
#include "UI/EvoSpeciesTell.h"
#include "Narrative/EvoTell.h"
#include "UI/EvoTimeline.h"
#include "UI/EvoUIStyle.h"
#include "Game/EvoPlayerController.h"
#include "Creatures/EvoCreatureRendererComponent.h"
#include "Simulation/EvoChronicleDefinition.h"
#include "Planet/EvoPlanet.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Components/Button.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"

#define LOCTEXT_NAMESPACE "EvoChronicleWords"

namespace EvoChronicleLayout
{
	constexpr float Hills = 93.f, FirstColumn = 540.f, ColumnStep = 460.f, FirstRow = 664.f, RowStep = 130.f, CardWide = 412.f, CardTall = 118.f;
	static FString Numbered(const TCHAR* Name, int32 I) { return FString::Printf(TEXT("%s%d"), Name, I); }
}

using EvoChronicleLayout::Numbered;

void UEvoChronicleViewWidget::NativeConstruct()
{
	FollowParent();
	Line->OnPicked.AddUniqueDynamic(this, &ThisClass::HandleMoment);
	Line->OnBandPicked.AddUniqueDynamic(this, &ThisClass::HandleBand);
	PlaceButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandlePlace);
	CauseButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleCause);
	BeforeButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleBefore);
	AfterButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleAfter);
	FilterButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleFilter);
	MoreButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleMore);
	SpeciesButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleSpecies);
	for (int32 I = 0; I < MaxCards; ++I) { if (auto* Card = Cast<UEvoIdButton>(GetWidgetFromName(*Numbered(TEXT("Card"), I)))) { Card->Id = I; Card->OnPicked.AddUniqueDynamic(this, &ThisClass::HandleCard); } }
	for (int32 I = 0; I < 4; ++I) { if (auto* One = Cast<UEvoIdButton>(GetWidgetFromName(*Numbered(TEXT("FilterPick"), I)))) { One->Id = I; One->OnPicked.AddUniqueDynamic(this, &ThisClass::HandleFilterPicked); } }
	const FVector2f Stops[] = { { 0.f, 0.f }, { 1.f, 1.f } };
	FSlateBrush Brush;
	Brush.SetResourceObject(UEvoPageWidget::MakeFade(FLinearColor::FromSRGBColor(FColor(0x24, 0x45, 0x4B)), Stops));
	Sky->SetBrush(Brush);
	FilterList->SetVisibility(ESlateVisibility::Collapsed);
	Super::NativeConstruct();
}

void UEvoChronicleViewWidget::ShowEntry(int32 Entry)
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	if (!Simulation || !Simulation->HasWorld()) { return; }
	Asked = Entry;
	Chosen = EvoChronicleTell::FindMoment(*Simulation, Entry);
	Turned = 0;
	StoryClock = HistoryClock = 0.;
}

void UEvoChronicleViewWidget::OnEntered()
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	StoryClock = HistoryClock = 0.;
	Zoomed = INDEX_NONE;
	FilterList->SetVisibility(ESlateVisibility::Collapsed);
	if (Simulation && Simulation->GetSetup().GameId != Game) { Game = Simulation->GetSetup().GameId; Asked = Chosen = INDEX_NONE; Filter = EEvoStoryFilter::All; }
}

bool UEvoChronicleViewWidget::GoBack()
{
	if (FilterList->IsVisible()) { FilterList->SetVisibility(ESlateVisibility::Collapsed); return true; }
	if (Zoomed != INDEX_NONE) { Zoomed = INDEX_NONE; HistoryClock = 0.; return true; }
	return false;
}

void UEvoChronicleViewWidget::RunAction(FName Command, int32 Value)
{
	const AEvoPlayerController* Controller = GetEvoController();
	UEvoHUDWidget* Hud = Controller ? Controller->GetHUDWidget() : nullptr;
	if (Command == TEXT("Filter")) { HandleFilterPicked(Value); }
	else if (Command == TEXT("Event")) { ShowEntry(Value); }
	else if (Command == TEXT("Zoom")) { HandleBand(Value); }
	else if (Command == TEXT("Place") && Hud && Value != INDEX_NONE) { Hud->ClosePages(); const_cast<AEvoPlayerController*>(Controller)->FocusCell(Value); }
}

void UEvoChronicleViewWidget::HandleMoment(int32 Id) { ShowEntry(Id); RefreshNow(); }

void UEvoChronicleViewWidget::HandleBand(int32 Band)
{
	// In and out of an era.
	Zoomed = Zoomed == INDEX_NONE && Line->GetBands().Num() > 1 ? Band : INDEX_NONE;
	HistoryClock = 0.;
	RefreshNow();
}

void UEvoChronicleViewWidget::HandleCard(int32 Card)
{
	const FEvoStoryCard* One = Seats.IsValidIndex(Card) && Story.Cards.IsValidIndex(Seats[Card].Card) ? &Story.Cards[Seats[Card].Card] : nullptr;
	if (!One) { return; }
	if (One->Moment != INDEX_NONE) { ShowEntry(One->Moment); RefreshNow(); }
	else { RunAction(TEXT("Place"), One->Cell); }
}

void UEvoChronicleViewWidget::HandlePlace() { RunAction(TEXT("Place"), Story.Cell); }
void UEvoChronicleViewWidget::HandleCause() { if (Story.Cause != INDEX_NONE) { ShowEntry(Story.Cause); RefreshNow(); } }
void UEvoChronicleViewWidget::HandleFilter() { FilterList->SetVisibility(FilterList->IsVisible() ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible); }
void UEvoChronicleViewWidget::HandleMore() { ++Turned; RefreshNow(); }
void UEvoChronicleViewWidget::HandleSpecies() { if (const AEvoPlayerController* Controller = GetEvoController(); Controller && Controller->GetHUDWidget()) { Controller->GetHUDWidget()->ShowSpecies(Story.SpeciesId); } }

void UEvoChronicleViewWidget::HandleFilterPicked(int32 Which)
{
	Filter = static_cast<EEvoStoryFilter>(FMath::Clamp(Which, 0, 3));
	FilterList->SetVisibility(ESlateVisibility::Collapsed);
	HistoryClock = StoryClock = 0.;
	RefreshNow();
	// What is told belongs to what is shown.
	if (!Moments.IsEmpty() && !Moments.ContainsByPredicate([this](const FEvoStoryMoment& M) { return M.Id == Chosen; })) { ShowEntry(FindFirst()); RefreshNow(); }
}

void UEvoChronicleViewWidget::Move(int32 Step)
{
	if (Moments.IsEmpty()) { return; }
	int32 At = Moments.IndexOfByPredicate([this](const FEvoStoryMoment& M) { return M.Id == Chosen; });
	if (At == INDEX_NONE)
	{
		// What is told is not among those shown: the nearest in time.
		At = Moments.IndexOfByPredicate([this](const FEvoStoryMoment& M) { return M.Time > Story.Time; });
		At = At == INDEX_NONE ? Moments.Num() : At;
		if (Step > 0) { --At; }
	}
	const int32 Next = At + Step;
	if (!Moments.IsValidIndex(Next)) { return; }
	ShowEntry(Moments[Next].Id);
	if (Zoomed != INDEX_NONE)
	{
		float From, To;
		Span(From, To);
		if (Moments[Next].Time < From || Moments[Next].Time > To) { Zoomed = INDEX_NONE; }
	}
	RefreshNow();
}

int32 UEvoChronicleViewWidget::FindFirst() const
{
	// The last gesture with a consequence, otherwise the last thing that weighed.
	int32 Best = INDEX_NONE;
	float Most = -1.f;
	for (int32 I = 0; I < Moments.Num(); ++I)
	{
		const float Score = (Moments[I].bGesture && Moments[I].Weight > 60 ? 1000.f : Moments[I].Weight >= 45 ? 500.f : 0.f) + 100.f * (I + 1) / Moments.Num();
		if (Score > Most) { Most = Score; Best = Moments[I].Id; }
	}
	return Best;
}

// ------------------------------------------------------------------------------------------------ Reading

void UEvoChronicleViewWidget::Refresh()
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	if (!Simulation || !Simulation->HasWorld()) { return; }
	const double Now = FPlatformTime::Seconds();
	if (Now - HistoryClock > 2.) { HistoryClock = Now; ReadHistory(); }
	if (Now - StoryClock > 1.) { StoryClock = Now; ReadStory(); }
	SeatCards();
	PlaceFaces();
	const FText Filters[] = { LOCTEXT("FilterAll", "Show everything"), LOCTEXT("FilterGestures", "Your gestures"), LOCTEXT("FilterHistory", "Firsts and eras"), LOCTEXT("FilterLife", "Life") };
	SetText(FilterText, Filters[static_cast<int32>(Filter)]);
	const int32 At = Moments.IndexOfByPredicate([this](const FEvoStoryMoment& M) { return M.Id == Chosen; });
	BeforeButton->SetIsEnabled(At > 0 || (At == INDEX_NONE && !Moments.IsEmpty() && Moments[0].Time < Story.Time));
	AfterButton->SetIsEnabled(At == INDEX_NONE ? !Moments.IsEmpty() && Moments.Last().Time > Story.Time : At + 1 < Moments.Num());
}

void UEvoChronicleViewWidget::Span(float& OutFrom, float& OutTo) const
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	OutFrom = 0.f;
	OutTo = FMath::Max(Simulation->GetSimTime(), 1.f);
	const TArray<FEvoEraRecord>& Eras = Simulation->GetChronicle().Eras;
	if (Eras.IsValidIndex(Zoomed))
	{
		OutFrom = Zoomed == 0 ? 0.f : Eras[Zoomed].StartTime;
		if (Eras.IsValidIndex(Zoomed + 1)) { OutTo = Eras[Zoomed + 1].StartTime; }
		OutTo = FMath::Max(OutTo, OutFrom + 1.f);
	}
}

void UEvoChronicleViewWidget::ReadHistory()
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	const AEvoPlayerController* Controller = GetEvoController();
	const AEvoPlanet* Planet = Controller ? Controller->GetPlanet() : nullptr;
	Moments = EvoChronicleTell::GetMoments(this, *Simulation, Filter);
	if (Chosen == INDEX_NONE) { Asked = Chosen = FindFirst(); StoryClock = 0.; }

	float From, To;
	Span(From, To);
	Hills = EvoChronicleTell::GetHills(*Simulation, From, To, HillSteps);
	float Most = 1.f;
	for (int32 K = 0; K < HillSteps; ++K) { float Sum = 0.f; for (const FEvoHill& Hill : Hills) { Sum += Hill.Numbers[K]; } Most = FMath::Max(Most, Sum); }
	Line->Ceiling = 1.9f * Most;
	// From the whole down to the oldest species: each layer covers what is under it.
	TArray<FEvoTimeCurve> Curves;
	for (int32 H = Hills.Num() - 1; H >= 0; --H)
	{
		FEvoTimeCurve& Curve = Curves.AddDefaulted_GetRef();
		for (int32 K = 0; K < HillSteps; ++K)
		{
			float Sum = 0.f;
			for (int32 Under = 0; Under <= H; ++Under) { Sum += Hills[Under].Numbers[K]; }
			Curve.Points.Emplace(FMath::Lerp(From, To, float(K) / (HillSteps - 1)), Sum);
		}
		const FEvoSpecies* S = Simulation->FindSpecies(Hills[H].SpeciesId);
		FLinearColor Colour(0.09f, 0.11f, 0.12f);
		if (S && Planet && Planet->GetCreatureRenderer())
		{
			// The colour of their coat, softened: it is a landscape.
			FLinearColor Coat = Planet->GetCreatureRenderer()->GetBodyColour(S->Archetype, EvoSpeciesTell::MeanBody(*S)).LinearRGBToHSV();
			Coat.G = FMath::Clamp(0.72f * Coat.G, 0.12f, 0.6f);
			// One lineage has one colour: neighbours in the hill differ by their light.
			Coat.B = H % 2 == 0 ? 0.3f : 0.17f;
			Colour = Coat.HSVToLinearRGB();
		}
		Curve.Ground = Colour.CopyWithNewOpacity(1.f);
		Curve.Colour = UEvoUIStyle::WithAlpha(Style.Ivory, 0.5f);
		Curve.Fill = 1.f;
		Curve.Thickness = 1.5f;
	}
	TArray<FEvoMoment> Planted;
	for (const FEvoStoryMoment& M : Moments)
	{
		FEvoMoment& One = Planted.AddDefaulted_GetRef();
		One.Id = M.Id;
		One.Time = M.Time;
		One.Title = M.Title;
		One.Line = M.Line;
		One.Sign = M.Sign;
		One.Look = M.bDanger ? EEvoMoment::Ember : EEvoMoment::Dot;
		One.bQuiet = M.bGone;
		One.Weight = M.Weight + (M.Id == Chosen ? 1000 : 0);
	}
	const UEvoChronicleDefinition* Definition = Simulation->GetChronicleDefinition();
	const TArray<FEvoEraRecord>& Eras = Simulation->GetChronicle().Eras;
	TArray<FEvoTimeBand> Bands;
	for (int32 E = 0; E < Eras.Num(); ++E)
	{
		const FEvoEraDefinition* Era = Definition ? Definition->FindEra(Eras[E].Id) : nullptr;
		FEvoTimeBand& Band = Bands.AddDefaulted_GetRef();
		Band.From = E == 0 ? 0.f : Eras[E].StartTime;
		Band.Title = Era ? Era->Title : FText::GetEmpty();
		const FText Date = EvoTell::Capital(EvoChronicleTell::When(*Simulation, Band.From));
		Band.Line = E + 1 < Eras.Num() ? Date : FText::Format(LOCTEXT("EraNow", "{0}, today"), Date);
	}
	Line->SetSpan(From, To);
	Line->SetCurves(MoveTemp(Curves));
	Line->SetBands(MoveTemp(Bands));
	Line->SetMoments(MoveTemp(Planted));
	Line->SetChosen(Chosen);
}

void UEvoChronicleViewWidget::ReadStory()
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	if (!EvoChronicleTell::Read(this, *Simulation, Chosen, Story)) { Story = FEvoStory(); }
	auto Show = [](UWidget* Widget, bool bShown) { Widget->SetVisibility(!bShown ? ESlateVisibility::Collapsed : Widget->IsA<UButton>() ? ESlateVisibility::Visible : ESlateVisibility::SelfHitTestInvisible); };
	const bool bTold = Story.IsValid();
	Show(StoryPart, bTold);
	Show(EmptyText, !bTold);
	SetText(EmptyText, Moments.IsEmpty() && Filter == EEvoStoryFilter::All ? LOCTEXT("Empty", "Nothing to tell yet. Shape the planet or let time run: your gestures, the firsts and the eras are written here.")
		: bTold ? FText::GetEmpty() : LOCTEXT("EmptyFilter", "Nothing of the kind has happened yet."));
	SetText(KickerText, Story.Kicker);
	SetText(TitleText, Story.Title);
	SetText(FactsText, Story.Facts);
	Show(CauseButton->GetParent(), Story.Cause != INDEX_NONE && !Story.CauseTitle.IsEmpty());
	SetText(CauseText, FText::Format(LOCTEXT("ComesFrom", "Comes from: {0}"), Story.CauseTitle));
	Show(PlaceButton->GetParent(), Story.Cell != INDEX_NONE);
	Show(SpeciesButton->GetParent(), Simulation->FindSpecies(Story.SpeciesId) != nullptr);
	SetText(NoteText, Story.Note);
	Show(NoteText, !Story.Note.IsEmpty());
	Line->SetChosen(Chosen);
}

void UEvoChronicleViewWidget::SeatCards()
{
	// Three rows, two or three columns: what does not fit comes at the next turn.
	const int32 Columns = LastWidth > 0.f && LastWidth < EvoChronicleLayout::FirstColumn + 2.f * EvoChronicleLayout::ColumnStep + EvoChronicleLayout::CardWide ? 2 : 3;
	TArray<int32> By[3];
	for (int32 I = 0; I < Story.Cards.Num(); ++I) { if (Story.Cards[I].Column < Columns) { By[Story.Cards[I].Column].Add(I); } }
	int32 Pages = 1;
	for (int32 C = 0; C < 2; ++C) { Pages = FMath::Max(Pages, FMath::DivideAndRoundUp(By[C].Num(), 3)); }
	Turned = Turned % Pages;
	Seats.Reset();
	NumHidden = 0;
	for (int32 C = 0; C < Columns; ++C)
	{
		TArray<int32> Kept;
		for (const int32 I : By[C])
		{
			// A card whose parent is not there would come from nowhere: it comes with it, at another turn.
			if (Story.Cards[I].From != INDEX_NONE && !Seats.ContainsByPredicate([&](const FSeat& S) { return S.Card == Story.Cards[I].From; })) { continue; }
			Kept.Add(I);
		}
		const int32 First = Kept.Num() > 3 ? FMath::Min(3 * Turned, 3 * ((Kept.Num() - 1) / 3)) : 0;
		NumHidden += FMath::Max(0, Kept.Num() - 3);
		for (int32 K = First; K < FMath::Min(First + 3, Kept.Num()); ++K) { Seats.Add({ Kept[K], C, K - First }); }
	}
	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	for (int32 S = 0; S < MaxCards; ++S)
	{
		UWidget* Box = GetWidgetFromName(*Numbered(TEXT("CardBox"), S));
		const bool bThere = Seats.IsValidIndex(S);
		Box->SetVisibility(bThere ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
		if (!bThere) { continue; }
		const FEvoStoryCard& Card = Story.Cards[Seats[S].Card];
		if (auto* Frame = Cast<UCanvasPanelSlot>(Box->Slot))
		{
			using namespace EvoChronicleLayout;
			Frame->SetPosition(FVector2D(FirstColumn + ColumnStep * Seats[S].Column, FirstRow + RowStep * Seats[S].Row));
		}
		SetText(Cast<UTextBlock>(GetWidgetFromName(*Numbered(TEXT("CardTitle"), S))), Card.Title);
		SetText(Cast<UTextBlock>(GetWidgetFromName(*Numbered(TEXT("CardLine"), S))), Card.Line);
		auto* Sign = Cast<UImage>(GetWidgetFromName(*Numbered(TEXT("CardSign"), S)));
		auto* Face = Cast<UEvoPortraitDisc>(GetWidgetFromName(*Numbered(TEXT("CardFace"), S)));
		const FEvoSpecies* Species = Card.Sign ? nullptr : GetSimulation()->FindSpecies(Card.SpeciesId);
		Sign->SetVisibility(Card.Sign ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		Face->SetVisibility(Species ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		if (Card.Sign) { Sign->SetBrushFromTexture(Card.Sign); Sign->SetDesiredSizeOverride(FVector2D(34.)); }
		if (Species) { Face->SetGone(Species->bExtinct); Face->ShowSpecies(Species->Id); }
		Sign->SetColorAndOpacity(Card.Certainty == EEvoLinkCertainty::Contemporary ? Style.Quiet : Style.Ivory);
	}
	MoreButton->GetParent()->SetVisibility(NumHidden > 0 ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	SetText(MoreText, FText::Format(LOCTEXT("More", "{0} more {0}|plural(one=consequence,other=consequences)"), NumHidden));
	const FEvoSpecies* About = Seats.IsEmpty() && Story.IsValid() ? GetSimulation()->FindSpecies(Story.SpeciesId) : nullptr;
	Figure->SetVisibility(About ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	if (About) { Figure->SetGone(About->bExtinct); Figure->ShowSpecies(About->Id); }
	Legend->SetVisibility(Seats.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	DrawLinks();
}

void UEvoChronicleViewWidget::DrawLinks()
{
	using namespace EvoChronicleLayout;
	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	TArray<FEvoAimLine> Lines;
	auto Left = [](const FSeat& S) { return FVector2f(FirstColumn + ColumnStep * S.Column, FirstRow + RowStep * S.Row + 44.f); };
	for (const FSeat& S : Seats)
	{
		const FEvoStoryCard& Card = Story.Cards[S.Card];
		const FSeat* From = Card.From == INDEX_NONE ? nullptr : Seats.FindByPredicate([&](const FSeat& Other) { return Other.Card == Card.From; });
		const FVector2f A = From ? Left(*From) + FVector2f(CardWide, 0.f) : FVector2f(502.f, FirstRow + 44.f), B = Left(S);
		FEvoAimLine& Link = Lines.AddDefaulted_GetRef();
		if (FMath::IsNearlyEqual(A.Y, B.Y)) { Link.Points = { A, B }; }
		else
		{
			// Down the gap between two columns, with round corners.
			const float X = 0.5f * (A.X + B.X), R = FMath::Min3(9.f, X - A.X, 0.5f * FMath::Abs(B.Y - A.Y)), Way = B.Y > A.Y ? 1.f : -1.f;
			Link.Points = { A, FVector2f(X - R, A.Y) };
			for (int32 I = 1; I <= 6; ++I) { const float T = UE_HALF_PI * I / 6.f; Link.Points.Add(FVector2f(X - R + R * FMath::Sin(T), A.Y + Way * R * (1.f - FMath::Cos(T)))); }
			for (int32 I = 0; I <= 6; ++I) { const float T = UE_HALF_PI * I / 6.f; Link.Points.Add(FVector2f(X + R * (1.f - FMath::Cos(T)), B.Y - Way * R * (1.f - FMath::Sin(T)))); }
			Link.Points.Add(B);
		}
		Link.Colour = Style.Ivory;
		Link.Thickness = 2.f;
		if (Card.Certainty == EEvoLinkCertainty::Hypothesis) { Link.Dash = 10.f; Link.Gap = 7.f; }
		else if (Card.Certainty == EEvoLinkCertainty::Contemporary)
		{
			Link.Dash = 2.f;
			Link.Gap = 7.f;
			// A dotted frame too: it may have nothing to do with it.
			const FVector2f C = B - FVector2f(0.f, 44.f);
			FEvoAimLine& Rim = Lines.AddDefaulted_GetRef();
			Rim.Points = { C, C + FVector2f(CardWide, 0.f), C + FVector2f(CardWide, CardTall), C + FVector2f(0.f, CardTall), C };
			Rim.Colour = UEvoUIStyle::WithAlpha(Style.Ivory, 0.35f);
			Rim.Thickness = 1.f;
			Rim.Dash = Rim.Gap = 4.f;
		}
	}
	Links->SetLines(MoveTemp(Lines));
}

void UEvoChronicleViewWidget::PlaceFaces()
{
	// Portraits over the discs without a pictogram: asked for at each refresh, kept while someone wants them.
	int32 Used = 0;
	for (int32 I = 0; I < Moments.Num() && Used < MaxFaces; ++I)
	{
		const FEvoStoryMoment& M = Moments[I];
		const FEvoSpecies* Species = M.Sign ? nullptr : GetSimulation()->FindSpecies(M.SpeciesId);
		FVector2D Centre;
		float Size;
		if (!Species || !Line->GetDisc(I, Centre, Size)) { continue; }
		auto* Face = Cast<UEvoPortraitDisc>(GetWidgetFromName(*Numbered(TEXT("Face"), Used)));
		if (!Face) { break; }
		const float Inside = Size - 5.f;
		if (Face->Diameter != Inside) { Face->Diameter = Inside; Face->SynchronizeProperties(); }
		Face->SetGone(Species->bExtinct);
		Face->ShowSpecies(Species->Id);
		Face->SetVisibility(ESlateVisibility::HitTestInvisible);
		if (auto* Frame = Cast<UCanvasPanelSlot>(Face->Slot)) { Frame->SetPosition(FVector2D(Centre.X, EvoChronicleLayout::Hills + Centre.Y)); }
		++Used;
	}
	for (; Used < MaxFaces; ++Used) { if (UWidget* Face = GetWidgetFromName(*Numbered(TEXT("Face"), Used))) { Face->SetVisibility(ESlateVisibility::Collapsed); } }
}

void UEvoChronicleViewWidget::NativeTick(const FGeometry& Geometry, float InDeltaTime)
{
	Super::NativeTick(Geometry, InDeltaTime);
	const float Width = float(Geometry.GetLocalSize().X);
	if (Width > 1.f && Width != LastWidth && GetSimulation() && GetSimulation()->HasWorld()) { LastWidth = Width; SeatCards(); PlaceFaces(); }
}

bool UEvoChronicleViewWidget::ReadTip(const FVector2D& ScreenPoint, FEvoTip& OutTip, FGeometry& OutAnchor) const
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	if (!Simulation || !Simulation->HasWorld() || FilterList->IsVisible()) { return false; }
	for (int32 S = 0; S < Seats.Num(); ++S)
	{
		const UWidget* Box = GetWidgetFromName(*Numbered(TEXT("CardBox"), S));
		if (!IsUnder(Box, ScreenPoint) || !Story.Cards.IsValidIndex(Seats[S].Card)) { continue; }
		const FEvoStoryCard& Card = Story.Cards[Seats[S].Card];
		OutAnchor = Box->GetCachedGeometry();
		OutTip.Title = Card.Title;
		OutTip.Body = Card.Tip;
		OutTip.Note = Card.Moment != INDEX_NONE ? LOCTEXT("TipCard", "A click goes on from there") : LOCTEXT("TipCardPlace", "A click shows the place");
		return true;
	}
	if (!IsUnder(Line, ScreenPoint)) { return false; }
	const FGeometry& Place = Line->GetCachedGeometry();
	const FVector2D At = Place.AbsoluteToLocal(ScreenPoint);
	if (const int32 Hot = Line->GetHot(); Moments.IsValidIndex(Hot))
	{
		const FEvoStoryMoment& M = Moments[Hot];
		FVector2D Centre = At;
		float Size = 12.f;
		Line->GetDisc(Hot, Centre, Size);
		OutAnchor = Place.MakeChild(FVector2f(Size), FSlateLayoutTransform(FVector2f(Centre) - FVector2f(0.5f * Size)));
		OutTip.Title = M.Title;
		OutTip.Body = M.Line;
		OutTip.Note = EvoTell::Capital(EvoChronicleTell::When(*Simulation, M.Time));
		return true;
	}
	// On the hills: who lived then. In the sky: the era.
	if (Hills.IsEmpty()) { return false; }
	float From, To;
	Span(From, To);
	const float Time = Line->TimeAt(float(At.X));
	const int32 K = FMath::Clamp(FMath::RoundToInt((HillSteps - 1) * (Time - From) / FMath::Max(To - From, 1.f)), 0, HillSteps - 1);
	float Total = 0.f;
	TArray<TPair<float, FText>> Who;
	for (const FEvoHill& Hill : Hills) { Total += Hill.Numbers[K]; if (Hill.Numbers[K] >= 0.5f) { Who.Add({ Hill.Numbers[K], Hill.Name }); } }
	const float Top = float(Place.GetLocalSize().Y) * (1.f - Total / FMath::Max(Line->Ceiling, 1.f));
	OutAnchor = Place.MakeChild(FVector2f(8.f, 8.f), FSlateLayoutTransform(FVector2f(float(At.X) - 4.f, FMath::Min(Top, float(At.Y)))));
	if (At.Y >= Top - 6.f)
	{
		Who.StableSort([](const TPair<float, FText>& A, const TPair<float, FText>& B) { return A.Key > B.Key; });
		TArray<FText> Parts;
		for (const TPair<float, FText>& One : Who) { Parts.Add(FText::Format(LOCTEXT("NumberOf", "{0} {1}"), FMath::RoundToInt(One.Key), One.Value)); }
		OutTip.Title = EvoTell::Capital(EvoChronicleTell::When(*Simulation, Time));
		OutTip.Body = Parts.IsEmpty() ? LOCTEXT("NobodyThen", "Nobody lived on the planet.") : EvoPageText::Lines(Parts);
		return true;
	}
	const TArray<FEvoTimeBand>& Bands = Line->GetBands();
	int32 Band = INDEX_NONE;
	for (int32 B = 0; B < Bands.Num(); ++B) { if (Bands[B].From <= Time) { Band = B; } }
	if (Band == INDEX_NONE || (Line->IsBandNamed(Band) && Bands.Num() < 2)) { return false; }
	const TArray<FEvoEraRecord>& Eras = Simulation->GetChronicle().Eras;
	const UEvoChronicleDefinition* Definition = Simulation->GetChronicleDefinition();
	const FEvoEraDefinition* Era = Definition && Eras.IsValidIndex(Band) ? Definition->FindEra(Eras[Band].Id) : nullptr;
	OutTip.Title = Bands[Band].Title;
	OutTip.Body = Era ? FText::Format(LOCTEXT("EraTip", "{0}. {1}"), Bands[Band].Line, FText::Format(Era->Reason, Era->bShare ? FText::AsPercent(Eras[Band].Value) : FText::AsNumber(FMath::RoundToInt(Eras[Band].Value)))) : Bands[Band].Line;
	OutTip.Note = Bands.Num() < 2 ? FText::GetEmpty() : Zoomed == INDEX_NONE ? LOCTEXT("ZoomIn", "A click stretches this era") : LOCTEXT("ZoomOut", "A click shows the whole history");
	return true;
}

#undef LOCTEXT_NAMESPACE
