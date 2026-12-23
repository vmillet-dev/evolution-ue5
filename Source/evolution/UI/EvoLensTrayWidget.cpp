// Evolution — tray of the lenses.

#include "UI/EvoLensTrayWidget.h"
#include "UI/EvoKeys.h"
#include "UI/EvoPickWidget.h"
#include "Core/EvoPlayerController.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/TextBlock.h"

#define LOCTEXT_NAMESPACE "EvoLens"

void UEvoLensTrayWidget::NativeConstruct()
{
	PreviousButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandlePrevious);
	NextButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleNext);
	SetVisibility(ESlateVisibility::Collapsed);
	Super::NativeConstruct();
}

void UEvoLensTrayWidget::Show(bool bShown)
{
	if (bShown && !HasAppeared())
	{
		// Opened on the family of the map shown.
		LastMap = INDEX_NONE;
		RefreshNow();
	}
	Appear(bShown);
}

void UEvoLensTrayWidget::ShowFamily(EEvoLensFamily InFamily)
{
	Family = InFamily;
	RefreshNow();
}

void UEvoLensTrayWidget::HandlePicked(int32 Map)
{
	AEvoPlayerController* Controller = GetEvoController();
	if (!Controller) { return; }
	// The same again: back to the planet as it is.
	Controller->SetHeatmap(Controller->GetHeatmap() == Map ? 0 : Map);
	RefreshNow();
}

void UEvoLensTrayWidget::Refresh()
{
	SetText(Named<UTextBlock>(TEXT("MapKeyText")), EvoKeys::Word(TEXT("CycleHeatmap")));
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	const AEvoPlayerController* Controller = GetEvoController();
	if (!Simulation || !Simulation->HasWorld() || !Controller || !TileClass) { return; }
	const int32 Shown = Controller->GetHeatmap();
	Lenses = UEvoLensSet::Get().Arrange(Simulation->GetHeatmapLayers());
	if (LastMap != Shown)
	{
		LastMap = Shown;
		if (const FEvoLens* Lens = Lenses.FindByPredicate([Shown](const FEvoLens& One) { return One.Map == Shown; })) { Family = Lens->Family; }
	}
	SetText(FamilyText, UEvoLensSet::GetFamilyName(Family));
	TArray<const FEvoLens*> Row;
	for (const FEvoLens& Lens : Lenses) { if (Lens.Family == Family) { Row.Add(&Lens); } }
	while (Tiles.Num() > Row.Num()) { Tiles.Pop()->RemoveFromParent(); }
	while (Tiles.Num() < Row.Num())
	{
		auto* Tile = CreateWidget<UEvoPickWidget>(this, TileClass);
		Tile->OnPicked.AddUniqueDynamic(this, &ThisClass::HandlePicked);
		TileBox->AddChildToHorizontalBox(Tile)->SetVerticalAlignment(VAlign_Fill);
		Tiles.Add(Tile);
	}
	// Each tile is as wide as its longest word asks; what is left is shared, up to a comfortable width.
	TArray<float> Widths;
	float Sum = 0.f;
	for (int32 I = 0; I < Row.Num(); ++I)
	{
		Tiles[I]->Setup(Row[I]->Map, Row[I]->Word, Row[I]->Picture);
		Tiles[I]->SetChosen(Row[I]->Map == Shown);
		Widths.Add(FMath::Max(NarrowTile, Tiles[I]->MeasureWord() + 20.f));
		Sum += Widths.Last();
	}
	const float Shrink = Sum > TileRoom ? TileRoom / Sum : 1.f, Extra = Row.IsEmpty() ? 0.f : FMath::Max(0.f, TileRoom - Sum) / Row.Num();
	for (int32 I = 0; I < Row.Num(); ++I) { Tiles[I]->SetRoom(FMath::FloorToFloat(FMath::Max(Widths[I] * Shrink, FMath::Min(Widths[I] + Extra, WideTile) * (Shrink < 1.f ? 0.f : 1.f)))); }
}

bool UEvoLensTrayWidget::ReadTip(const FVector2D& ScreenPoint, FEvoTip& OutTip, FGeometry& OutAnchor) const
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	if (!Simulation || !IsUnder(this, ScreenPoint)) { return false; }
	const TArray<FEvoHeatmapLayer> Maps = Simulation->GetHeatmapLayers();
	for (const UEvoPickWidget* Tile : Tiles)
	{
		const FEvoLens* Lens = Lenses.FindByPredicate([Tile](const FEvoLens& One) { return One.Map == Tile->GetIndex(); });
		if (!Lens || !Maps.IsValidIndex(Lens->Map) || !IsUnder(Tile, ScreenPoint)) { continue; }
		OutAnchor = Tile->GetCachedGeometry();
		OutTip.Title = Lens->Word;
		OutTip.Body = FText::Format(LOCTEXT("TipSentence", "{0}."), Lens->Note);
		if (Tile->IsChosen() && Lens->Map != 0) { OutTip.Note = LOCTEXT("TipBack", "Click again to see the planet as it is."); }
		return true;
	}
	return false;
}

#undef LOCTEXT_NAMESPACE
