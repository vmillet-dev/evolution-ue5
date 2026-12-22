// Evolution — procedural skeleton: spine of beads, two-bone legs with feet on the ground, gaits, undulation, balance.

#include "Creatures/EvoCreatureSkeleton.h"
#include "Algo/Reverse.h"

namespace EvoSkeletonPrivate
{
	/** Rotation whose X axis follows Dir, Z as close as possible to UpHint. */
	static FQuat AlongX(const FVector& Dir, const FVector& UpHint)
	{
		FVector X = Dir.GetSafeNormal();
		if (X.IsNearlyZero()) { X = FVector::ForwardVector; }
		FVector Z = UpHint - X * (UpHint | X);
		if (Z.SizeSquared() < 1e-6f) { Z = FVector::RightVector ^ X; }
		return FRotationMatrix::MakeFromXZ(X, Z.GetSafeNormal()).ToQuat();
	}

	/** A limb spanning A..B in one piece (far legs). */
	static void AddBone(FEvoSkeletonPose& Out, const FVector& A, const FVector& B, float Radius, float Shade)
	{
		FEvoSkeletonBead& Bead = Out.Beads.AddDefaulted_GetRef();
		const float Length = FVector::Dist(A, B);
		Bead.Center = 0.5f * (A + B);
		Bead.Rotation = AlongX(B - A, FVector::UpVector);
		Bead.Extent = FVector(FMath::Max(Radius, 0.5f * Length + 0.35f * Radius), Radius, Radius);
		Bead.Shade = Shade;
		Bead.Piece = EEvoSkeletonPiece::Limb;
	}

	/** A limb bone from joint A (radius Radius, the mesh tapering towards B), a little past both joints to cover them. */
	static void AddLimb(FEvoSkeletonPose& Out, const FVector& A, const FVector& B, float Radius, float Shade, const FVector& Front)
	{
		FEvoSkeletonBead& Bead = Out.Beads.AddDefaulted_GetRef();
		const FVector Dir = (B - A).GetSafeNormal();
		const float Length = FVector::Dist(A, B);
		Bead.Center = 0.5f * (A + B) - Dir * (0.08f * Radius);
		Bead.Rotation = AlongX(Dir, Front);
		Bead.Extent = FVector(0.5f * Length + 0.3f * Radius, Radius, Radius);
		Bead.Shade = Shade;
		Bead.Piece = EEvoSkeletonPiece::Limb;
	}

	/**
	 * Tip of a limb that does not bear (phase 7D): separate digits fanning out from its end, a thumb closing against them,
	 * a claw. Nothing for a paw with fused digits, so legacy bodies keep their beads.
	 */
	static void AddTip(FEvoSkeletonPose& Out, const FVector& End, const FVector& Dir, const FVector& Side, const FVector& Front, float Radius,
		int32 Digits, float Opposition, float Claw, float Shade)
	{
		FVector Down = (Dir ^ Side).GetSafeNormal();
		if ((Down | FVector::UpVector) > 0.f) { Down = -Down; }
		const float Length = Radius * (2.4f + 0.8f * Claw);
		const float Thin = Radius * FMath::Lerp(0.42f, 0.32f, Claw);
		// A palm where the digits start: the hand reads as a hand from the player's camera.
		if (Digits > 0)
		{
			FEvoSkeletonBead& Palm = Out.Beads.AddDefaulted_GetRef();
			Palm.Center = End + Dir * (0.35f * Radius);
			Palm.Rotation = FRotationMatrix::MakeFromXY(Dir, Side).ToQuat();
			Palm.Extent = FVector(0.7f * Radius, 1.15f * Radius, 0.45f * Radius);
			Palm.Shade = Shade;
			Palm.Piece = EEvoSkeletonPiece::Foot;
		}
		if (Digits <= 0)
		{
			// A claw on a paw: one curved hook.
			if (Claw > 0.f) { AddLimb(Out, End, End + (Dir + 0.5f * Down).GetSafeNormal() * Length * Claw, Thin, Shade * 0.6f, Front); }
			return;
		}
		// The thumb is the first digit, turned against the others as the opposition grows.
		const int32 Fingers = Digits - (Opposition > 0.f ? 1 : 0);
		for (int32 D = 0; D < Fingers; ++D)
		{
			const float Spread = Fingers > 1 ? (static_cast<float>(D) / (Fingers - 1) - 0.5f) * 1.1f : 0.f;
			const FVector FingerDir = (Dir + Side * Spread + Down * (0.25f + 0.35f * Claw)).GetSafeNormal();
			const FVector Base = End + Dir * (0.6f * Radius) + Side * (Spread * Radius);
			AddLimb(Out, Base, Base + FingerDir * Length, Thin, Shade, Front);
		}
		if (Opposition > 0.f)
		{
			const FVector ThumbDir = (Dir * (1.f - Opposition) - Side * 0.8f + Down * (0.6f * Opposition)).GetSafeNormal();
			AddLimb(Out, End - Dir * (0.3f * Radius), End - Dir * (0.3f * Radius) + ThumbDir * (Length * 0.8f), Thin * 1.1f, Shade, Front);
		}
	}

	/**
	 * A surface stretched behind a limb (phase 7D): a wing membrane from the limb back to the flank, or webbing spread into a
	 * paddle at its end. A flat piece, mirrored on both sides like the limb.
	 */
	static void AddSheet(FEvoSkeletonPose& Out, const FVector& A, const FVector& B, const FVector& Back, float Chord, float Thickness, float Shade)
	{
		FEvoSkeletonBead& Sheet = Out.Beads.AddDefaulted_GetRef();
		const FVector Dir = (B - A).GetSafeNormal();
		FVector Width = Back - Dir * (Back | Dir);
		if (Width.SizeSquared() < 1e-6f) { Width = FVector::UpVector ^ Dir; }
		Width = Width.GetSafeNormal();
		Sheet.Center = 0.5f * (A + B) + Width * (0.5f * Chord);
		Sheet.Rotation = FRotationMatrix::MakeFromXY(Dir, Width).ToQuat();
		Sheet.Extent = FVector(0.5f * FVector::Dist(A, B), 0.5f * Chord, Thickness);
		Sheet.Shade = Shade;
		// A flattened bead of the spine mesh: an ellipse of skin, not the box of a foot.
		Sheet.Piece = EEvoSkeletonPiece::Segment;
	}

	/** Two-bone limb from Hip towards Target (clamped to its reach), the joint bending towards Pole. */
	static void SolveTwoBone(const FVector& Hip, const FVector& Target, float Upper, float Lower, const FVector& PoleHint, FVector& Joint, FVector& End)
	{
		const FVector ToTarget = Target - Hip;
		const float Distance = FMath::Clamp(static_cast<float>(ToTarget.Size()), 0.15f * (Upper + Lower), 0.98f * (Upper + Lower));
		const FVector Dir = ToTarget.GetSafeNormal();
		End = Hip + Dir * Distance;
		FVector Pole = PoleHint - Dir * (PoleHint | Dir);
		if (Pole.SizeSquared() < 1e-6f) { Pole = FVector::UpVector ^ Dir; }
		Pole = Pole.GetSafeNormal();
		const float CosA = FMath::Clamp((Upper * Upper + Distance * Distance - Lower * Lower) / (2.f * Upper * Distance), -1.f, 1.f);
		Joint = Hip + (Dir * CosA + Pole * FMath::Sqrt(1.f - CosA * CosA)) * Upper;
	}

