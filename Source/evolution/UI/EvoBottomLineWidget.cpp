// Evolution — the line of the bottom.

#include "UI/EvoBottomLineWidget.h"
#include "UI/EvoSpeciesStripWidget.h"
#include "UI/EvoUIStyle.h"
#include "Powers/EvoPowerDefinition.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"

#define LOCTEXT_NAMESPACE "EvoLine"

EEvoShelf EvoShelf::Of(const UEvoPowerDefinition& Tool)
{
	switch (Tool.GetFamily())
	{
	case EEvoToolFamily::Terrain: return EEvoShelf::Land;
	case EEvoToolFamily::Vegetation: return EEvoShelf::Plants;
	case EEvoToolFamily::Climate: return EEvoShelf::Climate;
	case EEvoToolFamily::Wildlife:
	case EEvoToolFamily::Protection: return EEvoShelf::Animals;
	case EEvoToolFamily::Disturbance: return EEvoShelf::Wonders;
	default: return EEvoShelf::Lab;
	}
}

void UEvoShelfButtonWidget::NativePreConstruct()
{
	Super::NativePreConstruct();
	Paint();
}

void UEvoShelfButtonWidget::NativeConstruct()
{
	Button->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleClicked);
	Super::NativeConstruct();
}

void UEvoShelfButtonWidget::SetOpen(bool bInOpen)
{
	if (bOpen == bInOpen) { return; }
	bOpen = bInOpen;
	Paint();
}

void UEvoShelfButtonWidget::Paint()
{
	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	if (Sign && Picture) { Sign->SetBrushResourceObject(Picture); }
	SetText(Label, Word);
	const FLinearColor Ink = bOpen ? Style.Night : Style.Ivory;
	if (Sign) { Sign->SetColorAndOpacity(Ink); }
	if (Label) { Label->SetColorAndOpacity(FSlateColor(Ink)); }
	if (Button)
	{
		// Square: open, it stands on the whole height of the line.
		FButtonStyle Look = Style.MakeButton(bOpen ? EEvoButtonLook::Solid : EEvoButtonLook::Quiet, FMargin(0.f));
		for (FSlateBrush* Brush : { &Look.Normal, &Look.Hovered, &Look.Pressed, &Look.Disabled }) { Brush->OutlineSettings.CornerRadii = FVector4(0., 0., 0., 0.); }
		Button->SetStyle(Look);
	}
}

// ------------------------------------------------------------------------------------------------

void UEvoBottomLineWidget::NativeConstruct()
{
	Buttons.Reset();
	WidgetTree->ForEachWidget([this](UWidget* Widget)
	{
		if (auto* Found = Cast<UEvoShelfButtonWidget>(Widget))
		{
			Found->OnPressed.AddUniqueDynamic(this, &ThisClass::HandlePressed);
			Buttons.Add(Found);
		}
	});
	Super::NativeConstruct();
}

void UEvoBottomLineWidget::SetOpen(EEvoShelf Shelf)
{
	for (UEvoShelfButtonWidget* Item : Buttons) { Item->SetOpen(Item->Shelf == Shelf); }
}

void UEvoBottomLineWidget::Refresh()
{
	if (const UEvoPowerSubsystem* Powers = GetPowers())
	{
		EnergyPart->SetVisibility(Powers->UsesDivineEnergy() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
		SetText(EnergyText, FText::AsNumber(FMath::FloorToInt(Powers->GetEnergy())));
	}
	const FGeometry& Whole = GetCachedGeometry();
	auto Edge = [&Whole](const UWidget* Widget, double Share) { const FGeometry& Place = Widget->GetCachedGeometry(); return Whole.AbsoluteToLocal(Place.LocalToAbsolute(FVector2D(Place.GetLocalSize().X * Share, 0.))).X; };
	const UEvoShelfButtonWidget* const* Lenses = Buttons.FindByPredicate([](const UEvoShelfButtonWidget* Item) { return Item->Shelf == EEvoShelf::Lenses; });
	auto* Centre = Cast<UCanvasPanelSlot>(Middle->Slot);
	if (Whole.GetLocalSize().X > 1. && Middle->GetCachedGeometry().GetLocalSize().X > 1. && Lenses && Centre)
	{
		// On a narrow screen the middle of the line gives way to the lenses.
		const double Shift = Centre->GetPosition().X, Free = Edge(*Lenses, 0.) - Edge(Middle, 1.) + Shift;
		Centre->SetPosition(FVector2D(FMath::Min(0., Free), 0.));
		// The species take what it leaves them: five places and the count of the others on a wide screen, fewer on a narrow one.
		constexpr double CellWidth = 88.;
		Species->SetRoom(FMath::Max(2, FMath::FloorToInt32((Edge(Middle, 0.) - Edge(Species, 0.)) / CellWidth)));
	}
	Species->RefreshNow();
}

bool UEvoBottomLineWidget::ReadTip(const FVector2D& ScreenPoint, FEvoTip& OutTip, FGeometry& OutAnchor) const
{
	if (Species->ReadTip(ScreenPoint, OutTip, OutAnchor)) { return true; }
	const UEvoPowerSubsystem* Powers = GetPowers();
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	if (Powers && Simulation && IsUnder(EnergyPart, ScreenPoint))
	{
		OutAnchor = EnergyPart->GetCachedGeometry();
		OutTip.Title = LOCTEXT("EnergyTip", "Divine energy");
		OutTip.Body = FText::Format(LOCTEXT("EnergyTipBody", "{0} out of {1}. It comes back by itself, faster when several species thrive together."),
			FText::AsNumber(FMath::FloorToInt(Powers->GetEnergy())), FText::AsNumber(FMath::RoundToInt(Powers->GetMaxEnergy())));
		return true;
	}
	return false;
}

#undef LOCTEXT_NAMESPACE
