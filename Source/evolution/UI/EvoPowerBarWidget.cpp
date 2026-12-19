// Evolution — power bar.

#include "UI/EvoPowerBarWidget.h"
#include "UI/EvoPowerButtonWidget.h"
#include "UI/EvoChoiceButtonWidget.h"
#include "Components/Button.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Powers/EvoPowerDefinition.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Core/EvoPlayerController.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/TextBlock.h"

#define LOCTEXT_NAMESPACE "EvoUI"

void UEvoPowerBarWidget::NativeConstruct()
{
	PageButton->OnClicked.AddUniqueDynamic(this, &ThisClass::TogglePage);
	Super::NativeConstruct();
}

void UEvoPowerBarWidget::RebuildButtons()
{
	const UEvoPowerSubsystem* Powers = GetPowers();
	if (!Powers || !PowerButtonClass)
	{
		return;
	}
	HoveredPower = nullptr;
	PowerBox->ClearChildren();
	Buttons.Reset();

	const TArray<UEvoPowerDefinition*>& Available = Powers->GetAvailablePowers();
	PageButton->SetVisibility(Available.Num() > 10 ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	SetText(PageText, bLab ? LOCTEXT("ToolsPage", "Powers") : LOCTEXT("LabPage", "Lab"));
	for (int32 Index = 0; Index < Available.Num(); ++Index)
	{
		if ((Index >= 10) != bLab) { continue; }
		UEvoPowerButtonWidget* Button = CreateWidget<UEvoPowerButtonWidget>(this, PowerButtonClass);
		if (!Button)
		{
			continue;
		}
		Button->Setup(Available[Index], Index, this);
		if (UHorizontalBoxSlot* BoxSlot = PowerBox->AddChildToHorizontalBox(Button))
		{
			BoxSlot->SetPadding(ButtonPadding);
		}
		Buttons.Add(Button);
	}
	BuiltPowerCount = Available.Num();
}

void UEvoPowerBarWidget::SetHoveredPower(UEvoPowerDefinition* Power)
{
	HoveredPower = Power;
	Refresh();
}

void UEvoPowerBarWidget::TogglePage()
{
	if (auto* C = GetEvoController()) { C->ClearPower(); }
	bLab = !bLab;
	RebuildButtons();
	Refresh();
}

void UEvoPowerBarWidget::Adjust(int32 Index)
{
	auto* Selected = GetEvoController() ? GetEvoController()->GetSelectedPower() : nullptr;
	if (!Selected) { return; }
	if (auto* Z = Selected->FindAction<UEvoAction_ExperimentZone>(); Z && Z->bAdjustable)
	{
		auto Cycle = [](float& Value, float Min, float Max, float Step)
		{
			Value = Value + Step > Max + 0.001f ? Min : Value + Step;
		};
		switch (Index)
		{
		case 0: Cycle(Z->TemperatureOffset, -15.f, 15.f, 5.f); break;
		case 1: Cycle(Z->HumidityOffset, -0.6f, 0.6f, 0.3f); break;
		case 2: Cycle(Z->FoodGrowth, 0.f, 2.f, 0.5f); break;
		case 3: Cycle(Z->HuntingFactor, 0.f, 2.f, 0.5f); break;
		case 4: Cycle(Z->Competition, 0.f, 2.f, 0.5f); break;
		case 5: Cycle(Z->Duration, 60.f, 600.f, 60.f); break;
		case 6: Cycle(Selected->RadiusCells, 1.f, 6.f, 1.f); break;
		}
	}
	if (auto* Blessing = Selected->FindAction<UEvoAction_Blessing>())
	{
		const auto* Genome = GetSimulation()->GetGenomeConfig();
		if (Genome->NumGenes()) { Blessing->Gene = Genome->Genes[(Genome->FindGene(Blessing->Gene) + 1) % Genome->NumGenes()].Id; }
	}
	Refresh();
}

void UEvoPowerBarWidget::UpdateControls(UEvoPowerDefinition* Selected)
{
	auto* Z = Selected ? Selected->FindAction<UEvoAction_ExperimentZone>() : nullptr;
	auto* Blessing = Selected ? Selected->FindAction<UEvoAction_Blessing>() : nullptr;
	const bool bAdjust = Z && Z->bAdjustable;
	const int32 Count = bAdjust ? 7 : Blessing ? 1 : 0;
	if (!SettingClass) { return; }
	SettingsBox->SetVisibility(Count ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	if (!Count) { return; }
	if (SettingsBox->GetChildrenCount() != Count)
	{
		SettingsBox->ClearChildren();
		for (int32 I = 0; I < Count; ++I)
		{
			auto* Choice = CreateWidget<UEvoChoiceButtonWidget>(this, SettingClass);
			Choice->OnChosen.AddUniqueDynamic(this, &ThisClass::Adjust);
			SettingsBox->AddChildToHorizontalBox(Choice)->SetPadding(FMargin(2, 2));
		}
	}
	auto Label = [this](int32 Index, const FText& Text)
	{
		CastChecked<UEvoChoiceButtonWidget>(SettingsBox->GetChildAt(Index))->Setup(Index, Text, LOCTEXT("CycleSetting", "Click to cycle through values"));
	};
	if (bAdjust)
	{
		Label(0, FText::Format(LOCTEXT("LabTemp", "Δ {0} °C"), FText::AsNumber(Z->TemperatureOffset)));
		Label(1, FText::Format(LOCTEXT("LabHum", "Moisture Δ {0}"), FText::AsPercent(Z->HumidityOffset)));
		Label(2, FText::Format(LOCTEXT("LabFood", "Growth ×{0}"), FText::AsNumber(Z->FoodGrowth)));
		Label(3, FText::Format(LOCTEXT("LabHunt", "Hunt ×{0}"), FText::AsNumber(Z->HuntingFactor)));
		Label(4, FText::Format(LOCTEXT("LabCrowd", "Crowding ×{0}"), FText::AsNumber(Z->Competition)));
		Label(5, FText::Format(LOCTEXT("LabTime", "{0} min"), FText::AsNumber(Z->Duration / 60.f)));
		Label(6, FText::Format(LOCTEXT("LabSize", "Radius {0}"), FText::AsNumber(Selected->RadiusCells)));
	}
	else if (Blessing)
	{
		const auto* Genome = GetSimulation()->GetGenomeConfig();
		const int32 Gene = Genome->FindGene(Blessing->Gene);
		if (Gene != INDEX_NONE) { Label(0, FText::Format(LOCTEXT("LabBless", "Favour {0}  ›"), Genome->Genes[Gene].DisplayName)); }
	}
}

void UEvoPowerBarWidget::Refresh()
{
	const AEvoPlayerController* Controller = GetEvoController();
	const auto* Simulation = GetSimulation();
	const auto* System = GetPowers();
	if (!Controller || !System || !Simulation) { return; }
	const int32 Selection = Controller->GetSelectedPowerIndex();
	const bool bSwitch = Selection != INDEX_NONE && LastSelection != Selection && (Selection >= 10) != bLab;
	LastSelection = Selection;
	if (bSwitch) { bLab = !bLab; }
	if (bSwitch || WorldGeneration != Simulation->GetWorldGeneration() || System->GetAvailablePowers().Num() != BuiltPowerCount)
	{
		WorldGeneration = Simulation->GetWorldGeneration();
		RebuildButtons();
	}
	UpdateControls(Controller->GetSelectedPower());
	const UEvoPowerDefinition* Shown = HoveredPower ? HoveredPower.Get() : (Controller ? Controller->GetSelectedPower() : nullptr);
	if (Shown)
	{
		const UEvoPowerSubsystem* Powers = GetPowers();
		const FText Title = (Powers && Powers->UsesDivineEnergy())
			? FText::Format(LOCTEXT("PowerTitleCost", "{0}  \u00B7  {1} energy"), Shown->DisplayName, FText::AsNumber(FMath::RoundToInt(Shown->Cost)))
			: Shown->DisplayName;
		SetText(InfoTitleText, Title);
		SetText(InfoText, Shown->Description);
	}
	else
	{
		SetText(InfoTitleText, LOCTEXT("ObserveTitle", "Observe"));
		SetText(InfoText, LOCTEXT("ObserveHint", "Pick a power (keys 1 to 0). Right-drag to turn, wheel to zoom, double-click a creature to follow it."));
	}
}

#undef LOCTEXT_NAMESPACE
