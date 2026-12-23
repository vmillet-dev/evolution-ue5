// Evolution — a line of time.

#include "UI/EvoTimeline.h"
#include "UI/EvoUIStyle.h"
#include "Core/EvoGameInstance.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"
#include "Engine/Texture2D.h"
#include "Widgets/SLeafWidget.h"

class SEvoTimeline : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SEvoTimeline) {}
	SLATE_END_ARGS()

	void Construct(const FArguments&, UEvoTimeline* InOwner)
	{
		Owner = InOwner;
		SetCanTick(false);
	}
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(0., 0.); }

	/** Rows of small titles, for eras too narrow for a large one. */
	static constexpr int32 NameRows = 3;

	/** Everything the painting needs, worked out for a size of the widget. */
	struct FWords
	{
		FVector2f Point = FVector2f::ZeroVector;
		FSlateRect Box;
		bool bShown = false;
		bool bAbove = false;
		float TitleWidth = 0.f, LineWidth = 0.f;
	};
	struct FLayout
	{
		FVector2f Size = FVector2f(-1.f);
		float Left = 0.f, Right = 0.f, Top = 0.f, Bottom = 0.f;
		TArray<FWords> Words;
		TArray<TArray<FVector2f>> Lines;
		/** Discs: centre and diameter (0: a dot on the curve). */
		TArray<FVector2f> Centres;
		TArray<float> Sizes;
		/** Title of each era: INDEX_NONE under the mouse only, 0 large, with its date; from 1 on small, on that row. */
		TArray<int32> Named;
		FSlateFontInfo TitleFont, LineFont, TickFont, SmallFont;
		float TitleHeight = 0.f, LineHeight = 0.f;
	};
	mutable FLayout Kept;
	void Forget() { Kept.Size = FVector2f(-1.f); }

	float ToX(const UEvoTimeline& T, float Time) const { return FMath::Lerp(Kept.Left, Kept.Right, FMath::Clamp((Time - T.Start) / FMath::Max(T.End - T.Start, 1e-3f), 0.f, 1.f)); }

	static float ReadCurve(const TArray<FVector2f>& Line, float X)
	{
		for (int32 I = 1; I < Line.Num(); ++I)
		{
			if (Line[I].X >= X) { const float Span = Line[I].X - Line[I - 1].X; return Span > 1e-3f ? FMath::Lerp(Line[I - 1].Y, Line[I].Y, (X - Line[I - 1].X) / Span) : Line[I].Y; }
		}
		return Line.IsEmpty() ? 0.f : Line.Last().Y;
	}

	void Arrange(const UEvoTimeline& T, const FVector2f& Size) const
	{
		if (Kept.Size.Equals(Size, 0.5f)) { return; }
		const UEvoUIStyle& Style = UEvoUIStyle::Get();
		const UEvoGameInstance* Game = T.GetWorld() ? T.GetWorld()->GetGameInstance<UEvoGameInstance>() : nullptr;
		const float Larger = Game && Game->bLargeText ? 2.f / 0.75f : 0.f;
		Kept = FLayout();
		Kept.Size = Size;
		Kept.TitleFont = Style.MakeFont(Style.Body + Larger, EEvoFontWeight::Medium);
		Kept.LineFont = Style.MakeFont(Style.Caption + Larger);
		Kept.TickFont = Style.MakeFont(Style.Caption + Larger);
		const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
		Kept.TitleHeight = Measure->GetMaxCharacterHeight(Kept.TitleFont) + 1.f;
		Kept.LineHeight = Measure->GetMaxCharacterHeight(Kept.LineFont);
		const bool bCurve = !T.Curves.IsEmpty();
		Kept.Left = T.bDiscs ? 0.f : bCurve ? 1.f : T.Margin;
		Kept.Right = Size.X - (T.bDiscs ? 0.f : bCurve ? 8.f : T.Margin);
		Kept.Top = bCurve ? 10.f : T.LineHeight;
		Kept.Bottom = T.bDiscs ? Size.Y : bCurve ? Size.Y - (T.Ticks.IsEmpty() ? 6.f : Kept.LineHeight + 12.f) : T.LineHeight;

		// ---- Curves
		float Most = T.Ceiling;
		if (Most <= 0.f)
		{
			for (const FEvoTimeCurve& C : T.Curves) { for (const FVector2f& P : C.Points) { Most = FMath::Max(Most, P.Y); } }
			Most *= 1.12f;
		}
		for (const FEvoTimeCurve& C : T.Curves)
		{
			TArray<FVector2f>& Line = Kept.Lines.AddDefaulted_GetRef();
			// One point every two pixels at most.
			for (const FVector2f& P : C.Points)
			{
				if (P.X < T.Start || P.X > T.End) { continue; }
				const FVector2f At(ToX(T, P.X), FMath::Lerp(Kept.Bottom, Kept.Top, FMath::Clamp(P.Y / FMath::Max(Most, 1e-3f), 0.f, 1.f)));
				if (!Line.IsEmpty() && At.X - Line.Last().X < 2.f) { Line.Last().Y = At.Y; continue; }
				Line.Add(At);
			}
		}

		// ---- Words of the moments, the most important first; none over another
		Kept.Words.SetNum(T.Moments.Num());
		TArray<int32> Order;
		for (int32 I = 0; I < T.Moments.Num(); ++I) { Order.Add(I); }
		Order.StableSort([&T](int32 A, int32 B) { return T.Moments[A].Weight > T.Moments[B].Weight; });
		if (T.bDiscs) { Plant(T, Size, Order, *Measure); return; }
		TArray<FSlateRect> Taken;
		for (const int32 I : Order)
		{
			const FEvoMoment& M = T.Moments[I];
			FWords& W = Kept.Words[I];
			W.Point = FVector2f(ToX(T, M.Time), Kept.Bottom);
			if (bCurve && !Kept.Lines.IsEmpty() && !Kept.Lines[0].IsEmpty()) { W.Point.Y = ReadCurve(Kept.Lines[0], W.Point.X); }
			W.TitleWidth = Measure->Measure(M.Title, Kept.TitleFont).X;
			W.LineWidth = M.Line.IsEmpty() ? 0.f : Measure->Measure(M.Line, Kept.LineFont).X;
			const float Width = FMath::Max(W.TitleWidth, W.LineWidth), Height = Kept.TitleHeight + (M.Line.IsEmpty() ? 0.f : Kept.LineHeight + 2.f);
			if (M.Title.IsEmpty() && M.Line.IsEmpty()) { continue; }
			// Places tried: for a life, under the line; on a curve, above or below at two distances, centred then pushed aside.
			float Best = 1e9f;
			const float Sides[] = { 0.f, -0.32f, 0.32f, -0.55f, 0.55f };
			for (int32 Try = 0; Try < (bCurve ? 4 : 1); ++Try)
			{
				const bool bAbove = bCurve && Try % 2 == 0;
				const float Away = bCurve ? (Try < 2 ? 22.f : 46.f) : 44.f;
				const float Y = bAbove ? W.Point.Y - Away - Height : W.Point.Y + Away - (bCurve ? 4.f : 0.f);
				if (bCurve && (Y < 0.f || Y + Height > Kept.Bottom - 2.f)) { continue; }
				for (int32 S = 0; S < UE_ARRAY_COUNT(Sides); ++S)
				{
					float X = W.Point.X - Width * 0.5f + Sides[S] * Width;
					const float Clamped = FMath::Clamp(X, 0.f, FMath::Max(0.f, Size.X - Width));
					float Price = FMath::Abs(Sides[S]) * 60.f + (Try >= 2 ? 20.f : 0.f) + FMath::Abs(X - Clamped);
					X = Clamped;
					const FSlateRect Box(X, Y, X + Width, Y + Height);
					const FSlateRect Wide(Box.Left - 14.f, Box.Top - 2.f, Box.Right + 14.f, Box.Bottom + 2.f);
					if (Taken.ContainsByPredicate([&Wide](const FSlateRect& Other) { return FSlateRect::DoRectanglesIntersect(Wide, Other); })) { continue; }
					if (bCurve)
					{
						// Off the curve, as far as it can be.
						for (float At = Box.Left; At <= Box.Right; At += 8.f)
						{
							const float On = ReadCurve(Kept.Lines[0], At);
							if (On > Box.Top - 4.f && On < Box.Bottom + 4.f) { Price += 12.f; }
						}
					}
					if (Price < Best) { Best = Price; W.Box = Box; W.bAbove = bAbove; W.bShown = true; }
				}
			}
			if (W.bShown) { Taken.Add(W.Box); }
			else
			{
				// Under the mouse only: where it fits best by itself.
				const float X = FMath::Clamp(W.Point.X - Width * 0.5f, 0.f, FMath::Max(0.f, Size.X - Width));
				W.bAbove = bCurve && W.Point.Y - 26.f - Height > 0.f;
				const float Y = W.bAbove ? W.Point.Y - 26.f - Height : W.Point.Y + (bCurve ? 22.f : 44.f);
				W.Box = FSlateRect(X, Y, X + Width, Y + Height);
			}
		}
	}

	/** Each moment on a stem of its own, at the first of four heights where its disc touches no other; without room, a dot on the hill. */
	void Plant(const UEvoTimeline& T, const FVector2f& Size, const TArray<int32>& Order, const FSlateFontMeasure& Measure) const
	{
		Kept.Centres.SetNumZeroed(T.Moments.Num());
		Kept.Sizes.SetNumZeroed(T.Moments.Num());
		// The titles of the eras, when there is room before the next one.
		Kept.TitleFont = UEvoUIStyle::Get().MakeFont(26.f + (Kept.TitleFont.Size - UEvoUIStyle::Get().Body * 0.75f) / 0.75f, EEvoFontWeight::Medium);
		Kept.TitleHeight = Measure.GetMaxCharacterHeight(Kept.TitleFont) + 1.f;
		Kept.SmallFont = UEvoUIStyle::Get().MakeFont(UEvoUIStyle::Get().Label + (Kept.LineFont.Size - UEvoUIStyle::Get().Caption * 0.75f) / 0.75f);
		TArray<FVector2f> Rows[1 + NameRows];
		for (int32 B = 0; B < T.Bands.Num(); ++B)
		{
			const float From = ToX(T, T.Bands[B].From), To = T.Bands.IsValidIndex(B + 1) ? ToX(T, T.Bands[B + 1].From) : Size.X;
			const float Wide = FMath::Max(Measure.Measure(T.Bands[B].Title, Kept.TitleFont).X, Measure.Measure(T.Bands[B].Line, Kept.LineFont).X);
			const bool bLarge = To > T.Start && To - From > Wide + (B == 0 || From <= 1.f ? 60.f : 36.f);
			Kept.Named.Add(bLarge ? 0 : INDEX_NONE);
			if (bLarge) { Rows[0].Add(FVector2f(From, From + (From <= 1.f ? 48.f : 24.f) + Wide)); }
		}
		// Eras that follow one another too fast: small titles on a few rows, each as far as the next one of its row.
		for (int32 B = 0; B < T.Bands.Num(); ++B)
		{
			const float From = ToX(T, T.Bands[B].From);
			if (Kept.Named[B] != INDEX_NONE || (T.Bands.IsValidIndex(B + 1) && T.Bands[B + 1].From <= T.Start) || T.Bands[B].From >= T.End) { continue; }
			const FVector2f Own(FMath::Max(From, 0.f), FMath::Max(From, 0.f) + 14.f + Measure.Measure(T.Bands[B].Title, Kept.SmallFont).X);
			auto Meets = [&Own](const FVector2f& Other) { return Own.X < Other.Y + 10.f && Other.X < Own.Y + 10.f; };
			if (Own.Y > Size.X - 6.f || Rows[0].ContainsByPredicate(Meets)) { continue; }
			for (int32 Row = 1; Row <= NameRows && Kept.Named[B] == INDEX_NONE; ++Row) { if (!Rows[Row].ContainsByPredicate(Meets)) { Kept.Named[B] = Row; Rows[Row].Add(Own); } }
		}
		const float Ceiling = 25.f + Kept.TitleHeight + Kept.LineHeight + 14.f;
		TArray<int32> Placed;
		for (const int32 I : Order)
		{
			const FEvoMoment& M = T.Moments[I];
			FWords& W = Kept.Words[I];
			W.Point = FVector2f(ToX(T, M.Time), Kept.Bottom);
			if (!Kept.Lines.IsEmpty() && !Kept.Lines[0].IsEmpty()) { W.Point.Y = ReadCurve(Kept.Lines[0], W.Point.X); }
			if (M.Time < T.Start || M.Time > T.End) { continue; }
			const float D = M.Id != INDEX_NONE && M.Id == T.Chosen ? T.ChosenSize : T.DiscSize;
			for (const float Stem : { 34.f, 88.f, 142.f, 196.f })
			{
				const FVector2f At(FMath::Clamp(W.Point.X, 0.5f * D + 2.f, Size.X - 0.5f * D - 2.f), W.Point.Y - Stem - 0.5f * D);
				if (At.Y - 0.5f * D < Ceiling) { break; }
				const bool bTouches = Placed.ContainsByPredicate([&](int32 Other)
				{
					const float Room = 0.5f * (D + Kept.Sizes[Other]) + 6.f;
					// Neither the disc nor its stem crosses another disc.
					return FVector2f::Distance(At, Kept.Centres[Other]) < Room || (FMath::Abs(W.Point.X - Kept.Centres[Other].X) < 0.5f * Kept.Sizes[Other] + 4.f && Kept.Centres[Other].Y > At.Y)
						|| (FMath::Abs(Kept.Words[Other].Point.X - At.X) < 0.5f * D + 4.f && Kept.Centres[Other].Y < At.Y);
				});
				if (bTouches) { continue; }
				Kept.Centres[I] = At;
				Kept.Sizes[I] = D;
				Placed.Add(I);
				break;
			}
		}
	}

	virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&, FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool) const override
	{
		const UEvoTimeline* T = Owner.Get();
		if (!T) { return Layer; }
		const FVector2f Size(Geometry.GetLocalSize());
		if (Size.X < 8.f || Size.Y < 8.f) { return Layer; }
		Arrange(*T, Size);
		const UEvoUIStyle& Look = UEvoUIStyle::Get();
		const FLinearColor Tint = Style.GetColorAndOpacityTint();
		const FPaintGeometry Whole = Geometry.ToPaintGeometry();
		auto Line = [&](const TArray<FVector2f>& Points, const FLinearColor& Colour, float Thickness, int32 On) { FSlateDrawElement::MakeLines(Elements, On, Whole, Points, ESlateDrawEffect::None, Colour * Tint, true, Thickness); };
		auto Box = [&](const FVector2f& At, const FVector2f& Of, const FSlateBrush* Brush, const FLinearColor& Colour, int32 On) { FSlateDrawElement::MakeBox(Elements, On, Geometry.ToPaintGeometry(Of, FSlateLayoutTransform(At)), Brush, ESlateDrawEffect::None, Colour * Tint); };
		auto Text = [&](const FVector2f& At, const FText& Words, const FSlateFontInfo& Font, const FLinearColor& Colour, int32 On) { FSlateDrawElement::MakeText(Elements, On, Geometry.ToPaintGeometry(Size, FSlateLayoutTransform(At)), Words, Font, ESlateDrawEffect::None, Colour * Tint); };
		const FSlateBrush* Plain = FCoreStyle::Get().GetBrush("WhiteBrush");
		const bool bCurve = !T->Curves.IsEmpty();

		if (T->bDiscs)
		{
			// Hills from the highest line to the lowest, each one covering what is under it.
			for (int32 C = 0; C < Kept.Lines.Num(); ++C)
			{
				if (Kept.Lines[C].Num() < 2) { continue; }
				Fill(Elements, Layer + 1 + C, Geometry, Kept.Lines[C], Kept.Bottom, T->Curves[C].Ground * Tint);
			}
			const int32 Above = Layer + 2 + Kept.Lines.Num();
			for (int32 C = 0; C < Kept.Lines.Num(); ++C) { if (Kept.Lines[C].Num() > 1 && T->Curves[C].Thickness > 0.f) { Line(Kept.Lines[C], T->Curves[C].Colour, T->Curves[C].Thickness, Above); } }
			for (int32 B = 0; B < T->Bands.Num(); ++B)
			{
				const FEvoTimeBand& Band = T->Bands[B];
				const float X = ToX(*T, Band.From);
				const bool bEdge = X <= 1.f;
				if (!bEdge && Band.From < T->End) { Box(FVector2f(X, 25.f), FVector2f(1.5f, Kept.Bottom - 25.f), Plain, UEvoUIStyle::WithAlpha(Look.Ivory, B == HotBand ? 0.55f : 0.3f), Above); }
				if (!Kept.Named.IsValidIndex(B) || Kept.Named[B] == INDEX_NONE) { continue; }
				if (Kept.Named[B] > 0) { Text(FVector2f(FMath::Max(X, 0.f) + 12.f, 23.f + 25.f * (Kept.Named[B] - 1)), Band.Title, Kept.SmallFont, B == HotBand ? Look.Ivory : Look.Quiet, Above + 1); continue; }
				Text(FVector2f(X + (bEdge ? 48.f : 24.f), 25.f), Band.Title, Kept.TitleFont, Look.Ivory, Above + 1);
				Text(FVector2f(X + (bEdge ? 48.f : 24.f), 25.f + Kept.TitleHeight), Band.Line, Kept.LineFont, Look.Quiet, Above + 1);
			}
			for (int32 Pass = 0; Pass < 2; ++Pass)
			{
				for (int32 I = 0; I < T->Moments.Num() && I < Kept.Sizes.Num(); ++I)
				{
					const FEvoMoment& M = T->Moments[I];
					const bool bChosen = M.Id != INDEX_NONE && M.Id == T->Chosen, bHot = I == Hot;
					if ((bChosen || bHot) != (Pass == 1) || M.Time < T->Start || M.Time > T->End) { continue; }
					const FLinearColor Rim = bChosen ? Look.Glacier : M.Look == EEvoMoment::Ember ? Look.Ember : M.bQuiet ? Look.Quiet : Look.Ivory;
					const FWords& W = Kept.Words[I];
					const float D = Kept.Sizes[I];
					const int32 On = Above + 2 + Pass * 5;
					if (D <= 0.f) { Box(W.Point - FVector2f(bHot ? 5.f : 3.5f), FVector2f(bHot ? 10.f : 7.f), &Round, UEvoUIStyle::WithAlpha(Rim, bHot ? 1.f : 0.8f), On); continue; }
					const FVector2f At = Kept.Centres[I];
					Line({ W.Point, FVector2f(At.X, At.Y + 0.5f * D) }, UEvoUIStyle::WithAlpha(Rim, bChosen ? 1.f : 0.7f), bChosen ? 2.f : 1.5f, On);
					if (bHot && !bChosen) { Box(At - FVector2f(0.5f * D + 4.f), FVector2f(D + 8.f), &Round, UEvoUIStyle::WithAlpha(Look.Ivory, 0.18f), On + 1); }
					Box(At - FVector2f(0.5f * D), FVector2f(D), &Round, Rim, On + 2);
					Box(At - FVector2f(0.5f * D - (bChosen ? 2.f : 1.5f)), FVector2f(D - (bChosen ? 4.f : 3.f)), &Round, Look.Night.CopyWithNewOpacity(1.f), On + 3);
					if (UTexture2D* Sign = M.Sign.Get())
					{
						FSlateBrush& Brush = Signs.FindOrAdd(Sign);
						if (!Brush.GetResourceObject()) { Brush.SetResourceObject(Sign); Brush.ImageSize = FVector2D(32.); }
						const float Wide = D * (bChosen ? 0.5f : 0.57f);
						Box(At - FVector2f(0.5f * Wide), FVector2f(Wide), &Brush, Rim, On + 4);
					}
				}
			}
			// The ground opens under the moment told below.
			for (int32 I = 0; I < T->Moments.Num(); ++I)
			{
				if (T->Moments[I].Id == INDEX_NONE || T->Moments[I].Id != T->Chosen || T->Moments[I].Time < T->Start || T->Moments[I].Time > T->End) { continue; }
				const float X = Kept.Words[I].Point.X;
				Fill(Elements, Above + 9, Geometry, { FVector2f(X - 20.f, Kept.Bottom), FVector2f(X, Kept.Bottom - 15.f), FVector2f(X + 20.f, Kept.Bottom) }, Kept.Bottom, Look.Night.CopyWithNewOpacity(1.f) * Tint);
			}
			return Above + 14;
		}

		if (bCurve)
		{
			for (int32 C = 0; C < Kept.Lines.Num(); ++C)
			{
				const TArray<FVector2f>& Points = Kept.Lines[C];
				if (Points.Num() < 2) { continue; }
				if (T->Curves[C].Fill > 0.f) { Fill(Elements, Layer + 1, Geometry, Points, Kept.Bottom, UEvoUIStyle::WithAlpha(T->Curves[C].Ground, T->Curves[C].Fill) * Tint); }
				Line(Points, T->Curves[C].Colour, T->Curves[C].Thickness, Layer + 2);
			}
			Box(FVector2f(0.f, Kept.Bottom), FVector2f(Size.X, 1.f), Plain, Look.Line, Layer + 2);
			for (const FEvoTimeTick& Tick : T->Ticks)
			{
				const float X = ToX(*T, Tick.Time);
				if (Tick.Time > T->Start) { Box(FVector2f(X, Kept.Bottom), FVector2f(1.f, Tick.bLight ? 5.f : 7.f), Plain, UEvoUIStyle::WithAlpha(Look.Ivory, Tick.bLight ? 0.25f : 0.4f), Layer + 2); }
				Text(FVector2f(Tick.Time > T->Start ? X + 6.f : X, Kept.Bottom + 9.f), Tick.Text, Kept.TickFont, Tick.bLight ? UEvoUIStyle::WithAlpha(Look.Quiet, 0.7f) : Look.Quiet, Layer + 3);
			}
		}
		else
		{
			// Past in one stroke, what may come in dashes.
			const float Until = T->Now > T->Start ? ToX(*T, FMath::Min(T->Now, T->End)) : Kept.Right;
			Box(FVector2f(Kept.Left, Kept.Bottom - 1.f), FVector2f(FMath::Max(Until - Kept.Left, 1.f), 2.f), Plain, Look.Ivory, Layer + 1);
			for (float X = Until + 6.f; X < Kept.Right; X += 11.f) { Box(FVector2f(X, Kept.Bottom - 1.f), FVector2f(FMath::Min(6.f, Kept.Right - X), 2.f), Plain, UEvoUIStyle::WithAlpha(Look.Ivory, 0.4f), Layer + 1); }
		}

		for (int32 Pass = 0; Pass < 2; ++Pass)
		{
			for (int32 I = 0; I < Kept.Words.Num(); ++I)
			{
				// The one under the mouse is drawn last, over the others.
				const bool bHot = I == Hot;
				if (bHot != (Pass == 1)) { continue; }
				const FEvoMoment& M = T->Moments[I];
				const FWords& W = Kept.Words[I];
				const int32 On = Layer + 3 + Pass * 4;
				const bool bEmber = M.Look == EEvoMoment::Ember;
				const FLinearColor Colour = bEmber ? Look.Ember : Look.Ivory;
				if (bCurve && (W.bShown || bHot))
				{
					const float To = W.bAbove ? W.Box.Bottom + 3.f : W.Box.Top - 3.f;
					Line({ W.Point, FVector2f(W.Point.X, To) }, UEvoUIStyle::WithAlpha(Colour, 0.45f), 1.f, On);
				}
				if (M.Look != EEvoMoment::Place)
				{
					const float R = (bHot ? 8.5f : 6.5f);
					Box(W.Point - FVector2f(R), FVector2f(R * 2.f), &Round, Colour, On + 1);
					if (M.Look == EEvoMoment::Open) { Box(W.Point - FVector2f(R - 2.f), FVector2f((R - 2.f) * 2.f), &Round, Look.Night, On + 2); }
				}
				if (!W.bShown && !bHot) { continue; }
				if (bCurve && W.bShown) { Box(FVector2f(W.Box.Left - 5.f, W.Box.Top - 1.f), FVector2f(W.Box.Right - W.Box.Left + 10.f, W.Box.Bottom - W.Box.Top + 2.f), &Pane, UEvoUIStyle::WithAlpha(Look.Night, 0.62f), On + 2); }
				if (bHot && !W.bShown) { Box(FVector2f(W.Box.Left - 10.f, W.Box.Top - 6.f), FVector2f(W.Box.Right - W.Box.Left + 20.f, W.Box.Bottom - W.Box.Top + 12.f), &Pane, UEvoUIStyle::WithAlpha(Look.Night, 0.95f), On + 2); }
				const float Middle = 0.5f * (W.Box.Left + W.Box.Right);
				Text(FVector2f(Middle - W.TitleWidth * 0.5f, W.Box.Top), M.Title, Kept.TitleFont, bEmber ? Look.Ember : M.Look == EEvoMoment::Open && !bCurve ? Look.Quiet : Look.Ivory, On + 3);
				if (!M.Line.IsEmpty()) { Text(FVector2f(Middle - W.LineWidth * 0.5f, W.Box.Top + Kept.TitleHeight + 2.f), M.Line, Kept.LineFont, Look.Quiet, On + 3); }
			}
		}
		return Layer + 11;
	}

	static void Fill(FSlateWindowElementList& Elements, int32 Layer, const FGeometry& Geometry, const TArray<FVector2f>& Points, float Bottom, const FLinearColor& Colour)
	{
		const FSlateResourceHandle Handle = FSlateApplication::Get().GetRenderer()->GetResourceHandle(*FCoreStyle::Get().GetBrush("GenericWhiteBox"));
		if (!Handle.IsValid()) { return; }
		TArray<FSlateVertex> Vertices;
		TArray<SlateIndex> Indices;
		// The renderer reads the colours of vertices as those of a picture.
		const FColor Of = Colour.ToFColor(true);
		const FSlateRenderTransform& To = Geometry.GetAccumulatedRenderTransform();
		for (const FVector2f& P : Points)
		{
			Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(To, P, FVector2f(0.5f, 0.5f), Of));
			Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(To, FVector2f(P.X, Bottom), FVector2f(0.5f, 0.5f), Of));
		}
		for (int32 I = 0; I + 1 < Points.Num(); ++I)
		{
			const SlateIndex A = SlateIndex(I * 2);
			Indices.Append({ A, SlateIndex(A + 1), SlateIndex(A + 2), SlateIndex(A + 1), SlateIndex(A + 3), SlateIndex(A + 2) });
		}
		FSlateDrawElement::MakeCustomVerts(Elements, Layer, Handle, Vertices, Indices, nullptr, 0, 0);
	}

	// ---------------------------------------------------------------- Mouse

	int32 Find(const FGeometry& Geometry, const FVector2D& Screen) const
	{
		const FVector2f At(Geometry.AbsoluteToLocal(Screen));
		int32 Best = INDEX_NONE;
		if (const UEvoTimeline* T = Owner.Get(); T && T->bDiscs)
		{
			float Near = 1e9f;
			for (int32 I = 0; I < Kept.Sizes.Num() && T->Moments.IsValidIndex(I); ++I)
			{
				if (T->Moments[I].Time < T->Start || T->Moments[I].Time > T->End) { continue; }
				const float Away = Kept.Sizes[I] > 0.f ? FVector2f::Distance(At, Kept.Centres[I]) - 0.5f * Kept.Sizes[I] : FVector2f::Distance(At, Kept.Words[I].Point) - 4.f;
				if (Away < (Kept.Sizes[I] > 0.f ? 3.f : 7.f) && Away < Near) { Near = Away; Best = I; }
			}
			return Best;
		}
		float Closest = 18.f;
		for (int32 I = 0; I < Kept.Words.Num(); ++I)
		{
			const FWords& W = Kept.Words[I];
			float Away = FVector2f::Distance(At, W.Point);
			if (W.bShown && W.Box.ContainsPoint(At)) { Away = 2.f; }
			if (Away < Closest) { Closest = Away; Best = I; }
		}
		return Best;
	}
	virtual FReply OnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event) override
	{
		if (const int32 Under = Find(Geometry, Event.GetScreenSpacePosition()); Under != Hot) { Hot = Under; Invalidate(EInvalidateWidgetReason::Paint); }
		if (const UEvoTimeline* T = Owner.Get(); T && T->bDiscs)
		{
			const int32 Band = Hot == INDEX_NONE ? FindBand(*T, float(Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition()).X)) : INDEX_NONE;
			if (Band != HotBand) { HotBand = Band; Invalidate(EInvalidateWidgetReason::Paint); }
		}
		return FReply::Unhandled();
	}
	virtual void OnMouseLeave(const FPointerEvent& Event) override
	{
		SLeafWidget::OnMouseLeave(Event);
		if (Hot != INDEX_NONE || HotBand != INDEX_NONE) { Hot = HotBand = INDEX_NONE; Invalidate(EInvalidateWidgetReason::Paint); }
	}
	virtual FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override
	{
		UEvoTimeline* T = Owner.Get();
		const int32 Under = Find(Geometry, Event.GetScreenSpacePosition());
		if (T && T->bDiscs && Under == INDEX_NONE && Event.GetEffectingButton() == EKeys::LeftMouseButton)
		{
			const int32 Band = FindBand(*T, float(Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition()).X));
			if (Band != INDEX_NONE) { T->OnBandPicked.Broadcast(Band); return FReply::Handled(); }
		}
		if (!T || Event.GetEffectingButton() != EKeys::LeftMouseButton || !T->Moments.IsValidIndex(Under) || T->Moments[Under].Id == INDEX_NONE) { return FReply::Unhandled(); }
		T->OnPicked.Broadcast(T->Moments[Under].Id);
		return FReply::Handled();
	}
	virtual FCursorReply OnCursorQuery(const FGeometry&, const FPointerEvent&) const override
	{
		const UEvoTimeline* T = Owner.Get();
		return T && T->Moments.IsValidIndex(Hot) && T->Moments[Hot].Id != INDEX_NONE ? FCursorReply::Cursor(EMouseCursor::Hand) : FCursorReply::Unhandled();
	}

	int32 GetHot() const { return Hot; }
	int32 FindBand(const UEvoTimeline& T, float X) const
	{
		int32 Best = INDEX_NONE;
		for (int32 B = 0; B < T.Bands.Num(); ++B) { if (T.Bands[B].From <= T.Start || ToX(T, T.Bands[B].From) <= X) { Best = B; } }
		return Best;
	}

