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
#include "UI/EvoSliderWidget.h"

#define LOCTEXT_NAMESPACE "EvoUI"

namespace
{
	enum { EditPage, PowerPage, LabPage, FavoritePage };

	FText FamilyName(EEvoToolFamily Family)
	{
		switch (Family)
		{
		case EEvoToolFamily::Terrain: return LOCTEXT("FamilyTerrain", "Terrain");
		case EEvoToolFamily::Vegetation: return LOCTEXT("FamilyVegetation", "Vegetation");
		case EEvoToolFamily::Climate: return LOCTEXT("FamilyClimate", "Climate");
		case EEvoToolFamily::Wildlife: return LOCTEXT("FamilyWildlife", "Wildlife");
		case EEvoToolFamily::Protection: return LOCTEXT("FamilyProtection", "Protection and evolution");
		case EEvoToolFamily::Disturbance: return LOCTEXT("FamilyDisturbance", "Disturbances");
		default: return LOCTEXT("LabPage", "Lab");
		}
	}
}

TArray<EEvoToolFamily> UEvoPowerBarWidget::GetFamilies(int32 InPage)
{
	switch (InPage)
	{
	case EditPage: return { EEvoToolFamily::Terrain, EEvoToolFamily::Vegetation, EEvoToolFamily::Climate, EEvoToolFamily::Wildlife };
	case PowerPage: return { EEvoToolFamily::Protection, EEvoToolFamily::Disturbance };
	default: return {};
	}
}

int32 UEvoPowerBarWidget::GetPage(const UEvoPowerDefinition& Tool)
{
	return Tool.IsEditingTool() ? EditPage : Tool.GetFamily() == EEvoToolFamily::Laboratory ? LabPage : PowerPage;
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
	Families->ClearChildren();
	if (SettingClass)
	{
		for (int32 I = 0; I < 4; ++I)
		{
			auto* Tab = CreateWidget<UEvoChoiceButtonWidget>(this, SettingClass);
			Tab->OnChosen.AddUniqueDynamic(this, &ThisClass::ChooseFamily);
			Families->AddChildToHorizontalBox(Tab)->SetPadding(FMargin(3, 0));
		}
	}
	RedoButton->OnClicked.AddUniqueDynamic(this, &ThisClass::Redo);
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
		const TArray<EEvoToolFamily> Shown = GetFamilies(Page);
		const bool bShow = Page == FavoritePage ? Favorites.Contains(AssetKey(Index))
			: GetPage(*Available[Index]) == Page && (Shown.IsEmpty() || Available[Index]->GetFamily() == Shown[PageFamily[Page]]);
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
	return GetPowers() ? GetPowers()->GetToolKey(Index) : FString();
}

