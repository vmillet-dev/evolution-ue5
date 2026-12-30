// Evolution — the thread of the news.

#include "UI/EvoNewsThreadWidget.h"
#include "UI/EvoCensusSubsystem.h"
#include "UI/EvoNewsSubsystem.h"
#include "UI/EvoPortraitDisc.h"
#include "UI/EvoUIStyle.h"
#include "UI/Kit/EvoRow.h"
#include "UI/Kit/EvoStyled.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"

#define LOCTEXT_NAMESPACE "EvoNews"

// ------------------------------------------------------------------------------------------------ A card

void UEvoNewsCardWidget::NativeConstruct()
{
	Button->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleClicked);
	SetVisibility(ESlateVisibility::Collapsed);
	Super::NativeConstruct();
}

void UEvoNewsCardWidget::Tell(const FEvoNews* News)
{
	Appear(News != nullptr);
	NewsId = News ? News->Id : INDEX_NONE;
	if (!News) { return; }
	Restyle();
	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	const bool bSpecies = News->SpeciesId != INDEX_NONE;
	Portrait->SetVisibility(bSpecies ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	SignPart->SetVisibility(bSpecies ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	if (bSpecies)
	{
		Portrait->ShowSpecies(News->SpeciesId);
		Portrait->SetDanger(News->bDanger);
	}
	else
	{
		if (UTexture2D* Picture = Style.FindSign(News->Sign); Picture && Sign->GetBrush().GetResourceObject() != Picture) { Sign->SetBrushResourceObject(Picture); }
		EvoKit::SetTone(Sign, News->bDanger ? EEvoTone::Ember : EEvoTone::Ivory);
	}
	SetText(TitleText, News->Title);
	SetText(LineText, News->Line);
	LineText->SetVisibility(News->Line.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	Chevron->SetVisibility(News->HasTarget() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	// Without a place to go to, its words stay as clear as the others.
	Button->SetVisibility(News->HasTarget() ? ESlateVisibility::Visible : ESlateVisibility::HitTestInvisible);
}

// ------------------------------------------------------------------------------------------------ The thread

void UEvoNewsThreadWidget::NativeConstruct()
{
	Cards.Reset();
	EvoRows::Find(WidgetTree->RootWidget, Cards);
	for (UEvoNewsCardWidget* Card : Cards) { Card->OnPicked.AddUniqueDynamic(this, &ThisClass::HandleCard); }
	LineButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleLine);
	LinePart->SetVisibility(ESlateVisibility::Collapsed);
	Super::NativeConstruct();
}

void UEvoNewsThreadWidget::Show(bool bShown, bool bInFolded, float Room)
{
	if (bFolded != bInFolded || !FMath::IsNearlyEqual(Height, Room, 1.f)) { bFolded = bInFolded; Height = Room; Serial = INDEX_NONE; }
	Appear(bShown);
}

FText UEvoNewsThreadWidget::GetLine() const { return LinePart->IsVisible() ? LineText->GetText() : FText::GetEmpty(); }

bool UEvoNewsThreadWidget::CoversPoint(const FVector2D& ScreenPoint) const
{
	// The space between two cards belongs to the planet.
	return IsUnder(LinePart, ScreenPoint) || Cards.ContainsByPredicate([&ScreenPoint](const UEvoNewsCardWidget* Card) { return IsUnder(Card, ScreenPoint); });
}

bool UEvoNewsThreadWidget::ReadTip(const FVector2D& ScreenPoint, FEvoTip& OutTip, FGeometry& OutAnchor) const
{
	if (LineNews != Births || !IsUnder(LinePart, ScreenPoint)) { return false; }
	const FEvoPlanetMinute Minute = UEvoCensusSubsystem::Get(this)->GetLastMinute();
	OutTip.Title = FText::Format(LOCTEXT("BirthsAndDeaths", "{0} {0}|plural(one=birth,other=births), {1} {1}|plural(one=death,other=deaths)"), Minute.Births, Minute.Deaths);
	OutTip.Body = LOCTEXT("LastMinute", "Over the last minute of the planet.");
	OutAnchor = LinePart->GetCachedGeometry();
	return true;
}

double UEvoNewsThreadWidget::GetWidth() const
{
	const USizeBox* Box = Cards.IsEmpty() ? nullptr : Cast<USizeBox>(Cards[0]->GetRootWidget());
	return FMath::Max(Box ? double(Box->GetWidthOverride()) : 0., GetDesiredSize().X);
}

void UEvoNewsThreadWidget::NativeTick(const FGeometry& Geometry, float InDeltaTime)
{
	Super::NativeTick(Geometry, InDeltaTime);
	// At once when something is new; the portraits and the births follow at the usual pace.
	if (const UEvoNewsSubsystem* News = UEvoNewsSubsystem::Get(this); News && News->GetSerial() != Serial) { RefreshNow(); }
}

void UEvoNewsThreadWidget::Refresh()
{
	const UEvoNewsSubsystem* News = UEvoNewsSubsystem::Get(this);
	const UEvoSimulation* Simulation = GetSimulation();
	if (!News || !Simulation) { return; }
	Serial = News->GetSerial();
	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	const TArray<FEvoNews>& Thread = News->GetThread();

	// The line: what is minor, for a moment; otherwise the births of the last minute. Folded, how many news wait.
	const FEvoNews* Small = bFolded ? nullptr : News->GetSmall();
	const int32 Born = Small || bFolded ? 0 : UEvoCensusSubsystem::Get(this)->GetLastMinute().Births;
	bool bLine = true, bDanger = Small && Small->bDanger;
	LineNews = Small ? Small->Id : bFolded ? Folded : Births;
	if (Small) { SetText(LineText, Small->Line.IsEmpty() ? Small->Title : FText::Format(LOCTEXT("TitleAndLine", "{0} · {1}"), Small->Title, Small->Line)); }
	else if (Born > 0) { SetText(LineText, FText::Format(LOCTEXT("Births", "{0} {0}|plural(one=birth,other=births)"), Born)); }
	else if (bFolded && !Thread.IsEmpty())
	{
		SetText(LineText, FText::Format(LOCTEXT("Folded", "{0} {0}|plural(one=news,other=news)"), Thread.Num()));
		bDanger = Thread.ContainsByPredicate([](const FEvoNews& One) { return One.bDanger; });
	}
	else { bLine = false; }
	EvoKit::SetTone(LineText, bDanger ? EEvoTone::Ember : EEvoTone::Ivory);
	LinePart->SetVisibility(bLine ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	LinePart->ForceLayoutPrepass();

	// As many cards as there is room for above it: a long text or large letters take the place of another.
	float Used = FMath::Max(44.f, bLine ? float(LinePart->GetDesiredSize().Y) : 0.f);
	bool bRoom = !bFolded;
	for (int32 I = 0; I < Cards.Num(); ++I)
	{
		if (!bRoom || !Thread.IsValidIndex(I)) { Cards[I]->Tell(nullptr); continue; }
		Cards[I]->Tell(&Thread[I]);
		Cards[I]->ForceLayoutPrepass();
		Used += Cards[I]->GetDesiredSize().Y + 12.f;
		bRoom = Used <= Height;
		// At once: a card that fades out still takes its place.
		if (!bRoom) { Cards[I]->Tell(nullptr); Cards[I]->SetVisibility(ESlateVisibility::Collapsed); }
	}
}

#undef LOCTEXT_NAMESPACE
