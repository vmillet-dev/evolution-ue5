// Evolution — the tray of the tools and of their settings.

#include "UI/EvoToolTrayWidget.h"
#include "UI/Kit/EvoStyled.h"
#include "Core/EvoOptions.h"
#include "UI/EvoSettingWidget.h"
#include "UI/EvoUIStyle.h"
#include "Planet/EvoSelectionComponent.h"
#include "Powers/EvoToolComponent.h"
#include "Save/EvoPlanetSubsystem.h"
#include "UI/EvoScreensComponent.h"
#include "Powers/EvoPowerDefinition.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Powers/EvoPowerWords.h"
#include "Simulation/EvoSimulation.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Core/EvoInputSettings.h"
#include "Engine/Texture2D.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"

#define LOCTEXT_NAMESPACE "EvoTray"

/** Settings held by the tray itself. Under a name of their own: files compiled together see what stands at the top of one another, and a parameter called Radius would stop everything. */
namespace EvoTraySettings
{
	const FName Radius(TEXT("Radius")), Force(TEXT("Force")), Edge(TEXT("Edge")), ZoneRadius(TEXT("ZoneRadius"));
}

namespace
{
	ESlateVisibility Shows(bool bShown, ESlateVisibility How = ESlateVisibility::SelfHitTestInvisible) { return bShown ? How : ESlateVisibility::Collapsed; }

	FText Cells(float Value)
	{
		return FText::Format(LOCTEXT("SizeCells", "{0} {0}|plural(one=cell,other=cells)"), FMath::Max(1, FMath::RoundToInt(Value)));
	}

	/** The zone of the laboratory: placed first, its conditions are set on a card beside it. */
	const UEvoAction_ExperimentZone* GetLabZone(const UEvoPowerDefinition& Tool)
	{
		const auto* Zone = Tool.FindAction<UEvoAction_ExperimentZone>();
		return Zone && Zone->bAdjustable ? Zone : nullptr;
	}
}

// ------------------------------------------------------------------------------------------------ Tile

void UEvoToolTileWidget::NativeConstruct()
{
	Button->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleClicked);
	Button->OnHovered.AddUniqueDynamic(this, &ThisClass::HandleHovered);
	Button->OnUnhovered.AddUniqueDynamic(this, &ThisClass::HandleUnhovered);
	Super::NativeConstruct();
}

void UEvoToolTileWidget::Setup(int32 InTool, float Width)
{
	Tool = InTool;
	Frame->SetWidthOverride(Width);
	const UEvoPowerSubsystem* Powers = GetPowers();
	const UEvoPowerDefinition* Definition = Powers && Powers->GetAvailablePowers().IsValidIndex(Tool) ? Powers->GetAvailablePowers()[Tool] : nullptr;
	if (!Definition) { return; }
	SetText(Label, Definition->GetShortName());
	if (Definition->Icon && Sign->GetBrush().GetResourceObject() != Definition->Icon) { Sign->SetBrushResourceObject(Definition->Icon); }
	Refresh();
}

void UEvoToolTileWidget::Refresh()
{
	const UEvoPowerSubsystem* Powers = GetPowers();
	const UEvoPowerDefinition* Definition = Powers && Powers->GetAvailablePowers().IsValidIndex(Tool) ? Powers->GetAvailablePowers()[Tool] : nullptr;
	if (!Definition) { return; }
	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	bLocked = Powers->IsToolLocked(Definition);
	const float Cost = Powers->UsesDivineEnergy() ? Powers->GetCost(Definition) : 0.f;
	// A long word, or a large text, gets smaller rather than leaving its tile.
	FSlateFontInfo Font = Style.MakeFont(Style.Label);
	Font.Size += UEvoOptions::Values().bLargeText ? 2.f : 0.f;
	const float Room = Frame->GetWidthOverride() - 6.f, Wide = FSlateApplication::IsInitialized() ? FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Label->GetText(), Font).X : 0.f;
	if (Wide > Room && Room > 0.f) { Font.Size = FMath::FloorToFloat(Font.Size * 4.f * Room / Wide) / 4.f; }
	if (!FMath::IsNearlyEqual(Label->GetFont().Size, Font.Size)) { Label->SetFont(Font); }
	const EEvoTone Ink = bLocked || !Powers->CanAfford(Definition) ? EEvoTone::Quiet : EEvoTone::Ivory;
	EvoKit::SetTone(Label, Ink);
	EvoKit::SetTone(Sign, Ink);
	LockSign->SetVisibility(Shows(bLocked, ESlateVisibility::HitTestInvisible));
	PricePart->SetVisibility(Shows(!bLocked && Cost > 0.f, ESlateVisibility::HitTestInvisible));
	SetText(PriceText, FText::AsNumber(FMath::CeilToInt(Cost)));
	Mark->SetVisibility(bHovered ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
}

