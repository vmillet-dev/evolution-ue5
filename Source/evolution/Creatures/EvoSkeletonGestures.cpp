// Evolution — gestures of a body: the curves of the visual set over the posture, and what the limbs that do not bear are doing.

#include "Creatures/EvoSkeletonLayers.h"

namespace EvoSkeletonGesturesPrivate
{
	using namespace EvoSkeletonLayers;

	/** How much the animal is doing what a gesture waits for (0..1). */
	static float GetCueAmount(EEvoGestureCue Cue, const FEvoSkeletonInput& In)
	{
		const float Walk = FMath::Clamp(In.WalkAmount, 0.f, 1.f), Swim = FMath::Clamp(In.SwimAmount, 0.f, 1.f), Air = FMath::Clamp(FMath::Max(In.GlideAmount, In.LeapAmount), 0.f, 1.f);
		switch (Cue)
		{
		case EEvoGestureCue::Idle: return (1.f - Walk) * (1.f - Swim) * (1.f - Air) * (1.f - In.EatAmount) * (1.f - In.AlertAmount) * (1.f - In.WrestleAmount) * (1.f - FMath::Max(In.ReachAmount, In.HoldAmount));
		case EEvoGestureCue::Walk: return Walk * (1.f - Swim) * (1.f - Air);
		case EEvoGestureCue::Eat: return In.EatAmount;
		case EEvoGestureCue::Alert: return In.AlertAmount;
		case EEvoGestureCue::Swim: return Swim;
		case EEvoGestureCue::Glide: return Air;
		case EEvoGestureCue::Wrestle: return In.WrestleAmount;
		default: return 1.f;
		}
	}

	/**
	 * Tip of a limb that does not bear: separate digits fanning out from its end, a thumb closing against them,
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

	/** One pair of limbs that do not bear, and how much it is doing of each gesture (0..1). */
	struct FLimb
	{
		int32 Index = 0;
		const FStubRoot* Root = nullptr;
		FVector Side = FVector::RightVector;
		float Length = 0.f, Radius = 0.f;
		float Push = 0.f, Vane = 0.f, Webbing = 0.f;
		/** Ends in digits: it hangs forward, its hand in front of the chest, ready to take. */
		bool bHand = false;
		/** The first pair that can hold (digits or a claw) does the work of the free limbs. */
		bool bHolder = false;
		/** Pushing along with the steps. */
		float Swing = 0.f;
		// Gestures, from the state the simulation already gives: wings spread in the air and beat in powered flight; webbed
		// limbs stroke in the water; hands climb one over the other on a trunk, and carry food to the mouth.
		float Spread = 0.f, Beat = 0.f, Stroke = 0.f, Climb = 0.f, Feed = 0.f;
		// Free limbs at work: reach for the stock and close on it, hold the load in front of the chest, push in a wrestle.
		float Reach = 0.f, Hold = 0.f, Wrestle = 0.f;
		bool bClosing = false;

		/** How much the hand goes to a point rather than hanging in a direction. */
		float GetAim() const { return FMath::Max(FMath::Max3(Climb, Feed, Reach), FMath::Max(Hold, Wrestle)); }
	};

