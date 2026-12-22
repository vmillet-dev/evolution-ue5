// Evolution — marks over the herds.

#include "UI/EvoMarksWidget.h"
#include "UI/EvoUIStyle.h"
#include "Creatures/EvoPortraitSubsystem.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Engine/Texture2D.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SLeafWidget.h"

namespace
{
	constexpr float PillHeight = 44.f, FaceSize = 36.f, FootSize = 7.f, SignDisc = 52.f, SignSize = 28.f;
	FSlateFontInfo NumberFont() { return UEvoUIStyle::Get().MakeFont(19.f, EEvoFontWeight::Medium); }
}

class SEvoMarks : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SEvoMarks) {}
	SLATE_END_ARGS()

	void Construct(const FArguments&, UEvoMarksWidget* InOwner) { Owner = InOwner; SetCanTick(false); }
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }

	virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&, FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool) const override
	{
		const UEvoMarksWidget* All = Owner.Get();
		if (!All) { return Layer; }
		const UEvoUIStyle& Look = UEvoUIStyle::Get();
		const FLinearColor Tint = Style.GetColorAndOpacityTint();
		const FSlateBrush* White = FCoreStyle::Get().GetBrush("GenericWhiteBox");
		auto Box = [&](const FSlateBrush* Brush, const FVector2D& Corner, const FVector2D& Size, const FLinearColor& Colour)
		{
			FSlateDrawElement::MakeBox(Elements, Layer, Geometry.ToPaintGeometry(FVector2f(Size), FSlateLayoutTransform(FVector2f(Corner))), Brush, ESlateDrawEffect::None, Colour * Tint);
		};
		++Layer;
		for (const FVector2D& Dot : All->Dots) { Box(&Round, Dot - FVector2D(6.), FVector2D(12.), UEvoUIStyle::WithAlpha(Look.Ivory, 0.55f)); }
		for (const FEvoHerdMark& Mark : All->Marks)
		{
			// One mark after the other: a pill in front hides the stem of the one behind.
			++Layer;
			const FVector2D Top(Mark.Foot.X, Mark.Pill.Max.Y);
			const FLinearColor& Ink = Mark.bDanger ? Look.Ember : Look.Ivory;
			Box(White, FVector2D(Mark.Foot.X - 0.75, Top.Y), FVector2D(1.5, FMath::Max(0., Mark.Foot.Y - Top.Y)), Ink);
			Box(&Round, Mark.Foot - FVector2D(FootSize * 0.5), FVector2D(FootSize), Ink);
			const FSlateBrush* Frame = Mark.bDanger ? &EmberRing : Mark.Sign ? &IvoryRing : &Round;
			Box(Frame, Mark.Pill.Min, Mark.Pill.GetSize(), Mark.bChosen ? Look.Ivory : UEvoUIStyle::WithAlpha(Look.Night, Look.GlassOpacity));
			++Layer;
			if (Mark.Sign)
			{
				FSlateBrush Picture;
				Picture.SetResourceObject(Mark.Sign);
				Picture.ImageSize = FVector2D(SignSize);
				Box(&Picture, Mark.Pill.GetCenter() - FVector2D(SignSize * 0.5), FVector2D(SignSize), Ink);
				continue;
			}
			if (const FSlateBrush* Portrait = All->FindFace(Mark.SpeciesId != INDEX_NONE ? Mark.SpeciesId : All->Species)) { Box(Portrait, Mark.Pill.Min + FVector2D(4.), FVector2D(FaceSize), FLinearColor::White); }
			if (Mark.Number.IsEmpty()) { continue; }
			const FVector2D Words(Mark.Pill.Min.X + 4. + FaceSize + 9., Mark.Pill.Min.Y + (PillHeight - Font.Size * 1.92) * 0.5);
			FSlateDrawElement::MakeText(Elements, Layer, Geometry.ToPaintGeometry(FVector2f(200.f, PillHeight), FSlateLayoutTransform(FVector2f(Words))), Mark.Number, Font, ESlateDrawEffect::None, (Mark.bChosen ? Look.Night : Look.Ivory) * Tint);
		}
		return Layer;
	}

	FSlateFontInfo Font = NumberFont();

private:
	TWeakObjectPtr<UEvoMarksWidget> Owner;
	FSlateRoundedBoxBrush Round = FSlateRoundedBoxBrush(FLinearColor::White);
	FSlateRoundedBoxBrush IvoryRing = FSlateRoundedBoxBrush(FLinearColor::White, UEvoUIStyle::Get().Ivory, 1.5f);
	FSlateRoundedBoxBrush EmberRing = FSlateRoundedBoxBrush(FLinearColor::White, UEvoUIStyle::Get().Ember, 1.5f);
};

TSharedRef<SWidget> UEvoMarksWidget::RebuildWidget() { return SAssignNew(Drawing, SEvoMarks, this); }

void UEvoMarksWidget::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	Drawing.Reset();
}

const FSlateBrush* UEvoMarksWidget::FindFace(int32 SpeciesId) const
{
	const int32 Face = FaceSpecies.Find(SpeciesId);
	return Face != INDEX_NONE && Pictures[Face] ? &FaceBrushes[Face] : nullptr;
}

