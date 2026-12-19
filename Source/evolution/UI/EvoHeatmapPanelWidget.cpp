// Evolution — heatmap panel.

#include "UI/EvoHeatmapPanelWidget.h"
#include "UI/EvoChoiceButtonWidget.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Simulation/EvoBiomeSet.h"
#include "Planet/EvoHexGrid.h"
#include "Environment/EvoEnvironmentFactor.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Ecology/EvoFoodResource.h"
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
	SetText(CellInfoText, DescribeCell(*Simulation, Cell));
}

FText UEvoHeatmapPanelWidget::DescribeCell(const UEvoSimulationSubsystem& SimulationRef, int32 Cell)
{
	const UEvoSimulationSubsystem* Simulation = &SimulationRef;
	if (!Simulation->GetGrid().IsValidCell(Cell))
	{
		return FText::GetEmpty();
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
	const TArray<float>& Trees = Simulation->GetTreeCover();
	const float TreeCover = Trees.IsValidIndex(Cell) ? Trees[Cell] : 0.f;

	// Every food of the cell: how much is left, in which layer, and what it takes to reach it.
	TArray<FText> Foods;
	for (int32 F = 0; F < Simulation->GetNumFoods(); ++F)
	{
		const UEvoFoodResource* Food = Simulation->GetFood(F);
		if (!Food) { continue; }
		const float Amount = Simulation->GetFoodAmount(F, Cell);
		const float Potential = Simulation->GetFoodPotential(F, Cell);
		const float Shown = 0.04f * Simulation->GetFoodDisplayMax(F);
		if (!Food || (Amount < Shown && (Food->Source != EEvoFoodSource::Produced || Potential < Shown)))
		{
			continue;
		}
		const uint8 Layer = static_cast<uint8>(Food->Layer);
		const FEvoHabitat* Habitat = Simulation->Habitat(Layer);
		const FText LayerName = Habitat ? Habitat->Name : FText::GetEmpty();
		FText Access;
		if (!Simulation->IsCellLayerOpen(Cell, Layer))
		{
			Access = LOCTEXT("AccessClosed", "closed here");
		}
		else if (Habitat && Habitat->Requires != EEvoAdaptation::None)
		{
			const FEvoAdaptationRule* Rule = Simulation->GetConfig()->Adaptations.FindByPredicate([Habitat](const FEvoAdaptationRule& R) { return R.Ability == Habitat->Requires; });
			Access = Rule ? FText::Format(LOCTEXT("AccessNeeds", "needs {0}"), Rule->Name) : FText::GetEmpty();
		}
		else if (Food->Layer == EEvoHabitatLayer::Canopy)
		{
			Access = LOCTEXT("AccessClimb", "needs climbing");
		}
		else if (Habitat && Habitat->MaxMass < 5.f)
		{
			Access = LOCTEXT("AccessSmall", "small bodies only");
		}
		// A produced food shows what is left of what the cell can grow (eaten down, or full).
		const FText Stock = Potential > 0.f && Food->Source == EEvoFoodSource::Produced
			? FText::Format(LOCTEXT("FoodStockOf", "{0}/{1}"), FText::AsNumber(FMath::RoundToInt(Amount)), FText::AsNumber(FMath::RoundToInt(Potential)))
			: FText::AsNumber(FMath::RoundToInt(Amount));
		Foods.Add(Access.IsEmpty()
			? FText::Format(LOCTEXT("FoodEntry", "{0} {1} ({2})"), Food->DisplayName, Stock, LayerName)
			: FText::Format(LOCTEXT("FoodEntryAccess", "{0} {1} ({2}, {3})"), Food->DisplayName, Stock, LayerName, Access));
	}
	const FText FoodLine = Foods.Num() > 0 ? FText::Join(LOCTEXT("ReadoutSeparator", "  \u00B7  "), Foods) : LOCTEXT("NoFoodHere", "no food");
	return FText::Format(LOCTEXT("CellInfoLayers", "{0}{1}  \u00B7  {2}\nGrass {3}  \u00B7  trees {4}  \u00B7  {5} creatures ({6} predators){7}\n{8}"),
		BiomeName, Trend, FText::Join(LOCTEXT("ReadoutSeparator", "  \u00B7  "), Values), FText::AsPercent(Info.Food), FText::AsPercent(TreeCover),
		FText::AsNumber(Info.CreatureCount), FText::AsNumber(Info.PredatorCount), Mutation, FoodLine);
}

#undef LOCTEXT_NAMESPACE