	struct FSpinePoint
	{
		FVector Position;
		float Radius;
		/** Section height over width. */
		float Depth;
		float Shade;
	};

	/** Catmull-Rom between B and C (A, D: the neighbours), and its derivative along T. */
	template <typename T>
	static T CatmullRom(const T& A, const T& B, const T& C, const T& D, float U, T* OutDerivative = nullptr)
	{
		const float U2 = U * U, U3 = U2 * U;
		if (OutDerivative)
		{
			*OutDerivative = 0.5f * ((C - A) + 2.f * (2.f * A - 5.f * B + 4.f * C - D) * U + 3.f * (3.f * B - A - 3.f * C + D) * U2);
		}
		return 0.5f * ((2.f * B) + (C - A) * U + (2.f * A - 5.f * B + 4.f * C - D) * U2 + (3.f * B - A - 3.f * C + D) * U3);
	}

	/** Beads every Spacing along a smooth curve through the points (Catmull-Rom), radius, section and shade interpolated
	 *  the same way: one continuous tube without kinks where the neck or the tail leave the trunk. */
	static void Sweep(FEvoSkeletonPose& Out, const TArray<FSpinePoint, TInlineAllocator<48>>& Points, float Spacing, float Overlap)
	{
		const int32 Num = Points.Num();
		if (Num < 2) { return; }
		TArray<float, TInlineAllocator<48>> Lengths;
		Lengths.Add(0.f);
		for (int32 I = 1; I < Num; ++I)
		{
			Lengths.Add(Lengths.Last() + FVector::Dist(Points[I - 1].Position, Points[I].Position));
		}
		const float Total = Lengths.Last();
		const int32 Count = FMath::Clamp(FMath::CeilToInt(Total / FMath::Max(Spacing, 1e-3f)), 1, 120);
		const float Step = Total / Count;
		int32 Segment = 0;
		for (int32 J = 0; J <= Count; ++J)
		{
			const float S = J * Step;
			while (Segment < Num - 2 && Lengths[Segment + 1] < S) { ++Segment; }
			const float SegmentLength = FMath::Max(Lengths[Segment + 1] - Lengths[Segment], 1e-4f);
			const float T = FMath::Clamp((S - Lengths[Segment]) / SegmentLength, 0.f, 1.f);
			const FSpinePoint& PA = Points[FMath::Max(Segment - 1, 0)];
			const FSpinePoint& P0 = Points[Segment];
			const FSpinePoint& P1 = Points[Segment + 1];
			const FSpinePoint& PD = Points[FMath::Min(Segment + 2, Num - 1)];
			// End segments: mirror the missing neighbour so the curve keeps its direction.
			const FVector A = Segment > 0 ? PA.Position : 2.f * P0.Position - P1.Position;
			const FVector D = Segment + 2 < Num ? PD.Position : 2.f * P1.Position - P0.Position;
			FVector Tangent;
			const FVector Center = CatmullRom(A, P0.Position, P1.Position, D, T, &Tangent);
			float RadiusSlope = 0.f;
			const float Radius = FMath::Max(0.05f * P0.Radius, CatmullRom(PA.Radius, P0.Radius, P1.Radius, PD.Radius, T, &RadiusSlope));
			const float Depth = FMath::Max(0.3f, CatmullRom(PA.Depth, P0.Depth, P1.Depth, PD.Depth, T));
			FEvoSkeletonBead& Bead = Out.Beads.AddDefaulted_GetRef();
			Bead.Center = Center;
			Bead.Rotation = AlongX(Tangent.IsNearlyZero() ? P1.Position - P0.Position : Tangent, FVector::UpVector);
			// Near the camera thin beads, each overlapping its neighbours by far (Overlap 2): the junctions meet almost flat (no
			// crease for the ambient occlusion to darken) and curved spines stay round (the segment mesh is flat-sided along X).
			// Far away fewer, longer beads overlap less: long flat-sided beads would read as boxes.
			Bead.Extent = FVector(FMath::Max(Step * Overlap, 0.12f * Radius), Radius, Radius * Depth);
			Bead.Shade = FMath::Lerp(P0.Shade, P1.Shade, T);
			// The two end beads keep their round caps; the others shade as a tube with the body's taper.
			Bead.Tube = J == 0 || J == Count ? 0.3f : 1.f;
			Bead.Slope = FMath::Clamp(RadiusSlope / FMath::Max(Tangent.Size(), 1e-4f), -2.f, 2.f);
		}
	}

	static float Frac(float X) { return X - FMath::FloorToFloat(X); }

	/** A gait curve at X, or Default while it has no keys. */
	static float Curve(const FRuntimeFloatCurve& Curve, float X, float Default)
	{
		const FRichCurve* Rich = Curve.GetRichCurveConst();
		return Rich && Rich->GetNumKeys() > 0 ? Rich->Eval(X) : Default;
	}

	static float Bump(float X, float Center, float Width) { return FMath::Exp(-FMath::Square((X - Center) / Width)); }
}

float EvoSkeleton::CycleLength(const FEvoSkeletonLook& Look, const FEvoBodyPlan& Body, float Scale)
{
	const float Girth = Look.GirthScale * Scale;
	if (Body.LegPairs <= 0)
	{
		return FMath::Max(0.1f, Look.UndulationWavelength * Girth);
	}
	// While a foot stays down for StanceRatio of the cycle it slides back by one stride: the body moves stride / stance.
	const float Leg = FMath::Max(0.05f, Body.LegLength) * Girth * Look.LegScale;
	return FMath::Max(0.05f, Look.StrideScale * Leg / FMath::Max(Look.StanceRatio, 0.2f));
}

