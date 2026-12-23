// Evolution — the tree of life.

#include "UI/EvoTreeOfLife.h"
#include "UI/EvoUIStyle.h"
#include "Core/EvoGameInstance.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SLeafWidget.h"

// ------------------------------------------------------------------------------------------------ Places

float FEvoTreeLayout::GetY(int32 Branch, float X) const
{
	float Y = Top + 0.5f * Height;
	if (Steps.IsValidIndex(Branch)) { for (const FStep& S : Steps[Branch]) { Y += S.X <= X0 ? S.Delta : S.Delta * FMath::SmoothStep(0.f, 1.f, (X - S.X) / W); } }
	return Y;
}

void FEvoTreeLayout::Build(TConstArrayView<FEvoBranch> N)
{
	Order.Reset();
	Steps.Reset();
	Steps.SetNum(N.Num());
	if (N.IsEmpty()) { return; }
	TArray<TArray<int32>> Kids;
	Kids.SetNum(N.Num());
	for (int32 I = 0; I < N.Num(); ++I) { if (N[I].Parent != INDEX_NONE) { Kids[N[I].Parent].Add(I); } }
	// A daughter goes to the side where the fewest species lived at her birth. It only depends on the past: the tree never turns over.
	TFunction<int32(int32, float)> Count = [&](int32 I, float Time)
	{
		int32 Sum = N[I].Born < Time && (N[I].End < 0.f || N[I].End > Time);
		for (const int32 K : Kids[I]) { if (N[K].Born < Time) { Sum += Count(K, Time); } }
		return Sum;
	};
	TArray<int32> Side;	// -1: above her mother
	Side.Init(1, N.Num());
	for (int32 I = 0; I < N.Num(); ++I)
	{
		const int32 P = N[I].Parent;
		if (P == INDEX_NONE) { continue; }
		int32 Above = 0, Below = 0;
		for (const int32 K : Kids[P]) { if (K >= I) { break; } (Side[K] < 0 ? Above : Below) += Count(K, N[I].Born); }
		Side[I] = Above < Below ? -1 : Below < Above ? 1 : N[P].Parent == INDEX_NONE ? 1 : Side[P];
	}
	// On each side the youngest is the closest to her mother: otherwise she would cross her elders.
	TFunction<void(int32)> Visit = [&](int32 I)
	{
		for (const int32 K : Kids[I]) { if (Side[K] < 0) { Visit(K); } }
		Order.Add(I);
		for (int32 J = Kids[I].Num() - 1; J >= 0; --J) { if (Side[Kids[I][J]] > 0) { Visit(Kids[I][J]); } }
	};
	for (int32 I = 0; I < N.Num(); ++I) { if (N[I].Parent == INDEX_NONE) { Visit(I); } }
	// A branch that is cut keeps its place for as long as its name takes, while there are few of them.
	int32 Gone = 0;
	for (const FEvoBranch& One : N) { Gone += One.End >= 0.f; }
	const float Room = (Gone <= 6 ? 170.f : Gone <= 14 ? 60.f : 0.f) / FMath::Max(XN - X0, 1.f) * (Now - From);
	TArray<float> Moments = { From, Now };
	for (const FEvoBranch& One : N)
	{
		Moments.Add(One.Born);
		if (One.End >= 0.f && One.End + Room < Now) { Moments.Add(One.End + Room); }
	}
	Moments.Sort();
	TArray<float> Last, At;
	Last.Init(Top + 0.5f * Height, N.Num());
	for (const float Time : Moments)
	{
		// At the right end only the living have a place: their names stand at the same distance from one another.
		const TArray<int32> Here = Order.FilterByPredicate([&](int32 I) { return N[I].Born <= Time && (N[I].End < 0.f || (Time < Now && N[I].End + Room > Time)); });
		if (Here.IsEmpty()) { continue; }
		At.Init(-1.f, N.Num());
		for (int32 K = 0; K < Here.Num(); ++K) { At[Here[K]] = Top + Height * (K + 0.5f) / Here.Num(); }
		for (int32 I = 0; I < N.Num(); ++I)
		{
			// Not born yet: it is still on its mother.
			int32 On = I;
			while (N[On].Born > Time && N[On].Parent != INDEX_NONE) { On = N[On].Parent; }
			if (At[On] >= 0.f && At[On] != Last[I])
			{
				Steps[I].Add({ ToX(Time), At[On] - Last[I] });
				Last[I] = At[On];
			}
		}
	}
}

