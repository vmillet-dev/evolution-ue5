// Evolution — side profile of an animal drawn from its genome.

#include "UI/EvoPortrait.h"
#include "Genetics/EvoGenomeConfig.h"

float EvoPortrait::FitGirth(const UEvoGenomeConfig& Config, const FEvoGenome& Genome, float Width, float Height)
{
	const FEvoBodyPlan Plan = Config.ComputeBodyPlan(Genome);
	return FMath::Clamp(FMath::Min(Width / FMath::Max(Plan.TotalLength + 0.6f, 0.1f), Height / FMath::Max(Plan.HeadHeight + Plan.HeadLength + 0.4f, 0.1f)), 4.f, 60.f);
}

void EvoPortrait::Draw(FSlateWindowElementList& Elements, const FPaintGeometry& Paint, int32& Z, const UEvoGenomeConfig& Config, const FEvoGenome& G, const FVector2D& Base, float U)
{
	const FEvoBodyPlan B = Config.ComputeBodyPlan(G);
	const FLinearColor Ink(0.018f, 0.031f, 0.05f);
	auto Gene = [&](FName Id) { return G.Get(Config.FindGene(Id)); };
	auto Level = [&](FName Id) { return Config.GetModuleLevel(G, Id); };
	const float Scale = U / 36.f;
	const float Fur = Gene(TEXT("Fur"));
	const auto Coat = FMath::Lerp(FLinearColor(G.Hue * 360, 0.15f + 0.85f * Gene(TEXT("Pigment")), 0.85f).HSVToLinearRGB(), FLinearColor::White, Fur * 0.55f);
	auto Line = [&](FVector2D A, FVector2D C, float Width, FLinearColor Color)
	{
		TArray<FVector2D> Points = { A, C };
		FSlateDrawElement::MakeLines(Elements, ++Z, Paint, Points, ESlateDrawEffect::None, Color, true, FMath::Max(1.f, Width));
	};
	auto Oval = [&](FVector2D C, float RX, float RY, FLinearColor Color)
	{
		// Horizontal strokes approximate an ellipse.
		const float Step = FMath::Max(1.5f, 2.f * Scale);
		for (float Row = -RY; Row <= RY; Row += Step)
		{
			const float W = RX * FMath::Sqrt(FMath::Max(0.f, 1.f - FMath::Square(Row / FMath::Max(RY, 0.1f))));
			Line(C + FVector2D(-W, Row), C + FVector2D(W, Row), Step + 0.5f, Color);
		}
	};
	// Side view in girths (X forward, Y up), then pixels from the common baseline.
	auto At = [&](float X, float Y) { return Base + FVector2D(X * U, -Y * U); };
	const float Radius = 0.5f * B.Girth;
	// The same legs as in the game: those of the graph where it puts them, or the legacy layout.
	const int32 Legs = B.bLegPlaces ? FMath::Clamp(B.NumLegs, 0, 8) : FMath::Clamp(B.LegPairs, 0, 8);
	const bool bLegless = Legs == 0, bBiped = Legs == 1 && (!B.bLegPlaces || B.Uprightness >= 0.5f);
	const float Pitch = bBiped ? FMath::DegreesToRadians(26.f) * (3.f * B.Balance - 2.f) : 0.f;
	const FVector2D Axis(FMath::Cos(Pitch), FMath::Sin(Pitch));
	const float Height = bLegless ? Radius : B.LegLength * 0.8f + Radius * 0.45f;
	const FVector2D Centre(bBiped ? 0.15f * B.TrunkLength * Axis.X : 0.f, Height + (bBiped ? 0.15f * B.TrunkLength * Axis.Y : 0.f));
	const FVector2D Back = Centre - Axis * (0.5f * B.TrunkLength), Front = Centre + Axis * (0.5f * B.TrunkLength);
	// Legs behind the body (darker), then the tail, trunk beads, neck and head.
	for (int32 L = 0; L < Legs; ++L)
	{
		const float Place = B.bLegPlaces ? B.LegPlace[L] : FMath::Lerp(0.34f, -0.34f, Legs == 1 ? 0.5f : float(L) / (Legs - 1));
		const float Span = B.bLegPlaces ? B.LegSpan[L] : B.LegLength;
		const FVector2D Hip = bBiped ? FVector2D(0.f, Height) : Centre + Axis * (B.TrunkLength * Place);
		const float Thick = 0.22f * U;
		// Legacy legs reach the ground; a shorter leg of the graph (still growing) stops where it ends.
		const float FootY = B.bLegPlaces ? FMath::Max(0.f, Hip.Y - Span) : 0.f;
		Line(At(Hip.X, Hip.Y), At(Hip.X - 0.12f * Span, FootY), Thick, Coat * 0.48f);
		Line(At(Hip.X + 0.1f, Hip.Y), At(Hip.X + 0.12f * Span, FootY), Thick, Coat * 0.78f);
	}
	// Limbs that do not bear: short strokes from the flank (a bud is seen as a bud).
	for (int32 K = 0; K < FMath::Min(B.NumStubs, FEvoBodyPlan::MaxStubs); ++K)
	{
		const FVector2D Root = Centre + Axis * (B.TrunkLength * B.StubPlace[K]) - FVector2D(0.f, 0.3f * Radius);
		const float Span = FMath::Max(0.08f, B.StubLength[K]);
		Line(At(Root.X, Root.Y), At(Root.X - 0.3f * Span, FMath::Max(0.f, Root.Y - 0.8f * Span)), FMath::Max(1.f, 0.16f * U * FMath::Clamp(B.StubSection[K], 0.3f, 1.f)), Coat * 0.6f);
	}
	if (B.TailLength > 0.f)
	{
		const float Droop = bBiped ? -0.1f : -0.35f;
		const FVector2D Tip = Back - FVector2D(FMath::Cos(Droop), -FMath::Sin(Droop)) * B.TailLength * (bLegless ? 1.f : 0.9f);
		const int32 Steps = FMath::Clamp(FMath::CeilToInt(B.TailLength / 0.3f), 2, 12);
		for (int32 K = 0; K <= Steps; ++K)
		{
			const float T = float(K) / Steps;
			const FVector2D P = FMath::Lerp(Back, bLegless ? FVector2D(Back.X - B.TailLength, Radius * 0.6f) : Tip, T);
			Oval(At(P.X, FMath::Max(P.Y, Radius * 0.3f)), Radius * 0.55f * (1.f - 0.8f * T) * U, Radius * 0.55f * (1.f - 0.8f * T) * U, Coat * 0.9f);
		}
	}
	const int32 TrunkSteps = FMath::Clamp(FMath::CeilToInt(B.TrunkLength / 0.25f), 3, 24);
	for (int32 K = 0; K <= TrunkSteps; ++K)
	{
		const FVector2D P = FMath::Lerp(Back, Front, float(K) / TrunkSteps);
		Oval(At(P.X, P.Y), (Radius + 0.04f * Fur) * U, (Radius + 0.06f * Fur) * U, Coat);
	}
	const float NeckAngle = bLegless ? 0.35f : 0.62f + 0.25f * FMath::Min(1.f, B.NeckLength / 1.5f);
	const FVector2D NeckBase = Front - Axis * (0.2f * Radius);
	const FVector2D NeckTip = NeckBase + FVector2D(FMath::Cos(NeckAngle), FMath::Sin(NeckAngle)) * B.NeckLength;
	const int32 NeckSteps = FMath::Clamp(FMath::CeilToInt(B.NeckLength / 0.25f), 1, 12);
	for (int32 K = 0; K <= NeckSteps; ++K)
	{
		const float T = float(K) / NeckSteps;
		const FVector2D P = FMath::Lerp(NeckBase, NeckTip, T);
		Oval(At(P.X, P.Y), Radius * FMath::Lerp(0.62f, 0.42f, T) * U, Radius * FMath::Lerp(0.62f, 0.42f, T) * U, Coat);
	}
	// Organs on the trunk and the head, placed with the old unit (36 per girth) around their bone.
	const FVector2D Body = At(Centre.X, Centre.Y);
	auto OnBody = [&](float X, float Y) { return Body + FVector2D(X, Y) * Scale; };
	if (int32 Shell = Level(TEXT("Shell"))) { Oval(OnBody(-3, -11), 0.75f * B.TrunkLength * 18.f * Scale, (8 + 4 * Shell) * Scale, Coat * 0.4f); }
	if (int32 Skin = Level(TEXT("Membrane"))) { Oval(OnBody(-3, 3), (19 + 3 * Skin) * Scale * B.TrunkLength / 1.8f, (2 + 2 * Skin) * Scale, Coat * 1.5f); }
	if (int32 Fins = Level(TEXT("Fins"))) { Line(OnBody(0, 3), OnBody(-12, 12. + Fins * 4), 7 * Scale, Coat * 0.6f); }
	if (int32 Claws = Level(TEXT("Claws")); Claws && !bLegless)
	{
		Line(OnBody(15, 8), OnBody(25. + 3 * Claws, 21), 4.f * Scale, Coat * 1.65f);
	}
	// Diets show on the head: browsers have a long head, insect eaters a thin snout, seed eaters a hard beak.
	const float Browse = Gene(TEXT("Browsing"));
	const FVector2D HeadCentre = At(NeckTip.X, NeckTip.Y) + FVector2D(10.f + 5.f * Browse, -2.f) * Scale;
	auto OnHead = [&](float X, float Y) { return HeadCentre + FVector2D(X - 29.f - 5.f * Browse, Y + 12.f) * Scale; };
	const float HeadFront = 45.f + 10.f * Browse;
	Oval(HeadCentre, (16 + 5 * Browse) * Scale, 14 * Scale, Coat * 1.2f);
	if (const float Insects = Gene(TEXT("Insectivory")); Insects >= 0.15f)
	{
		Line(OnHead(HeadFront - 3, -9), OnHead(HeadFront + 4 + 16 * Insects, -4), 3.5f * Scale, Coat * 0.82f);
	}
	if (const float Seeds = Gene(TEXT("Granivory")); Seeds >= 0.15f)
	{
		Line(OnHead(HeadFront - 4, -5), OnHead(HeadFront + 3 + 6 * Seeds, -1), (5.f + 4.f * Seeds) * Scale, FLinearColor(0.80f, 0.66f, 0.34f));
	}
	if (const float Lichens = Gene(TEXT("Lichenivory")); Lichens >= 0.15f)
	{
		Oval(OnHead(HeadFront - 5, 0), (6.f + 6.f * Lichens) * Scale, 3.f * Scale, FLinearColor(0.80f, 0.78f, 0.66f));
	}
	if (const float Fungi = Gene(TEXT("Fungivory")); Fungi >= 0.15f)
	{
		Line(OnHead(HeadFront - 4, -2), OnHead(HeadFront, 5.f + 8.f * Fungi), 2.f * Scale, FLinearColor(0.70f, 0.30f, 0.26f));
	}
	if (const float Cacti = Gene(TEXT("Succulence")); Cacti >= 0.15f)
	{
		Oval(OnHead(HeadFront - 1, -5), (3.f + 3.f * Cacti) * Scale, (4.f + 3.f * Cacti) * Scale, FLinearColor(0.20f, 0.30f, 0.16f));
	}
	Oval(OnHead(21, -25), 4 * Scale, (4 + Gene(TEXT("HeatTolerance")) * 8) * Scale, Coat);
	if (int32 Horns = Level(TEXT("Horns"))) { Line(OnHead(38, -20), OnHead(46. + 5 * Horns, -30), 4 * Scale, FLinearColor::White); }
	if (int32 Sensors = Level(TEXT("Sensors"))) { Line(OnHead(29, -23), OnHead(34, -28. - Sensors * 6), 2 * Scale, Coat); }
	Oval(OnHead(34, -15), 4.5f * Scale, 4.5f * Scale, FLinearColor::White);
	Oval(OnHead(35, -15), 2.5f * Scale, 2.5f * Scale, Ink);
}
