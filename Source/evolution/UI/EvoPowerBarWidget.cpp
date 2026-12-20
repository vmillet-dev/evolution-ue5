// Evolution — power bar.

#include "UI/EvoPowerBarWidget.h"
#include "UI/EvoHUDWidget.h"
#include "Components/VerticalBox.h"
#include "UI/EvoPowerButtonWidget.h"
#include "UI/EvoChoiceButtonWidget.h"
#include "Components/Button.h"
#include "Components/SizeBox.h"
#include "Components/WrapBox.h"
#include "Components/WrapBoxSlot.h"
#include "Objectives/EvoLevelDefinition.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Powers/EvoPowerDefinition.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Core/EvoPlayerController.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/TextBlock.h"

#define LOCTEXT_NAMESPACE "EvoUI"

namespace
{
	enum { EditPage, PowerPage, LabPage, FavoritePage };

	int32 ToolPage(const UEvoPowerDefinition& Power)
	{
		const auto* Zone = Power.FindAction<UEvoAction_ExperimentZone>();
		if ((Zone && Zone->bAdjustable) || Power.FindAction<UEvoAction_PairedRelease>()) { return LabPage; }
		if (Power.bRequiresConfirmation || Zone) { return PowerPage; }
		if (Power.bUndoable || Power.FindAction<UEvoAction_ModifyHumidity>() || Power.FindAction<UEvoAction_ModifyTemperature>()
			|| Power.FindAction<UEvoAction_AddPlants>() || Power.FindAction<UEvoAction_GrowTrees>()
			|| Power.FindAction<UEvoAction_IntroduceSpecies>()) { return EditPage; }
		return PowerPage;
	}
}

void UEvoPowerBarWidget::NativeConstruct()
{
	ObserveButton->OnClicked.AddUniqueDynamic(this, &ThisClass::ToggleObservation);
	PinButton->OnClicked.AddUniqueDynamic(this, &ThisClass::ToggleFavorite);
	UndoButton->OnClicked.AddUniqueDynamic(this, &ThisClass::Undo);
	if (!FParse::Param(FCommandLine::Get(), TEXT("EvoTestUI")))
	{
		GConfig->GetArray(TEXT("Evolution.UI"), TEXT("Favorites"), Favorites, GGameUserSettingsIni);
	}
	Pages->ClearChildren();
	const FText Labels[] = { LOCTEXT("EditTools", "Edit"), LOCTEXT("ToolsPage", "Powers"), LOCTEXT("LabPage", "Lab"), LOCTEXT("Favorites", "Favorites") };
	if (SettingClass)
	{
		for (int32 I = 0; I < UE_ARRAY_COUNT(Labels); ++I)
		{
			auto* Tab = CreateWidget<UEvoChoiceButtonWidget>(this, SettingClass);
			Tab->Setup(I, Labels[I], FText::GetEmpty());
			Tab->OnChosen.AddUniqueDynamic(this, &ThisClass::ChoosePage);
			Pages->AddChildToHorizontalBox(Tab)->SetPadding(FMargin(3, 0));
		}
	}
	BuiltPowerCount = INDEX_NONE;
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
	UpdatePages();
	for (int32 Index = 0; Index < Available.Num(); ++Index)
	{
		// Keep the tenth shortcut visible alongside the other nine on the starting page.
		const bool bShow = Page == FavoritePage ? Favorites.Contains(AssetKey(Index))
			: ToolPage(*Available[Index]) == Page || (Page == EditPage && Index == 9);
		if (!bShow) { continue; }
		UEvoPowerButtonWidget* Button = CreateWidget<UEvoPowerButtonWidget>(this, PowerButtonClass);
		if (!Button)
		{
			continue;
		}
		Button->Setup(Available[Index], Index, this);
		if (UWrapBoxSlot* BoxSlot = PowerBox->AddChildToWrapBox(Button))
		{
			BoxSlot->SetPadding(ButtonPadding);
		}
		Buttons.Add(Button);
	}
	// Fewer tools on a page leave more room for their names.
	const float TileWidth = FMath::Clamp(1034.f / FMath::Max(1, Buttons.Num()) - 2.f, 92.f, 166.f);
	for (UEvoPowerButtonWidget* Tool : Buttons)
	{
		if (auto* Frame = Cast<USizeBox>(Tool->GetRootWidget())) { Frame->SetWidthOverride(TileWidth); }
	}
	BuiltPowerCount = Available.Num();
}

