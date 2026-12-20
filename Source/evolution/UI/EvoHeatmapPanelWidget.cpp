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

namespace
{
	enum EMapGroup { TerrainGroup, FoodGroup, LifeGroup };

	int32 GroupOf(EEvoHeatmapSource Source)
	{
		switch (Source)
		{
		case EEvoHeatmapSource::Biomes:
		case EEvoHeatmapSource::Factor: return TerrainGroup;
		case EEvoHeatmapSource::Trees:
		case EEvoHeatmapSource::Food:
		case EEvoHeatmapSource::FoodResource: return FoodGroup;
		default: return LifeGroup;
		}
	}
}

void UEvoHeatmapPanelWidget::BrowseGroup(int32 Index)
{
	Group = Index;
	Refresh();
}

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
	MapGroups->ClearChildren();
	const FText Groups[] = { LOCTEXT("MapTerrain", "Terrain"), LOCTEXT("MapFood", "Resources"), LOCTEXT("MapLife", "Wildlife") };
	for (int32 I = 0; I < UE_ARRAY_COUNT(Groups); ++I)
	{
		auto* Tab = CreateWidget<UEvoChoiceButtonWidget>(this, ModeButtonClass);
		Tab->Setup(I, Groups[I], FText::GetEmpty());
		Tab->OnChosen.AddUniqueDynamic(this, &ThisClass::BrowseGroup);
		MapGroups->AddChild(Tab);
	}
	LastMap = INDEX_NONE;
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
	// Browsing a group does not paint a different map. Keyboard changes follow the active layer.
	if (LastMap != Active && Layers.IsValidIndex(Active))
	{
		LastMap = Active;
		Group = GroupOf(Layers[Active].Source);
		SetText(ActiveMap, FText::Format(LOCTEXT("CurrentMap", "Map · {0}"), Layers[Active].Name));
	}
	for (int32 I = 0; I < MapGroups->GetChildrenCount(); ++I)
	{
		CastChecked<UEvoChoiceButtonWidget>(MapGroups->GetChildAt(I))->SetSelected(I == Group);
	}
	for (UEvoChoiceButtonWidget* Button : Buttons)
	{
		Button->SetVisibility(GroupOf(Layers[Button->GetIndex()].Source) == Group ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		Button->SetSelected(Button->GetIndex() == Active);
	}
	SetText(LegendText, Layers.IsValidIndex(Active) ? Layers[Active].Legend : FText::GetEmpty());
}

FEvoCellReadout UEvoHeatmapPanelWidget::DescribeHover() const
{
	const auto* Controller = GetEvoController();
	const auto* Simulation = GetSimulation();
	if (!Controller || !Simulation || !Simulation->HasWorld()) { return {}; }
	const int32 Active = Controller->GetHeatmap();
	int32 Cell = Controller->GetHoveredCell();
#if !UE_BUILD_SHIPPING
	if (PreviewCell != INDEX_NONE && Simulation->GetGrid().IsValidCell(PreviewCell)) { Cell = PreviewCell; }
#endif
	if (Cell == INDEX_NONE)
	{
		FEvoCellReadout Empty;
		Empty.Title = LOCTEXT("CellTitle", "Cell");
		Empty.Conditions = LOCTEXT("ExploreCell", "Hover to inspect a cell. Double-click a creature to follow it.");
		return Empty;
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
	auto Readout = ReadCell(*Simulation, Cell);
	if (!Readout.Effects.IsEmpty()) { Lines.Add(Readout.Effects); }
	Readout.Effects = FText::Join(FText::FromString(TEXT("\n")), Lines);
	return Readout;
}

FText UEvoHeatmapPanelWidget::DescribeCell(const UEvoSimulationSubsystem& SimulationRef, int32 Cell)
{
	const auto Readout = ReadCell(SimulationRef, Cell);
	TArray<FText> Lines = { Readout.Title, Readout.Conditions, Readout.Stocks, Readout.Effects };
	Lines.RemoveAll([](const FText& Line) { return Line.IsEmpty(); });
	return FText::Join(FText::FromString(TEXT("\n")), Lines);
}

FEvoCellReadout UEvoHeatmapPanelWidget::ReadCell(const UEvoSimulationSubsystem& SimulationRef, int32 Cell)
{
	FEvoCellReadout Result;
	const UEvoSimulationSubsystem* Simulation = &SimulationRef;
	if (!Simulation->GetGrid().IsValidCell(Cell))
	{
		return Result;
	}
	const FEvoCellInfo Info = Simulation->GetCellInfo(Cell);
	const UEvoBiomeSet* BiomeSet = Simulation->GetBiomeSet();
	const FText BiomeName = BiomeSet ? BiomeSet->GetBiomeName(Info.Biome) : FText::GetEmpty();
	const float Delta = Info.TargetTemperature - Info.Temperature;
	const FText Trend = FMath::Abs(Delta) < 0.5f ? FText::GetEmpty()
		: (Delta < 0.f ? LOCTEXT("Cooling", " (cooling)") : LOCTEXT("Warming", " (warming)"));

	// Every environment factor, so new factors show up without touching the UI.
	Result.Title = FText::Format(LOCTEXT("LocalBiome", "{0}{1}"), BiomeName, Trend);
	TArray<FText> Values;
	for (int32 F = 0; F < Simulation->GetNumFactors() && F < Info.FactorValues.Num(); ++F)
	{
		if (const UEvoEnvironmentFactor* Factor = Simulation->GetFactor(F))
		{
			const FText Value = FText::Format(LOCTEXT("FactorReadout", "{0} {1}"), Factor->DisplayName, Factor->FormatValue(Info.FactorValues[F]));
			if (Factor->IsA<UEvoAltitudeFactor>())
			{
				Result.Title = FText::Format(LOCTEXT("Location", "{0}   ·   {1}"), Result.Title, Value);
			}
			else { Values.Add(Value); }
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
	Result.Conditions = FText::Format(LOCTEXT("LocalLife", "{0}\nGrass {1} · trees {2}\n{3} creatures · {4} predators{5}"),
		FText::Join(LOCTEXT("ReadoutSeparator", "  \u00B7  "), Values), FText::AsPercent(Info.Food), FText::AsPercent(TreeCover),
		FText::AsNumber(Info.CreatureCount), FText::AsNumber(Info.PredatorCount), Mutation);
	Result.Stocks = FoodLine;
	if (const auto* Zone = Simulation->FindZoneAt(Cell))
	{
		const auto Local = Simulation->GetLocalEffects(Cell);
		Result.Effects = FText::Format(LOCTEXT("ZoneInfo", "{0} · {1} s left · Δ {2} °C · moisture Δ {3} · growth ×{4} · hunting ×{5} · crowding ×{6}"),
			Zone->Label, FText::AsNumber(FMath::CeilToInt(Zone->Remaining)), FText::AsNumber(Local.TemperatureOffset),
			FText::AsPercent(Local.HumidityOffset), FText::AsNumber(Local.FoodGrowth), FText::AsNumber(Local.HuntingFactor), FText::AsNumber(Local.Competition));
	}
	return Result;
}

#undef LOCTEXT_NAMESPACE
