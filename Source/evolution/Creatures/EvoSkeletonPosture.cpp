// Evolution — posture of a body: where the trunk, the tail, the neck and the head are, before any leg.

#include "Creatures/EvoSkeletonLayers.h"
#include "Algo/Reverse.h"

namespace EvoSkeletonPosturePrivate
{
	using namespace EvoSkeletonLayers;

	static float Bump(float X, float Center, float Width) { return FMath::Exp(-FMath::Square((X - Center) / Width)); }

	/** Faster than this, in girths per second, the ground did not slope: the body went from one support to another. */
	static constexpr float OtherSupport = 20.f;

	/** Height of what is under a point of the body, as the body rides over it on its legs, or lies on it: a belly has no legs to fold, and follows the ground twice as
	 *  closely. Part: what is kept of it, when contacts are. */
	static float Ride(const FEvoPoseContext& C, FEvoFootAnchors::FRide* Part, const FVector& P)
	{
		const float Under = C.Relief(P), Seconds = C.Look.Motion.ReliefSeconds * (C.bLegless ? 0.5f : 1.f), Dt = C.In.DeltaTime;
		if (!Part || Seconds <= 0.f) { return Under; }
		FEvoFootAnchors::FRide& Kept = *Part;
		if (!Kept.bSet && C.In.Anchors->bFromAfar) { Kept.Height.Set(0.f); }
		else if (!Kept.bSet || (Dt <= 0.f && !C.IsPaused())) { Kept.Height.Set(Under); }
		else if (Dt > 0.f)
		{
			const float Slope = (Under - Kept.Under) / Dt;
			const bool bSame = FMath::Abs(Slope) < OtherSupport * C.G;
			float Behind = Kept.Height.Value - (bSame ? Kept.Under : Under);
			FEvoSpring::Chase(Behind, Kept.Height.Rate, bSame ? Slope : 0.f, Dt, Seconds);
			Kept.Height.Value = Under + Behind;
		}
		Kept.Under = Under;
		Kept.bSet = true;
		return Kept.Height.Value;
	}

	/**
	 * A tail laid step after step from its root (the first of Points), out of what is under it: at once without contacts kept between frames, otherwise no
	 * faster than a tail is lifted.
	 */
	static void LayTail(const FEvoPoseContext& C, TConstArrayView<FVector> Steps, TArray<FVector, TInlineAllocator<17>>& Points, TFunctionRef<float(float)> RadiusAt)
	{
		const FEvoSkeletonInput& In = C.In;
		const int32 Count = Steps.Num();
		float Below = 0.f;
		for (int32 I = 1; I <= Count; ++I)
		{
			// What has lifted a point carries the ones after it.
			FVector P = Points[I - 1] + Steps[I - 1];
			const float Radius = RadiusAt(static_cast<float>(I) / Count);
			if (In.PushOut) { P = In.PushOut(P, Radius); }
			else
			{
				const float Height = C.Relief(P), Run = static_cast<float>(FVector::Dist2D(P, Points[I - 1]));
				// Against a steep slope the tail stays as far from the ground as it is thick, not only that much above it.
				const float Slope = In.Anchors && I > 1 && Run > 1e-3f ? FMath::Clamp((Height - Below) / Run, -3.f, 3.f) : 0.f;
				P.Z = FMath::Max(P.Z, Height + (Slope != 0.f ? Radius * FMath::Sqrt(1.f + Slope * Slope) : Radius));
				Below = Height;
			}
			Points.Add(P);
		}
		FEvoFootAnchors* Kept = In.Anchors;
		const float Seconds = C.Look.Motion.ReliefSeconds;
		if (!Kept || Seconds <= 0.f || Points.Num() > FEvoFootAnchors::MaxTailPoints) { return; }
		// Only what the ground adds is on a spring: the tail still swings as it wants.
		const bool bNew = Kept->TailPoints != Points.Num(), bPaused = C.IsPaused();
		FVector Free = Points[0];
		for (int32 I = 1; I <= Count; ++I)
		{
			Free += Steps[I - 1];
			const FVector3f Push(Points[I] - Free);
			if (bNew || (In.DeltaTime <= 0.f && !bPaused))
			{
				Kept->TailPush[I] = bNew && Kept->bFromAfar ? FVector3f::ZeroVector : Push;
				Kept->TailRate[I] = FVector3f::ZeroVector;
			}
			else if (!bPaused)
			{
				// It keeps up with a slope, and takes its time from one support to another.
				const FVector3f Slope = (Push - Kept->TailUnder[I]) / In.DeltaTime;
				const bool bSame = Slope.SizeSquared() < FMath::Square(OtherSupport * C.G);
				FVector3f Behind = Kept->TailPush[I] - (bSame ? Kept->TailUnder[I] : Push);
				FEvoSpring::Chase(Behind, Kept->TailRate[I], bSame ? Slope : FVector3f::ZeroVector, In.DeltaTime, Seconds);
				Kept->TailPush[I] = Push + Behind;
			}
			Kept->TailUnder[I] = Push;
			Points[I] = Free + FVector(Kept->TailPush[I]);
		}
		Kept->TailPoints = Points.Num();
	}