void UEvoPowerBarWidget::ToggleObservation()
{
	if (auto* C = GetEvoController(); C && C->GetHUDWidget()) { C->GetHUDWidget()->ToggleObservation(); }
}

void UEvoPowerBarWidget::SetObservation(bool bEnabled)
{
	const auto State = bEnabled ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible;
	ToolContent->GetParent()->SetVisibility(State);
	ToolRow->SetVisibility(State);
	SetText(ObserveText, bEnabled ? LOCTEXT("RestoreHud", "Show interface · Esc") : LOCTEXT("WatchPlanet", "Observe"));
	HoveredPower = nullptr;
	Refresh();
}

void UEvoPowerBarWidget::SetHoveredPower(UEvoPowerDefinition* Power)
{
	HoveredPower = Power;
	Refresh();
}

FString UEvoPowerBarWidget::AssetKey(int32 Index) const
{
	// Adjustable tools are transient copies. Persist the original asset, independent of slot and language.
	if (const auto* Level = GetSimulation() ? GetSimulation()->GetLevel() : nullptr)
	{
		for (const UEvoPowerDefinition* Tool : Level->Powers)
		{
			if (Tool && Index-- == 0) { return Tool->GetPathName(); }
		}
	}
	return {};
}

void UEvoPowerBarWidget::UpdatePages()
{
	for (int32 I = 0; I < Pages->GetChildrenCount(); ++I)
	{
		CastChecked<UEvoChoiceButtonWidget>(Pages->GetChildAt(I))->SetSelected(Page == I);
	}
}

void UEvoPowerBarWidget::ChoosePage(int32 Index)
{
	if (Page == Index) { return; }
	if (auto* C = GetEvoController()) { C->ClearPower(); }
	Page = Index;
	RebuildButtons();
	Refresh();
}