void UEvoPowerBarWidget::UpdatePages()
{
	for (int32 I = 0; I < Pages->GetChildrenCount(); ++I)
	{
		CastChecked<UEvoChoiceButtonWidget>(Pages->GetChildAt(I))->SetSelected(Page == I);
	}
	const TArray<EEvoToolFamily> Shown = GetFamilies(Page);
	Families->SetVisibility(Shown.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
	for (int32 I = 0; I < Families->GetChildrenCount(); ++I)
	{
		auto* Tab = CastChecked<UEvoChoiceButtonWidget>(Families->GetChildAt(I));
		Tab->SetVisibility(Shown.IsValidIndex(I) ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		if (Shown.IsValidIndex(I))
		{
			Tab->Setup(I, FamilyName(Shown[I]), FText::GetEmpty());
			Tab->SetSelected(PageFamily[Page] == I);
		}
	}
}

void UEvoPowerBarWidget::ShowPage(int32 InPage, int32 InFamily)
{
	Page = FMath::Clamp(InPage, 0, 3);
	PageFamily[Page] = FMath::Clamp(InFamily, 0, FMath::Max(0, GetFamilies(Page).Num() - 1));
	RebuildButtons();
	Refresh();
}

void UEvoPowerBarWidget::ChooseFamily(int32 Index)
{
	if (PageFamily[Page] == Index) { return; }
	if (auto* C = GetEvoController()) { C->ClearPower(); }
	ShowPage(Page, Index);
}

void UEvoPowerBarWidget::Redo()
{
	if (auto* C = GetEvoController()) { C->RedoTerraform(); }
	Refresh();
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

TArray<UEvoPowerBarWidget::FControl> UEvoPowerBarWidget::MakeControls(UEvoPowerDefinition* Selected) const
{
	TArray<FControl> Out;
	UEvoPowerSubsystem* System = GetPowers();
	if (!Selected || !System) { return Out; }
	auto Add = [&Out](const FEvoToolSetting& Setting, FName Command) -> FControl&
	{
		FControl& Control = Out.AddDefaulted_GetRef();
		Control.Setting = Setting;
		Control.Command = Command;
		return Control;
	};
	if (Selected->UsesSharedBrush())
	{
		const FEvoBrush Brush = System->GetBrush(Selected);
		Add({ Brush.Radius < 0.5f ? LOCTEXT("BrushCell", "Size one cell") : FText::Format(LOCTEXT("BrushSize", "Size {0} cells"), FText::AsNumber(Brush.Radius)), Brush.Radius, 0.f, 12.f, 1.f }, TEXT("Radius"));
		Add({ FText::Format(LOCTEXT("BrushStrength", "Strength {0}"), FText::AsPercent(Brush.Strength)), Brush.Strength, 0.25f, 3.f, 0.25f }, TEXT("Strength"));
		Add({ FText::Format(LOCTEXT("BrushSoftness", "Soft edge {0}"), FText::AsPercent(Brush.Softness)), Brush.Softness, 0.f, 1.f, 0.1f }, TEXT("Softness"));
	}
	for (UEvoPowerAction* Action : Selected->Actions)
	{
		TArray<FEvoToolSetting> Settings;
		if (Action) { Action->GetSettings(System, Settings); }
		for (int32 Local = 0; Local < Settings.Num(); ++Local)
		{
			FControl& Control = Add(Settings[Local], NAME_None);
			Control.Action = Action;
			Control.Local = Local;
		}
	}
	const auto* Sculpt = Selected->FindAction<UEvoAction_Sculpt>();
	if (Sculpt && Sculpt->Mode == EEvoSculptMode::Flatten)
	{
		Add({ System->HasPickedAltitude()
			? FText::Format(LOCTEXT("PickedPlateau", "Plateau {0} m · release"), FText::AsNumber(FMath::RoundToInt(System->GetPickedAltitude() * GetSimulation()->GetMetersPerAltitude())))
			: LOCTEXT("PickPlateau", "Alt + click picks an altitude"), 0.f, 0.f, 1.f, 1.f, true }, TEXT("Release"));
	}
	if (Selected->IsGlobalTool())
	{
		Add({ LOCTEXT("SeaApply", "Apply"), 0.f, 0.f, 1.f, 1.f, true }, TEXT("Apply"));
		Add({ LOCTEXT("SeaSaveApply", "Keep this world, then apply"), 0.f, 0.f, 1.f, 1.f, true }, TEXT("SaveApply"));
		Add({ LOCTEXT("SeaCancel", "Give up"), 0.f, 0.f, 1.f, 1.f, true }, TEXT("Cancel"));
	}
	return Out;
}

void UEvoPowerBarWidget::Adjust(int32 Index)
{
	if (!Controls.IsValidIndex(Index)) { return; }
	const FControl Control = Controls[Index];
	UEvoPowerSubsystem* System = GetPowers();
	AEvoPlayerController* C = GetEvoController();
	if (Control.Action.IsValid())
	{
		// Buttons walk through their values and come back to the first one.
		const FEvoToolSetting& S = Control.Setting;
		Slide(Index, S.Value + S.Step > S.Max + 0.001f ? S.Min : S.Value + S.Step);
		return;
	}
	if (Control.Command == TEXT("Release") && System) { System->ClearPickedAltitude(); }
	else if (Control.Command == TEXT("Apply") && C) { C->ApplyGlobalTool(false); }
	else if (Control.Command == TEXT("SaveApply") && C) { C->ApplyGlobalTool(true); }
	else if (Control.Command == TEXT("Cancel") && C && System && GetSimulation())
	{
		// Each global action gives up what was prepared (the sea target, the sky of the sliders).
		if (UEvoPowerDefinition* Selected = C->GetSelectedPower())
		{
			for (UEvoPowerAction* Action : Selected->Actions) { if (Action) { Action->CancelSettings(System); } }
		}
		C->ClearPower();
	}
	Refresh();
}

void UEvoPowerBarWidget::Slide(int32 Index, float Value)
{
	UEvoPowerSubsystem* System = GetPowers();
	const auto* Controller = GetEvoController();
	if (!Controls.IsValidIndex(Index) || !System || !Controller) { return; }
	const FControl Control = Controls[Index];
	if (Control.Action.IsValid())
	{
		Control.Action->ChangeSetting(System, Control.Local, Value);
		System->TouchSettings();
	}
	else
	{
		FEvoBrush Brush = System->GetBrush(Controller->GetSelectedPower());
		if (Control.Command == TEXT("Radius")) { Brush.Radius = Value; }
		else if (Control.Command == TEXT("Strength")) { Brush.Strength = Value; }
		else if (Control.Command == TEXT("Softness")) { Brush.Softness = Value; }
		System->SetBrush(Brush);
	}
	Refresh();
}

void UEvoPowerBarWidget::UpdateControls(UEvoPowerDefinition* Selected)
{
	if (!SettingClass || !SliderClass) { return; }
	const TArray<FControl> Wanted = MakeControls(Selected);
	SettingsBox->SetVisibility(Wanted.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
	SettingsBox->SetWrapSize(1034.f);
	bool bSame = Wanted.Num() == Controls.Num() && SettingsBox->GetChildrenCount() == Wanted.Num();
	for (int32 I = 0; bSame && I < Wanted.Num(); ++I) { bSame = Wanted[I].Setting.bButton == Controls[I].Setting.bButton; }
	Controls = Wanted;
	if (!bSame)
	{
		SettingsBox->ClearChildren();
		for (const FControl& Control : Controls)
		{
			UUserWidget* Child = nullptr;
			if (Control.Setting.bButton)
			{
				auto* Choice = CreateWidget<UEvoChoiceButtonWidget>(this, SettingClass);
				Choice->OnChosen.AddUniqueDynamic(this, &ThisClass::Adjust);
				Child = Choice;
			}
			else
			{
				auto* Slider = CreateWidget<UEvoSliderWidget>(this, SliderClass);
				Slider->OnMoved.AddUniqueDynamic(this, &ThisClass::Slide);
				Child = Slider;
			}
			UWrapBoxSlot* BoxSlot = SettingsBox->AddChildToWrapBox(Child);
			BoxSlot->SetPadding(FMargin(4, 2));
			BoxSlot->SetVerticalAlignment(VAlign_Center);
		}
	}
	for (int32 I = 0; I < Controls.Num(); ++I)
	{
		const FEvoToolSetting& S = Controls[I].Setting;
		if (S.bButton) { CastChecked<UEvoChoiceButtonWidget>(SettingsBox->GetChildAt(I))->Setup(I, S.Label, FText::GetEmpty()); }
		else { CastChecked<UEvoSliderWidget>(SettingsBox->GetChildAt(I))->Setup(I, S.Label, S.Value, S.Min, S.Max, S.Step); }
	}
}

FText UEvoPowerBarWidget::DescribeTool(const UEvoPowerDefinition& Tool) const
{
	// Exceptional interventions: what they are for, what they risk, what stays.
	TArray<FText> Lines = { Tool.Description };
	TArray<FText> Choice;
	if (!Tool.Benefit.IsEmpty()) { Choice.Add(FText::Format(LOCTEXT("ToolBenefit", "For: {0}"), Tool.Benefit)); }
	if (!Tool.Risk.IsEmpty()) { Choice.Add(FText::Format(LOCTEXT("ToolRisk", "Risk: {0}"), Tool.Risk)); }
	if (!Tool.Trace.IsEmpty()) { Choice.Add(FText::Format(LOCTEXT("ToolTrace", "Afterwards: {0}"), Tool.Trace)); }
	if (!Choice.IsEmpty()) { Lines.Add(FText::Join(FText::FromString(TEXT("  ")), Choice)); }
	return FText::Join(FText::FromString(TEXT("\n")), Lines);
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
	if (bSwitch)
	{
		// A number key shows the tool where it lives.
		Page = GetPage(*Active);
		PageFamily[Page] = FMath::Max(0, GetFamilies(Page).IndexOfByKey(Active->GetFamily()));
	}
	if (bSwitch || WorldGeneration != Simulation->GetWorldGeneration() || System->GetAvailablePowers().Num() != BuiltPowerCount)
	{
		WorldGeneration = Simulation->GetWorldGeneration();
		RebuildButtons();
	}
	UpdateControls(Controller->GetSelectedPower());
	PinButton->SetIsEnabled(Active != nullptr);
	SetText(PinText, Active && Favorites.Contains(AssetKey(Selection)) ? LOCTEXT("UnpinTool", "Unpin") : LOCTEXT("PinTool", "Pin tool"));
	UndoButton->SetIsEnabled(System->CanUndo());
	RedoButton->SetIsEnabled(System->CanRedo());
	SetText(UndoText, !System->CanUndo() ? LOCTEXT("UndoHint", "Undo · Ctrl+Z")
		: System->HasFreeEditing() ? FText::Format(LOCTEXT("UndoStrokes", "Undo ({0})"), FText::AsNumber(System->GetUndoCount()))
		: FText::Format(LOCTEXT("UndoNow", "Undo · {0} s"), FText::AsNumber(FMath::CeilToInt(System->GetUndoTimeRemaining()))));

	const auto* Shown = HoveredPower ? HoveredPower.Get() : Active;
	InfoTitleText->SetVisibility(Shown ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	InfoText->SetVisibility(Shown ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	if (!Shown)
	{
		SetText(InfoTitleText, FText::GetEmpty());
		SetText(InfoText, FText::GetEmpty());
		SetText(GestureText, Page == FavoritePage ? LOCTEXT("PinHelp", "Select a tool and use Pin tool to keep it here.")
			: Page != EditPage ? LOCTEXT("WatchHelp", "Right-drag to turn · Wheel to zoom · Double-click a creature to follow")
			: LOCTEXT("EditHint", "Choose a tool, set its brush and paint on the planet. Life goes on while you edit. Ctrl+Z undoes, Ctrl+Shift+Z redoes."));
		return;
	}
	FText Title = !System->UsesDivineEnergy() ? Shown->DisplayName
		: System->GetCost(Shown) <= 0.f ? FText::Format(LOCTEXT("FreeTool", "{0}  \u00B7  free"), Shown->DisplayName)
		: FText::Format(LOCTEXT("PowerTitleCost", "{0}  \u00B7  {1} energy"), Shown->DisplayName, FText::AsNumber(Shown->Cost));
	if (Shown->bRequiresConfirmation) { Title = FText::Format(LOCTEXT("DangerTool", "Danger · {0}"), Title); }
	FText Node;
	const bool bLocked = System->IsToolLocked(Shown, &Node);
	if (bLocked) { Title = FText::Format(LOCTEXT("LockedTool", "{0} · opens with {1}"), Shown->DisplayName, Node); }
	else if (!System->CanAfford(Shown)) { Title = FText::Format(LOCTEXT("LowEnergyTool", "{0} · Not enough energy"), Title); }
	if (Active && Active != Shown) { Title = FText::Format(LOCTEXT("ActiveTool", "Active · {0}    /    {1}"), Active->DisplayName, Title); }
	SetText(InfoTitleText, Title);
	// While the cursor is on the planet, what is at stake replaces the description.
	const bool bAim = Active && Active == Shown && Controller->HasStakes();
	SetText(InfoText, bAim ? System->DescribeStakesText(Controller->GetStakes()) : DescribeTool(*Shown));

	TArray<FText> Help;
	if (Shown->FindAction<UEvoAction_PairedRelease>())
	{
		Help.Add(System->FirstSite == INDEX_NONE ? LOCTEXT("PairA", "Click land A, then B") : LOCTEXT("PairB", "Click land B"));
	}
	else
	{
		Help.Add(Shown->bRequiresConfirmation ? LOCTEXT("ConfirmGesture", "Click twice on the zone")
			: Shown->bContinuous ? LOCTEXT("HoldGesture", "Hold left click") : LOCTEXT("ClickGesture", "Left click"));
		if (!Shown->UsesSharedBrush() && !Shown->IsGlobalTool()) { Help.Add(FText::Format(LOCTEXT("ToolRadius", "Radius {0} cells"), FText::AsNumber(Shown->RadiusCells))); }
	}
	const auto* Zone = Shown->FindAction<UEvoAction_ExperimentZone>();
	const auto* Blessing = Shown->FindAction<UEvoAction_Blessing>();
	if (Zone || Blessing) { Help.Add(FText::Format(LOCTEXT("TimedTool", "{0} simulated s"), FText::AsNumber(Zone ? Zone->Duration : Blessing->Duration))); }
	else if (Shown->ImpactDelay > 0) { Help.Add(FText::Format(LOCTEXT("ToolImpact", "Impact in {0} real s"), FText::AsNumber(Shown->ImpactDelay))); }
	else if (Shown->FindAction<UEvoAction_ModifyHumidity>() || (Shown->FindAction<UEvoAction_ModifyTemperature>() && !Shown->bRequiresConfirmation))
	{ Help.Add(LOCTEXT("GradualTool", "Gradual climate change")); }
	else if (Shown->FindAction<UEvoAction_MutationBoost>()) { Help.Add(LOCTEXT("FadingTool", "Fades over time")); }
	else { Help.Add(LOCTEXT("InstantTool", "Immediate")); }
	if (Shown->UsesSharedBrush() && Shown->GetFamily() == EEvoToolFamily::Terrain) { Help.Add(LOCTEXT("PickGesture", "Alt + click picks an altitude")); }
	Help.Add(!Shown->bUndoable ? LOCTEXT("CancelGesture", "Esc before use · No undo")
		: System->HasFreeEditing() ? LOCTEXT("UndoFreely", "Ctrl+Z · Ctrl+Shift+Z · Esc to exit") : LOCTEXT("UndoGesture", "Ctrl+Z within 10 s · Esc to exit"));
	SetText(GestureText, FText::Join(FText::FromString(TEXT("   ·   ")), Help));
}

#undef LOCTEXT_NAMESPACE
