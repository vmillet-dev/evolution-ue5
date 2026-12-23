// Evolution — the book of the planet: its tabs.

#include "UI/EvoBookWidget.h"
#include "UI/EvoChronicleViewWidget.h"
#include "UI/EvoCollectionViewWidget.h"
#include "UI/EvoPlanetViewWidget.h"
#include "UI/EvoResearchViewWidget.h"
#include "UI/EvoUIStyle.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"

#define LOCTEXT_NAMESPACE "EvoBook"

void UEvoBookWidget::NativeConstruct()
{
	if (UButton* Tab = Named<UButton>(TEXT("TabButton"), 0)) { Tab->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleTab0); }
	if (UButton* Tab = Named<UButton>(TEXT("TabButton"), 1)) { Tab->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleTab1); }
	if (UButton* Tab = Named<UButton>(TEXT("TabButton"), 2)) { Tab->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleTab2); }
	if (UButton* Tab = Named<UButton>(TEXT("TabButton"), 3)) { Tab->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleTab3); }
	Super::NativeConstruct();
}

UEvoBookViewWidget* UEvoBookWidget::GetView() const
{
	if (Page == EEvoBookPage::Research) { return ResearchView; }
	if (Page == EEvoBookPage::Chronicle) { return ChronicleView; }
	if (Page == EEvoBookPage::Collection) { return CollectionView; }
	return PlanetView;
}

int32 UEvoBookWidget::GetEntry() const { return GetView()->GetEntry(); }
float UEvoBookWidget::GetBannerLeft() const { return float(GetView()->GetBannerPlace().X); }
float UEvoBookWidget::GetBannerTop() const { return float(GetView()->GetBannerPlace().Y); }

FText UEvoBookWidget::GetPageName() const
{
	switch (Page)
	{
	case EEvoBookPage::Research:	return LOCTEXT("TabResearch", "Research");
	case EEvoBookPage::Chronicle:	return LOCTEXT("TabChronicle", "Chronicle");
	case EEvoBookPage::Collection:	return LOCTEXT("TabCollection", "Collection");
	default:						return LOCTEXT("TabPlanet", "Your planet");
	}
}

void UEvoBookWidget::Show(EEvoBookPage InPage, int32 Entry)
{
	const bool bTurned = InPage != Page || !IsOpen();
	if (bTurned && bEntered) { GetView()->OnLeft(); }
	Page = InPage;
	UEvoBookViewWidget* View = GetView();
	if (Entry != INDEX_NONE) { View->ShowEntry(Entry); }
	if (bTurned) { View->OnEntered(); bEntered = true; }
	if (Entry != INDEX_NONE) { View->ShowEntry(Entry); }
	Open();
}

void UEvoBookWidget::OnClosed()
{
	if (bEntered) { GetView()->OnLeft(); }
	bEntered = false;
}

bool UEvoBookWidget::GoBack()
{
	if (!GetView()->GoBack()) { return false; }
	RefreshNow();
	return true;
}

void UEvoBookWidget::RunAction(FName Command, int32 Value)
{
	GetView()->RunAction(Command, Value);
	if (IsOpen()) { RefreshNow(); }
}

void UEvoBookWidget::Refresh()
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	if (!IsOpen() || !Simulation || !Simulation->HasWorld()) { return; }
	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	for (int32 I = 0; I < 4; ++I)
	{
		const bool bThis = I == static_cast<int32>(Page);
		if (UWidget* Mark = Named<UWidget>(TEXT("TabMark"), I)) { Mark->SetVisibility(bThis ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden); }
		if (UTextBlock* Text = Named<UTextBlock>(TEXT("TabText"), I)) { Text->SetColorAndOpacity(FSlateColor(bThis ? Style.Ivory : Style.Quiet)); }
	}
	UEvoBookViewWidget* View = GetView();
	SetShown(ResearchView, View == ResearchView);
	SetShown(ChronicleView, View == ChronicleView);
	SetShown(CollectionView, View == CollectionView);
	SetShown(PlanetView, View == PlanetView);
	Cover->SetVisibility(View == PlanetView ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
	// The view is read at the same moment as the bar: a page asked for is whole at once.
	View->RefreshNow();
	SetText(SummaryText, View->GetSummary());
}

bool UEvoBookWidget::ReadTip(const FVector2D& ScreenPoint, FEvoTip& OutTip, FGeometry& OutAnchor) const { return IsOpen() && GetView()->ReadTip(ScreenPoint, OutTip, OutAnchor); }

#undef LOCTEXT_NAMESPACE
