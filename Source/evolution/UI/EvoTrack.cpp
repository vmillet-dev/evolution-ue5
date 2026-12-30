// Evolution — gauge and slider.

#include "UI/EvoTrack.h"
#include "UI/EvoUIStyle.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SLeafWidget.h"

/** Paints the values of its UEvoTrack, and moves them when it is a slider. */
class SEvoTrack : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SEvoTrack) {}
	SLATE_END_ARGS()

	void Construct(const FArguments&, UEvoTrack* InOwner)
	{
		Owner = InOwner;
		SetCanTick(false);
	}

	virtual FVector2D ComputeDesiredSize(float) const override
	{
		const UEvoTrack* Track = Owner.Get();
		// A slider keeps a comfortable height for the mouse around its thin line.
		return FVector2D(80., !Track ? 0. : Track->bChange ? 16. : Track->bSlider ? Track->HandleSize + 8. : Track->bPointer ? Track->Thickness + 16. : Track->Thickness);
	}

	virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&, FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override
	{
		const UEvoTrack* Track = Owner.Get();
		if (!Track) { return Layer; }
		const FSlateBrush* White = FCoreStyle::Get().GetBrush("GenericWhiteBox");
		const FVector2D Size = Geometry.GetLocalSize();
		const double Margin = GetMargin(*Track), Width = FMath::Max(1., Size.X - 2. * Margin), Top = FMath::RoundToDouble((Size.Y - Track->Thickness) * 0.5);
		const FLinearColor Tint = Style.GetColorAndOpacityTint() * FLinearColor(1.f, 1.f, 1.f, bParentEnabled && IsEnabled() ? 1.f : 0.4f);
		auto Bar = [&](double From, double To, const FLinearColor& Colour, double Y, double Height)
		{
			if (To - From < 0.5) { return; }
			FSlateDrawElement::MakeBox(Elements, ++Layer, Geometry.ToPaintGeometry(FVector2f(To - From, Height), FSlateLayoutTransform(FVector2f(Margin + From, Y))), White, ESlateDrawEffect::None, Colour * Tint);
		};
		const double At = Width * FMath::Clamp(Track->Value, 0.f, 1.f), Start = Width * FMath::Clamp(Track->Origin, 0.f, 1.f);
		if (Track->bChange)
		{
			const double Middle = Size.Y * 0.5, Was = Width * FMath::Clamp(Track->Before < 0.f ? Track->Value : Track->Before, 0.f, 1.f);
			auto Circle = [&](double X, float D, const FLinearColor& Colour) { FSlateDrawElement::MakeBox(Elements, ++Layer, Geometry.ToPaintGeometry(FVector2f(D, D), FSlateLayoutTransform(FVector2f(float(Margin + X) - D * 0.5f, float(Middle) - D * 0.5f))), &Round, ESlateDrawEffect::None, Colour * Tint); };
			Bar(0., Width, Track->Empty, Middle - 1., 2.);
			Bar(FMath::Min(At, Was), FMath::Max(At, Was), Track->Fill, Middle - 2., 4.);
			if (Track->Before >= 0.f) { Circle(Was, 12.f, Track->MarkColour); Circle(Was, 8.f, UEvoUIStyle::Get().Night); }
			Circle(At, 14.f, Track->Handle);
			return Layer;
		}
		if (Track->Scale.Num() > 1 && Track->bScaleInRange)
		{
			Bar(0., Width, Track->Empty, Top + Track->Thickness * 0.5 - 1., 2.);
			if (At - Start >= 1.)
			{
				TArray<FSlateGradientStop> Stops;
				for (int32 I = 0; I <= 8; ++I) { Stops.Emplace(FVector2f(float(At - Start) * I / 8.f, 0.f), UEvoUIStyle::ReadScale(Track->Scale, float((Start + (At - Start) * I / 8.) / Width)) * Tint); }
				FSlateDrawElement::MakeGradient(Elements, ++Layer, Geometry.ToPaintGeometry(FVector2f(At - Start, Track->Thickness), FSlateLayoutTransform(FVector2f(Margin + Start, Top))), Stops, Orient_Vertical);
			}
		}
		else if (Track->Scale.Num() > 1)
		{
			TArray<FSlateGradientStop> Stops;
			for (int32 I = 0; I < Track->Scale.Num(); ++I) { Stops.Emplace(FVector2f(float(Width) * I / (Track->Scale.Num() - 1), 0.f), Track->Scale[I] * Tint); }
			FSlateDrawElement::MakeGradient(Elements, ++Layer, Geometry.ToPaintGeometry(FVector2f(Width, Track->Thickness), FSlateLayoutTransform(FVector2f(Margin, Top))), Stops, Orient_Vertical);
		}
		else
		{
			Bar(0., Width, Track->Empty, Top, Track->Thickness);
			if (!Track->bPointer) { Bar(FMath::Min(At, Start), FMath::Max(At, Start), Track->Fill, Top, Track->Thickness); }
		}
		// The value that changes nothing.
		if (Track->Origin > 0.f && Track->bMarkOrigin) { Bar(Start - 1., Start + 1., Track->Handle, Top - 5., Track->Thickness + 10.); }
		if (Track->Before >= 0.f)
		{
			const double Was = Width * FMath::Clamp(Track->Before, 0.f, 1.f);
			Bar(Was - 1., Was + 1., Track->MarkColour, Top - 9., Track->Thickness + 18.);
		}
		if (Track->bPointer) { Bar(At - 1.5, At + 1.5, Track->Handle, Top - 8., Track->Thickness + 16.); }
		if (Track->bSlider)
		{
			const double D = Track->HandleSize;
			FSlateDrawElement::MakeBox(Elements, ++Layer, Geometry.ToPaintGeometry(FVector2f(D, D), FSlateLayoutTransform(FVector2f(Margin + At - D * 0.5, (Size.Y - D) * 0.5))), &Round, ESlateDrawEffect::None, Track->Handle * Tint);
		}
		return Layer;
	}

	virtual FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override
	{
		if (!Owner.IsValid() || !Owner->bSlider || Event.GetEffectingButton() != EKeys::LeftMouseButton) { return FReply::Unhandled(); }
		Move(Geometry, Event);
		return FReply::Handled().CaptureMouse(SharedThis(this));
	}
	virtual FReply OnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event) override
	{
		if (!HasMouseCapture()) { return FReply::Unhandled(); }
		Move(Geometry, Event);
		return FReply::Handled();
	}
	virtual FReply OnMouseButtonUp(const FGeometry&, const FPointerEvent&) override
	{
		return HasMouseCapture() ? FReply::Handled().ReleaseMouseCapture() : FReply::Unhandled();
	}
	virtual bool SupportsKeyboardFocus() const override { return Owner.IsValid() && Owner->bSlider && Owner->IsFocusable; }
	virtual FReply OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override
	{
		const EUINavigation Way = FSlateApplication::Get().GetNavigationDirectionFromKey(Event);
		if (!SupportsKeyboardFocus() || (Way != EUINavigation::Left && Way != EUINavigation::Right)) { return SLeafWidget::OnKeyDown(Geometry, Event); }
		Owner->MoveTo(Owner->Value + (Way == EUINavigation::Right ? 0.05f : -0.05f));
		return FReply::Handled();
	}
	virtual FCursorReply OnCursorQuery(const FGeometry&, const FPointerEvent&) const override
	{
		return Owner.IsValid() && Owner->bSlider ? FCursorReply::Cursor(EMouseCursor::Hand) : FCursorReply::Unhandled();
	}

