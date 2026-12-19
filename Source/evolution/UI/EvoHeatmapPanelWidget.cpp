// Evolution — heatmap panel.

#include "UI/EvoHeatmapPanelWidget.h"
#include "UI/EvoChoiceButtonWidget.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Simulation/EvoBiomeSet.h"
#include "Environment/EvoEnvironmentFactor.h"
#include "Core/EvoPlayerController.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"

#define LOCTEXT_NAMESPACE "EvoUI"

void UEvoHeatmapPanelWidget::NativeConstruct()
{
	BuildButtons();
	Super::NativeConstruct();
}

void UEvoHeatmapPanelWidget::BuildButtons()
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	if (!Simulation || !Simulation->HasWorld() || !ModeButtonClass)
	{
		return;
	}
	Layers = Simulation->GetHeatmapLayers();
	ModeList->ClearChildren();
	Buttons.Reset();
	for (int32 Index = 0; Index < Layers.Num(); ++Index)
	{
		UEvoChoiceButtonWidget* Button = CreateWidget<UEvoChoiceButtonWidget>(this, ModeButtonClass);
		Button->Setup(Index, Layers[Index].Name, Layers[Index].Legend);
		Button->OnChosen.AddUniqueDynamic(this, &ThisClass::HandleChosen);
		ModeList->AddChild(Button);
		Buttons.Add(Button);
	}
}

void UEvoHeatmapPanelWidget::HandleChosen(int32 Index)
{
	if (AEvoPlayerController* Controller = GetEvoController())
	{
		Controller->SetHeatmap(Index);
	}
	Refresh();
}

void UEvoHeatmapPanelWidget::Refresh()
{
	const AEvoPlayerController* Controller = GetEvoController();
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	if (!Controller || !Simulation || !Simulation->HasWorld())
	{
		return;
	}
	if (Buttons.Num() == 0)
	{
		BuildButtons();
	}

	const int32 Active = Controller->GetHeatmap();
	for (UEvoChoiceButtonWidget* Button : Buttons)
	{
		Button->SetSelected(Button->GetIndex() == Active);
	}
	SetText(LegendText, Layers.IsValidIndex(Active) ? Layers[Active].Legend : FText::GetEmpty());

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

	// Every environment factor, so new factors show up without touching the UI.
	TArray<FText> Values;
	for (int32 F = 0; F < Simulation->GetNumFactors() && F < Info.FactorValues.Num(); ++F)
	{
		if (const UEvoEnvironmentFactor* Factor = Simulation->GetFactor(F))
		{
			Values.Add(FText::Format(LOCTEXT("FactorReadout", "{0} {1}"), Factor->DisplayName, Factor->FormatValue(Info.FactorValues[F])));
		}
	}
	const FText Mutation = Info.MutationBoost > 0.05f ? FText::Format(LOCTEXT("MutationReadout", "  \u00B7  mutations x{0}"), FText::AsNumber(FMath::RoundToInt((1.f + Info.MutationBoost) * 10.f) / 10.f)) : FText::GetEmpty();
	SetText(CellInfoText, FText::Format(LOCTEXT("CellInfo", "{0}{1}  \u00B7  {2}\nPlants {3}  \u00B7  {4} creatures ({5} predators){6}"),
		BiomeName, Trend, FText::Join(LOCTEXT("ReadoutSeparator", "  \u00B7  "), Values), FText::AsPercent(Info.Food), FText::AsNumber(Info.CreatureCount), FText::AsNumber(Info.PredatorCount), Mutation));
}

#undef LOCTEXT_NAMESPACE