private:
	TWeakObjectPtr<UEvoTimeline> Owner;
	mutable TMap<TWeakObjectPtr<UTexture2D>, FSlateBrush> Signs;
	int32 HotBand = INDEX_NONE;
	int32 Hot = INDEX_NONE;
	FSlateRoundedBoxBrush Round = FSlateRoundedBoxBrush(FLinearColor::White);
	FSlateRoundedBoxBrush Pane = FSlateRoundedBoxBrush(FLinearColor::White, 6.f);
};

TSharedRef<SWidget> UEvoTimeline::RebuildWidget() { return SAssignNew(Drawing, SEvoTimeline, this); }

void UEvoTimeline::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	Drawing.Reset();
}

void UEvoTimeline::Changed()
{
	if (Drawing) { Drawing->Forget(); Drawing->Invalidate(EInvalidateWidgetReason::Paint); }
}

void UEvoTimeline::SetSpan(float From, float To, float InNow) { Start = From; End = FMath::Max(To, From + 1.f); Now = InNow; Changed(); }
void UEvoTimeline::SetMoments(TArray<FEvoMoment>&& InMoments) { Moments = MoveTemp(InMoments); Changed(); }
void UEvoTimeline::SetCurves(TArray<FEvoTimeCurve>&& InCurves) { Curves = MoveTemp(InCurves); Changed(); }
void UEvoTimeline::SetTicks(TArray<FEvoTimeTick>&& InTicks) { Ticks = MoveTemp(InTicks); Changed(); }

