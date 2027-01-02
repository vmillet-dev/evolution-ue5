// Evolution — procedural skeleton: a body posed layer after layer (posture, steps, gestures), then the pieces along its spine.

#include "Creatures/EvoCreatureSkeleton.h"
#include "Creatures/EvoSkeletonLayers.h"

// ------------------------------------------------------------------------------------------------
// Pieces

FQuat EvoSkeletonLayers::AlongX(const FVector& Dir, const FVector& UpHint)
{
	FVector X = Dir.GetSafeNormal();
	if (X.IsNearlyZero()) { X = FVector::ForwardVector; }
	FVector Z = UpHint - X * (UpHint | X);
	if (Z.SizeSquared() < 1e-6f) { Z = FVector::RightVector ^ X; }
	return FRotationMatrix::MakeFromXZ(X, Z.GetSafeNormal()).ToQuat();
}

void EvoSkeletonLayers::AddBone(FEvoSkeletonPose& Out, const FVector& A, const FVector& B, float Radius, float Shade)
{
	FEvoSkeletonBead& Bead = Out.Beads.AddDefaulted_GetRef();
	const float Length = FVector::Dist(A, B);
	Bead.Center = 0.5f * (A + B);
	Bead.Rotation = AlongX(B - A, FVector::UpVector);
	Bead.Extent = FVector(FMath::Max(Radius, 0.5f * Length + 0.35f * Radius), Radius, Radius);
	Bead.Shade = Shade;
	Bead.Piece = EEvoSkeletonPiece::Limb;
}

void EvoSkeletonLayers::AddLimb(FEvoSkeletonPose& Out, const FVector& A, const FVector& B, float Radius, float Shade, const FVector& Front)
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

void EvoSkeletonLayers::AddSheet(FEvoSkeletonPose& Out, const FVector& A, const FVector& B, const FVector& Back, float Chord, float Thickness, float Shade)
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

FVector EvoSkeletonLayers::SolveTwoBone(const FVector& Hip, const FVector& Target, float Upper, float Lower, const FVector& PoleHint, float MinReach, float MaxReach, FVector& Joint, FVector& End)
{
	const FVector ToTarget = Target - Hip;
	const float Distance = FMath::Clamp(static_cast<float>(ToTarget.Size()), MinReach * (Upper + Lower), MaxReach * (Upper + Lower));
	const FVector Dir = ToTarget.GetSafeNormal();
	End = Hip + Dir * Distance;
	FVector Pole = PoleHint - Dir * (PoleHint | Dir);
	if (Pole.SizeSquared() < 1e-6f) { Pole = FVector::UpVector ^ Dir; }
	Pole = Pole.GetSafeNormal();
	const float CosA = FMath::Clamp((Upper * Upper + Distance * Distance - Lower * Lower) / (2.f * Upper * Distance), -1.f, 1.f);
	Joint = Hip + (Dir * CosA + Pole * FMath::Sqrt(1.f - CosA * CosA)) * Upper;
	return Pole;
}