// ------------------------------------------------------------------------------------------------ Tray

TArray<int32> UEvoToolTrayWidget::GetToolsOf(const UEvoPowerSubsystem& Powers, EEvoShelf Family)
{
	const TArray<UEvoPowerDefinition*>& All = Powers.GetAvailablePowers();
	TArray<int32> Out;
	for (int32 I = 0; I < All.Num(); ++I) { if (All[I] && All[I]->GetShelf() == Family) { Out.Add(I); } }
	Out.StableSort([&All](int32 A, int32 B) { return All[A]->Order < All[B]->Order; });
	return Out;
}

TArray<FText> UEvoToolTrayWidget::GetKeys(const UEvoPowerSubsystem& Powers, int32 Tool)
{
	const TArray<UEvoPowerDefinition*>& All = Powers.GetAvailablePowers();
	const EEvoShelf Shelf = All.IsValidIndex(Tool) ? All[Tool]->GetShelf() : EEvoShelf::None;
	const int32 Place = GetToolsOf(Powers, Shelf).IndexOfByKey(Tool);
	if (!EvoShelf::IsFamily(Shelf) || Place == INDEX_NONE || Place >= EvoShelf::MaxTools) { return {}; }
	auto Key = [](int32 Digit) { return FText::AsCultureInvariant(FString::FromInt(Digit)); };
	return { Key(static_cast<int32>(Shelf) - static_cast<int32>(EEvoShelf::Land) + 1), Key((Place + 1) % 10) };
}

void UEvoToolTrayWidget::NativeConstruct()
{
	BackButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleBack);
	UndoButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleUndo);
	GiveUpButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleGiveUp);
	ApplyButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleApply);
	KeepButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleKeep);
	ReleaseButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleRelease);
	SetVisibility(ESlateVisibility::Collapsed);
	Super::NativeConstruct();
}

void UEvoToolTrayWidget::ShowFamily(EEvoShelf InFamily)
{
	// Fading out, it keeps showing what it showed.
	if (EvoShelf::IsFamily(InFamily))
	{
		Family = InFamily;
		RefreshNow();
	}
	Appear(EvoShelf::IsFamily(InFamily));
}

void UEvoToolTrayWidget::RebuildTiles()
{
	const UEvoPowerSubsystem* Powers = GetPowers();
	if (!Powers || !TileClass) { return; }
	const TArray<int32> Tools = GetToolsOf(*Powers, Family);
	const float Width = Tools.Num() * TileWidth > SettingsRoom + 239.f ? NarrowTile : TileWidth;
	while (Tiles.Num() > Tools.Num()) { Tiles.Pop()->RemoveFromParent(); }
	for (int32 I = 0; I < Tools.Num(); ++I)
	{
		if (!Tiles.IsValidIndex(I))
		{
			UEvoToolTileWidget* Tile = CreateWidget<UEvoToolTileWidget>(this, TileClass);
			Tile->OnTaken.AddUniqueDynamic(this, &ThisClass::HandleTaken);
			TileBox->AddChildToHorizontalBox(Tile);
			Tiles.Add(Tile);
		}
		Tiles[I]->Setup(Tools[I], Width);
	}
	EmptyText->SetVisibility(Shows(Tools.IsEmpty(), ESlateVisibility::HitTestInvisible));
	BuiltFamily = Family;
}