void UEvoPowerBarWidget::ToggleFavorite()
{
	if (!GetEvoController()) { return; }
	const FString Key = AssetKey(GetEvoController()->GetSelectedPowerIndex());
	if (Key.IsEmpty()) { return; }
	if (!Favorites.Remove(Key)) { Favorites.Add(Key); }
	if (!FParse::Param(FCommandLine::Get(), TEXT("EvoTestUI")))
	{
		GConfig->SetArray(TEXT("Evolution.UI"), TEXT("Favorites"), Favorites, GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
	}
	if (Page == FavoritePage) { GetEvoController()->ClearPower(); RebuildButtons(); }
	Refresh();
}

void UEvoPowerBarWidget::Undo()
{
	if (auto* C = GetEvoController()) { C->UndoTerraform(); }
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
	// The lab's two actions sit beside their controls. Other pages can use the full width.
	const bool bSide = Page == LabPage && Count > 0;
	SettingsBox->SetWrapSize(bSide ? 636.f : 1034.f);
	if (!Count) { return; }
	if (SettingsBox->GetChildrenCount() != Count)
	{
		SettingsBox->ClearChildren();
		for (int32 I = 0; I < Count; ++I)
		{
			auto* Choice = CreateWidget<UEvoChoiceButtonWidget>(this, SettingClass);
			Choice->OnChosen.AddUniqueDynamic(this, &ThisClass::Adjust);
			SettingsBox->AddChildToWrapBox(Choice)->SetPadding(FMargin(3, 3));
		}
	}
	auto Label = [this](int32 Index, const FText& Text)
	{
		CastChecked<UEvoChoiceButtonWidget>(SettingsBox->GetChildAt(Index))->Setup(Index, Text, LOCTEXT("CycleSetting", "Click to cycle through values"));
	};
	if (bAdjust)
	{
		Label(0, FText::Format(LOCTEXT("LabTemperature", "Heat Δ {0} °C"), FText::AsNumber(Z->TemperatureOffset)));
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
	const auto* Active = Controller->GetSelectedPower();
	const bool bSwitch = Active && LastSelection != Selection && !Buttons.ContainsByPredicate(
		[Active](const UEvoPowerButtonWidget* B) { return B->GetPower() == Active; });
	LastSelection = Selection;
	if (bSwitch) { Page = ToolPage(*Active); }
	if (bSwitch || WorldGeneration != Simulation->GetWorldGeneration() || System->GetAvailablePowers().Num() != BuiltPowerCount)
	{
		WorldGeneration = Simulation->GetWorldGeneration();
		RebuildButtons();
	}
	UpdateControls(Controller->GetSelectedPower());
	PinButton->SetIsEnabled(Active != nullptr);
	SetText(PinText, Active && Favorites.Contains(AssetKey(Selection)) ? LOCTEXT("UnpinTool", "Unpin") : LOCTEXT("PinTool", "Pin tool"));
	UndoButton->SetIsEnabled(System->CanUndo());
	SetText(UndoText, System->CanUndo() ? FText::Format(LOCTEXT("UndoNow", "Undo · {0} s"), FText::AsNumber(FMath::CeilToInt(System->GetUndoTimeRemaining())))
		: LOCTEXT("UndoHint", "Undo · Ctrl+Z"));

	const auto* Shown = HoveredPower ? HoveredPower.Get() : Active;
	InfoTitleText->SetVisibility(Shown ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	InfoText->SetVisibility(Shown ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	if (!Shown)
	{
		SetText(InfoTitleText, FText::GetEmpty());
		SetText(InfoText, FText::GetEmpty());
		SetText(GestureText, Page == FavoritePage ? LOCTEXT("PinHelp", "Select a tool and use Pin tool to keep it here.")
			: Page != EditPage ? LOCTEXT("WatchHelp", "Right-drag to turn · Wheel to zoom · Double-click a creature to follow")
			: LOCTEXT("IslandHint", "Island · Hold Land (2) over the sea. Read the cell altitude. Undo with Ctrl+Z within 10 s."));
		return;
	}
	FText Title = System->UsesDivineEnergy()
		? FText::Format(LOCTEXT("PowerTitleCost", "{0}  \u00B7  {1} energy"), Shown->DisplayName, FText::AsNumber(Shown->Cost))
		: Shown->DisplayName;
	if (Shown->bRequiresConfirmation) { Title = FText::Format(LOCTEXT("DangerTool", "Danger · {0}"), Title); }
	if (!System->CanAfford(Shown)) { Title = FText::Format(LOCTEXT("LowEnergyTool", "{0} · Not enough energy"), Title); }
	if (Active && Active != Shown) { Title = FText::Format(LOCTEXT("ActiveTool", "Active · {0}    /    {1}"), Active->DisplayName, Title); }
	SetText(InfoTitleText, Title);
	SetText(InfoText, Shown->Description);

	TArray<FText> Help;
	if (Shown->FindAction<UEvoAction_PairedRelease>())
	{
		Help.Add(System->FirstSite == INDEX_NONE ? LOCTEXT("PairA", "Click land A, then B") : LOCTEXT("PairB", "Click land B"));
	}
	else
	{
		Help.Add(Shown->bRequiresConfirmation ? LOCTEXT("ConfirmGesture", "Click twice on the zone")
			: Shown->bContinuous ? LOCTEXT("HoldGesture", "Hold left click") : LOCTEXT("ClickGesture", "Left click"));
		Help.Add(FText::Format(LOCTEXT("ToolRadius", "Radius {0} cells"), FText::AsNumber(Shown->RadiusCells)));
	}
	const auto* Zone = Shown->FindAction<UEvoAction_ExperimentZone>();
	const auto* Blessing = Shown->FindAction<UEvoAction_Blessing>();
	if (Zone || Blessing) { Help.Add(FText::Format(LOCTEXT("TimedTool", "{0} simulated s"), FText::AsNumber(Zone ? Zone->Duration : Blessing->Duration))); }
	else if (Shown->ImpactDelay > 0) { Help.Add(FText::Format(LOCTEXT("ToolImpact", "Impact in {0} real s"), FText::AsNumber(Shown->ImpactDelay))); }
	else if (Shown->FindAction<UEvoAction_ModifyHumidity>() || (Shown->FindAction<UEvoAction_ModifyTemperature>() && !Shown->bRequiresConfirmation))
	{ Help.Add(LOCTEXT("GradualTool", "Gradual climate change")); }
	else if (Shown->FindAction<UEvoAction_MutationBoost>()) { Help.Add(LOCTEXT("FadingTool", "Fades over time")); }
	else { Help.Add(LOCTEXT("InstantTool", "Immediate")); }
	Help.Add(Shown->bUndoable ? LOCTEXT("UndoGesture", "Ctrl+Z within 10 s · Esc to exit") : LOCTEXT("CancelGesture", "Esc before use · No undo"));
	SetText(GestureText, FText::Join(FText::FromString(TEXT("   ·   ")), Help));
}

#undef LOCTEXT_NAMESPACE