// ------------------------------------------------------------------------------------------------ Drawing

class SEvoTreeOfLife : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SEvoTreeOfLife) {}
	SLATE_END_ARGS()

	void Construct(const FArguments&, UEvoTreeOfLife* InOwner)
	{
		Owner = InOwner;
		SetCanTick(false);
	}
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(0., 0.); }

	struct FSample { FVector2f At; float Half; };
	struct FWords
	{
		int32 Branch = INDEX_NONE;
		FVector2f Node = FVector2f::ZeroVector;
		FSlateRect Box;
		FText Title, Line;
		bool bEnd = false;
	};
	struct FLayout
	{
		FVector2f Size = FVector2f(-1.f);
		/** Each branch every few pixels, from its birth to its end or to the right end. */
		TArray<TArray<FSample>> Samples;
		TArray<FVector2f> Nodes;
		TArray<FWords> Words;
		TSet<int32> Path;
		FSlateFontInfo TitleFont, LineFont, TickFont, EndFont;
		float TitleHeight = 0.f, LineHeight = 0.f;
	};
	mutable FLayout Kept;
	mutable TArray<FSlateVertex> Vertices;
	mutable TArray<SlateIndex> Indices;
	mutable FSlateRenderTransform DrawnAt;
	mutable FLinearColor DrawnTint = FLinearColor::Transparent;
	mutable int32 Drawn = 0;
	void Forget() { Kept.Size = FVector2f(-1.f); }

	static float ReadNumber(const TArray<FVector2f>& Line, float Time)
	{
		for (int32 I = 1; I < Line.Num(); ++I) { if (Line[I].X >= Time) { const float Span = Line[I].X - Line[I - 1].X; return Span > 1e-3f ? FMath::Lerp(Line[I - 1].Y, Line[I].Y, FMath::Clamp((Time - Line[I - 1].X) / Span, 0.f, 1.f)) : Line[I].Y; } }
		return Line.IsEmpty() ? 1.f : Line.Last().Y;
	}

	void Arrange(UEvoTreeOfLife& T, const FVector2f& Size) const
	{
		if (Kept.Size.Equals(Size, 0.5f)) { return; }
		Kept = FLayout();
		Kept.Size = Size;
		Vertices.Reset();
		FEvoTreeLayout& L = T.Layout;
		const float End = FMath::Max(Size.X - T.Right, 420.f);
		L.W = FMath::Clamp(140.f * (Size.X - 750.f) / 1170.f, 60.f, 140.f);
		L.XN = End - L.W;
		L.Height = FMath::Max(Size.Y - 60.f, 100.f);
		L.From = T.Branches.IsEmpty() ? 0.f : T.Branches[0].Born;
		L.Now = FMath::Max(T.Now, L.From + 1.f);
		L.Build(T.Branches);

		const UEvoUIStyle& Style = UEvoUIStyle::Get();
		const UEvoGameInstance* Game = T.GetWorld() ? T.GetWorld()->GetGameInstance<UEvoGameInstance>() : nullptr;
		const float Larger = Game && Game->bLargeText ? 2.f / 0.75f : 0.f;
		Kept.TitleFont = Style.MakeFont(20.f + Larger, EEvoFontWeight::Medium);
		Kept.EndFont = Style.MakeFont(20.f + Larger);
		Kept.LineFont = Style.MakeFont(Style.Label + Larger);
		Kept.TickFont = Style.MakeFont(Style.Label + Larger);
		const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
		Kept.TitleHeight = Measure->GetMaxCharacterHeight(Kept.TitleFont);
		Kept.LineHeight = Measure->GetMaxCharacterHeight(Kept.LineFont);

		// ---- Each branch, every few pixels
		float Most = 1.f;
		for (const FEvoBranch& B : T.Branches) { Most = FMath::Max(Most, float(B.Alive)); for (const FVector2f& P : B.Number) { Most = FMath::Max(Most, P.Y); } }
		constexpr float Step = 6.f;
		TArray<int32> Together;
		Together.Init(0, FMath::CeilToInt((L.GetRight() - L.X0) / Step) + 2);
		auto Slot = [&](float X) { return FMath::Clamp(FMath::RoundToInt((X - L.X0) / Step), 0, Together.Num() - 1); };
		for (const FEvoBranch& B : T.Branches) { for (int32 I = Slot(L.ToX(B.Born)); I <= Slot(B.End < 0.f ? L.GetRight() : L.ToX(B.End)); ++I) { ++Together[I]; } }
		for (int32 I = 0; I < T.Branches.Num(); ++I)
		{
			const FEvoBranch& B = T.Branches[I];
			TArray<FSample>& Line = Kept.Samples.AddDefaulted_GetRef();
			const float First = L.ToX(B.Born), Last = FMath::Max(B.End < 0.f ? L.GetRight() : L.ToX(B.End), First + 1.f);
			const int32 Num = FMath::Max(1, FMath::CeilToInt((Last - First) / Step));
			for (int32 K = 0; K <= Num; ++K)
			{
				const float X = FMath::Lerp(First, Last, float(K) / Num);
				const float Number = X > L.XN && B.End < 0.f ? float(B.Alive) : ReadNumber(B.Number, L.ToTime(X));
				const float Room = FMath::Min(30.f, 0.62f * L.Height / FMath::Max(Together[Slot(X)], 1));
				Line.Add({ FVector2f(X, L.GetY(I, X)), 0.5f * FMath::Clamp(30.f * FMath::Sqrt(FMath::Max(Number, 0.f) / Most), 3.f, FMath::Max(Room, 3.f)) });
			}
			Kept.Nodes.Add(B.Parent == INDEX_NONE ? FVector2f(-100.f) : FVector2f(First, L.GetY(B.Parent, First)));
		}
		for (int32 I = T.Branches.IndexOfByPredicate([&T](const FEvoBranch& B) { return B.SpeciesId == T.Chosen; }); I != INDEX_NONE; I = T.Branches[I].Parent) { Kept.Path.Add(I); }

		// ---- What separated them, and how the others ended: only where there is room
		TArray<FSlateRect> Taken;
		auto IsFree = [&](const FSlateRect& Box)
		{
			if (Box.Left < 4.f || Box.Right > L.GetRight() - 4.f || Box.Top < 32.f || Box.Bottom > Size.Y - 2.f) { return false; }
			for (const FSlateRect& Other : Taken) { if (Box.Left < Other.Right + 14.f && Box.Right > Other.Left - 14.f && Box.Top < Other.Bottom + 3.f && Box.Bottom > Other.Top - 3.f) { return false; } }
			for (const FVector2f& Node : Kept.Nodes) { if (Node.X > Box.Left - 12.f && Node.X < Box.Right + 12.f && Node.Y > Box.Top - 12.f && Node.Y < Box.Bottom + 12.f) { return false; } }
			for (const TArray<FSample>& Line : Kept.Samples)
			{
				for (const FSample& S : Line) { if (S.At.X > Box.Left - 4.f && S.At.X < Box.Right + 4.f && S.At.Y + S.Half > Box.Top - 3.f && S.At.Y - S.Half < Box.Bottom + 3.f) { return false; } }
			}
			return true;
		};
		TArray<int32> Queue;
		for (int32 I = 0; I < T.Branches.Num(); ++I) { Queue.Add(I); }
		auto Weight = [&](int32 I) { const FEvoBranch& B = T.Branches[I]; float Peak = 0.f; for (const FVector2f& P : B.Number) { Peak = FMath::Max(Peak, P.Y); } return (Kept.Path.Contains(I) ? 1.e7f : 0.f) + (B.End < 0.f ? 1.e5f : 0.f) + Peak; };
		TArray<float> Weights;
		for (const int32 I : Queue) { Weights.Add(Weight(I)); }
		Queue.StableSort([&](int32 A, int32 B) { return Weights[A] > Weights[B]; });
		for (int32 Pass = 0; Pass < 2; ++Pass)
		{
			for (const int32 I : Queue)
			{
				const FEvoBranch& B = T.Branches[I];
				const bool bEnd = Pass == 1;
				if (B.Shade < 0.5f || (bEnd ? B.End < 0.f : B.Parent == INDEX_NONE || B.SplitTitle.IsEmpty())) { continue; }
				FWords W;
				W.Branch = I;
				W.bEnd = bEnd;
				W.Title = bEnd ? B.Name : B.SplitTitle;
				W.Line = bEnd ? B.EndLine : B.SplitLine;
				W.Node = bEnd ? Kept.Samples[I].Last().At : Kept.Nodes[I];
				const float Wide = FMath::Max(Measure->Measure(W.Title, bEnd ? Kept.EndFont : Kept.TitleFont).X, W.Line.IsEmpty() ? 0.f : Measure->Measure(W.Line, Kept.LineFont).X), Tall = Kept.TitleHeight + (W.Line.IsEmpty() ? 0.f : Kept.LineHeight - 2.f);
				auto Try = [&](float X, float Y) { const FSlateRect Box(X, Y, X + Wide, Y + Tall); if (!IsFree(Box)) { return false; } W.Box = Box; Taken.Add(Box); Kept.Words.Add(W); return true; };
				bool bDone = false;
				if (bEnd)
				{
					// Beside its cross, otherwise above or under it.
					bDone = Try(W.Node.X + 18.f, W.Node.Y - 0.5f * Tall) || Try(W.Node.X - 0.5f * Wide, W.Node.Y + 14.f) || Try(W.Node.X - 0.5f * Wide, W.Node.Y - 14.f - Tall);
					continue;
				}
				for (const float Away : { 16.f, 34.f, 58.f, 84.f, 112.f })
				{
					for (const float Shift : { -0.6f, -0.3f, -0.9f, 0.f, 0.15f })
					{
						for (const bool bAbove : { true, false })
						{
							if (!bDone) { bDone = Try(W.Node.X + Shift * Wide, bAbove ? W.Node.Y - Away - Tall : W.Node.Y + Away); }
						}
					}
				}
			}
		}
	}

	FLinearColor ColourOf(const UEvoTreeOfLife& T, int32 Branch) const
	{
		const UEvoUIStyle& Look = UEvoUIStyle::Get();
		const FEvoBranch& B = T.Branches[Branch];
		if (B.SpeciesId == T.Chosen) { return UEvoUIStyle::WithAlpha(Look.Glacier, B.End < 0.f ? 0.92f : 0.6f); }
		return UEvoUIStyle::WithAlpha(Look.Ivory, (Kept.Path.Contains(Branch) ? 0.40f : B.End < 0.f ? 0.27f : 0.17f) * B.Shade);
	}

	/** A soft edged band along the samples, with a round end on the right for those who live. */
	void AddBand(const TArray<FSample>& Line, const FColor& Colour, bool bRound, const FSlateRenderTransform& To) const
	{
		FColor Clear = Colour;
		Clear.A = 0;
		auto Vertex = [&](const FVector2f& P, const FColor& C) { Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(To, P, FVector2f(0.5f, 0.5f), C)); };
		const SlateIndex Start = SlateIndex(Vertices.Num());
		FVector2f Across(0.f, 1.f);
		for (int32 I = 0; I < Line.Num(); ++I)
		{
			const FVector2f Way = (Line[FMath::Min(I + 1, Line.Num() - 1)].At - Line[FMath::Max(I - 1, 0)].At).GetSafeNormal();
			if (!Way.IsNearlyZero()) { Across = FVector2f(-Way.Y, Way.X); }
			const float H = Line[I].Half;
			Vertex(Line[I].At - Across * (H + 0.8f), Clear);
			Vertex(Line[I].At - Across * FMath::Max(H - 0.4f, 0.f), Colour);
			Vertex(Line[I].At + Across * FMath::Max(H - 0.4f, 0.f), Colour);
			Vertex(Line[I].At + Across * (H + 0.8f), Clear);
			if (I == 0) { continue; }
			const SlateIndex A = Start + SlateIndex((I - 1) * 4), B = A + 4;
			for (SlateIndex K = 0; K < 3; ++K) { Indices.Append({ A + K, B + K, A + K + 1, A + K + 1, B + K, B + K + 1 }); }
		}
		if (!bRound || Line.IsEmpty()) { return; }
		const SlateIndex Middle = SlateIndex(Vertices.Num());
		const FSample& Last = Line.Last();
		Vertex(Last.At, Colour);
		constexpr int32 Slices = 10;
		for (int32 K = 0; K <= Slices; ++K)
		{
			const float Angle = -HALF_PI + PI * K / Slices;
			const FVector2f Out(FMath::Cos(Angle), FMath::Sin(Angle));
			Vertex(Last.At + Out * FMath::Max(Last.Half - 0.4f, 0.f), Colour);
			Vertex(Last.At + Out * (Last.Half + 0.8f), Clear);
			if (K == 0) { continue; }
			const SlateIndex A = Middle + 1 + SlateIndex((K - 1) * 2), B = A + 2;
			Indices.Append({ Middle, A, B, A, SlateIndex(A + 1), B, B, SlateIndex(A + 1), SlateIndex(B + 1) });
		}
	}

	virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&, FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool) const override
	{
		UEvoTreeOfLife* T = Owner.Get();
		const FVector2f Size(Geometry.GetLocalSize());
		if (!T || Size.X < 8.f || Size.Y < 8.f) { return Layer; }
		Arrange(*T, Size);
		const UEvoUIStyle& Look = UEvoUIStyle::Get();
		const FEvoTreeLayout& L = T->Layout;
		const FLinearColor Tint = Style.GetColorAndOpacityTint();
		const FPaintGeometry Whole = Geometry.ToPaintGeometry();
		auto Line = [&](const TArray<FVector2f>& Points, const FLinearColor& Colour, float Thickness, int32 On) { FSlateDrawElement::MakeLines(Elements, On, Whole, Points, ESlateDrawEffect::None, Colour * Tint, true, Thickness); };
		auto Box = [&](const FVector2f& At, const FVector2f& Of, const FSlateBrush* Brush, const FLinearColor& Colour, int32 On) { FSlateDrawElement::MakeBox(Elements, On, Geometry.ToPaintGeometry(Of, FSlateLayoutTransform(At)), Brush, ESlateDrawEffect::None, Colour * Tint); };
		auto Text = [&](const FVector2f& At, const FText& Words, const FSlateFontInfo& Font, const FLinearColor& Colour, int32 On) { FSlateDrawElement::MakeText(Elements, On, Geometry.ToPaintGeometry(Size, FSlateLayoutTransform(At)), Words, Font, ESlateDrawEffect::None, Colour * Tint); };
		const FSlateBrush* Plain = FCoreStyle::Get().GetBrush("WhiteBrush");

		// ---- Years, and seasons when few years have passed
		float Written = -1000.f;
		const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
		for (int32 I = 0; I < T->Ticks.Num(); ++I)
		{
			const FEvoTimeTick& Tick = T->Ticks[I];
			const float X = L.ToX(Tick.Time);
			if (X > L.XN - 40.f) { continue; }
			Box(FVector2f(X, 10.f), FVector2f(1.f, Size.Y - 16.f), Plain, Tick.bLight ? UEvoUIStyle::WithAlpha(Look.Line, 0.45f) : Look.Line, Layer);
			// A year is always written; a season only where it does not touch the words before.
			const float Wide = Measure->Measure(Tick.Text, Kept.TickFont).X;
			if (X + 12.f < Written + 10.f || (I + 1 < T->Ticks.Num() && Tick.bLight && X + 12.f + Wide > L.ToX(T->Ticks[I + 1].Time) - 4.f)) { continue; }
			Text(FVector2f(X + 12.f, 4.f), Tick.Text, Kept.TickFont, Tick.bLight ? UEvoUIStyle::WithAlpha(Look.Quiet, 0.7f) : Look.Quiet, Layer + 1);
			Written = X + 12.f + Wide;
		}

		// ---- Branches: the dead under the living, the way to the one chosen over them
		const FSlateRenderTransform& To = Geometry.GetAccumulatedRenderTransform();
		if (Vertices.IsEmpty() || DrawnAt != To || DrawnTint != Tint)
		{
			DrawnAt = To;
			DrawnTint = Tint;
			Vertices.Reset();
			Indices.Reset();
			TArray<int32> Order;
			for (int32 I = 0; I < T->Branches.Num(); ++I) { Order.Add(I); }
			auto Rank = [&](int32 I) { const FEvoBranch& B = T->Branches[I]; return B.SpeciesId == T->Chosen ? 3 : Kept.Path.Contains(I) ? 2 : B.End < 0.f ? 1 : 0; };
			Order.StableSort([&](int32 A, int32 B) { return Rank(A) < Rank(B); });
			for (const int32 I : Order) { AddBand(Kept.Samples[I], (ColourOf(*T, I) * Tint).ToFColor(true), T->Branches[I].End < 0.f, To); }
		}
		// A brush with a picture of its own: the plain white one has none, and nothing would be drawn.
		const FSlateResourceHandle Handle = FSlateApplication::Get().GetRenderer()->GetResourceHandle(*FCoreStyle::Get().GetBrush("GenericWhiteBox"));
		Drawn = Handle.IsValid() ? Indices.Num() / 3 : 0;
		if (Drawn > 0) { FSlateDrawElement::MakeCustomVerts(Elements, Layer + 2, Handle, Vertices, Indices, nullptr, 0, 0); }
		if (Hot != INDEX_NONE && Kept.Samples.IsValidIndex(Hot))
		{
			TArray<FVector2f> Outline;
			for (const FSample& S : Kept.Samples[Hot]) { Outline.Add(S.At); }
			Line(Outline, UEvoUIStyle::WithAlpha(Look.Ivory, 0.8f), 1.5f, Layer + 3);
		}
		// The way from the root to the species chosen.
		TArray<int32> Way = Kept.Path.Array();
		Way.Sort();
		TArray<FVector2f> Thread;
		for (int32 K = 0; K < Way.Num(); ++K)
		{
			const float Until = K + 1 < Way.Num() ? L.ToX(T->Branches[Way[K + 1]].Born) : UE_BIG_NUMBER;
			for (const FSample& S : Kept.Samples[Way[K]]) { if (S.At.X <= Until) { Thread.Add(S.At); } }
		}
		if (Thread.Num() > 1) { Line(Thread, Look.Ivory, 2.f, Layer + 4); }

		// ---- Where each left her mother, where each ended
		for (int32 I = 0; I < T->Branches.Num(); ++I)
		{
			const FEvoBranch& B = T->Branches[I];
			const float Shows = FMath::Max(B.Shade, 0.25f);
			if (B.Parent != INDEX_NONE)
			{
				const float R = I == Hot ? 10.f : 8.f;
				Box(Kept.Nodes[I] - FVector2f(R), FVector2f(R * 2.f), &Round, UEvoUIStyle::WithAlpha(Look.Ivory, Shows), Layer + 5);
				Box(Kept.Nodes[I] - FVector2f(R - 2.f), FVector2f((R - 2.f) * 2.f), &Round, Look.Night, Layer + 6);
			}
			if (B.End >= 0.f)
			{
				const FVector2f At = Kept.Samples[I].Last().At;
				const FLinearColor Colour = UEvoUIStyle::WithAlpha(B.SpeciesId == T->Chosen ? Look.Ivory : Look.Quiet, Shows);
				Line({ At + FVector2f(-8.f, -8.f), At + FVector2f(8.f, 8.f) }, Colour, 2.f, Layer + 6);
				Line({ At + FVector2f(-8.f, 8.f), At + FVector2f(8.f, -8.f) }, Colour, 2.f, Layer + 6);
			}
		}
		for (const FWords& W : Kept.Words)
		{
			if (!W.bEnd)
			{
				const bool bAbove = W.Box.Bottom < W.Node.Y;
				const float X = FMath::Clamp(W.Node.X, W.Box.Left + 2.f, W.Box.Right - 2.f), From = bAbove ? W.Box.Bottom + 2.f : W.Box.Top - 1.f, Until = bAbove ? W.Node.Y - 10.f : W.Node.Y + 10.f;
				if (FMath::Abs(Until - From) > 10.f && FMath::Abs(X - W.Node.X) < 3.f) { Line({ FVector2f(X, From), FVector2f(X, Until) }, UEvoUIStyle::WithAlpha(Look.Ivory, 0.4f), 1.f, Layer + 5); }
			}
			Text(FVector2f(W.Box.Left, W.Box.Top), W.Title, W.bEnd ? Kept.EndFont : Kept.TitleFont, W.bEnd && T->Branches[W.Branch].SpeciesId != T->Chosen ? Look.Quiet : Look.Ivory, Layer + 7);
			if (!W.Line.IsEmpty()) { Text(FVector2f(W.Box.Left, W.Box.Top + Kept.TitleHeight - 2.f), W.Line, Kept.LineFont, Look.Quiet, Layer + 7); }
		}
		return Layer + 8;
	}

	// ---------------------------------------------------------------- Mouse

	int32 Find(const FGeometry& Geometry, const FVector2D& Screen, FVector2f& OutAt) const
	{
		const FVector2f At(Geometry.AbsoluteToLocal(Screen));
		float Closest = 14.f;
		int32 Best = INDEX_NONE;
		for (int32 I = 0; I < Kept.Nodes.Num(); ++I) { if (const float Away = FVector2f::Distance(At, Kept.Nodes[I]); Away < Closest) { Closest = Away; Best = I; OutAt = Kept.Nodes[I]; } }
		for (const FWords& W : Kept.Words) { if (Best == INDEX_NONE && W.Box.ContainsPoint(At)) { Best = W.Branch; OutAt = W.Node; } }
		if (Best != INDEX_NONE) { return Best; }
		Closest = UE_BIG_NUMBER;
		for (int32 I = 0; I < Kept.Samples.Num(); ++I)
		{
			for (const FSample& S : Kept.Samples[I])
			{
				if (FMath::Abs(S.At.X - At.X) > 4.f) { continue; }
				const float Away = FMath::Abs(S.At.Y - At.Y);
				if (Away < FMath::Max(S.Half, 9.f) && Away < Closest) { Closest = Away; Best = I; OutAt = S.At; }
			}
		}
		return Best;
	}
	virtual FReply OnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event) override
	{
		FVector2f At = HotAt;
		if (const int32 Under = Find(Geometry, Event.GetScreenSpacePosition(), At); Under != Hot || (Under != INDEX_NONE && !At.Equals(HotAt, 30.f)))
		{
			Hot = Under;
			HotAt = At;
			Invalidate(EInvalidateWidgetReason::Paint);
		}
		return FReply::Unhandled();
	}
	virtual void OnMouseLeave(const FPointerEvent& Event) override
	{
		SLeafWidget::OnMouseLeave(Event);
		if (Hot != INDEX_NONE) { Hot = INDEX_NONE; Invalidate(EInvalidateWidgetReason::Paint); }
	}
	virtual FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override
	{
		UEvoTreeOfLife* T = Owner.Get();
		FVector2f At;
		const int32 Under = Find(Geometry, Event.GetScreenSpacePosition(), At);
		if (!T || Event.GetEffectingButton() != EKeys::LeftMouseButton || !T->Branches.IsValidIndex(Under)) { return FReply::Unhandled(); }
		T->OnPicked.Broadcast(T->Branches[Under].SpeciesId);
		return FReply::Handled();
	}
	virtual FCursorReply OnCursorQuery(const FGeometry&, const FPointerEvent&) const override { return Hot != INDEX_NONE ? FCursorReply::Cursor(EMouseCursor::Hand) : FCursorReply::Unhandled(); }

	int32 Hot = INDEX_NONE;
	FVector2f HotAt = FVector2f::ZeroVector;