void UEvoToolTrayWidget::Refresh()
{
	const UEvoToolComponent* Tools = GetTools();
	const UEvoSimulation* Simulation = GetSimulation();
	if (!Tools || !Simulation || !EvoShelf::IsFamily(Family))
	{
		return;
	}
	if (BuiltFamily != Family || BuiltWorld != Simulation->GetWorldGeneration())
	{
		BuiltWorld = Simulation->GetWorldGeneration();
		RebuildTiles();
	}
	UEvoPowerDefinition* Tool = Tools->GetTool();
	if (ToolShown != Tools->GetIndex())
	{
		ToolShown = Tools->GetIndex();
		// Overwriting the world kept before is never a habit: asked for again with each tool.
		bKeepWorld = false;
	}
	ListPart->SetVisibility(Shows(Tool == nullptr));
	SettingsPart->SetVisibility(Shows(Tool != nullptr));
	if (Tool) { RefreshSettings(*Tool); }
}

TArray<UEvoToolTrayWidget::FControl> UEvoToolTrayWidget::MakeControls(UEvoPowerDefinition& Tool) const
{
	TArray<FControl> Out;
	UEvoPowerSubsystem* Powers = GetPowers();
	if (!Powers) { return Out; }
	auto Add = [&Out](const FEvoToolSetting& Setting, FName Command) { FControl& Control = Out.AddDefaulted_GetRef(); Control.Setting = Setting; Control.Command = Command; };
	if (GetLabZone(Tool))
	{
		Add({ LOCTEXT("SizeName", "Size"), Cells(Tool.RadiusCells), Tool.RadiusCells, 1.f, 6.f, 1.f, 240.f }, EvoTraySettings::ZoneRadius);
		return Out;
	}
	for (UEvoPowerAction* Action : Tool.Actions)
	{
		TArray<FEvoToolSetting> Settings;
		if (Action) { Action->GetSettings(Powers, Settings); }
		for (int32 Local = 0; Local < Settings.Num(); ++Local)
		{
			Add(Settings[Local], NAME_None);
			Out.Last().Action = Action;
			Out.Last().Local = Local;
		}
	}
	// What the tool is, before how much of it.
	Out.StableSort([](const FControl& A, const FControl& B) { return !A.Setting.Choices.IsEmpty() && B.Setting.Choices.IsEmpty(); });
	if (Tool.UsesSharedBrush())
	{
		const FEvoBrush Brush = Powers->GetBrush(&Tool);
		Add({ LOCTEXT("SizeName", "Size"), Cells(Brush.Radius), Brush.Radius, 0.f, 12.f, 1.f, 200.f }, EvoTraySettings::Radius);
		if (Tool.HasBrushForce())
		{
			Add({ LOCTEXT("ForceName", "Strength"), Brush.Strength < 0.7f ? LOCTEXT("ForceLight", "light") : Brush.Strength < 1.4f ? LOCTEXT("ForceNormal", "normal")
				: Brush.Strength < 2.2f ? LOCTEXT("ForceStrong", "marked") : LOCTEXT("ForceVery", "very strong"), Brush.Strength, 0.25f, 3.f, 0.25f, 200.f }, EvoTraySettings::Force);
			Add({ LOCTEXT("EdgeName", "Edge"), Brush.Softness < 0.25f ? LOCTEXT("EdgeSharp", "sharp") : Brush.Softness < 0.75f ? LOCTEXT("EdgeSoft", "soft") : LOCTEXT("EdgeVery", "very soft"),
				Brush.Softness, 0.f, 1.f, 0.1f, 170.f }, EvoTraySettings::Edge);
		}
	}
	return Out;
}