	static FLimb MakeLimb(const FEvoPoseContext& C, int32 Index, bool& bHolderTaken)
	{
		const FEvoSkeletonInput& In = C.In;
		const FEvoBodyPlan& B = C.B;
		FLimb L;
		L.Index = Index;
		L.Root = &C.Stubs[Index];
		L.Side = (L.Root->Up ^ L.Root->Along).GetSafeNormal();
		L.Length = FMath::Max(0.02f, B.StubLength[Index]) * C.G * C.Look.LegScale;
		L.Radius = C.Look.LegThickness * C.G * FMath::Clamp(B.StubSection[Index], 0.3f, 1.f);
		L.Push = FMath::Clamp(B.StubPush[Index], 0.f, 1.f);
		L.Vane = FMath::Clamp(B.StubVane[Index], 0.f, 1.f);
		L.Webbing = FMath::Clamp(B.StubWebbing[Index], 0.f, 1.f);
		L.bHand = B.StubDigits[Index] > 0;
		L.Swing = 0.5f * L.Push * C.Move * FMath::Sin(2.f * PI * (C.Cycle + 0.25f * Index));
		L.Spread = L.Vane > 0.f ? FMath::Max(In.GlideAmount, In.FlyAmount) : 0.f;
		L.Beat = In.FlyAmount * FMath::Sin(In.Time * C.Look.WingBeatRate + In.IdHash * 6.f);
		L.Stroke = L.Webbing > 0.f ? C.SwimMix : 0.f;
		L.Climb = L.bHand && In.Grip > 0.f ? FMath::Clamp(In.ClimbAmount, 0.f, 1.f) : 0.f;
		L.Feed = L.bHand && L.Climb < 1.f ? In.EatAmount * (1.f - C.Move) * (1.f - L.Climb) : 0.f;
		L.bHolder = !bHolderTaken && L.Climb < 1.f && (L.bHand || B.StubClaw[Index] >= 0.2f);
		bHolderTaken |= L.bHolder;
		if (L.bHolder)
		{
			// Taking hold of a trunk, the hand leaves what it was doing little by little.
			L.Reach = FMath::Clamp(In.ReachAmount, 0.f, 1.f) * (1.f - L.Climb);
			L.Hold = FMath::Clamp(In.HoldAmount, 0.f, 1.f) * (1.f - L.Climb);
			L.Wrestle = FMath::Clamp(In.WrestleAmount, 0.f, 1.f) * (1.f - L.Climb);
			L.bClosing = In.GraspClose > 0.5f || L.Hold > 0.f || L.Wrestle > 0.f;
		}
		return L;
	}

	/** Which way the limb hangs when its hand has nowhere to go: at rest, folded or spread wing, webbing rowing. */
	static FVector HangDirection(const FEvoPoseContext& C, const FLimb& L, float Sign)
	{
		const FEvoGestureLook& Gestures = C.Look.Gestures;
		const FStubRoot& R = *L.Root;
		auto Toward = [&](const FVector& D, float Lift) { return L.Side * (Sign * static_cast<float>(D.Y)) + R.Along * static_cast<float>(D.X) + R.Up * (static_cast<float>(D.Z) + Lift); };
		// A limb ending in digits does not row: it hangs forward, its hand in front of the chest, ready to take.
		const FVector& Rest = Gestures.HandRest;
		FVector Dir = L.bHand ? (L.Side * (Sign * static_cast<float>(Rest.Y)) + R.Up * static_cast<float>(Rest.Z) + R.Along * (static_cast<float>(Rest.X) + 0.5f * L.Swing)).GetSafeNormal()
			: (L.Side * (Sign * 0.8f) - R.Up * (0.3f + 0.5f * L.Push) - R.Along * (0.2f - L.Swing)).GetSafeNormal();
		// A wing at rest folds back along the flank; spread, it stands out sideways, a little back, and beats up and down.
		if (L.Vane > 0.f)
		{
			const FVector& Fold = Gestures.WingFolded;
			const FVector Folded = (L.Side * (Sign * static_cast<float>(Fold.Y)) + R.Up * static_cast<float>(Fold.Z) + R.Along * static_cast<float>(Fold.X)).GetSafeNormal();
			const FVector Open = Toward(Gestures.WingOpen, Gestures.WingBeat * L.Beat).GetSafeNormal();
			Dir = FMath::Lerp(FMath::Lerp(Dir, Folded, FMath::Min(1.f, 2.f * L.Vane)), Open, L.Spread).GetSafeNormal();
		}
		// Webbing strokes back and forth under the body, both sides together.
		if (L.Stroke > 0.f)
		{
			const float Row = FMath::Sin(C.In.Time * Gestures.RowRate + C.In.IdHash * 6.f);
			const FVector Paddle = (L.Side * (Sign * 0.7f) - R.Up * 0.45f - R.Along * (Gestures.RowStroke * Row)).GetSafeNormal();
			Dir = FMath::Lerp(Dir, Paddle, L.Stroke).GetSafeNormal();
		}
		return Dir;
	}

