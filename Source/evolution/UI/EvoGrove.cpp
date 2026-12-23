// Evolution — the drawing behind the research tree.

#include "UI/EvoGrove.h"
#include "UI/EvoUIStyle.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SLeafWidget.h"

class SEvoGrove : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SEvoGrove) {}
	SLATE_END_ARGS()

	void Construct(const FArguments&, UEvoGrove* InOwner) { Owner = InOwner; SetCanTick(false); }
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(100.f); }

	virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&, FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool) const override
	{
		const UEvoGrove* G = Owner.Get();
		const FVector2f Size(Geometry.GetLocalSize());
		if (!G || Size.X < 2.f) { return Layer; }
		const FLinearColor Tint = Style.GetColorAndOpacityTint();
		const FPaintGeometry Place = Geometry.ToPaintGeometry();

		// ---- A sky that never changes
		for (int32 I = 0; I < G->Stars; ++I)
		{
			const FVector2f At(FMath::Fmod(379.f * I, Size.X), G->SkyTop + FMath::Fmod(197.f * I + 18.f, 850.f));
			if (At.Y > G->GetGround(At.X) - 4.f) { continue; }
			const float R = I % 5 == 0 ? 1.9f : 1.2f;
			FSlateDrawElement::MakeBox(Elements, Layer + 1, Geometry.ToPaintGeometry(FVector2f(2.f * R), FSlateLayoutTransform(At - FVector2f(R))), &Round, ESlateDrawEffect::None, FLinearColor(1.f, 1.f, 1.f, I % 3 == 0 ? 0.34f : 0.16f) * Tint);
		}

		// ---- The air, then the ground, in bands that follow the horizon
		struct FBand { float From, To; FLinearColor A, B; };
		const FBand Bands[] = { { -G->AirHeight, 0.f, G->Air.CopyWithNewOpacity(0.f), G->Air }, { 0.f, 45.f, G->Edge, G->Under }, { 45.f, 180.f, G->Under, G->Deep }, { 180.f, 2000.f, G->Deep, G->Deep } };
		const FSlateResourceHandle Handle = FSlateApplication::Get().GetRenderer()->GetResourceHandle(*FCoreStyle::Get().GetBrush("GenericWhiteBox"));
		G->NumTriangles = 0;
		if (Handle.IsValid())
		{
			const FSlateRenderTransform& To = Geometry.GetAccumulatedRenderTransform();
			const int32 Columns = FMath::Max(2, FMath::CeilToInt(Size.X / 24.f) + 1);
			TArray<FSlateVertex> Vertices;
			TArray<SlateIndex> Indices;
			for (const FBand& Band : Bands)
			{
				const int32 First = Vertices.Num();
				for (int32 C = 0; C < Columns; ++C)
				{
					const float X = Size.X * C / (Columns - 1), Y = G->GetGround(X);
					Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(To, FVector2f(X, FMath::Min(Y + Band.From, Size.Y)), FVector2f(0.5f, 0.5f), (Band.A * Tint).ToFColor(true)));
					Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(To, FVector2f(X, FMath::Min(Y + Band.To, Size.Y)), FVector2f(0.5f, 0.5f), (Band.B * Tint).ToFColor(true)));
				}
				for (int32 C = 0; C + 1 < Columns; ++C)
				{
					const SlateIndex A = SlateIndex(First + C * 2);
					Indices.Append({ A, SlateIndex(A + 1), SlateIndex(A + 2), SlateIndex(A + 1), SlateIndex(A + 3), SlateIndex(A + 2) });
				}
			}
			FSlateDrawElement::MakeCustomVerts(Elements, Layer + 2, Handle, Vertices, Indices, nullptr, 0, 0);
			G->NumTriangles = Indices.Num() / 3;
			// Its edge, smooth.
			TArray<FVector2f> Rim;
			for (int32 C = 0; C < Columns; ++C) { const float X = Size.X * C / (Columns - 1); Rim.Add(FVector2f(X, G->GetGround(X))); }
			FSlateDrawElement::MakeLines(Elements, Layer + 3, Place, Rim, ESlateDrawEffect::None, G->Edge * Tint, true, 1.5f);
		}

		// ---- The fibres, as far as they have grown
		for (const FEvoFibre& Fibre : G->Fibres)
		{
			if (Fibre.Points.Num() < 2 || Fibre.Grown <= 0.f) { continue; }
			if (Fibre.Grown >= 1.f) { FSlateDrawElement::MakeLines(Elements, Layer + 4, Place, Fibre.Points, ESlateDrawEffect::None, Fibre.Colour * Tint, true, Fibre.Thickness); continue; }
			float Whole = 0.f;
			for (int32 I = 1; I < Fibre.Points.Num(); ++I) { Whole += FVector2f::Distance(Fibre.Points[I - 1], Fibre.Points[I]); }
			float Left = Whole * Fibre.Grown;
			TArray<FVector2f> Part = { Fibre.Points[0] };
			for (int32 I = 1; I < Fibre.Points.Num() && Left > 0.f; ++I)
			{
				const float Step = FVector2f::Distance(Fibre.Points[I - 1], Fibre.Points[I]);
				Part.Add(Step <= Left ? Fibre.Points[I] : FMath::Lerp(Fibre.Points[I - 1], Fibre.Points[I], Left / FMath::Max(Step, 0.001f)));
				Left -= Step;
			}
			if (Part.Num() > 1) { FSlateDrawElement::MakeLines(Elements, Layer + 4, Place, Part, ESlateDrawEffect::None, Fibre.Colour * Tint, true, Fibre.Thickness); }
		}
		return Layer + 5;
	}

private:
	TWeakObjectPtr<UEvoGrove> Owner;
	FSlateRoundedBoxBrush Round = FSlateRoundedBoxBrush(FLinearColor::White);
};

TSharedRef<SWidget> UEvoGrove::RebuildWidget() { return SAssignNew(Drawing, SEvoGrove, this); }

void UEvoGrove::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	Drawing.Reset();
}

float UEvoGrove::GetGround(float X) const { return Top + Radius - FMath::Sqrt(FMath::Max(0.f, Radius * Radius - FMath::Square(X - Axis))); }

void UEvoGrove::SetFibres(TArray<FEvoFibre>&& InFibres)
{
	Fibres = MoveTemp(InFibres);
	if (Drawing) { Drawing->Invalidate(EInvalidateWidgetReason::Paint); }
}

void UEvoGrove::SetAxis(float InAxis)
{
	if (Axis == InAxis) { return; }
	Axis = InAxis;
	if (Drawing) { Drawing->Invalidate(EInvalidateWidgetReason::Paint); }
}