void UEvoToolTrayWidget::RefreshSettings(UEvoPowerDefinition& Tool)
{
	const UEvoPowerSubsystem* Powers = GetPowers();
	const UEvoSimulation* Simulation = GetSimulation();
	const UEvoToolComponent* Tools = GetTools();
	SetText(ToolName, Tool.GetShortName());
	if (Tool.Icon && ToolSign->GetBrush().GetResourceObject() != Tool.Icon) { ToolSign->SetBrushResourceObject(Tool.Icon); }

	// ---- What stands on the right: undo, price, or the buttons that apply a change of the whole planet
	const bool bGlobal = Tool.IsGlobalTool();
	const float Cost = Powers->UsesDivineEnergy() ? Powers->GetCost(&Tool) : 0.f;
	const bool bUndo = Tool.bUndoable && !bGlobal, bPrice = Cost > 0.f && !bGlobal;
	UndoPart->SetVisibility(Shows(bUndo));
	PricePart->SetVisibility(Shows(bPrice, ESlateVisibility::HitTestInvisible));
	GlobalPart->SetVisibility(Shows(bGlobal));
	SetText(PriceText, FText::AsNumber(FMath::CeilToInt(Cost)));
	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	UndoButton->SetIsEnabled(Powers->CanUndo());
	for (UWidget* Piece : { static_cast<UWidget*>(UndoText), static_cast<UWidget*>(UndoSign) }) { EvoKit::SetTone(Piece, Powers->CanUndo() ? EEvoTone::Ivory : EEvoTone::Quiet, Powers->CanUndo() ? 1.f : 0.6f); }
	SetText(ApplyText, Cost > 0.f ? FText::Format(LOCTEXT("ApplyFor", "Apply for {0}"), FText::AsNumber(FMath::CeilToInt(Cost))) : LOCTEXT("Apply", "Apply"));
	KeepMark->SetVisibility(bKeepWorld ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);

	// ---- Altitude the plateau tool extends
	const auto* Sculpt = Tool.FindAction<UEvoAction_Sculpt>();
	const bool bPlateau = Sculpt && Sculpt->Mode == EEvoSculptMode::Flatten;
	PlateauPart->SetVisibility(Shows(bPlateau));
	if (bPlateau)
	{
		const bool bPicked = Powers->HasPickedAltitude();
		SetText(PlateauText, bPicked ? FText::Format(LOCTEXT("PlateauAt", "{0} m"), EvoPowerWords::Number(FMath::RoundToFloat(Powers->GetPickedAltitude() * Simulation->GetMetersPerAltitude()))) : LOCTEXT("PlateauFree", "where it starts"));
		PlateauHelp->SetVisibility(Shows(!bPicked, ESlateVisibility::HitTestInvisible));
		ReleaseButton->SetVisibility(Shows(bPicked, ESlateVisibility::Visible));
	}

	// ---- The settings, all of them at their place: they shrink together when there is no room left
	const TArray<FControl> Wanted = MakeControls(Tool);
	bool bSame = Wanted.Num() == Shown.Num();
	for (int32 I = 0; bSame && I < Wanted.Num(); ++I) { bSame = Wanted[I].Setting.Choices.Num() == Controls[I].Setting.Choices.Num(); }
	Controls = Wanted;
	if (!bSame && SettingClass)
	{
		SettingBox->ClearChildren();
		Shown.Reset();
		for (int32 I = 0; I < Controls.Num(); ++I)
		{
			UEvoSettingWidget* Setting = CreateWidget<UEvoSettingWidget>(this, SettingClass);
			Setting->OnChanged.AddUniqueDynamic(this, &ThisClass::HandleChanged);
			Setting->OnToggled.AddUniqueDynamic(this, &ThisClass::HandleToggled);
			UHorizontalBoxSlot* Place = SettingBox->AddChildToHorizontalBox(Setting);
			Place->SetVerticalAlignment(VAlign_Center);
			Place->SetPadding(FMargin(I > 0 ? SettingGap : 0.f, 0.f, 0.f, 0.f));
			Shown.Add(Setting);
		}
	}
	if (bGlobal) { GlobalPart->ForceLayoutPrepass(); }
	float Fixed = SettingGap * FMath::Max(0, Controls.Num() - 1), Free = 0.f;
	for (const FControl& Control : Controls) { (Control.Setting.Choices.IsEmpty() ? Free : Fixed) += Control.Setting.Width; }
	Fixed += (bGlobal ? GlobalPart->GetDesiredSize().X : bUndo ? 144.f : bPrice ? 64.f : 0.f) + (bPlateau ? 200.f : 0.f) + (bUndo || bPrice || bGlobal ? SettingGap : 0.f);
	// Letters are a little wider on some screens: a few pixels are left for them.
	const float Share = Free > 0.f ? FMath::Min(1.f, (SettingsRoom - 4.f - Fixed) / Free) : 1.f;
	for (int32 I = 0; I < Shown.Num() && I < Controls.Num(); ++I)
	{
		const FEvoToolSetting& Setting = Controls[I].Setting;
		Shown[I]->Show(I, Setting, Setting.Choices.IsEmpty() ? FMath::FloorToFloat(Setting.Width * Share) : Setting.Width);
	}

	// ---- A tool without settings says what it does and how to use it
	const bool bLab = GetLabZone(Tool) != nullptr;
	if (auto* Place = Cast<UHorizontalBoxSlot>(WordsPart->Slot)) { Place->SetPadding(FMargin(Controls.IsEmpty() ? 8.f : SettingGap, 0.f, 0.f, 0.f)); }
	WordsPart->SetVisibility(Shows(Controls.IsEmpty() || bLab, ESlateVisibility::HitTestInvisible));
	SetText(WordsText, bLab ? (Tools && Tools->GetPlacedCell() != INDEX_NONE ? LOCTEXT("LabPlaced", "Set the question on the card beside the zone. A click elsewhere moves it.") : LOCTEXT("LabPlace", "Click the place to study: its question comes next."))
		: Tool.Description);
	WordsText->SetWrapTextAt(bLab ? 430.f : 690.f);
	SetText(UseText, bLab ? FText::GetEmpty() : DescribeUse(*Powers, Tool));
	UseText->SetVisibility(Shows(!bLab, ESlateVisibility::HitTestInvisible));
}

