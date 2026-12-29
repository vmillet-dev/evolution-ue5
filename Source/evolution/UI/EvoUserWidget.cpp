// Evolution — base widget.

#include "UI/EvoUserWidget.h"
#include "UI/EvoUIStyle.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Objectives/EvoObjectiveSubsystem.h"
#include "Narrative/EvoJournalSubsystem.h"
#include "Game/EvoPlayerController.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "Components/Button.h"
#include "Components/BackgroundBlur.h"
#include "Components/Border.h"
#include "Components/Image.h"
#include "Components/EditableTextBox.h"
#include "Blueprint/WidgetTree.h"
#include "Core/EvoOptions.h"

void UEvoUserWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (auto* SizeButton = Cast<UButton>(GetWidgetFromName(TEXT("TextSizeButton"))))
	{
		SizeButton->OnClicked.AddUniqueDynamic(this, &ThisClass::ToggleTextSize);
	}
	RefreshTextSize();
	RefreshTimer = 0.f;
	Refresh();
	OnRefreshed();
}

void UEvoUserWidget::ToggleTextSize()
{
	UEvoOptions::Get().Change([](FEvoOptionValues& V) { V.bLargeText = !V.bLargeText; });
	RefreshTextSize();
}

void UEvoUserWidget::RefreshTextSize()
{
	if (!WidgetTree) { return; }
	RefreshContrast();
	if (bEnlarged == UEvoOptions::Values().bLargeText) { return; }
	bEnlarged = UEvoOptions::Values().bLargeText;
	// Each WBP owns its own tree, including dynamically added journal and map entries.
	const int32 Delta = bEnlarged ? 2 : -2;
	WidgetTree->ForEachWidget([Delta](UWidget* Widget)
	{
		if (auto* Text = Cast<UTextBlock>(Widget))
		{
			auto Font = Text->GetFont();
			Font.Size += Delta;
			Text->SetFont(Font);
		}
		else if (auto* Field = Cast<UEditableTextBox>(Widget))
		{
			auto Style = Field->GetWidgetStyle();
			Style.TextStyle.Font.Size += Delta;
			Field->SetWidgetStyle(Style);
		}
	});
}

void UEvoUserWidget::RefreshContrast()
{
	const bool bStrong = UEvoOptions::Values().bContrast;
	if (bStrong == bContrasted) { return; }
	bContrasted = bStrong;
	// The code reads the strong style by itself (UEvoUIStyle::Get). What was written in the tree when it was made is changed here, and given back.
	const UEvoUIStyle &Plain = UEvoUIStyle::GetPlain(), &Strong = Plain.GetStrong();
	auto Same = [](const FLinearColor& A, const FLinearColor& B) { return A.Equals(B, 0.004f); };
	auto Turn = [&](const FLinearColor& Colour)
	{
		const TPair<FLinearColor, FLinearColor> Pairs[] = { { Plain.Quiet, Strong.Quiet }, { Plain.Line, Strong.Line }, { Plain.Track, Strong.Track }, { Plain.Veil, Strong.Veil } };
		for (const TPair<FLinearColor, FLinearColor>& One : Pairs) { if (Same(Colour, bStrong ? One.Key : One.Value)) { return bStrong ? One.Value : One.Key; } }
		// Night seen through: the glass, full once it is asked for.
		const FLinearColor Solid = Colour.CopyWithNewOpacity(1.f);
		if (bStrong && Same(Solid, Plain.Night.CopyWithNewOpacity(1.f)) && Colour.A >= 0.5f && Colour.A < 1.f) { return Strong.Night.CopyWithNewOpacity(0.985f - 0.0001f * FMath::RoundToFloat(100.f * Colour.A)); }
		if (!bStrong && Same(Solid, Strong.Night.CopyWithNewOpacity(1.f)) && Colour.A > 0.97f && Colour.A < 0.985f) { return Plain.Night.CopyWithNewOpacity((0.985f - Colour.A) * 100.f); }
		return Colour;
	};
	auto TurnBrush = [&](FSlateBrush& Brush)
	{
		Brush.TintColor = FSlateColor(Turn(Brush.TintColor.GetSpecifiedColor()));
		const FLinearColor Outline = Brush.OutlineSettings.Color.GetSpecifiedColor(), New = Turn(Outline);
		if (!Same(Outline, New)) { Brush.OutlineSettings.Color = FSlateColor(New); Brush.OutlineSettings.Width *= bStrong ? 2.f : 0.5f; }
	};
	WidgetTree->ForEachWidget([&](UWidget* Widget)
	{
		if (UTextBlock* Text = Cast<UTextBlock>(Widget)) { Text->SetColorAndOpacity(FSlateColor(Turn(Text->GetColorAndOpacity().GetSpecifiedColor()))); }
		else if (UBackgroundBlur* Blur = Cast<UBackgroundBlur>(Widget)) { Blur->SetRenderOpacity(bStrong ? 0.f : 1.f); }
		else if (UBorder* Border = Cast<UBorder>(Widget)) { FSlateBrush Brush = Border->Background; TurnBrush(Brush); Border->SetBrush(Brush); }
		else if (UImage* Image = Cast<UImage>(Widget)) { Image->SetColorAndOpacity(Turn(Image->GetColorAndOpacity())); }
		else if (UButton* Button = Cast<UButton>(Widget))
		{
			FButtonStyle Style = Button->GetStyle();
			for (FSlateBrush* Brush : { &Style.Normal, &Style.Hovered, &Style.Pressed, &Style.Disabled }) { TurnBrush(*Brush); }
			Button->SetStyle(Style);
		}
	});
}

void UEvoUserWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (bFading)
	{
		const float Target = bAppeared ? 1.f : 0.f;
		SetRenderOpacity(FMath::FInterpConstantTo(GetRenderOpacity(), Target, InDeltaTime, 1.f / FMath::Max(UEvoUIStyle::Get().Fade, 0.01f)));
		bFading = GetRenderOpacity() != Target;
		if (!bFading && !bAppeared) { SetVisibility(ESlateVisibility::Collapsed); }
	}
	RefreshTimer -= InDeltaTime;
	if (RefreshTimer <= 0.f && !bFollowsParent)
	{
		RefreshTimer = RefreshInterval;
		RefreshTextSize();
		Refresh();
		OnRefreshed();
	}
}

void UEvoUserWidget::Appear(bool bShown)
{
	if (bShown == bAppeared && (bShown || GetVisibility() == ESlateVisibility::Collapsed)) { return; }
	if (bShown && GetVisibility() == ESlateVisibility::Collapsed)
	{
		SetRenderOpacity(0.f);
		SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	}
	bAppeared = bShown;
	bFading = true;
}

bool UEvoUserWidget::IsUnder(const UWidget* Widget, const FVector2D& ScreenPoint)
{
	return Widget && Widget->IsVisible() && Widget->GetCachedGeometry().IsUnderLocation(ScreenPoint);
}

bool UEvoUserWidget::CoversPoint(const FVector2D& ScreenPoint) const
{
	return GetCachedGeometry().IsUnderLocation(ScreenPoint);
}

void UEvoUserWidget::RefreshNow()
{
	RefreshTimer = RefreshInterval;
	RefreshTextSize();
	Refresh();
	OnRefreshed();
}

UEvoSimulationSubsystem* UEvoUserWidget::GetClock() const
{
	return UEvoSimulationSubsystem::Get(this);
}

UEvoSimulation* UEvoUserWidget::GetSimulation() const
{
	return UEvoSimulation::Get(this);
}

UEvoPowerSubsystem* UEvoUserWidget::GetPowers() const
{
	return UEvoPowerSubsystem::Get(this);
}

UEvoObjectiveSubsystem* UEvoUserWidget::GetObjectives() const
{
	return UEvoObjectiveSubsystem::Get(this);
}

UEvoJournalSubsystem* UEvoUserWidget::GetJournal() const
{
	return UEvoJournalSubsystem::Get(this);
}

AEvoPlayerController* UEvoUserWidget::GetEvoController() const
{
	return Cast<AEvoPlayerController>(GetOwningPlayer());
}

void UEvoUserWidget::SetShown(UWidget* Widget, bool bShown)
{
	if (Widget) { Widget->SetVisibility(!bShown ? ESlateVisibility::Collapsed : Widget->IsA<UButton>() ? ESlateVisibility::Visible : Widget->IsA<UPanelWidget>() || Widget->IsA<UUserWidget>() ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::HitTestInvisible); }
}

void UEvoUserWidget::SetText(UTextBlock* Block, const FText& Text)
{
	if (Block && !Block->GetText().EqualTo(Text))
	{
		Block->SetText(Text);
	}
}