private:
	static double GetMargin(const UEvoTrack& Track) { return Track.bSlider ? Track.HandleSize * 0.5 : 0.; }

	void Move(const FGeometry& Geometry, const FPointerEvent& Event)
	{
		const double Margin = GetMargin(*Owner), X = Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition()).X;
		Owner->MoveTo(float((X - Margin) / FMath::Max(1., Geometry.GetLocalSize().X - 2. * Margin)));
	}

	TWeakObjectPtr<UEvoTrack> Owner;
	FSlateRoundedBoxBrush Round = FSlateRoundedBoxBrush(FLinearColor::White);
};

UEvoTrack::UEvoTrack()
{
	const UEvoUIStyle& Style = *GetDefault<UEvoUIStyle>();
	Fill = Handle = Style.Ivory;
	Empty = Style.Track;
	MarkColour = Style.Quiet;
	Thickness = Style.GaugeThickness;
}

TSharedRef<SWidget> UEvoTrack::RebuildWidget()
{
	return SAssignNew(Line, SEvoTrack, this);
}

void UEvoTrack::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	Line.Reset();
}

void UEvoTrack::SynchronizeProperties()
{
	Super::SynchronizeProperties();
	if (Line) { Line->Invalidate(EInvalidateWidgetReason::LayoutAndVolatility); }
}

void UEvoTrack::SetValue(float InValue)
{
	InValue = FMath::Clamp(InValue, 0.f, 1.f);
	if (InValue == Value) { return; }
	Value = InValue;
	if (Line) { Line->Invalidate(EInvalidateWidgetReason::Paint); }
}

void UEvoTrack::MoveTo(float NewValue)
{
	const float Old = Value;
	SetValue(NewValue);
	if (Value != Old) { OnMoved.Broadcast(Value); }
}

void UEvoTrack::SetOrigin(float InOrigin)
{
	if (InOrigin == Origin) { return; }
	Origin = InOrigin;
	if (Line) { Line->Invalidate(EInvalidateWidgetReason::Paint); }
}

void UEvoTrack::SetRange(float Low, float High)
{
	bMarkOrigin = false;
	SetOrigin(FMath::Clamp(Low, 0.f, 1.f));
	SetValue(FMath::Clamp(High, 0.f, 1.f));
}

void UEvoTrack::SetFill(const FLinearColor& Colour)
{
	if (Colour == Fill) { return; }
	Fill = Colour;
	if (Line) { Line->Invalidate(EInvalidateWidgetReason::Paint); }
}

void UEvoTrack::SetBefore(float InBefore)
{
	if (InBefore == Before) { return; }
	Before = InBefore;
	if (Line) { Line->Invalidate(EInvalidateWidgetReason::Paint); }
}

void UEvoTrack::SetScale(const TArray<FLinearColor>& Colours)
{
	if (Scale == Colours) { return; }
	Scale = Colours;
	if (Line) { Line->Invalidate(EInvalidateWidgetReason::Paint); }
}

#if WITH_EDITOR
const FText UEvoTrack::GetPaletteCategory() { return FText::AsCultureInvariant(TEXT("Evolution")); }
#endif