FText UEvoToolTrayWidget::DescribeUse(const UEvoPowerSubsystem& Powers, const UEvoPowerDefinition& Tool)
{
	TArray<FText> Help;
	if (Tool.IsGlobalTool()) { Help.Add(LOCTEXT("UseGlobal", "Prepared here, then applied to the whole planet")); }
	else if (Tool.FindAction<UEvoAction_PairedRelease>())
	{
		Help.Add(Powers.FirstSite == INDEX_NONE ? LOCTEXT("PairA", "Click the first land, then the second") : LOCTEXT("PairB", "Now click the second land"));
		if (const UEvoSimulation* Simulation = UEvoSimulation::Get(&Powers))
		{
			// The species comes from the portraits of the bottom line.
			const UEvoSelectionComponent* Selection = UEvoSelectionComponent::Get(&Powers);
			const FEvoSpecies* Species = Simulation->FindSpecies(Powers.FirstSite != INDEX_NONE ? Powers.ReleaseSpecies : Selection ? Selection->GetInspectedSpecies() : INDEX_NONE);
			if (Species) { Help.Add(Species->Name); }
		}
	}
	else
	{
		Help.Add(Tool.bRequiresConfirmation && (Tool.IsGlobalTool() || UEvoOptions::Values().bConfirm) ? LOCTEXT("UseTwice", "Click twice on the zone") : Tool.bContinuous ? LOCTEXT("UseHold", "Hold the left button and move") : LOCTEXT("UseClick", "One click"));
	}
	if (Tool.UsesSharedBrush() && Tool.bUndoable) { Help.Add(LOCTEXT("UsePick", "Alt + click picks an altitude")); }
	if (Tool.bUndoable) { Help.Add(FText::Format(Powers.HasFreeEditing() ? LOCTEXT("UseUndo", "Ctrl+{0} undoes, Ctrl+Shift+{0} redoes") : LOCTEXT("UseUndoSoon", "Ctrl+{0} within 10 s undoes and refunds"), UEvoInputSettings::Word(&Powers, TEXT("Undo")))); }
	return FText::Join(LOCTEXT("UseDot", " · "), Help);
}

FText UEvoToolTrayWidget::DescribePrice(const UEvoPowerDefinition& Tool) const
{
	const UEvoPowerSubsystem* Powers = GetPowers();
	FText Node;
	if (Powers->IsToolLocked(&Tool, &Node)) { return FText::Format(LOCTEXT("PriceLocked", "Opens with \"{0}\" in the research"), Node); }
	const float Cost = Powers->UsesDivineEnergy() ? Powers->GetCost(&Tool) : 0.f;
	if (Cost <= 0.f) { return Tool.bUndoable ? LOCTEXT("PriceFreeUndo", "Free here, and can be undone") : LOCTEXT("PriceFree", "Free here"); }
	const int32 Missing = FMath::CeilToInt(Cost - Powers->GetEnergy());
	return Missing > 0 ? FText::Format(LOCTEXT("PriceMissing", "{0} energy: {1} missing"), FMath::CeilToInt(Cost), Missing) : FText::Format(LOCTEXT("PriceEnergy", "{0} energy"), FMath::CeilToInt(Cost));
}