	/** Where the hand of a side goes from where it hangs: up the bark, to a stock, against the chest, forward against a rival, to the mouth. */
	static FVector AimHand(FEvoPoseContext& C, const FLimb& L, const FVector& Hip, const FVector& Hanging, float Sign)
	{
		const FEvoGestureLook& Gestures = C.Look.Gestures;
		const FEvoSkeletonInput& In = C.In;
		const FStubRoot& R = *L.Root;
		const float Length = L.Length;
		// A point in limb lengths from the shoulder.
		auto At = [&](const FVector& P) { return Hip + R.Along * (static_cast<float>(P.X) * Length) + R.Up * (static_cast<float>(P.Z) * Length) + L.Side * (Sign * static_cast<float>(P.Y) * Length); };
		FVector Target = Hanging;
		// Hand over hand up the bark: each hand reaches up the trunk in turn, close to it.
		if (L.Climb > 0.f)
		{
			const float Reach = 0.5f + 0.5f * FMath::Sin(2.f * PI * (C.Cycle + (Sign > 0.f ? 0.f : 0.5f)));
			const FVector Bark = Hip + R.Along * ((static_cast<float>(Gestures.ClimbReach.X) + static_cast<float>(Gestures.ClimbReach.Y) * Reach) * Length) + L.Side * (Sign * FMath::Min(In.Grip, 0.6f * Length)) - R.Up * (0.25f * Length);
			Target = L.Climb < 1.f ? FMath::Lerp(Target, Bark, L.Climb) : Bark;
		}
		// Reaching for a stock: out and up to the tips of the branches in a crown, out and down to the ground otherwise. The right limb
		// holds, the left one helps.
		if (L.Reach > 0.f)
		{
			const FVector Aim = At(In.ReachHigh > 0.f ? Gestures.GraspHigh : Gestures.GraspLow);
			Target = FMath::Lerp(Target, Aim, L.Reach * (Sign > 0.f ? 1.f : static_cast<float>(Gestures.HelpingHand.X)));
			if (Sign > 0.f) { C.Out.ReachTarget = Aim; C.Out.bReach = true; }
		}
		// Holding the load against the chest; eating from the hand picks it there.
		const FVector Chest = At(Gestures.HoldAt);
		if (L.Hold > 0.f) { Target = FMath::Lerp(Target, Chest, L.Hold * (Sign > 0.f ? 1.f : static_cast<float>(Gestures.HelpingHand.Y))); }
		if (L.Wrestle > 0.f) { Target = FMath::Lerp(Target, At(Gestures.PushAt), L.Wrestle); }
		// Eating by hand: one hand picks low in front, then rises to the mouth while the other goes down (the head stays up).
		if (L.Feed > 0.f)
		{
			const FVector Mouth = C.NeckTip + C.HeadDir * (1.1f * C.HeadHalf.X) - FVector::UpVector * (0.4f * C.HeadHalf.Z);
			const float Lift = 0.5f + 0.5f * FMath::Sin(In.Time * Gestures.FeedRate + In.IdHash * 11.f + (Sign > 0.f ? 0.f : PI));
			const FVector Pick = L.Hold > 0.f ? Chest : At(Gestures.PickAt);
			const FVector ToMouth = Mouth + L.Side * (Sign * 0.15f * C.HeadHalf.Y);
			Target = FMath::Lerp(Target, FMath::Lerp(Pick, ToMouth, Ease(Lift)), L.Feed);
		}
		return Target;
	}