namespace EvoSkeletonPrivate
{
	using namespace EvoSkeletonLayers;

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
	static void Sweep(FEvoPoseContext& C, float Spacing, float Overlap)
	{
		FEvoSkeletonPose& Out = C.Out;
		const TArray<FSpinePoint, TInlineAllocator<48>>& Points = C.Spine;
		const int32 Num = Points.Num();
		if (Num < 2) { return; }
		TArray<float, TInlineAllocator<48>> Lengths;
		Lengths.Add(0.f);
		for (int32 I = 1; I < Num; ++I)
		{
			Lengths.Add(Lengths.Last() + FVector::Dist(Points[I - 1].Position, Points[I].Position));
		}
		const float Total = Lengths.Last();
		auto ShareAt = [&Lengths, Num, Total](float Point)
		{
			const int32 Before = FMath::Clamp(FMath::FloorToInt(Point), 0, Num - 2);
			return FMath::Lerp(Lengths[Before], Lengths[Before + 1], FMath::Clamp(Point - Before, 0.f, 1.f)) / FMath::Max(Total, 1e-4f);
		};
		Out.TrunkFrom = ShareAt(C.TrunkFirst);
		Out.TrunkTo = ShareAt(C.TrunkLast);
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
}

// ------------------------------------------------------------------------------------------------
// Body

EvoSkeletonLayers::FEvoPoseContext::FEvoPoseContext(const FEvoSkeletonLook& InLook, const FEvoSkeletonInput& InInput, FEvoSkeletonPose& InOut)
	: Look(InLook), In(InInput), Out(InOut), B(InInput.Body)
{
	G = Look.GirthScale * In.Scale;
	TrunkRadius = 0.5f * FMath::Max(0.2f, B.Girth) * G * 0.5f * (In.TrunkScale.Y + In.TrunkScale.Z) * In.Breath;
	Trunk = FMath::Max(0.3f, B.TrunkLength) * G * In.TrunkScale.X;
	Neck = FMath::Max(0.05f, B.NeckLength) * G;
	Tail = FMath::Max(0.f, B.TailLength) * G;
	Leg = FMath::Max(0.05f, B.LegLength) * G * Look.LegScale;
	Pairs = B.bLegPlaces ? FMath::Clamp(B.NumLegs, 0, 8) : FMath::Clamp(B.LegPairs, 0, 8);
	bLegless = Pairs == 0;
	bBiped = Pairs == 1 && (!B.bLegPlaces || B.Uprightness >= 0.5f);
	bDragged = Pairs == 1 && !bBiped;
	Depth = bLegless ? Look.LeglessDepth : Look.TrunkDepth;
	HeadHalf = Look.HeadSize * G * In.HeadScale;
	HeadHalf.Y = FMath::Max(HeadHalf.Y, TrunkRadius * Look.NeckRadius.Y * 1.15f);
	HeadHalf.Z = FMath::Max(HeadHalf.Z, TrunkRadius * Look.NeckRadius.Y * 1.1f);

	Move = FMath::Clamp(In.WalkAmount, 0.f, 1.f);
	Cycle = Frac(In.Cycle);
	SwimMix = In.SwimAmount <= 0.25f ? 0.f : In.SwimAmount >= 0.75f ? 1.f : FMath::SmoothStep(0.25f, 0.75f, In.SwimAmount);
	bSwim = SwimMix >= 1.f;
	bGround = In.bDetail && In.GroundHeight && !bSwim;
	Wave = 2.f * PI / FMath::Max(Look.UndulationWavelength * G, 1e-3f);
	Amplitude = Look.UndulationAmplitude * G * (bLegless ? 0.3f + 0.7f * Move : 0.6f * B.Undulation * Move);
}

void FEvoFootAnchors::Shrink(const FVector& Around, float Ratio)
{
	for (FFoot& F : Feet)
	{
		for (FVector* P : { &F.World, &F.Lift, &F.Drawn, &F.Goal }) { *P = Around + (*P - Around) * Ratio; }
		F.Behind *= Ratio;
	}
	auto Lower = [Ratio](FRide& Part) { Part.Height.Value *= Ratio; Part.Under *= Ratio; };
	Lower(Front);
	Lower(Rear);
	for (int32 I = 0; I < BellyPoints; ++I) { Lower(Belly[I]); }
	for (int32 I = 0; I < TailPoints; ++I)
	{
		TailPush[I] *= Ratio;
		TailUnder[I] *= Ratio;
	}
}

float EvoSkeletonLayers::FEvoPoseContext::Relief(const FVector& P) const
{
	if (!bGround) { return 0.f; }
	// A body that stands up along a trunk soon has the ground farther and farther away under a part of it: out of the reach of its legs, that part no longer goes
	// down to it.
	auto At = [this, Reach = FMath::Max(Leg, G)](const FVector& Q) { const float Height = Ground(Q); return Height < -Reach ? Reach * Reach / Height : Height; };
	const float Reach = Look.Motion.ReliefReach * G;
	if (!In.Anchors || Reach <= 0.f) { return At(P); }
	return 0.5f * At(P) + 0.25f * (At(P + FVector(Reach, 0.f, 0.f)) + At(P - FVector(Reach, 0.f, 0.f)));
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
	FEvoPoseContext C(Look, In, Out);
	C.Gesture = PlayGestures(C);

	if (C.bLegless)
	{
		PoseCrawling(C);
	}
	else
	{
		PoseStanding(C);
		StepLegs(C);
	}
	MoveFreeLimbs(C);
	Out.SpineFirst = Out.Beads.Num();
	Sweep(C, (In.SpineStep > 0.f ? In.SpineStep : In.bDetail ? Look.BeadSpacing : Look.FarBeadSpacing) * C.G, In.bDetail ? 2.f : 1.25f);
	Out.SpineNum = Out.Beads.Num() - Out.SpineFirst;

	// Head at the tip of the neck.
	Out.Head.Rotation = AlongX(C.HeadDir, FVector::UpVector);
	Out.Head.Origin = C.NeckTip + C.HeadDir * (C.HeadHalf.X * 0.55f);
	Out.Head.Extent = C.HeadHalf;
	FEvoSkeletonBead& HeadBead = Out.Beads.AddDefaulted_GetRef();
	HeadBead.Center = Out.Head.Origin;
	HeadBead.Rotation = Out.Head.Rotation;
	HeadBead.Extent = C.HeadHalf;
	HeadBead.Shade = Look.HeadShade;
	HeadBead.Piece = EEvoSkeletonPiece::Head;

	Out.Trunk.Origin = C.Center;
	Out.Trunk.Rotation = FRotationMatrix::MakeFromXZ(C.Axis, C.TrunkUp).ToQuat();
	Out.Trunk.Extent = FVector(0.5f * C.Trunk, C.TrunkRadius, C.TrunkRadius * C.Depth);
	if (C.Tail <= 0.f)
	{
		Out.Tail = Out.Trunk;
		Out.Tail.Origin = C.Center - C.Axis * (0.5f * C.Trunk);
	}

	// Sinking: the death fade, and swimmers floating with their back at the surface.
	const float Sink = (1.f - In.Fade) * (C.CenterHeight + C.TrunkRadius) * 0.9f + C.SwimMix * In.SwimSink * (C.CenterHeight + C.TrunkRadius);
	if (Sink != 0.f)
	{
		const FVector Down(0.f, 0.f, -Sink);
		for (FEvoSkeletonBead& Bead : Out.Beads) { Bead.Center += Down; }
		for (FEvoLimbMark& Mark : Out.Marks)
		{
			Mark.Root += Down;
			Mark.Joint += Down;
			Mark.Tip += Down;
		}
		Out.Trunk.Origin += Down;
		Out.Head.Origin += Down;
		Out.Tail.Origin += Down;
	}
	if (In.Anchors) { In.Anchors->bFromAfar = false; }
}