bool UEvoToolTrayWidget::ReadTip(const FVector2D& ScreenPoint, FEvoTip& OutTip, FGeometry& OutAnchor) const
{
	const UEvoPowerSubsystem* Powers = GetPowers();
	const UEvoToolComponent* Tools = GetTools();
	if (!Powers || !Tools || !IsUnder(this, ScreenPoint))
	{
		return false;
	}
	const UEvoPowerDefinition* Held = Tools->GetTool();
	auto Explain = [&](int32 Index, const UEvoPowerDefinition& Tool)
	{
		OutTip.Title = Tool.DisplayName;
		OutTip.Keys = GetKeys(*Powers, Index);
		TArray<FText> Lines = { Tool.Description };
		if (!Tool.Benefit.IsEmpty()) { Lines.Add(FText::Format(LOCTEXT("ToolBenefit", "For: {0}"), Tool.Benefit)); }
		if (!Tool.Risk.IsEmpty()) { Lines.Add(FText::Format(LOCTEXT("ToolRisk", "Risk: {0}"), Tool.Risk)); }
		if (!Tool.Trace.IsEmpty()) { Lines.Add(FText::Format(LOCTEXT("ToolTrace", "Afterwards: {0}"), Tool.Trace)); }
		OutTip.Body = FText::Join(FText::FromString(TEXT("\n")), Lines);
		OutTip.Note = DescribePrice(Tool);
	};
	if (!Held)
	{
		for (const UEvoToolTileWidget* Tile : Tiles)
		{
			if (!IsUnder(Tile, ScreenPoint) || !Powers->GetAvailablePowers().IsValidIndex(Tile->GetTool())) { continue; }
			OutAnchor = Tile->GetCachedGeometry();
			Explain(Tile->GetTool(), *Powers->GetAvailablePowers()[Tile->GetTool()]);
			return true;
		}
		return false;
	}
	for (const UEvoSettingWidget* Setting : Shown) { if (Setting->ReadTip(ScreenPoint, OutTip, OutAnchor)) { return true; } }
	if (IsUnder(BackButton, ScreenPoint))
	{
		OutAnchor = BackButton->GetCachedGeometry();
		OutTip.Title = LOCTEXT("BackTip", "Back to the tools");
		OutTip.Keys = { NSLOCTEXT("EvoUI", "KeyEscape", "Esc") };
		return true;
	}
	if (IsUnder(Head, ScreenPoint))
	{
		OutAnchor = Head->GetCachedGeometry();
		Explain(Tools->GetIndex(), *Held);
		OutTip.Note = FText::Format(LOCTEXT("HeadNote", "{0}\n{1}"), DescribeUse(*Powers, *Held), DescribePrice(*Held));
		return true;
	}
	if (IsUnder(UndoPart, ScreenPoint))
	{
		OutAnchor = UndoPart->GetCachedGeometry();
		OutTip.Title = LOCTEXT("UndoTip", "Undo the last stroke");
		OutTip.Keys = { FText::Format(LOCTEXT("KeyUndo", "Ctrl+{0}"), UEvoInputSettings::Word(this, TEXT("Undo"))) };
		OutTip.Body = !Powers->CanUndo() ? LOCTEXT("UndoNone", "Nothing to undo for now.")
			: Powers->HasFreeEditing() ? FText::Format(LOCTEXT("UndoSome", "{0} {0}|plural(one=stroke,other=strokes) can be undone. The relief comes back, not the life that was there. Ctrl+Shift+{1} does it again."), Powers->GetUndoCount(), UEvoInputSettings::Word(this, TEXT("Undo")))
			: FText::Format(LOCTEXT("UndoSeconds", "Refunded for {0} s more."), FMath::CeilToInt(Powers->GetUndoTimeRemaining()));
		return true;
	}
	if (IsUnder(KeepButton, ScreenPoint))
	{
		OutAnchor = KeepButton->GetCachedGeometry();
		OutTip.Title = LOCTEXT("KeepTip", "Keep this world first");
		OutTip.Body = LOCTEXT("KeepTipBody", "The living world of now is kept before the change: pause menu, My planets.");
		return true;
	}
	return false;
}