	/** The tail: from the root back, drooping then lifting (held straight out as a biped's counterweight), swinging. */
	static void PoseTail(FEvoPoseContext& C, const FVector& Back)
	{
		const FEvoSkeletonLook& Look = C.Look;
		const FEvoSkeletonInput& In = C.In;
		const int32 Count = FMath::Clamp(FMath::CeilToInt(C.Tail / (0.3f * C.G)), 4, 16);
		FVector P = Back + C.Axis * (0.15f * C.TrunkRadius);
		// The tail grows out of the rump at its full width and thins over its first third, then to a point.
		auto TailRadiusAt = [&](float U)
		{
			const float Root = FMath::Lerp(0.85f, Look.TailRadius, FMath::SmoothStep(0.f, 0.35f, U));
			return C.TrunkRadius * Root * (1.f - 0.85f * U);
		};
		// It swings with the steps, and gently on its own while the animal stands: two swings blended, never one whose pace changes with the steps
		// (the hour of the game times a changing pace would spin it through hundreds of swings).
		auto SwingAt = [&](float Phase) { return Curve(Look.Gait.TailYaw, Phase, FMath::Sin(2.f * PI * Phase)); };
		const float Offset = In.Cycle + In.IdHash * 0.955f;
		const float Standing = C.Move < 1.f ? Look.TailSwing * 0.3f * SwingAt(Frac(Offset + In.Time * Look.Gestures.TailIdleRate)) : 0.f;
		const float Walking = C.Move > 0.f ? Look.TailSwing * SwingAt(Frac(Offset)) : 0.f;
		const float Swing = (C.Move >= 1.f ? Walking : FMath::Lerp(Standing, Walking, C.Move)) + C.Gesture.TailYaw + In.Sway.Tail;
		const FVector2D& Slope = C.bBiped ? Look.Gestures.BipedTailSlope : Look.Gestures.TailSlope;
		const float SlopeRoot = static_cast<float>(Slope.X), SlopeRise = static_cast<float>(Slope.Y) + C.Gesture.TailPitch;
		TArray<FVector, TInlineAllocator<17>> Positions;
		TArray<FVector, TInlineAllocator<16>> Steps;
		Positions.Add(P);
		for (int32 I = 1; I <= Count; ++I)
		{
			const float U = static_cast<float>(I) / Count;
			const float Angle = SlopeRoot + SlopeRise * U;
			const float Yaw = Swing * U;
			FVector Dir = -C.Axis * FMath::Cos(Angle) * FMath::Cos(Yaw) + C.TrunkSide * FMath::Sin(Yaw) + FVector::UpVector * FMath::Sin(Angle);
			Steps.Add(Dir.GetSafeNormal() * (C.Tail / Count));
		}
		LayTail(C, Steps, Positions, TailRadiusAt);
		// The spine runs tail tip -> trunk -> neck.
		for (int32 I = Positions.Num() - 1; I >= 0; --I)
		{
			const float U = static_cast<float>(I) / Count;
			C.Spine.Add({ Positions[I], TailRadiusAt(U), FMath::Lerp(C.Depth, 1.f, FMath::Min(1.f, 2.f * U)), FMath::Lerp(Look.TrunkShade, Look.TailShade, U) });
		}
		C.Out.Tail.Origin = Positions[0];
		C.Out.Tail.Rotation = AlongX(Positions.Last() - Positions[0], FVector::UpVector);
		C.Out.Tail.Extent = FVector(0.5f * C.Tail, C.TrunkRadius * Look.TailRadius, C.TrunkRadius * Look.TailRadius);
	}