private:
	TWeakObjectPtr<UEvoTreeOfLife> Owner;
	FSlateRoundedBoxBrush Round = FSlateRoundedBoxBrush(FLinearColor::White);
};

TSharedRef<SWidget> UEvoTreeOfLife::RebuildWidget() { return SAssignNew(Drawing, SEvoTreeOfLife, this); }

void UEvoTreeOfLife::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	Drawing.Reset();
}

void UEvoTreeOfLife::Changed()
{
	if (Drawing) { Drawing->Forget(); Drawing->Invalidate(EInvalidateWidgetReason::Paint); }
}

void UEvoTreeOfLife::SetTree(TArray<FEvoBranch>&& InBranches, TArray<FEvoTimeTick>&& InTicks, float InNow)
{
	// The branch under the mouse is told by its place in the list.
	if (Drawing && InBranches.Num() != Branches.Num()) { Drawing->Hot = INDEX_NONE; }
	Branches = MoveTemp(InBranches);
	Ticks = MoveTemp(InTicks);
	Now = InNow;
	Changed();
}

void UEvoTreeOfLife::SetChosen(int32 SpeciesId) { if (Chosen != SpeciesId) { Chosen = SpeciesId; Changed(); } }

float UEvoTreeOfLife::GetPlace(int32 SpeciesId) const
{
	const FVector2f Size(GetCachedGeometry().GetLocalSize());
	if (!Drawing || Size.X < 8.f || Branches.IsEmpty()) { return -1.f; }
	Drawing->Arrange(*const_cast<UEvoTreeOfLife*>(this), Size);
	if (SpeciesId == INDEX_NONE) { return Layout.GetY(0, Layout.X0); }
	const int32 Index = Branches.IndexOfByPredicate([SpeciesId](const FEvoBranch& B) { return B.SpeciesId == SpeciesId; });
	return Index == INDEX_NONE || Branches[Index].End >= 0.f ? -1.f : Layout.GetY(Index, Layout.GetRight());
}

int32 UEvoTreeOfLife::GetHot(FVector2D& OutPlace) const
{
	if (!Drawing || !Branches.IsValidIndex(Drawing->Hot)) { return INDEX_NONE; }
	OutPlace = FVector2D(Drawing->HotAt);
	return Branches[Drawing->Hot].SpeciesId;
}

int32 UEvoTreeOfLife::GetNumTriangles() const { return Drawing ? Drawing->Drawn : 0; }

TArray<FSlateRect> UEvoTreeOfLife::GetWords() const
{
	TArray<FSlateRect> Out;
	if (Drawing) { for (const SEvoTreeOfLife::FWords& W : Drawing->Kept.Words) { Out.Add(W.Box); } }
	return Out;
}