void EvoSkeleton::Build(const FEvoSkeletonLook& Look, const FEvoSkeletonInput& In, FEvoSkeletonPose& Out)
{
	using namespace EvoSkeletonPrivate;
	Out.Beads.Reset();
	Out.Marks.Reset();
	const FEvoBodyPlan& B = In.Body;
	const FEvoGaitCurves& Gait = Look.Gait;
	const float G = Look.GirthScale * In.Scale;
	const float Spacing = (In.bDetail ? Look.BeadSpacing : Look.FarBeadSpacing) * G;
	const float TrunkRadius = 0.5f * FMath::Max(0.2f, B.Girth) * G * 0.5f * (In.TrunkScale.Y + In.TrunkScale.Z) * In.Breath;
	const float Trunk = FMath::Max(0.3f, B.TrunkLength) * G * In.TrunkScale.X;
	const float Neck = FMath::Max(0.05f, B.NeckLength) * G;
	const float Tail = FMath::Max(0.f, B.TailLength) * G;
	const float Leg = FMath::Max(0.05f, B.LegLength) * G * Look.LegScale;
	// Legs drawn: those of the graph where it puts them, or the legacy layout (up to 8 pairs either way).
	const int32 Pairs = B.bLegPlaces ? FMath::Clamp(B.NumLegs, 0, 8) : FMath::Clamp(B.LegPairs, 0, 8);
	const bool bLegless = Pairs == 0;
	// One pair rears the body up only at the pelvis; forward of it the pair pulls a body whose rear drags on its belly.
	const bool bBiped = Pairs == 1 && (!B.bLegPlaces || B.Uprightness >= 0.5f);
	const bool bDragged = Pairs == 1 && !bBiped;
	auto LegX = [&](int32 Pair, float TrunkLen)
	{
		return B.bLegPlaces ? B.LegPlace[Pair] * TrunkLen : TrunkLen * FMath::Lerp(0.34f, -0.34f, Pairs == 1 ? 0.5f : static_cast<float>(Pair) / (Pairs - 1));
	};
	const float Move = FMath::Clamp(In.WalkAmount, 0.f, 1.f);
	const float Cycle = Frac(In.Cycle);
	// Floating blends the feet from the ground to paddling (0 and 1 keep the two poses exactly).
	const float SwimMix = In.SwimAmount <= 0.25f ? 0.f : In.SwimAmount >= 0.75f ? 1.f : FMath::SmoothStep(0.25f, 0.75f, In.SwimAmount);
	const bool bSwim = SwimMix >= 1.f;
	const bool bGround = In.bDetail && In.GroundHeight && !bSwim;
	const float Depth = bLegless ? Look.LeglessDepth : Look.TrunkDepth;
	// Wading into deeper water the body leaves the bottom as it floats (the relief fades out with the swim).
	auto Ground = [&](const FVector& P) { return bGround ? (SwimMix > 0.f ? In.GroundHeight(P) * (1.f - SwimMix) : In.GroundHeight(P)) : 0.f; };
	FVector HeadHalf = Look.HeadSize * G * In.HeadScale;
	HeadHalf.Y = FMath::Max(HeadHalf.Y, TrunkRadius * Look.NeckRadius.Y * 1.15f);
	HeadHalf.Z = FMath::Max(HeadHalf.Z, TrunkRadius * Look.NeckRadius.Y * 1.1f);

	// Lateral wave: whole-body crawling without legs, a hint of it in long bodies on legs.
	const float Wave = 2.f * PI / FMath::Max(Look.UndulationWavelength * G, 1e-3f);
	const float Amplitude = Look.UndulationAmplitude * G * (bLegless ? 0.3f + 0.7f * Move : 0.6f * B.Undulation * Move);
	auto Lateral = [&](float FromHead) { return Amplitude * FMath::Clamp(FromHead / (0.8f * G), 0.f, 1.f) * FMath::Sin(Wave * FromHead - 2.f * PI * Cycle); };

	TArray<FSpinePoint, TInlineAllocator<48>> Spine;
	// Where the limbs that do not bear grow from (buds, auxiliary and vestigial legs): root, towards the head, up, girth.
	struct FStubRoot { FVector Root, Along, Up; float Radius; };
	TArray<FStubRoot, TInlineAllocator<FEvoBodyPlan::MaxStubs>> Stubs;
	FVector Center, Axis = FVector::ForwardVector, TrunkUp = FVector::UpVector, TrunkSide = FVector::RightVector;
	FVector NeckTip, HeadDir;
	float CenterHeight = 0.f;
	float NeckYaw = FMath::Sin(In.Time * 0.6f + In.IdHash * 9.f) * 0.3f * (1.f - Move) * (1.f - In.EatAmount);

	if (bLegless)
	{
		// Lying on the belly from the neck (front) to the tail tip, following the relief near the camera: the underside rests
		// on the ground (phase 7C: it used to sink 15 % of its height into it).
		CenterHeight = TrunkRadius * 0.98f * Depth;
		const float Total = Neck + Trunk + Tail;
		const float Compress = 1.f / FMath::Sqrt(1.f + 0.5f * FMath::Square(Amplitude * Wave));
		const float Front = (Neck + 0.5f * Trunk) * Compress;
		const int32 Count = FMath::Clamp(FMath::CeilToInt(Total / (0.45f * G)), 6, 40);
		const float Lift = (0.35f + 0.3f * In.AlertAmount) * G;
		for (int32 I = 0; I <= Count; ++I)
		{
			const float S = Total * I / Count;
			FVector P(Front - S * Compress, Lateral(S), CenterHeight);
			P.Z += Lift * FMath::Square(FMath::Clamp(1.f - S / (Neck + 0.6f * G), 0.f, 1.f)) + Ground(P);
			float Radius = TrunkRadius;
			float Section = Depth;
			float Shade = Look.TrunkShade;
			if (S < Neck)
			{
				const float U = S / FMath::Max(Neck, 1e-3f);
				Radius *= FMath::Lerp(static_cast<float>(Look.NeckRadius.X), 1.f, U);
				Section = FMath::Lerp(1.f, Depth, U);
			}
			else if (S > Neck + Trunk)
			{
				const float U = (S - Neck - Trunk) / FMath::Max(Tail, 1e-3f);
				Radius *= FMath::Lerp(1.f, 0.15f, U);
				Section = FMath::Lerp(Depth, 1.f, U);
				Shade = FMath::Lerp(Look.TrunkShade, Look.TailShade, U);
			}
			Spine.Add({ P, Radius, Section, Shade });
		}
		NeckTip = Spine[0].Position;
		HeadDir = (Spine[0].Position - Spine[1].Position).GetSafeNormal2D();
		HeadDir = FVector(HeadDir.X, HeadDir.Y, -0.1f + 0.3f * In.AlertAmount).GetSafeNormal();
		const int32 Mid = FMath::Clamp(FMath::RoundToInt(Count * (Neck + 0.5f * Trunk) / Total), 1, Count - 1);
		Center = Spine[Mid].Position;
		Axis = (Spine[Mid - 1].Position - Spine[Mid + 1].Position).GetSafeNormal();
		TrunkUp = FVector::UpVector;
		TrunkSide = (TrunkUp ^ Axis).GetSafeNormal();
		// Limbs of a crawling body grow from its flanks where the wave carries them.
		for (int32 K = 0; K < FMath::Min(B.NumStubs, FEvoBodyPlan::MaxStubs); ++K)
		{
			const float S = FMath::Clamp(Neck + (0.5f - B.StubPlace[K]) * Trunk, 0.f, Total);
			const float At = S / FMath::Max(Total, 1e-3f) * Count;
			const int32 I0 = FMath::Clamp(FMath::FloorToInt(At), 0, Count - 1);
			const FVector Root = FMath::Lerp(Spine[I0].Position, Spine[I0 + 1].Position, FMath::Clamp(At - I0, 0.f, 1.f));
			Stubs.Add({ Root, (Spine[I0].Position - Spine[I0 + 1].Position).GetSafeNormal(), FVector::UpVector, Spine[I0].Radius });
		}
		Algo::Reverse(Spine);
	}
	else
	{
		// Trunk on its legs: a biped stands half upright (balanced by its tail), the others follow the slope.
		const float LegRadius = Look.LegThickness * G * (0.75f + 0.35f * FMath::Sqrt(FMath::Max(0.1f, B.MassScale) * 2.f / Pairs));
		const FVector FootHalf = Look.FootSize * LegRadius;
		const float Ankle = FootHalf.Z * 1.4f;
		// Knees and elbows a little bent; many-legged bodies hang lower between arched legs.
		CenterHeight = Leg * (Pairs >= 3 ? 0.8f : 0.9f) + Ankle * 0.7f + TrunkRadius * 0.45f;
		const float BobDefault = FMath::Abs(FMath::Sin(2.f * PI * Cycle * 2.f)) * 0.03f;
		const float Bob = Move * Curve(Gait.BodyBob, Cycle, BobDefault) * (bBiped ? 2.f : 1.f) * Leg;
		float Pitch = 0.f;
		float Roll = Move * FMath::DegreesToRadians(Curve(Gait.BodyRoll, Cycle, 0.f));
		if (bBiped)
		{
			Pitch = FMath::DegreesToRadians(Look.BipedPitch) * (3.f * B.Balance - 2.f) - FMath::DegreesToRadians(8.f) * Move;
			Roll += FMath::DegreesToRadians(Look.BipedSway) * (1.2f - B.Balance) * FMath::Sin(2.f * PI * Cycle) * Move;
			CenterHeight += Ground(FVector::ZeroVector);
		}
		else if (bDragged)
		{
			// The hips stand at the height of the legs, the rump lies on the ground: the trunk slopes between them.
			const float HipX = LegX(0, Trunk);
			const float Rump = TrunkRadius * 0.85f * Depth;
			const float Slope = (CenterHeight - Rump) / FMath::Max(HipX + 0.5f * Trunk, 0.1f * Trunk);
			Pitch = FMath::Atan(Slope);
			CenterHeight = Rump + Slope * 0.5f * Trunk + Ground(FVector::ZeroVector);
		}
		else if (bGround)
		{
			const float FrontX = 0.36f * Trunk, BackX = -0.36f * Trunk;
			const float FrontZ = Ground(FVector(FrontX, 0.f, 0.f)), BackZ = Ground(FVector(BackX, 0.f, 0.f));
			Pitch = FMath::Atan2(FrontZ - BackZ, FrontX - BackX);
			CenterHeight += 0.5f * (FrontZ + BackZ);
		}
		Axis = FVector(FMath::Cos(Pitch), 0.f, FMath::Sin(Pitch));
		const FVector PitchedUp(-FMath::Sin(Pitch), 0.f, FMath::Cos(Pitch));
		TrunkUp = PitchedUp * FMath::Cos(Roll) + FVector::RightVector * FMath::Sin(Roll);
		TrunkSide = (TrunkUp ^ Axis).GetSafeNormal();
		const FVector Hips(0.f, 0.f, CenterHeight + Bob);
		Center = bBiped ? Hips + Axis * (0.15f * Trunk) : Hips;
		const FVector Back = Center - Axis * (0.5f * Trunk);
		const FVector FrontEnd = Center + Axis * (0.5f * Trunk);

		// Tail: from the root back, drooping then lifting (held straight out as a biped's counterweight), swinging.
		if (Tail > 0.f)
		{
			const int32 Count = FMath::Clamp(FMath::CeilToInt(Tail / (0.3f * G)), 4, 16);
			FVector P = Back + Axis * (0.15f * TrunkRadius);
			// The tail grows out of the rump at its full width and thins over its first third, then to a point.
			auto TailRadiusAt = [&](float U)
			{
				const float Root = FMath::Lerp(0.85f, Look.TailRadius, FMath::SmoothStep(0.f, 0.35f, U));
				return TrunkRadius * Root * (1.f - 0.85f * U);
			};
			const float TailPhase = Frac(In.Cycle + In.IdHash * 0.955f + In.Time * 0.127f * (1.f - Move));
			const float Swing = Look.TailSwing * (0.3f + 0.7f * Move) * Curve(Gait.TailYaw, TailPhase, FMath::Sin(2.f * PI * TailPhase));
			TArray<FVector, TInlineAllocator<16>> Positions;
			Positions.Add(P);
			for (int32 I = 1; I <= Count; ++I)
			{
				const float U = static_cast<float>(I) / Count;
				const float Angle = bBiped ? -0.12f + 0.1f * U : -0.45f + 0.6f * U;
				const float Yaw = Swing * U;
				FVector Dir = -Axis * FMath::Cos(Angle) * FMath::Cos(Yaw) + TrunkSide * FMath::Sin(Yaw) + FVector::UpVector * FMath::Sin(Angle);
				P += Dir.GetSafeNormal() * (Tail / Count);
				const float Radius = TailRadiusAt(U);
				if (In.PushOut) { P = In.PushOut(P, Radius); }
				else { P.Z = FMath::Max(P.Z, Ground(P) + Radius); }
				Positions.Add(P);
			}
			// The spine runs tail tip -> trunk -> neck.
			for (int32 I = Positions.Num() - 1; I >= 0; --I)
			{
				const float U = static_cast<float>(I) / Count;
				Spine.Add({ Positions[I], TailRadiusAt(U), FMath::Lerp(Depth, 1.f, FMath::Min(1.f, 2.f * U)), FMath::Lerp(Look.TrunkShade, Look.TailShade, U) });
			}
			Out.Tail.Origin = Positions[0];
			Out.Tail.Rotation = AlongX(Positions.Last() - Positions[0], FVector::UpVector);
			Out.Tail.Extent = FVector(0.5f * Tail, TrunkRadius * Look.TailRadius, TrunkRadius * Look.TailRadius);
		}
		// Without a tail the rump closes in a rounded end instead of the flat side of a bead.
		if (Tail <= 0.f)
		{
			const float Rump = 0.8f * TrunkRadius;
			for (const float U : { 0.98f, 0.86f, 0.62f })
			{
				Spine.Add({ Back - Axis * (Rump * U), Rump * FMath::Sqrt(1.f - U * U), Depth, Look.TrunkShade });
			}
		}
		// Trunk: rump, haunches, waist, deep chest and shoulders; the belly hangs under the ribs and tucks up towards the
		// hind legs (deeper section, centre lowered); long bodies wave sideways. It stops short of the chest front so the
		// spine runs on into the neck without turning back.
		const int32 TrunkCount = FMath::Clamp(FMath::CeilToInt(Trunk / (0.3f * G)), 4, 18);
		for (int32 I = 0; I <= TrunkCount; ++I)
		{
			const float U = static_cast<float>(I) / TrunkCount;
			FVector P = FMath::Lerp(Back, FrontEnd - Axis * (0.3f * TrunkRadius), U);
			P += TrunkSide * Lateral(Neck + (1.f - U) * Trunk);
			const float Chest = Look.ChestSwell * Bump(U, 0.7f, 0.2f);
			const float Belly = Look.BellySag * (Bump(U, 0.62f, 0.22f) - 0.6f * Bump(U, 0.15f, 0.12f));
			const float Radius = TrunkRadius * (0.8f + 0.2f * FMath::Sin(PI * (0.1f + 0.8f * U)) + Chest);
			P -= TrunkUp * (Belly * Radius);
			Spine.Add({ P, Radius, Depth + Belly + 0.5f * Chest, Look.TrunkShade });
		}
		// Neck: raised, lowered to the ground to graze (as far as its length allows), up when alert.
		const float Base = 0.62f + 0.25f * FMath::Min(1.f, Neck / (1.5f * G));
		const FVector NeckBase = FrontEnd + TrunkUp * (0.2f * TrunkRadius);
		const float Reach = HeadHalf.Z * 0.8f + Ground(NeckBase + Axis * Neck);
		const float EatAngle = FMath::Asin(FMath::Clamp((Reach - NeckBase.Z) / Neck, -1.f, 1.f));
		const float Graze = In.EatAmount * (0.75f + 0.25f * FMath::Sin(In.Time * 6.5f + In.IdHash * 20.f));
		const float NeckAngle = FMath::Lerp(Base + 0.35f * In.AlertAmount, FMath::Max(EatAngle, -1.25f), Graze);
		const FVector NeckDir(FMath::Cos(NeckAngle) * FMath::Cos(NeckYaw), FMath::Cos(NeckAngle) * FMath::Sin(NeckYaw), FMath::Sin(NeckAngle));
		const int32 NeckCount = FMath::Clamp(FMath::CeilToInt(Neck / (0.25f * G)), 3, 12);
		for (int32 I = 1; I <= NeckCount; ++I)
		{
			const float U = static_cast<float>(I) / NeckCount;
			// Thick where it leaves the chest, then from NeckRadius.X at a quarter of its length to NeckRadius.Y at the head.
			const float Width = FMath::Lerp(static_cast<float>(Look.NeckRadius.X), static_cast<float>(Look.NeckRadius.Y), U);
			const float Root = FMath::Lerp(0.95f, Width, FMath::SmoothStep(0.f, 0.3f, U));
			Spine.Add({ NeckBase + NeckDir * (Neck * U), TrunkRadius * FMath::Min(Root, 1.f), FMath::Lerp(Depth, 1.f, FMath::Min(1.f, 2.f * U)), Look.TrunkShade });
		}
		NeckTip = NeckBase + NeckDir * Neck;
		// The head stays level on slopes (HeadStabilisation) and nods with the steps.
		const float Nod = Move * FMath::DegreesToRadians(Curve(Gait.HeadPitch, Cycle, -2.f * FMath::Sin(4.f * PI * Cycle + 0.6f)));
		const float HeadPitch = -0.15f - 0.75f * Graze + 0.35f * In.AlertAmount + Nod + (1.f - Look.HeadStabilisation) * Pitch;
		HeadDir = FVector(FMath::Cos(HeadPitch) * FMath::Cos(NeckYaw), FMath::Cos(HeadPitch) * FMath::Sin(NeckYaw), FMath::Sin(HeadPitch));

		// Legs: hips spread along the trunk, feet stepping on the ground, knees solved by two-bone IK.
		const float Stride = Look.StrideScale * Leg * Move;
		const float Stance = FMath::Clamp(Look.StanceRatio, 0.2f, 0.9f);
		const float Splay = Leg * (Look.LegSplay + 0.05f * FMath::Max(0, Pairs - 2));
		const float Thigh = LegRadius * Look.ThighScale;
		// Contacts kept between frames: only near the camera, and reset when the legs drawn change.
		FEvoFootAnchors* Anchors = In.Anchors && In.bDetail && SwimMix <= 0.f && In.GlideAmount <= 0.f && In.LeapAmount <= 0.f ? In.Anchors : nullptr;
		if (Anchors && Anchors->Legs != Pairs) { Anchors->Reset(); Anchors->Legs = Pairs; }
		const float CycleStep = Anchors && Anchors->bHasCycle ? FMath::Clamp(In.Cycle - Anchors->LastCycle, 0.f, 0.5f) : 0.f;
		if (Anchors) { Anchors->LastCycle = In.Cycle; Anchors->bHasCycle = true; }
		for (int32 Pair = 0; Pair < Pairs; ++Pair)
		{
			const float X = bBiped && !B.bLegPlaces ? 0.f : (bBiped ? 0.f : LegX(Pair, Trunk));
			const bool bHind = bBiped || X < 0.f;
			// Each leg its own length when the graph gives one (a pair still growing is shorter).
			const float PairLeg = B.bLegPlaces ? FMath::Max(0.05f, B.LegSpan[Pair]) * G * Look.LegScale : Leg;
			for (const float Side : { 1.f, -1.f })
			{
				const FVector Root = bBiped ? Hips : Center + Axis * X;
				const FVector Hip = Root + TrunkSide * (Side * TrunkRadius * 0.6f) - TrunkUp * (TrunkRadius * 0.4f);
				const float Offset = bBiped ? (Side > 0.f ? 0.f : 0.5f)
					: Pairs <= 3 ? (Pair % 2) * 0.5f + (Side > 0.f ? 0.f : 0.5f)
					: Pair * 0.25f + (Side > 0.f ? 0.f : 0.5f);
				const float Phase = Frac(Cycle + Offset);
				// Built-in step: slide back while planted, swing forward lifted (smoothstep); curves replace either.
				float ForwardN, LiftN = 0.f, SwingU = -1.f;
				if (Phase < Stance)
				{
					ForwardN = 0.5f - Phase / Stance;
				}
				else
				{
					const float F = (Phase - Stance) / (1.f - Stance);
					ForwardN = -0.5f + F * F * (3.f - 2.f * F);
					LiftN = Look.StepHeight * FMath::Sin(PI * F);
					SwingU = F;
				}
				ForwardN = Curve(Gait.FootForward, Phase, ForwardN);
				LiftN = FMath::Max(0.f, Curve(Gait.FootLift, Phase, LiftN));
				const float LiftHeight = LiftN * Leg * Move;
				const float Toe = Look.FootRoll * Move * FMath::Clamp(LiftN / FMath::Max(Look.StepHeight, 0.01f), 0.f, 1.f);
				FVector Foot(Hip.X + Stride * ForwardN, Side * (TrunkRadius * 0.6f + Splay), 0.f);
				// On a trunk the feet close in around the bark.
				if (In.Grip > 0.f) { Foot.Y = Side * FMath::Min(FMath::Abs(static_cast<float>(Foot.Y)), In.Grip); }
				const FVector Paddle = Hip + FVector(0.35f * Leg * FMath::Sin(2.f * PI * Phase), Side * Splay, -0.75f * Leg);
				if (bSwim)
				{
					Foot = Paddle;
				}
				else
				{
					Foot.Z = Ground(Foot) + LiftHeight + Ankle;
					if (SwimMix > 0.f) { Foot = FMath::Lerp(Foot, Paddle, SwimMix); }
				}
				if (In.GlideAmount > 0.f)
				{
					// Legs that carry a wing membrane beat with it in powered flight (phase 7D).
					const float LegBeat = B.bLegPlaces ? FMath::Clamp(B.LegVane[Pair], 0.f, 1.f) * In.FlyAmount * FMath::Sin(In.Time * Look.WingBeatRate + In.IdHash * 6.f) : 0.f;
					const FVector Spread = Hip + TrunkSide * (Side * Leg * 0.85f) - Axis * (0.1f * Leg) - FVector::UpVector * (0.05f * Leg) + FVector::UpVector * (0.5f * Leg * LegBeat);
					Foot = FMath::Lerp(Foot, Spread, In.GlideAmount);
				}
				if (In.LeapAmount > 0.f)
				{
					// In a leap the fore feet reach ahead and the hind ones push back.
					const FVector Stretch = Hip + Axis * ((bHind ? -0.75f : 0.75f) * PairLeg) - TrunkUp * (0.3f * PairLeg) + TrunkSide * (Side * 0.2f * PairLeg);
					Foot = FMath::Lerp(Foot, Stretch, In.LeapAmount);
				}
				bool bPlanted = SwimMix <= 0.f && In.GlideAmount <= 0.f && In.LeapAmount <= 0.f && (Move <= 0.01f || Phase < Stance);
				if (Anchors)
				{
					// A planted foot stays where it touched down (planet coordinates); a swing leaves from where the foot was
					// and lands on the cycle's target. Out of reach (tight turn, jump), the foot goes back to the cycle.
					FEvoFootAnchors::FFoot& A = Anchors->Feet[FMath::Min(Pair * 2 + (Side > 0.f ? 0 : 1), 15)];
					const float FootReach = PairLeg * 1.04f;
					// In a turn the foot lands ahead on the arc by half the rotation of the stance to come: the body then turns
					// over it symmetrically, as it walks over it straight ahead.
					// Turned about the hip of the leg, so a long body turning hard never crosses its feet.
					const float Ahead = FMath::Clamp(In.TurnPerCycle, -2.f, 2.f) * Stance * 0.5f;
					const FVector FromHip(Foot.X - Hip.X, Foot.Y - Hip.Y, 0.f);
					FVector OnArc = FVector(Hip.X, Hip.Y, 0.f) + FQuat(FVector::UpVector, Ahead).RotateVector(FromHip) + FVector(0.f, 0.f, Foot.Z);
					// Held at a fixed point of the world, the foot is set on the support where it lands and its sole is what stays put
					// (the ankle turns over it as the body tilts).
					OnArc.Z = Ground(OnArc) + Ankle + LiftHeight;
					const FVector Sole(0.f, 0.f, Ankle);
					if (A.Rescue > 0.f)
					{
						// A quick step from where the foot was to where the cycle wants it, lifted, in a fifth of a cycle.
						A.Rescue = FMath::Min(1.f, A.Rescue + CycleStep / 0.2f + 1e-3f);
						FVector From = In.BodyToWorld.InverseTransformPosition(A.Lift) + Sole;
						const float U = A.Rescue * A.Rescue * (3.f - 2.f * A.Rescue);
						Foot = FMath::Lerp(From, OnArc, U) + FVector(0.f, 0.f, Look.StepHeight * PairLeg * FMath::Sin(PI * A.Rescue));
						bPlanted = false;
						if (A.Rescue >= 1.f) { A.Rescue = 0.f; A.World = In.BodyToWorld.TransformPosition(OnArc - Sole); A.bPlanted = true; }
					}
					else if (bPlanted)
					{
						if (!A.bValid || !A.bPlanted) { A.World = In.BodyToWorld.TransformPosition(OnArc - Sole); }
						FVector Held = In.BodyToWorld.InverseTransformPosition(A.World) + Sole;
						// Out of reach, or about to pass under the body to the other side: lift and step rather than slide (counted).
						if (FVector::Dist(Held, Hip) > FootReach || Held.Y * Side < 0.1f * TrunkRadius)
						{
							++Anchors->Releases;
							A.Lift = A.World;
							A.Rescue = 1e-3f;
							bPlanted = false;
						}
						else
						{
							Foot = Held;
							A.bPlanted = A.bValid = true;
						}
					}
					else
					{
						if (A.bValid && A.bPlanted) { A.Lift = A.World; }
						A.bPlanted = false;
						if (A.bValid && SwingU >= 0.f)
						{
							FVector From = In.BodyToWorld.InverseTransformPosition(A.Lift) + Sole;
							if (FVector::Dist(From, Hip) <= FootReach * 1.5f)
							{
								const float Blend = SwingU * SwingU * (3.f - 2.f * SwingU);
								const FVector Target = OnArc - FVector(0.f, 0.f, LiftHeight);
								Foot = FMath::Lerp(From, Target, Blend) + FVector(0.f, 0.f, LiftHeight);
							}
						}
						A.bValid = true;
					}
				}
				if (!In.bDetail)
				{
					AddBone(Out, Hip, Foot - FVector(0.f, 0.f, Ankle), LegRadius * 1.25f, Look.LegShade);
					Out.Marks.Add({ Out.Marks.Num(), Side, false, bPlanted, Hip, 0.5f * (Hip + Foot), Foot - FVector(0.f, 0.f, Ankle), PairLeg * 1.06f });
					continue;
				}
				// Haunches and shoulders join the thighs to the trunk (small on many-legged bodies).
				if (Look.Haunches > 0.f)
				{
					const float Mass = Look.Haunches * (bHind ? 1.1f : 0.85f) * (Pairs >= 3 ? 0.6f : 1.f) * Thigh;
					FEvoSkeletonBead& Haunch = Out.Beads.AddDefaulted_GetRef();
					Haunch.Center = Hip + TrunkUp * (0.35f * Mass) - TrunkSide * (Side * 0.15f * Mass);
					Haunch.Rotation = FRotationMatrix::MakeFromXZ(Axis, TrunkUp).ToQuat();
					Haunch.Extent = FVector(1.35f * Mass, 0.95f * Mass, 1.3f * Mass);
					Haunch.Shade = Look.TrunkShade;
					Haunch.Tube = 0.4f;
				}
				// Two-bone IK: elbows of front legs point back, knees of hind legs forward, many legs arch like a spider's.
				const float Upper = PairLeg * 0.53f, Lower = PairLeg * 0.53f;
				FVector Reach3 = Foot - Hip;
				const float Distance = FMath::Clamp(Reach3.Size(), 0.1f * (Upper + Lower), 0.999f * (Upper + Lower));
				const FVector Dir = Reach3.GetSafeNormal();
				const FVector End = Hip + Dir * Distance;
				FVector Pole = Pairs >= 3 ? TrunkSide * Side + FVector::UpVector : (bHind ? Axis : -Axis);
				Pole = (Pole - Dir * (Pole | Dir)).GetSafeNormal();
				const float CosA = FMath::Clamp((Upper * Upper + Distance * Distance - Lower * Lower) / (2.f * Upper * Distance), -1.f, 1.f);
				const FVector Knee = Hip + (Dir * CosA + Pole * FMath::Sqrt(1.f - CosA * CosA)) * Upper;
				AddLimb(Out, Hip, Knee, Thigh, Look.LegShade, Pole);
				AddLimb(Out, Knee, End, LegRadius * Look.ShinScale, Look.LegShade, Pole);
				Out.Marks.Add({ Out.Marks.Num(), Side, false, bPlanted, Hip, Knee, End - FVector(0.f, 0.f, Ankle), Upper + Lower });
				// Foot flat on the ground along the walk, toes dipping while it swings.
				FEvoSkeletonBead& FootBead = Out.Beads.AddDefaulted_GetRef();
				const FQuat FootRotation = AlongX(FVector(Axis.X, Axis.Y, 0.f), FVector::UpVector) * FQuat(FVector::RightVector, Toe);
				FootBead.Rotation = FootRotation;
				FootBead.Center = End + FootRotation.RotateVector(FVector(FootHalf.X * 0.15f, 0.f, -FootHalf.Z * 0.4f));
				FootBead.Extent = FootHalf;
				FootBead.Shade = Look.LegShade;
				FootBead.Piece = EEvoSkeletonPiece::Foot;
				// Surfaces of a bearing leg (phase 7D): webbed feet spread wide; a membrane runs from the leg back to the flank.
				if (B.bLegPlaces)
				{
					const float LegWebbing = FMath::Clamp(B.LegWebbing[Pair], 0.f, 1.f);
					const float LegVane = FMath::Clamp(B.LegVane[Pair], 0.f, 1.f);
					if (LegWebbing > 0.f) { FootBead.Extent.Y *= 1.f + 1.2f * LegWebbing; }
					if (LegVane > 0.f) { AddSheet(Out, Hip, Knee, -Axis, LegVane * 0.5f * PairLeg, 0.08f * LegRadius, Look.TrunkShade); }
				}
			}
		}
		for (int32 K = 0; K < FMath::Min(B.NumStubs, FEvoBodyPlan::MaxStubs); ++K)
		{
			Stubs.Add({ Center + Axis * (B.StubPlace[K] * Trunk), Axis, TrunkUp, TrunkRadius });
		}
	}

	// Limbs that do not bear, on both flanks, after the legs: a bud is a stump, an auxiliary leg reaches down and paddles
	// with the steps without carrying anything. Two bones near the camera, one far away, like the legs.
	// The first limb that can hold (digits or a claw) does the work of the free limbs (phase 7D-2).
	bool bHolderTaken = false;
	for (int32 K = 0; K < Stubs.Num(); ++K)
	{
		const FStubRoot& R = Stubs[K];
		const float Length = FMath::Max(0.02f, B.StubLength[K]) * G * Look.LegScale;
		const float Radius = Look.LegThickness * G * FMath::Clamp(B.StubSection[K], 0.3f, 1.f);
		const float Push = FMath::Clamp(B.StubPush[K], 0.f, 1.f);
		const FVector Side = (R.Up ^ R.Along).GetSafeNormal();
		const float Swing = 0.5f * Push * Move * FMath::Sin(2.f * PI * (Cycle + 0.25f * K));
		// A limb ending in digits does not row: it hangs forward, its hand in front of the chest, ready to take.
		const bool bHand = B.StubDigits[K] > 0;
		const float Vane = FMath::Clamp(B.StubVane[K], 0.f, 1.f);
		const float Webbing = FMath::Clamp(B.StubWebbing[K], 0.f, 1.f);
		// Gestures (phase 7D), from the state the simulation already gives: wings spread in the air and beat in powered
		// flight; webbed limbs stroke in the water; hands climb one over the other on a trunk, and carry food to the mouth.
		const float Spread = Vane > 0.f ? FMath::Max(In.GlideAmount, In.FlyAmount) : 0.f;
		const float Beat = In.FlyAmount * FMath::Sin(In.Time * Look.WingBeatRate + In.IdHash * 6.f);
		const float Stroke = Webbing > 0.f ? SwimMix : 0.f;
		const float Climb = bHand && In.Grip > 0.f ? 1.f : 0.f;
		const float Feed = bHand && Climb <= 0.f ? In.EatAmount * (1.f - Move) : 0.f;
		const FVector Mouth = NeckTip + HeadDir * (1.1f * HeadHalf.X) - FVector::UpVector * (0.4f * HeadHalf.Z);
		// Free limbs at work (phase 7D-2): reach for the stock and close on it, hold the load in front of the chest, push in a
		// wrestle. The right limb holds, the left one helps.
		const bool bHolder = !bHolderTaken && Climb <= 0.f && (bHand || B.StubClaw[K] >= 0.2f);
		bHolderTaken |= bHolder;
		const float Reaching = bHolder ? FMath::Clamp(In.ReachAmount, 0.f, 1.f) : 0.f;
		const float Hold = bHolder ? FMath::Clamp(In.HoldAmount, 0.f, 1.f) : 0.f;
		const float Wrestle = bHolder ? FMath::Clamp(In.WrestleAmount, 0.f, 1.f) : 0.f;
		const bool bClosing = bHolder && (In.GraspClose > 0.5f || Hold > 0.f || Wrestle > 0.f);
		for (const float Sign : { 1.f, -1.f })
		{
			const FVector Hip = R.Root + Side * (Sign * R.Radius * 0.7f) - R.Up * (R.Radius * 0.25f);
			FVector Dir = bHand ? (Side * (Sign * 0.35f) - R.Up * 0.75f + R.Along * (0.45f + 0.5f * Swing)).GetSafeNormal()
				: (Side * (Sign * 0.8f) - R.Up * (0.3f + 0.5f * Push) - R.Along * (0.2f - Swing)).GetSafeNormal();
			// A wing at rest folds back along the flank; spread, it stands out sideways, a little back, and beats up and down.
			if (Vane > 0.f)
			{
				const FVector Folded = (Side * (Sign * 0.35f) - R.Up * 0.25f - R.Along * 0.9f).GetSafeNormal();
				const FVector Open = (Side * Sign - R.Along * 0.15f + R.Up * (0.55f * Beat)).GetSafeNormal();
				Dir = FMath::Lerp(FMath::Lerp(Dir, Folded, FMath::Min(1.f, 2.f * Vane)), Open, Spread).GetSafeNormal();
			}
			// Webbing strokes back and forth under the body, both sides together.
			if (Stroke > 0.f)
			{
				const float Row = FMath::Sin(In.Time * 3.2f + In.IdHash * 6.f);
				const FVector Paddle = (Side * (Sign * 0.7f) - R.Up * 0.45f - R.Along * (0.6f * Row)).GetSafeNormal();
				Dir = FMath::Lerp(Dir, Paddle, Stroke).GetSafeNormal();
			}
			FVector Target = Hip + Dir * Length;
			// Hand over hand up the bark: each hand reaches up the trunk in turn, close to it.
			if (Climb > 0.f)
			{
				const float Reach = 0.5f + 0.5f * FMath::Sin(2.f * PI * (Cycle + (Sign > 0.f ? 0.f : 0.5f)));
				Target = Hip + R.Along * ((0.35f + 0.5f * Reach) * Length) + Side * (Sign * FMath::Min(In.Grip, 0.6f * Length)) - R.Up * (0.25f * Length);
			}
			// Reaching for a stock: out and up to the tips of the branches in a crown, out and down to the ground otherwise.
			const float Helps = Sign > 0.f ? 1.f : 0.5f;
			if (Reaching > 0.f)
			{
				const FVector Aim = In.ReachHigh > 0.f ? Hip + R.Along * (0.6f * Length) + R.Up * (0.7f * Length) + Side * (Sign * 0.15f * Length)
					: Hip + R.Along * (0.75f * Length) - R.Up * (0.6f * Length) + Side * (Sign * 0.1f * Length);
				Target = FMath::Lerp(Target, Aim, Reaching * Helps);
				if (Sign > 0.f) { Out.ReachTarget = Aim; Out.bReach = true; }
			}
			// Holding the load against the chest; eating from the hand picks it there.
			const FVector Chest = Hip + R.Along * (0.5f * Length) - R.Up * (0.05f * Length) + Side * (Sign * 0.12f * Length);
			if (Hold > 0.f) { Target = FMath::Lerp(Target, Chest, Hold * (Sign > 0.f ? 1.f : 0.6f)); }
			if (Wrestle > 0.f) { Target = FMath::Lerp(Target, Hip + R.Along * (0.95f * Length) + R.Up * (0.15f * Length) + Side * (Sign * 0.35f * Length), Wrestle); }
			// Eating by hand: one hand picks low in front, then rises to the mouth while the other goes down (the head stays up).
			if (Feed > 0.f)
			{
				const float Lift = 0.5f + 0.5f * FMath::Sin(In.Time * 2.4f + In.IdHash * 11.f + (Sign > 0.f ? 0.f : PI));
				const FVector Pick = Hold > 0.f ? Chest : Hip + R.Along * (0.6f * Length) - R.Up * (0.6f * Length) + Side * (Sign * 0.25f * Length);
				const FVector ToMouth = Mouth + Side * (Sign * 0.15f * HeadHalf.Y);
				Target = FMath::Lerp(Target, FMath::Lerp(Pick, ToMouth, Lift * Lift * (3.f - 2.f * Lift)), Feed);
			}
			const bool bAimed = Climb > 0.f || Feed > 0.f || Reaching > 0.f || Hold > 0.f || Wrestle > 0.f;
			// What the holding hand closes on: a young is drawn there by itself, food as a small round piece.
			auto Holds = [&](const FVector& HandTip, const FVector& Along)
			{
				if (!(bHolder && Sign > 0.f && (Hold > 0.f || In.GraspClose > 0.5f))) { return; }
				Out.HeldPoint = HandTip + Along * (0.6f * Radius);
				Out.bHeld = true;
				if (In.HeldSize > 0.f && Hold > 0.f)
				{
					FEvoSkeletonBead& HeldBead = Out.Beads.AddDefaulted_GetRef();
					HeldBead.Center = Out.HeldPoint;
					HeldBead.Extent = FVector(In.HeldSize * In.Scale);
					HeldBead.Shade = 0.7f;
					HeldBead.Piece = EEvoSkeletonPiece::Head;
				}
			};
			if (!In.bDetail)
			{
				const FVector Tip = bAimed ? Hip + (Target - Hip).GetClampedToMaxSize(Length) : Hip + Dir * Length;
				AddLimb(Out, Hip, Tip, Radius, Look.LegShade, R.Along);
				if (Vane > 0.f) { AddSheet(Out, Hip, Tip, -R.Along + R.Up * (0.2f * Beat), Vane * 0.6f * Length, 0.08f * Radius, Look.TrunkShade); }
				Out.Marks.Add({ Out.Marks.Num(), Sign, true, false, Hip, 0.5f * (Hip + Tip), Tip, Length });
				if (Reaching > 0.f && Sign > 0.f) { Out.ReachTip = Tip; }
				Holds(Tip, (Tip - Hip).GetSafeNormal());
				continue;
			}
			// A slight elbow: the second bone bends down towards the ground (or back, towards the body, for a reaching hand).
			FVector Knee = Hip + Dir * (0.55f * Length);
			FVector End = Knee + (Dir - R.Up * 0.4f * (1.f - Spread)).GetSafeNormal() * (0.45f * Length);
			if (bAimed) { SolveTwoBone(Hip, Target, 0.55f * Length, 0.45f * Length, -R.Along - R.Up * 0.5f + Side * (Sign * 0.4f), Knee, End); }
			AddLimb(Out, Hip, Knee, Radius, Look.LegShade, R.Along);
			AddLimb(Out, Knee, End, Radius * 0.8f, Look.LegShade, R.Along);
			const FVector TipDir = (End - Knee).GetSafeNormal();
			if (Reaching > 0.f && Sign > 0.f) { Out.ReachTip = End; }
			Holds(End, TipDir);
			if (B.StubDigits[K] > 0 || B.StubClaw[K] > 0.f)
			{
				// A closed hand while it holds (on the bark, a fruit on its way to the mouth, a load): digits curled in; open while
				// it reaches, until the digits close.
				const bool bCurled = Climb > 0.f || Feed > 0.f || bClosing;
				const FVector Curl = bCurled ? (TipDir - R.Up * 0.6f).GetSafeNormal() : TipDir;
				AddTip(Out, End, Curl, Side * Sign, R.Along, Radius * 0.8f, B.StubDigits[K], B.StubOpposition[K], B.StubClaw[K], Look.LegShade);
			}
			// The membrane runs from the arm back to the flank; the webbing spreads into a paddle beyond the end.
			if (Vane > 0.f)
			{
				const FVector Back = -R.Along + R.Up * (0.2f * Beat);
				AddSheet(Out, Hip, Knee, Back, Vane * 1.0f * Length, 0.08f * Radius, Look.TrunkShade);
				AddSheet(Out, Knee, End + TipDir * (0.3f * Length * Vane), Back, Vane * 0.75f * Length, 0.07f * Radius, Look.TrunkShade);
			}
			if (Webbing > 0.f)
			{
				AddSheet(Out, End, End + TipDir * ((0.25f + 0.35f * Webbing) * Length), Side * Sign, (0.15f + 0.35f * Webbing) * Length, 0.1f * Radius, Look.LegShade);
			}
			Out.Marks.Add({ Out.Marks.Num(), Sign, true, false, Hip, Knee, End, Length });
		}
	}

	Out.SpineFirst = Out.Beads.Num();
	Sweep(Out, Spine, Spacing, In.bDetail ? 2.f : 1.25f);
	Out.SpineNum = Out.Beads.Num() - Out.SpineFirst;

	// Head at the tip of the neck.
	Out.Head.Rotation = AlongX(HeadDir, FVector::UpVector);
	Out.Head.Origin = NeckTip + HeadDir * (HeadHalf.X * 0.55f);
	Out.Head.Extent = HeadHalf;
	FEvoSkeletonBead& HeadBead = Out.Beads.AddDefaulted_GetRef();
	HeadBead.Center = Out.Head.Origin;
	HeadBead.Rotation = Out.Head.Rotation;
	HeadBead.Extent = HeadHalf;
	HeadBead.Shade = Look.HeadShade;
	HeadBead.Piece = EEvoSkeletonPiece::Head;

	Out.Trunk.Origin = Center;
	Out.Trunk.Rotation = FRotationMatrix::MakeFromXZ(Axis, TrunkUp).ToQuat();
	Out.Trunk.Extent = FVector(0.5f * Trunk, TrunkRadius, TrunkRadius * Depth);
	if (Tail <= 0.f)
	{
		Out.Tail = Out.Trunk;
		Out.Tail.Origin = Center - Axis * (0.5f * Trunk);
	}

	// Sinking: the death fade, and swimmers floating with their back at the surface.
	const float Sink = (1.f - In.Fade) * (CenterHeight + TrunkRadius) * 0.9f + SwimMix * In.SwimSink * (CenterHeight + TrunkRadius);
	if (Sink != 0.f)
	{
		const FVector Down(0.f, 0.f, -Sink);
		for (FEvoSkeletonBead& Bead : Out.Beads) { Bead.Center += Down; }
		Out.Trunk.Origin += Down;
		Out.Head.Origin += Down;
		Out.Tail.Origin += Down;
	}
}