	/** The neck, raised, lowered to the ground to graze (as far as its length allows), up when alert; and the head at its tip. */
	static void PoseNeckAndHead(FEvoPoseContext& C, const FVector& FrontEnd, float Pitch)
	{
		const FEvoSkeletonLook& Look = C.Look;
		const FEvoSkeletonInput& In = C.In;
		const FEvoGestureLook& Gestures = Look.Gestures;
		const float Neck = C.Neck, G = C.G, TrunkRadius = C.TrunkRadius;
		const float NeckYaw = FMath::Sin(In.Time * Gestures.LookAroundRate + In.IdHash * 9.f) * Gestures.LookAround * (1.f - C.Move) * (1.f - In.EatAmount) + C.Gesture.NeckYaw + In.Sway.Head;
		const float Base = Gestures.NeckRaise + Gestures.LongNeckRaise * FMath::Min(1.f, Neck / (1.5f * G));
		const FVector NeckBase = FrontEnd + C.TrunkUp * (0.2f * TrunkRadius);
		const float Reach = C.HeadHalf.Z * 0.8f + C.Ground(NeckBase + C.Axis * Neck);
		const float EatAngle = FMath::Asin(FMath::Clamp((Reach - NeckBase.Z) / Neck, -1.f, 1.f));
		const float Graze = In.EatAmount * (Gestures.GrazeDepth + Gestures.GrazeNibble * FMath::Sin(In.Time * Gestures.GrazeRate + In.IdHash * 20.f));
		const float NeckAngle = FMath::Lerp(Base + Gestures.AlertRaise * In.AlertAmount, FMath::Max(EatAngle, -1.25f), Graze) + C.Gesture.NeckPitch;
		const FVector NeckDir(FMath::Cos(NeckAngle) * FMath::Cos(NeckYaw), FMath::Cos(NeckAngle) * FMath::Sin(NeckYaw), FMath::Sin(NeckAngle));
		const int32 NeckCount = FMath::Clamp(FMath::CeilToInt(Neck / (0.25f * G)), 3, 12);
		for (int32 I = 1; I <= NeckCount; ++I)
		{
			const float U = static_cast<float>(I) / NeckCount;
			// Thick where it leaves the chest, then from NeckRadius.X at a quarter of its length to NeckRadius.Y at the head.
			const float Width = FMath::Lerp(static_cast<float>(Look.NeckRadius.X), static_cast<float>(Look.NeckRadius.Y), U);
			const float Root = FMath::Lerp(0.95f, Width, FMath::SmoothStep(0.f, 0.3f, U));
			C.Spine.Add({ NeckBase + NeckDir * (Neck * U), TrunkRadius * FMath::Min(Root, 1.f), FMath::Lerp(C.Depth, 1.f, FMath::Min(1.f, 2.f * U)), Look.TrunkShade });
		}
		C.NeckTip = NeckBase + NeckDir * Neck;
		// The head stays level on slopes (HeadStabilisation) and nods with the steps.
		const float Nod = C.Move * FMath::DegreesToRadians(Curve(Look.Gait.HeadPitch, C.Cycle, -2.f * FMath::Sin(4.f * PI * C.Cycle + 0.6f)));
		const float HeadPitch = Gestures.HeadTilt - Gestures.GrazeHeadDip * Graze + Gestures.AlertRaise * In.AlertAmount + Nod + (1.f - Look.HeadStabilisation) * Pitch + C.Gesture.HeadPitch;
		C.HeadDir = FVector(FMath::Cos(HeadPitch) * FMath::Cos(NeckYaw), FMath::Cos(HeadPitch) * FMath::Sin(NeckYaw), FMath::Sin(HeadPitch));
	}
}

