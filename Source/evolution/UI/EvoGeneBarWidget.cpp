// Evolution — gene bar.

#include "UI/EvoGeneBarWidget.h"
#include "Components/TextBlock.h"
#include "Components/ProgressBar.h"
#include "Rendering/DrawElements.h"

void UEvoGeneBarWidget::Setup(EEvoGene InGene, const FText& InName, const FText& InDescription, const FLinearColor& InColor)
{
	Gene = InGene;
	SetText(NameText, InName);
	Bar->SetFillColorAndOpacity(InColor);
	SetToolTipText(InDescription);
}

void UEvoGeneBarWidget::SetValues(float Mean, float StdDev, float Individual)
{
	CurrentMean = FMath::Clamp(Mean, 0.f, 1.f);
	CurrentStdDev = FMath::Max(StdDev, 0.f);
	CurrentIndividual = Individual;
	Bar->SetPercent(CurrentMean);
	SetText(ValueText, FText::AsPercent(CurrentMean));
}

int32 UEvoGeneBarWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	int32 MaxLayer = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	if (!Bar)
	{
		return MaxLayer;
	}

	// Spread (mean +/- one standard deviation) and the followed individual, drawn over the bar.
	const FGeometry& BarGeometry = Bar->GetCachedGeometry();
	const FVector2D BarSize = BarGeometry.GetLocalSize();
	if (BarSize.X <= 1.f)
	{
		return MaxLayer;
	}
	const FVector2D BarOrigin = AllottedGeometry.AbsoluteToLocal(BarGeometry.GetAbsolutePosition());
	const float Y = BarOrigin.Y + BarSize.Y * 0.5f;

	const float Low = FMath::Clamp(CurrentMean - CurrentStdDev, 0.f, 1.f);
	const float High = FMath::Clamp(CurrentMean + CurrentStdDev, 0.f, 1.f);
	TArray<FVector2D> Spread = { FVector2D(BarOrigin.X + Low * BarSize.X, Y), FVector2D(BarOrigin.X + High * BarSize.X, Y) };
	FSlateDrawElement::MakeLines(OutDrawElements, MaxLayer + 1, AllottedGeometry.ToPaintGeometry(), Spread, ESlateDrawEffect::None, SpreadColor, true, 2.f);

	if (CurrentIndividual >= 0.f)
	{
		const float X = BarOrigin.X + FMath::Clamp(CurrentIndividual, 0.f, 1.f) * BarSize.X;
		TArray<FVector2D> Marker = { FVector2D(X, BarOrigin.Y - 2.f), FVector2D(X, BarOrigin.Y + BarSize.Y + 2.f) };
		FSlateDrawElement::MakeLines(OutDrawElements, MaxLayer + 2, AllottedGeometry.ToPaintGeometry(), Marker, ESlateDrawEffect::None, MarkerColor, true, 3.f);
	}
	return MaxLayer + 2;
}