void UEvoMarksWidget::ReadyFace(int32 SpeciesId)
{
	if (!PortraitMaterial || SpeciesId == INDEX_NONE) { return; }
	int32 Face = FaceSpecies.Find(SpeciesId);
	if (Face == INDEX_NONE)
	{
		// As many as can be drawn at once, and no more: a species seen long ago gives its place.
		constexpr int32 MaxFaces = 8;
		if (FaceSpecies.Num() >= MaxFaces)
		{
			Face = FaceSpecies.IndexOfByPredicate([this](int32 Id) { return Id != Species && !Marks.ContainsByPredicate([Id](const FEvoHerdMark& Mark) { return Mark.SpeciesId == Id; }); });
			if (Face == INDEX_NONE) { return; }
			FaceSpecies[Face] = SpeciesId;
			Pictures[Face] = nullptr;
		}
		else
		{
			const UEvoUIStyle& Style = UEvoUIStyle::Get();
			Face = FaceSpecies.Add(SpeciesId);
			UMaterialInstanceDynamic* Disc = UMaterialInstanceDynamic::Create(PortraitMaterial, this);
			Disc->SetVectorParameterValue(TEXT("Light"), Style.PortraitLight);
			Disc->SetVectorParameterValue(TEXT("Dark"), Style.PortraitDark);
			Disc->SetScalarParameterValue(TEXT("Size"), FaceSize);
			Disc->SetScalarParameterValue(TEXT("RingWidth"), 0.f);
			Disc->SetScalarParameterValue(TEXT("Gap"), 0.f);
			Faces.Add(Disc);
			Pictures.Add(nullptr);
			FSlateBrush& Brush = FaceBrushes.AddDefaulted_GetRef();
			Brush.SetResourceObject(Disc);
			Brush.ImageSize = FVector2D(FaceSize);
		}
	}
	// Asked for at each frame: the picture follows the species when it changes.
	UEvoPortraitSubsystem* Portraits = UEvoPortraitSubsystem::Get(this);
	UTexture* Wanted = Portraits ? Portraits->GetSpeciesPortrait(SpeciesId) : nullptr;
	if (Wanted == Pictures[Face]) { return; }
	Pictures[Face] = Wanted;
	if (Wanted) { Faces[Face]->SetTextureParameterValue(TEXT("Picture"), Wanted); Faces[Face]->SetScalarParameterValue(TEXT("Shown"), 1.f); }
}

void UEvoMarksWidget::SetMarks(int32 SpeciesId, TArray<FEvoHerdMark>&& InMarks, TArray<FVector2D>&& InDots, TArray<FBox2D>&& Kept)
{
	if (InMarks.IsEmpty() && Marks.IsEmpty() && InDots.IsEmpty() && Dots.IsEmpty()) { return; }
	Marks = MoveTemp(InMarks);
	Dots = MoveTemp(InDots);
	Species = SpeciesId;
	if (!Marks.IsEmpty()) { ReadyFace(Species); }
	for (const FEvoHerdMark& Mark : Marks) { if (!Mark.Sign && Mark.SpeciesId != INDEX_NONE) { ReadyFace(Mark.SpeciesId); } }
	// ---- Pills: those of the nearest herds (lower on the screen) first, the others rise until they are free; the chosen one never moves.
	const FSlateFontInfo Font = NumberFont();
	const TSharedPtr<FSlateFontMeasure> Measure = FSlateApplication::IsInitialized() ? FSlateApplication::Get().GetRenderer()->GetFontMeasureService().ToSharedPtr() : nullptr;
	TArray<int32> Order;
	for (int32 I = 0; I < Marks.Num(); ++I) { Order.Add(I); }
	Order.StableSort([this](int32 A, int32 B) { return Marks[A].bChosen != Marks[B].bChosen ? Marks[A].bChosen : Marks[A].Foot.Y > Marks[B].Foot.Y; });
	TArray<FBox2D> Taken = MoveTemp(Kept);
	const double Screen = GetCachedGeometry().GetLocalSize().X;
	for (const int32 I : Order)
	{
		FEvoHerdMark& Mark = Marks[I];
		const double Width = Mark.Sign ? SignDisc : Mark.Number.IsEmpty() ? PillHeight : 4. + FaceSize + 9. + (Measure ? Measure->Measure(Mark.Number, Font).X : 24.) + 14., Height = Mark.Sign ? SignDisc : PillHeight;
		for (int32 Try = 0; Try < 6; ++Try)
		{
			const double Bottom = Mark.Foot.Y - Mark.Stem;
			const double Left = Screen > Width + 16. ? FMath::Clamp(Mark.Foot.X - Width * 0.5, 8., Screen - 8. - Width) : Mark.Foot.X - Width * 0.5;
			Mark.Pill = FBox2D(FVector2D(Left, Bottom - Height), FVector2D(Left + Width, Bottom));
			const FBox2D* Hit = Taken.FindByPredicate([&Mark](const FBox2D& Other) { return Other.Intersect(Mark.Pill); });
			if (!Hit) { break; }
			Mark.Stem = float(Mark.Foot.Y - Hit->Min.Y + 5.);
		}
		Taken.Add(Mark.Pill);
	}
	Marks.StableSort([](const FEvoHerdMark& A, const FEvoHerdMark& B) { return A.bChosen != B.bChosen ? B.bChosen : A.Foot.Y < B.Foot.Y; });
	if (Drawing)
	{
		Drawing->Font = Font;
		Drawing->Invalidate(EInvalidateWidgetReason::Paint);
	}
}

int32 UEvoMarksWidget::GetHerdAt(const FVector2D& ScreenPoint) const
{
	const FVector2D Point = GetCachedGeometry().AbsoluteToLocal(ScreenPoint);
	for (int32 I = Marks.Num() - 1; I >= 0; --I) { if (Marks[I].Pill.IsInside(Point)) { return Marks[I].Herd; } }
	return INDEX_NONE;
}