void UEvoTimeline::SetBands(TArray<FEvoTimeBand>&& InBands) { Bands = MoveTemp(InBands); Changed(); }
void UEvoTimeline::SetChosen(int32 Id) { if (Id != Chosen) { Chosen = Id; Changed(); } }
int32 UEvoTimeline::GetHot() const { return Drawing ? Drawing->GetHot() : INDEX_NONE; }
bool UEvoTimeline::IsBandNamed(int32 Band) const { return Drawing && Drawing->Kept.Named.IsValidIndex(Band) && Drawing->Kept.Named[Band] != INDEX_NONE; }
float UEvoTimeline::TimeAt(float X) const { return Drawing ? FMath::Lerp(Start, End, FMath::Clamp((X - Drawing->Kept.Left) / FMath::Max(Drawing->Kept.Right - Drawing->Kept.Left, 1.f), 0.f, 1.f)) : Start; }

bool UEvoTimeline::GetDisc(int32 Moment, FVector2D& OutCentre, float& OutSize) const
{
	const FVector2f Size(GetCachedGeometry().GetLocalSize());
	if (!Drawing || Size.X < 8.f) { return false; }
	Drawing->Arrange(*this, Size);
	if (!Drawing->Kept.Sizes.IsValidIndex(Moment) || Drawing->Kept.Sizes[Moment] <= 0.f) { return false; }
	OutCentre = FVector2D(Drawing->Kept.Centres[Moment]);
	OutSize = Drawing->Kept.Sizes[Moment];
	return true;
}

bool UEvoTimeline::Locate(float Time, FVector2D& Out) const
{
	const FVector2f Size(GetCachedGeometry().GetLocalSize());
	if (!Drawing || Size.X < 8.f) { return false; }
	Drawing->Arrange(*this, Size);
	Out = FVector2D(Drawing->ToX(*this, Time), Drawing->Kept.Bottom);
	if (!Drawing->Kept.Lines.IsEmpty() && !Drawing->Kept.Lines[0].IsEmpty()) { Out.Y = SEvoTimeline::ReadCurve(Drawing->Kept.Lines[0], float(Out.X)); }
	return true;
}
