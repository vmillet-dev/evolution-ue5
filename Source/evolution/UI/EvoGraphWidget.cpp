// Evolution — line chart.

#include "UI/EvoGraphWidget.h"
#include "Rendering/DrawElements.h"

void UEvoGraphWidget::SetSeries(const TArray<float>& InPrimary, const TArray<float>& InSecondary, FLinearColor InSecondaryColor)
{
	Primary = InPrimary;
	Secondary = InSecondary;
	SecondaryColor = InSecondaryColor;
}

void UEvoGraphWidget::DrawSeries(const TArray<float>& Values, float MaxValue, const FLinearColor& Color, float LineThickness,
	const FGeometry& Geometry, FSlateWindowElementList& OutDrawElements, int32 LayerId) const
{
	if (Values.Num() < 2 || MaxValue <= 0.f)
	{
		return;
	}
	const FVector2D Size = Geometry.GetLocalSize();
	const float Left = GraphPadding.Left;
	const float Top = GraphPadding.Top;
	const float Width = FMath::Max(1.f, Size.X - GraphPadding.Left - GraphPadding.Right);
	const float Height = FMath::Max(1.f, Size.Y - GraphPadding.Top - GraphPadding.Bottom);

	TArray<FVector2D> Points;
	Points.Reserve(Values.Num());
	for (int32 Index = 0; Index < Values.Num(); ++Index)
	{
		const float X = Left + Width * Index / float(Values.Num() - 1);
		const float Y = Top + Height * (1.f - FMath::Clamp(Values[Index] / MaxValue, 0.f, 1.f));
		Points.Add(FVector2D(X, Y));
	}
	FSlateDrawElement::MakeLines(OutDrawElements, LayerId, Geometry.ToPaintGeometry(), Points, ESlateDrawEffect::None, Color, true, LineThickness);
}

int32 UEvoGraphWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	int32 MaxLayer = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);

	const FVector2D Size = AllottedGeometry.GetLocalSize();
	for (int32 Line = 1; Line < 4; ++Line)
	{
		const float Y = GraphPadding.Top + (Size.Y - GraphPadding.Top - GraphPadding.Bottom) * Line / 4.f;
		TArray<FVector2D> Grid = { FVector2D(GraphPadding.Left, Y), FVector2D(Size.X - GraphPadding.Right, Y) };
		FSlateDrawElement::MakeLines(OutDrawElements, MaxLayer + 1, AllottedGeometry.ToPaintGeometry(), Grid, ESlateDrawEffect::None, GridColor, true, 1.f);
	}

	float MaxPrimary = 1.f;
	for (const float Value : Primary)
	{
		MaxPrimary = FMath::Max(MaxPrimary, Value);
	}
	DrawSeries(Secondary, 1.f, SecondaryColor, Thickness * 0.8f, AllottedGeometry, OutDrawElements, MaxLayer + 2);
	DrawSeries(Primary, MaxPrimary * 1.1f, PrimaryColor, Thickness, AllottedGeometry, OutDrawElements, MaxLayer + 3);
	return MaxLayer + 3;
}