// ------------------------------------------------------------------------------------------------ Orders

void UEvoToolTrayWidget::HandleTaken(int32 Tool)
{
	if (UEvoToolComponent* Tools = GetTools())
	{
		Tools->Select(Tool);
	}
	RefreshNow();
}

void UEvoToolTrayWidget::HandleBack()
{
	if (UEvoToolComponent* Tools = GetTools())
	{
		Tools->PutDown();
	}
	RefreshNow();
}

void UEvoToolTrayWidget::HandleChanged(int32 Index, float Value)
{
	UEvoPowerSubsystem* Powers = GetPowers();
	const UEvoToolComponent* Tools = GetTools();
	UEvoPowerDefinition* Tool = Tools ? Tools->GetTool() : nullptr;
	if (!Powers || !Tool || !Controls.IsValidIndex(Index)) { return; }
	const FControl Control = Controls[Index];
	if (Control.Action.IsValid())
	{
		Control.Action->ChangeSetting(Powers, Control.Local, Value);
		Powers->TouchSettings();
	}
	else if (Control.Command == EvoTraySettings::ZoneRadius)
	{
		// The world's own copy of the tool, never the asset.
		Tool->RadiusCells = Value;
		Powers->TouchSettings();
	}
	else
	{
		FEvoBrush Brush = Powers->GetSharedBrush(Tool);
		if (Control.Command == EvoTraySettings::Radius) { Brush.Radius = Value; }
		else if (Control.Command == EvoTraySettings::Force) { Brush.Strength = Value; }
		else if (Control.Command == EvoTraySettings::Edge) { Brush.Softness = Value; }
		Powers->SetBrush(Brush);
	}
	RefreshNow();
}

void UEvoToolTrayWidget::HandleToggled(int32 Index)
{
	UEvoPowerSubsystem* Powers = GetPowers();
	if (!Powers || !Controls.IsValidIndex(Index) || !Controls[Index].Action.IsValid()) { return; }
	Controls[Index].Action->ToggleSetting(Powers, Controls[Index].Local);
	Powers->TouchSettings();
	RefreshNow();
}

void UEvoToolTrayWidget::HandleUndo()
{
	if (UEvoToolComponent* Tools = GetTools())
	{
		Tools->Undo();
	}
	RefreshNow();
}

void UEvoToolTrayWidget::HandleGiveUp()
{
	UEvoToolComponent* Tools = GetTools();
	UEvoPowerSubsystem* Powers = GetPowers();
	if (UEvoPowerDefinition* Tool = Tools ? Tools->GetTool() : nullptr)
	{
		for (UEvoPowerAction* Action : Tool->Actions) { if (Action) { Action->CancelSettings(Powers); } }
		Powers->TouchSettings();
		Tools->PutDown();
	}
	RefreshNow();
}

void UEvoToolTrayWidget::HandleApply()
{
	UEvoToolComponent* Tools = GetTools();
	UEvoPlanetSubsystem* Planets = UEvoPlanetSubsystem::Get(this);
	const UEvoPowerDefinition* Tool = Tools ? Tools->GetTool() : nullptr;
	if (Tool && Tool->IsGlobalTool())
	{
		if (bKeepWorld && !(Planets && Planets->KeepNow(this, EEvoMomentKind::BeforeChange)))
		{
			GetScreens()->Say(LOCTEXT("SaveBeforeFailed", "The world could not be saved: nothing was changed."));
		}
		else
		{
			Tools->ApplyToPlanet(bKeepWorld);
		}
	}
	RefreshNow();
}

void UEvoToolTrayWidget::HandleKeep()
{
	bKeepWorld = !bKeepWorld;
	RefreshNow();
}

void UEvoToolTrayWidget::HandleRelease()
{
	if (UEvoPowerSubsystem* Powers = GetPowers()) { Powers->ClearPickedAltitude(); }
	RefreshNow();
}

#undef LOCTEXT_NAMESPACE