void EvoSkeletonLayers::PoseCrawling(FEvoPoseContext& C)
{
	using namespace EvoSkeletonPosturePrivate;
	const FEvoSkeletonLook& Look = C.Look;
	const FEvoSkeletonInput& In = C.In;
	const FEvoBodyPlan& B = C.B;
	const float G = C.G, TrunkRadius = C.TrunkRadius, Trunk = C.Trunk, Neck = C.Neck, Tail = C.Tail, Depth = C.Depth;
	// Lying on the belly from the neck (front) to the tail tip, following the relief near the camera: the underside rests
	// on the ground (it used to sink 15 % of its height into it).
	C.CenterHeight = TrunkRadius * 0.98f * Depth;
	const float Total = Neck + Trunk + Tail;
	const float Compress = 1.f / FMath::Sqrt(1.f + 0.5f * FMath::Square(C.Amplitude * C.Wave));
	const float Front = (Neck + 0.5f * Trunk) * Compress;
	const int32 Count = FMath::Clamp(FMath::CeilToInt(Total / (0.45f * G)), 6, FEvoFootAnchors::MaxBellyPoints - 1);
	FEvoFootAnchors* Contacts = In.Anchors;
	if (Contacts && Contacts->BellyPoints != Count + 1)
	{
		for (FEvoFootAnchors::FRide& Part : Contacts->Belly) { Part.bSet = false; }
		Contacts->BellyPoints = Count + 1;
	}
	const float Lift = FMath::Max(0.f, (Look.Gestures.CrawlRaise + Look.Gestures.CrawlAlertRaise * In.AlertAmount) * G + C.Gesture.NeckPitch * (Neck + 0.6f * G));
	// The head turns first and the rear follows: the front third bends one way, the half behind the middle of the trunk the other, both without a kink.
	const float HeadYaw = C.Gesture.NeckYaw + In.Sway.Head, TailYaw = C.Gesture.TailYaw + In.Sway.Tail;
	const float FrontBend = Neck + 0.35f * Trunk, RearBend = Neck + 0.5f * Trunk;
	for (int32 I = 0; I <= Count; ++I)
	{
		const float S = Total * I / Count;
		FVector P(Front - S * Compress, C.Lateral(S), C.CenterHeight);
		if (HeadYaw != 0.f && S < FrontBend) { P.Y += 0.5f * HeadYaw * FMath::Square(FrontBend - S) / FrontBend; }
		if (TailYaw != 0.f && S > RearBend) { P.Y += 0.5f * TailYaw * FMath::Square(S - RearBend) / FMath::Max(Total - RearBend, 1e-3f); }
		P.Z += Lift * FMath::Square(FMath::Clamp(1.f - S / (Neck + 0.6f * G), 0.f, 1.f)) + Ride(C, Contacts ? &Contacts->Belly[I] : nullptr, P);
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
		C.Spine.Add({ P, Radius, Section, Shade });
	}
	C.NeckTip = C.Spine[0].Position;
	C.HeadDir = (C.Spine[0].Position - C.Spine[1].Position).GetSafeNormal2D();
	C.HeadDir = FVector(C.HeadDir.X, C.HeadDir.Y, -0.1f + 0.3f * In.AlertAmount + C.Gesture.HeadPitch).GetSafeNormal();
	const int32 Mid = FMath::Clamp(FMath::RoundToInt(Count * (Neck + 0.5f * Trunk) / Total), 1, Count - 1);
	C.Center = C.Spine[Mid].Position;
	C.Axis = (C.Spine[Mid - 1].Position - C.Spine[Mid + 1].Position).GetSafeNormal();
	C.TrunkUp = FVector::UpVector;
	C.TrunkSide = (C.TrunkUp ^ C.Axis).GetSafeNormal();
	// Limbs of a crawling body grow from its flanks where the wave carries them.
	for (int32 K = 0; K < FMath::Min(B.NumStubs, FEvoBodyPlan::MaxStubs); ++K)
	{
		const float S = FMath::Clamp(Neck + (0.5f - B.StubPlace[K]) * Trunk, 0.f, Total);
		const float At = S / FMath::Max(Total, 1e-3f) * Count;
		const int32 I0 = FMath::Clamp(FMath::FloorToInt(At), 0, Count - 1);
		const FVector Root = FMath::Lerp(C.Spine[I0].Position, C.Spine[I0 + 1].Position, FMath::Clamp(At - I0, 0.f, 1.f));
		C.Stubs.Add({ Root, (C.Spine[I0].Position - C.Spine[I0 + 1].Position).GetSafeNormal(), FVector::UpVector, C.Spine[I0].Radius });
	}
	Algo::Reverse(C.Spine);
	C.TrunkFirst = Count * Tail / Total;
	C.TrunkLast = Count * (Tail + Trunk) / Total;
}