	/** What the holding hand closes on: a young is drawn there by itself, food as a small round piece. */
	static void HoldLoad(FEvoPoseContext& C, const FLimb& L, float Sign, const FVector& HandTip, const FVector& Along)
	{
		if (!(L.bHolder && Sign > 0.f && (L.Hold > 0.f || C.In.GraspClose > 0.5f))) { return; }
		C.Out.HeldPoint = HandTip + Along * (0.6f * L.Radius);
		C.Out.bHeld = true;
		if (C.In.HeldSize > 0.f && L.Hold > 0.f)
		{
			FEvoSkeletonBead& Held = C.Out.Beads.AddDefaulted_GetRef();
			Held.Center = C.Out.HeldPoint;
			Held.Extent = FVector(C.In.HeldSize * C.In.Scale);
			Held.Shade = 0.7f;
			Held.Piece = EEvoSkeletonPiece::Head;
		}
	}

	/** The limb of one side, posed and drawn: two bones near the camera, one far away, like the legs. */
	static void DrawLimb(FEvoPoseContext& C, const FLimb& L, float Sign)
	{
		const FEvoSkeletonLook& Look = C.Look;
		const FEvoBodyPlan& B = C.B;
		FEvoSkeletonPose& Out = C.Out;
		const FStubRoot& R = *L.Root;
		const float Length = L.Length, Radius = L.Radius, Vane = L.Vane;
		const FVector Hip = R.Root + L.Side * (Sign * R.Radius * 0.7f) - R.Up * (R.Radius * 0.25f);
		const FVector Dir = HangDirection(C, L, Sign);
		const float Aim = L.GetAim();
		if (!C.In.bDetail)
		{
			const FVector Hanging = Hip + Dir * Length;
			const FVector Tip = Aim > 0.f ? Hip + (AimHand(C, L, Hip, Hanging, Sign) - Hip).GetClampedToMaxSize(Length) : Hanging;
			AddLimb(Out, Hip, Tip, Radius, Look.LegShade, R.Along);
			if (Vane > 0.f) { AddSheet(Out, Hip, Tip, -R.Along + R.Up * (0.2f * L.Beat), Vane * 0.6f * Length, 0.08f * Radius, Look.TrunkShade); }
			Out.Marks.Add({ Out.Marks.Num(), Sign, true, false, Hip, 0.5f * (Hip + Tip), Tip, Length, AlongX(Tip - Hip, R.Up), true });
			if (L.Reach > 0.f && Sign > 0.f) { Out.ReachTip = Tip; }
			HoldLoad(C, L, Sign, Tip, (Tip - Hip).GetSafeNormal());
			return;
		}
		// A slight elbow: the second bone bends down towards the ground (or back, towards the body, for a reaching hand).
		FVector Elbow = Hip + Dir * (0.55f * Length);
		FVector End = Elbow + (Dir - R.Up * 0.4f * (1.f - L.Spread)).GetSafeNormal() * (0.45f * Length);
		if (Aim > 0.f)
		{
			// From the arm as it hangs, elbow included, to the one that works: nothing jumps when a gesture begins.
			const FVector Target = AimHand(C, L, Hip, End, Sign), Line = (End - Hip).GetSafeNormal(), Bend = (Elbow - Hip) - Line * ((Elbow - Hip) | Line);
			FVector Pole = -R.Along - R.Up * 0.5f + L.Side * (Sign * 0.4f);
			if (Aim < 1.f) { Pole = FMath::Lerp(Bend.GetSafeNormal(), Pole.GetSafeNormal(), Aim); }
			SolveTwoBone(Hip, Target, 0.55f * Length, 0.45f * Length, Pole, 0.15f, 0.98f, Elbow, End);
		}
		AddLimb(Out, Hip, Elbow, Radius, Look.LegShade, R.Along);
		AddLimb(Out, Elbow, End, Radius * 0.8f, Look.LegShade, R.Along);
		const FVector TipDir = (End - Elbow).GetSafeNormal();
		if (L.Reach > 0.f && Sign > 0.f) { Out.ReachTip = End; }
		HoldLoad(C, L, Sign, End, TipDir);
		if (L.bHand || B.StubClaw[L.Index] > 0.f)
		{
			// A closed hand while it holds (on the bark, a fruit on its way to the mouth, a load): digits curled in; open while
			// it reaches, until the digits close.
			const bool bCurled = L.Climb > 0.f || L.Feed > 0.f || L.bClosing;
			const FVector Curl = bCurled ? (TipDir - R.Up * 0.6f).GetSafeNormal() : TipDir;
			AddTip(Out, End, Curl, L.Side * Sign, R.Along, Radius * 0.8f, B.StubDigits[L.Index], B.StubOpposition[L.Index], B.StubClaw[L.Index], Look.LegShade);
		}
		// The membrane runs from the arm back to the flank; the webbing spreads into a paddle beyond the end.
		if (Vane > 0.f)
		{
			const FVector Back = -R.Along + R.Up * (0.2f * L.Beat);
			AddSheet(Out, Hip, Elbow, Back, Vane * 1.0f * Length, 0.08f * Radius, Look.TrunkShade);
			AddSheet(Out, Elbow, End + TipDir * (0.3f * Length * Vane), Back, Vane * 0.75f * Length, 0.07f * Radius, Look.TrunkShade);
		}
		if (L.Webbing > 0.f)
		{
			AddSheet(Out, End, End + TipDir * ((0.25f + 0.35f * L.Webbing) * Length), L.Side * Sign, (0.15f + 0.35f * L.Webbing) * Length, 0.1f * Radius, Look.LegShade);
		}
		Out.Marks.Add({ Out.Marks.Num(), Sign, true, false, Hip, Elbow, End, Length, AlongX(TipDir, R.Up), true });
	}
}

