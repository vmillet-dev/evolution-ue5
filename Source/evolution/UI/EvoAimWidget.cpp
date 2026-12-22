// Evolution — thin lines over the world, and a handle to drag.

#include "UI/EvoAimWidget.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Rendering/DrawElements.h"
#include "Widgets/SLeafWidget.h"

class SEvoAim : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SEvoAim) {}
	SLATE_END_ARGS()

	void Construct(const FArguments&, UEvoAimWidget* InOwner) { Owner = InOwner; SetCanTick(false); }
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }

	virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&, FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool) const override
	{
		const UEvoAimWidget* Aim = Owner.Get();
		if (!Aim) { return Layer; }
		const FLinearColor Tint = Style.GetColorAndOpacityTint();
		const FPaintGeometry Place = Geometry.ToPaintGeometry();
		for (const FEvoAimLine& Line : Aim->Lines)
		{
			if (Line.Disc > 0.f && !Line.Points.IsEmpty())
			{
				FSlateDrawElement::MakeBox(Elements, Layer + 1, Geometry.ToPaintGeometry(FVector2f(Line.Disc * 2.f), FSlateLayoutTransform(Line.Points[0] - FVector2f(Line.Disc))), &Round, ESlateDrawEffect::None, Line.Colour * Tint);
				continue;
			}
			if (Line.Points.Num() < 2) { continue; }
			if (Line.Dash <= 0.f)
			{
				FSlateDrawElement::MakeLines(Elements, Layer + 1, Place, Line.Points, ESlateDrawEffect::None, Line.Colour * Tint, true, Line.Thickness);
				continue;
			}
			// Dashes of one length along the whole line, corners included.
			float Along = 0.f;
			const float Period = FMath::Max(Line.Dash + Line.Gap, 1.f);
			for (int32 I = 1; I < Line.Points.Num(); ++I)
			{
				const FVector2f From = Line.Points[I - 1], Span = Line.Points[I] - From;
				const float Length = Span.Size();
				if (Length < 0.01f || Length > 4000.f) { continue; }
				for (float At = -FMath::Fmod(Along, Period); At < Length; At += Period)
				{
					const float A = FMath::Max(At, 0.f), B = FMath::Min(At + Line.Dash, Length);
					if (B > A) { FSlateDrawElement::MakeLines(Elements, Layer + 1, Place, TArray<FVector2f>{ From + Span * (A / Length), From + Span * (B / Length) }, ESlateDrawEffect::None, Line.Colour * Tint, true, Line.Thickness); }
				}
				Along += Length;
			}
		}
		return Layer + 1;
	}

private:
	TWeakObjectPtr<UEvoAimWidget> Owner;
	FSlateRoundedBoxBrush Round = FSlateRoundedBoxBrush(FLinearColor::White);
};

TSharedRef<SWidget> UEvoAimWidget::RebuildWidget() { return SAssignNew(Drawing, SEvoAim, this); }

void UEvoAimWidget::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	Drawing.Reset();
}

void UEvoAimWidget::SetLines(TArray<FEvoAimLine>&& InLines)
{
	if (InLines.IsEmpty() && Lines.IsEmpty()) { return; }
	Lines = MoveTemp(InLines);
	if (Drawing) { Drawing->Invalidate(EInvalidateWidgetReason::Paint); }
}

// ------------------------------------------------------------------------------------------------

class SEvoHandle : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SEvoHandle) {}
	SLATE_END_ARGS()

	void Construct(const FArguments&, UEvoHandle* InOwner) { Owner = InOwner; SetCanTick(false); }
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(Owner.IsValid() ? Owner->GrabSize : 0.f); }

	virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&, FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool) const override
	{
		if (!Owner.IsValid()) { return Layer; }
		const float D = Owner->DotSize * (HasMouseCapture() || IsHovered() ? 1.2f : 1.f);
		const FVector2f Corner = (FVector2f(Geometry.GetLocalSize()) - FVector2f(D)) * 0.5f;
		FSlateDrawElement::MakeBox(Elements, Layer + 1, Geometry.ToPaintGeometry(FVector2f(D), FSlateLayoutTransform(Corner)), &Round, ESlateDrawEffect::None, Owner->Colour * Style.GetColorAndOpacityTint());
		return Layer + 1;
	}
	virtual FReply OnMouseButtonDown(const FGeometry&, const FPointerEvent& Event) override
	{
		return Event.GetEffectingButton() == EKeys::LeftMouseButton ? FReply::Handled().CaptureMouse(SharedThis(this)) : FReply::Unhandled();
	}
	virtual FReply OnMouseMove(const FGeometry&, const FPointerEvent& Event) override
	{
		if (!HasMouseCapture() || !Owner.IsValid()) { return FReply::Unhandled(); }
		Owner->OnDragged.Broadcast(FVector2D(Event.GetScreenSpacePosition()));
		return FReply::Handled();
	}
	virtual FReply OnMouseButtonUp(const FGeometry&, const FPointerEvent&) override { return HasMouseCapture() ? FReply::Handled().ReleaseMouseCapture() : FReply::Unhandled(); }
	virtual FCursorReply OnCursorQuery(const FGeometry&, const FPointerEvent&) const override { return FCursorReply::Cursor(HasMouseCapture() ? EMouseCursor::GrabHandClosed : EMouseCursor::GrabHand); }

private:
	TWeakObjectPtr<UEvoHandle> Owner;
	FSlateRoundedBoxBrush Round = FSlateRoundedBoxBrush(FLinearColor::White);
};

TSharedRef<SWidget> UEvoHandle::RebuildWidget() { return SAssignNew(Dot, SEvoHandle, this); }

void UEvoHandle::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	Dot.Reset();
}
