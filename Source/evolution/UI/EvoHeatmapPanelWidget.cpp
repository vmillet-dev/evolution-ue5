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
#include "Powers/EvoPowerDefinition.h"
#include "Creatures/EvoSpeciesArchetype.h"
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
}

FText UEvoHeatmapPanelWidget::DescribeHover() const
{
	const auto* Controller = GetEvoController();
	const auto* Simulation = GetSimulation();
	if (!Controller || !Simulation || !Simulation->HasWorld()) { return FText::GetEmpty(); }
	const int32 Active = Controller->GetHeatmap();
	int32 Cell = Controller->GetHoveredCell();
#if !UE_BUILD_SHIPPING
	if (PreviewCell != INDEX_NONE && Simulation->GetGrid().IsValidCell(PreviewCell)) { Cell = PreviewCell; }
#endif
	if (Cell == INDEX_NONE)
	{
		return LOCTEXT("NoCell", "Hover the planet to inspect a cell.");
	}
	TArray<FText> Lines;
	if (Layers.IsValidIndex(Active) && Layers[Active].Source == EEvoHeatmapSource::Potential)
	{
		TArray<FText> Potentials;
		for (uint8 L = 0; L < EvoLayerCount; ++L)
		{
			if (!Simulation->IsCellLayerOpen(Cell, L)) { continue; }
			if (const auto* H = Simulation->Habitat(L))
			{
				Potentials.Add(FText::Format(LOCTEXT("LayerScore", "{0} {1}"), H->Name, FText::AsPercent(Simulation->LayerPotential(Cell, L))));
			}
		}
		Lines.Add(FText::Join(FText::FromString(TEXT(" · ")), Potentials));
	}
	const auto* Selected = Controller->GetSelectedPower();
	const auto* Release = Selected ? Selected->FindAction<UEvoAction_IntroduceSpecies>() : nullptr;
	if (Release && Release->Archetype && Release->Archetype->Diet != EEvoDiet::Herbivore)
	{
		Lines.Add(Simulation->HuntingOpportunity(Cell) < 0.5f ? LOCTEXT("LowPrey", "Famine risk · few exposed ground prey nearby") : LOCTEXT("HighPrey", "Exposed ground prey nearby"));
		Lines.Add(LOCTEXT("RefugePreview", "See Refuges and Famine before releasing hunters."));
	}
	Lines.Add(DescribeCell(*Simulation, Cell));
	return FText::Join(FText::FromString(TEXT("\n")), Lines);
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
	const FText Description = FText::Format(LOCTEXT("CellInfoLayers", "{0}{1}  \u00B7  {2}\nGrass {3}  \u00B7  trees {4}  \u00B7  {5} creatures ({6} predators){7}\n{8}"),
		BiomeName, Trend, FText::Join(LOCTEXT("ReadoutSeparator", "  \u00B7  "), Values), FText::AsPercent(Info.Food), FText::AsPercent(TreeCover),
		FText::AsNumber(Info.CreatureCount), FText::AsNumber(Info.PredatorCount), Mutation, FoodLine);
	if (const auto* Zone = Simulation->FindZoneAt(Cell))
	{
		const auto Local = Simulation->GetLocalEffects(Cell);
		const FText Effect = FText::Format(LOCTEXT("ZoneInfo", "{0} · {1} s left · Δ {2} °C · moisture Δ {3} · growth ×{4} · hunting ×{5} · crowding ×{6}"),
			Zone->Label, FText::AsNumber(FMath::CeilToInt(Zone->Remaining)), FText::AsNumber(Local.TemperatureOffset),
			FText::AsPercent(Local.HumidityOffset), FText::AsNumber(Local.FoodGrowth), FText::AsNumber(Local.HuntingFactor), FText::AsNumber(Local.Competition));
		return FText::Join(FText::FromString(TEXT("\n")), TArray<FText>{Effect, Description});
	}
	return Description;
}

#undef LOCTEXT_NAMESPACE