void EvoSkeletonLayers::PoseStanding(FEvoPoseContext& C)
{
	using namespace EvoSkeletonPosturePrivate;
	const FEvoSkeletonLook& Look = C.Look;
	const FEvoSkeletonInput& In = C.In;
	const FEvoBodyPlan& B = C.B;
	const float G = C.G, TrunkRadius = C.TrunkRadius, Trunk = C.Trunk, Leg = C.Leg, Move = C.Move, Cycle = C.Cycle;
	// Trunk on its legs: a biped stands half upright (balanced by its tail), the others follow the slope.
	C.LegRadius = Look.LegThickness * G * (0.75f + 0.35f * FMath::Sqrt(FMath::Max(0.1f, B.MassScale) * 2.f / C.Pairs));
	C.FootHalf = Look.FootSize * C.LegRadius;
	C.Ankle = C.FootHalf.Z * 1.4f;
	// Knees and elbows a little bent; many-legged bodies hang lower between arched legs.
	C.CenterHeight = Leg * (C.Pairs >= 3 ? 0.8f : 0.9f) + C.Ankle * 0.7f + TrunkRadius * 0.45f;
	const float BobDefault = FMath::Abs(FMath::Sin(2.f * PI * Cycle * 2.f)) * 0.03f;
	const float Bob = Move * Curve(Look.Gait.BodyBob, Cycle, BobDefault) * (C.bBiped ? 2.f : 1.f) * Leg + C.Gesture.TrunkLift * Leg;
	float Pitch = 0.f;
	float Roll = Move * FMath::DegreesToRadians(Curve(Look.Gait.BodyRoll, Cycle, 0.f));
	FEvoFootAnchors::FRide* const FrontRide = In.Anchors ? &In.Anchors->Front : nullptr;
	FEvoFootAnchors::FRide* const RearRide = In.Anchors ? &In.Anchors->Rear : nullptr;
	if (C.bBiped)
	{
		Pitch = FMath::DegreesToRadians(Look.BipedPitch) * (3.f * B.Balance - 2.f) - FMath::DegreesToRadians(8.f) * Move;
		Roll += FMath::DegreesToRadians(Look.BipedSway) * (1.2f - B.Balance) * FMath::Sin(2.f * PI * Cycle) * Move;
		C.CenterHeight += Ride(C, FrontRide, FVector::ZeroVector);
	}
	else if (C.bDragged)
	{
		// The hips stand at the height of the legs, the rump lies on the ground: the trunk slopes between them.
		const float HipX = C.LegX(0);
		const float Rump = TrunkRadius * 0.85f * C.Depth;
		const float Slope = (C.CenterHeight - Rump) / FMath::Max(HipX + 0.5f * Trunk, 0.1f * Trunk);
		Pitch = FMath::Atan(Slope);
		C.CenterHeight = Rump + Slope * 0.5f * Trunk + Ride(C, FrontRide, FVector::ZeroVector);
	}
	else if (C.bGround || In.Anchors)
	{
		// Off the ground too, for a body that has just left it.
		const float FrontX = 0.36f * Trunk, BackX = -0.36f * Trunk;
		const float FrontZ = Ride(C, FrontRide, FVector(FrontX, 0.f, 0.f)), BackZ = Ride(C, RearRide, FVector(BackX, 0.f, 0.f));
		Pitch = FMath::Atan2(FrontZ - BackZ, FrontX - BackX);
		C.CenterHeight += 0.5f * (FrontZ + BackZ);
	}
	// What the body keeps of its motion (EvoMotion) and the gestures tilt the trunk over its feet, which stay where they are.
	Pitch += In.Sway.Pitch + C.Gesture.TrunkPitch;
	Roll += In.Sway.Roll + C.Gesture.TrunkRoll;
	C.Axis = FVector(FMath::Cos(Pitch), 0.f, FMath::Sin(Pitch));
	const FVector PitchedUp(-FMath::Sin(Pitch), 0.f, FMath::Cos(Pitch));
	C.TrunkUp = PitchedUp * FMath::Cos(Roll) + FVector::RightVector * FMath::Sin(Roll);
	C.TrunkSide = (C.TrunkUp ^ C.Axis).GetSafeNormal();
	C.Hips = FVector(0.f, 0.f, C.CenterHeight + Bob);
	C.Center = C.bBiped ? C.Hips + C.Axis * (0.15f * Trunk) : C.Hips;
	const FVector Back = C.Center - C.Axis * (0.5f * Trunk);
	const FVector FrontEnd = C.Center + C.Axis * (0.5f * Trunk);

	if (C.Tail > 0.f)
	{
		PoseTail(C, Back);
	}
	else
	{
		// Without a tail the rump closes in a rounded end instead of the flat side of a bead.
		const float Rump = 0.8f * TrunkRadius;
		for (const float U : { 0.98f, 0.86f, 0.62f })
		{
			C.Spine.Add({ Back - C.Axis * (Rump * U), Rump * FMath::Sqrt(1.f - U * U), C.Depth, Look.TrunkShade });
		}
	}
	// Trunk: rump, haunches, waist, deep chest and shoulders; the belly hangs under the ribs and tucks up towards the
	// hind legs (deeper section, centre lowered); long bodies wave sideways. It stops short of the chest front so the
	// spine runs on into the neck without turning back.
	const int32 TrunkCount = FMath::Clamp(FMath::CeilToInt(Trunk / (0.3f * G)), 4, 18);
	C.TrunkFirst = static_cast<float>(C.Spine.Num());
	C.TrunkLast = C.TrunkFirst + TrunkCount;
	for (int32 I = 0; I <= TrunkCount; ++I)
	{
		const float U = static_cast<float>(I) / TrunkCount;
		FVector P = FMath::Lerp(Back, FrontEnd - C.Axis * (0.3f * TrunkRadius), U);
		P += C.TrunkSide * C.Lateral(C.Neck + (1.f - U) * Trunk);
		const float Chest = Look.ChestSwell * Bump(U, 0.7f, 0.2f);
		const float Belly = Look.BellySag * (Bump(U, 0.62f, 0.22f) - 0.6f * Bump(U, 0.15f, 0.12f));
		const float Radius = TrunkRadius * (0.8f + 0.2f * FMath::Sin(PI * (0.1f + 0.8f * U)) + Chest);
		P -= C.TrunkUp * (Belly * Radius);
		C.Spine.Add({ P, Radius, C.Depth + Belly + 0.5f * Chest, Look.TrunkShade });
	}
	PoseNeckAndHead(C, FrontEnd, Pitch);

	for (int32 K = 0; K < FMath::Min(B.NumStubs, FEvoBodyPlan::MaxStubs); ++K)
	{
		C.Stubs.Add({ C.Center + C.Axis * (B.StubPlace[K] * Trunk), C.Axis, C.TrunkUp, TrunkRadius });
	}
}