EvoSkeletonLayers::FGestureOffsets EvoSkeletonLayers::PlayGestures(const FEvoPoseContext& C)
{
	FGestureOffsets Out;
	const FEvoSkeletonInput& In = C.In;
	if (!In.bDetail) { return Out; }
	for (const FEvoGesture& Gesture : C.Look.AddedGestures)
	{
		const float Amount = Gesture.bEnabled ? Gesture.Weight * EvoSkeletonGesturesPrivate::GetCueAmount(Gesture.Cue, In) : 0.f;
		if (Amount == 0.f) { continue; }
		// From the start of one to the start of the next; each animal somewhere else in it, or a herd would move as one.
		const float Seconds = FMath::Max(Gesture.Seconds, 0.05f), Period = FMath::Max(Seconds, Gesture.Every);
		const float At = Frac(In.Time / Period + In.IdHash * 7.f) * Period / Seconds;
		if (At > 1.f) { continue; }
		auto Read = [At, Amount](const FRuntimeFloatCurve& Keys) { return Amount * Curve(Keys, At, 0.f); };
		Out.NeckPitch += FMath::DegreesToRadians(Read(Gesture.NeckPitch));
		Out.NeckYaw += FMath::DegreesToRadians(Read(Gesture.NeckYaw));
		Out.HeadPitch += FMath::DegreesToRadians(Read(Gesture.HeadPitch));
		Out.TrunkPitch += FMath::DegreesToRadians(Read(Gesture.TrunkPitch));
		Out.TrunkRoll += FMath::DegreesToRadians(Read(Gesture.TrunkRoll));
		Out.TrunkLift += Read(Gesture.TrunkLift);
		Out.TailPitch += FMath::DegreesToRadians(Read(Gesture.TailPitch));
		Out.TailYaw += FMath::DegreesToRadians(Read(Gesture.TailYaw));
	}
	return Out;
}

void EvoSkeletonLayers::MoveFreeLimbs(FEvoPoseContext& C)
{
	// On both flanks, after the legs: a bud is a stump, an auxiliary leg reaches down and paddles with the steps without carrying anything.
	bool bHolderTaken = false;
	for (int32 K = 0; K < C.Stubs.Num(); ++K)
	{
		const EvoSkeletonGesturesPrivate::FLimb Limb = EvoSkeletonGesturesPrivate::MakeLimb(C, K, bHolderTaken);
		for (const float Sign : { 1.f, -1.f }) { EvoSkeletonGesturesPrivate::DrawLimb(C, Limb, Sign); }
	}
}
