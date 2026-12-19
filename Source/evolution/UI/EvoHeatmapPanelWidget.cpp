// Evolution — heatmap panel.

#include "UI/EvoHeatmapPanelWidget.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Simulation/EvoBiomeSet.h"
#include "Core/EvoPlayerController.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"

#define LOCTEXT_NAMESPACE "EvoUI"

void UEvoHeatmapPanelWidget::NativeConstruct()
{
	BiomesButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleBiomes);
	TemperatureButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleTemperature);
	HumidityButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleHumidity);
	FoodButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleFood);
	DensityButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleDensity);
	Super::NativeConstruct();
}

void UEvoHeatmapPanelWidget::SetMode(EEvoHeatmapMode Mode)
{
	if (AEvoPlayerController* Controller = GetEvoController())
	{
		Controller->SetHeatmap(Mode);
	}
	Refresh();
}

void UEvoHeatmapPanelWidget::HandleBiomes() { SetMode(EEvoHeatmapMode::None); }
void UEvoHeatmapPanelWidget::HandleTemperature() { SetMode(EEvoHeatmapMode::Temperature); }
void UEvoHeatmapPanelWidget::HandleHumidity() { SetMode(EEvoHeatmapMode::Humidity); }
void UEvoHeatmapPanelWidget::HandleFood() { SetMode(EEvoHeatmapMode::Food); }
void UEvoHeatmapPanelWidget::HandleDensity() { SetMode(EEvoHeatmapMode::Density); }

void UEvoHeatmapPanelWidget::Refresh()
{
	const AEvoPlayerController* Controller = GetEvoController();
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	if (!Controller || !Simulation)
	{
		return;
	}

	const EEvoHeatmapMode Mode = Controller->GetHeatmap();
	BiomesButton->SetBackgroundColor(Mode == EEvoHeatmapMode::None ? ActiveButtonColor : InactiveButtonColor);
	TemperatureButton->SetBackgroundColor(Mode == EEvoHeatmapMode::Temperature ? ActiveButtonColor : InactiveButtonColor);
	HumidityButton->SetBackgroundColor(Mode == EEvoHeatmapMode::Humidity ? ActiveButtonColor : InactiveButtonColor);
	FoodButton->SetBackgroundColor(Mode == EEvoHeatmapMode::Food ? ActiveButtonColor : InactiveButtonColor);
	DensityButton->SetBackgroundColor(Mode == EEvoHeatmapMode::Density ? ActiveButtonColor : InactiveButtonColor);

	switch (Mode)
	{
	case EEvoHeatmapMode::Temperature:	SetText(LegendText, LOCTEXT("LegendTemp", "Temperature: blue -30\u00B0C  >  red +45\u00B0C")); break;
	case EEvoHeatmapMode::Humidity:		SetText(LegendText, LOCTEXT("LegendHumidity", "Humidity: ochre dry  >  blue wet")); break;
	case EEvoHeatmapMode::Food:			SetText(LegendText, LOCTEXT("LegendFood", "Food: brown none  >  green plenty")); break;
	case EEvoHeatmapMode::Density:		SetText(LegendText, LOCTEXT("LegendDensity", "Density: dark empty  >  yellow crowded")); break;
	default:							SetText(LegendText, LOCTEXT("LegendBiomes", "Biomes (H: next map)")); break;
	}

	const int32 Cell = Controller->GetHoveredCell();
	if (Cell == INDEX_NONE)
	{
		SetText(CellInfoText, LOCTEXT("NoCell", "Hover the planet to inspect a cell."));
		return;
	}
	const FEvoCellInfo Info = Simulation->GetCellInfo(Cell);
	const UEvoBiomeSet* BiomeSet = Simulation->GetBiomeSet();
	const FText BiomeName = BiomeSet ? BiomeSet->GetBiomeName(Info.Biome) : FText::GetEmpty();
	const float Delta = Info.TargetTemperature - Info.Temperature;
	const FText Trend = FMath::Abs(Delta) < 0.5f ? FText::GetEmpty()
		: (Delta < 0.f ? LOCTEXT("Cooling", " (cooling)") : LOCTEXT("Warming", " (warming)"));
	SetText(CellInfoText, FText::Format(LOCTEXT("CellInfo", "{0}  \u00B7  {1}\u00B0C{2}\nHumidity {3}  \u00B7  Plants {4}  \u00B7  {5} creatures"),
		BiomeName, FText::AsNumber(FMath::RoundToInt(Info.Temperature)), Trend, FText::AsPercent(Info.Humidity), FText::AsPercent(Info.Food), FText::AsNumber(Info.CreatureCount)));
}

#undef LOCTEXT_NAMESPACE
