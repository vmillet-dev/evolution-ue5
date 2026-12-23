// Evolution — steps of the legs that bear: where the gait wants each foot, the contacts kept from one frame to the next, the knees.

#include "Creatures/EvoSkeletonLayers.h"

namespace EvoSkeletonStepsPrivate
{
	using namespace EvoSkeletonLayers;

	/** A foot that only leaves the ground this far into its swing (the animal sets off in the middle of a step) does its whole way in what is left of it;
	 *  further still, there is not enough left: it takes a quick step of its own, which goes on into the stance. */
	static constexpr float LateLift = 0.15f, TooLateLift = 0.5f;
	/** Shortest time a quick step takes, in seconds, whatever the pace of the animal (as long as the swing it replaces is not shorter). */
	static constexpr float QuickStepSeconds = 0.12f;

	/** What the steps of one body share this frame. */
	struct FGait
	{
		float Stride = 0.f;
		float Stance = 0.6f;
		float Splay = 0.f;
		/** Contacts kept between frames: only near the camera, on a support. */
		FEvoFootAnchors* Anchors = nullptr;
		/** Step cycle done since the last frame; none while time goes by: the body stands still. */
		float CycleStep = 0.f;
		bool bHalted = false;
	};

	/** One leg this frame. */
	struct FLeg
	{
		int32 Pair = 0;
		float Side = 1.f;
		bool bHind = false;
		float Length = 0.f;
		FVector Hip = FVector::ZeroVector;
		/** Where the ankle goes. */
		FVector Foot = FVector::ZeroVector;
		/** How far along its swing (-1: on the ground), how high it is lifted, how much the toes dip. */
		float SwingU = -1.f;
		float LiftHeight = 0.f;
		float Toe = 0.f;
		bool bPlanted = false;
	};

	/** Where the leg is in its own step: pairs alternate diagonally (trot, tripod), four pairs or more in a wave, bipeds side by side. */
	static float PhaseOffset(const FPoseContext& C, int32 Pair, float Side)
	{
		const float Other = Side > 0.f ? 0.f : 0.5f;
		return C.bBiped ? Other : C.Pairs <= 3 ? (Pair % 2) * 0.5f + Other : Pair * 0.25f + Other;
	}

	/** Height of a foot along its swing (0..1), in leg lengths. */
	static float SwingLift(const FPoseContext& C, const FGait& Gait, float U)
	{
		return FMath::Max(0.f, Curve(C.Look.Gait.FootLift, Gait.Stance + U * (1.f - Gait.Stance), C.Look.StepHeight * FMath::Sin(PI * U)));
	}

	/** Where the gait wants the foot, whatever it touches: stepping, paddling, spread in a glide, stretched in a leap. */
	static void PlaceFoot(const FPoseContext& C, const FGait& Gait, FLeg& Leg)
	{
		const FEvoSkeletonLook& Look = C.Look;
		const FEvoSkeletonInput& In = C.In;
		const float Phase = Frac(C.Cycle + PhaseOffset(C, Leg.Pair, Leg.Side));
		// Built-in step: slide back while planted, swing forward lifted (smoothstep); curves replace either.
		float ForwardN, LiftN = 0.f;
		if (Phase < Gait.Stance)
		{
			ForwardN = 0.5f - Phase / Gait.Stance;
		}
		else
		{
			const float F = (Phase - Gait.Stance) / (1.f - Gait.Stance);
			ForwardN = -0.5f + Ease(F);
			LiftN = Look.StepHeight * FMath::Sin(PI * F);
			Leg.SwingU = F;
		}
		ForwardN = Curve(Look.Gait.FootForward, Phase, ForwardN);
		LiftN = FMath::Max(0.f, Curve(Look.Gait.FootLift, Phase, LiftN));
		Leg.LiftHeight = LiftN * C.Leg * C.Move;
		Leg.Toe = Look.FootRoll * C.Move * FMath::Clamp(LiftN / FMath::Max(Look.StepHeight, 0.01f), 0.f, 1.f);
		const FVector& Hip = Leg.Hip;
		FVector& Foot = Leg.Foot;
		Foot = FVector(Hip.X + Gait.Stride * ForwardN, Leg.Side * (C.TrunkRadius * 0.6f + Gait.Splay), 0.f);
		// On a trunk the feet close in around the bark.
		if (In.Grip > 0.f) { Foot.Y = Leg.Side * FMath::Min(FMath::Abs(static_cast<float>(Foot.Y)), In.Grip); }
		const FVector Paddle = Hip + FVector(0.35f * C.Leg * FMath::Sin(2.f * PI * Phase), Leg.Side * Gait.Splay, -0.75f * C.Leg);
		if (C.bSwim)
		{
			Foot = Paddle;
		}
		else
		{
			Foot.Z = C.Ground(Foot) + Leg.LiftHeight + C.Ankle;
			if (C.SwimMix > 0.f) { Foot = FMath::Lerp(Foot, Paddle, C.SwimMix); }
		}
		if (In.GlideAmount > 0.f)
		{
			// Legs that carry a wing membrane beat with it in powered flight (phase 7D).
			const float LegBeat = C.B.bLegPlaces ? FMath::Clamp(C.B.LegVane[Leg.Pair], 0.f, 1.f) * In.FlyAmount * FMath::Sin(In.Time * Look.WingBeatRate + In.IdHash * 6.f) : 0.f;
			const FVector Spread = Hip + C.TrunkSide * (Leg.Side * C.Leg * 0.85f) - C.Axis * (0.1f * C.Leg) - FVector::UpVector * (0.05f * C.Leg) + FVector::UpVector * (0.5f * C.Leg * LegBeat);
			Foot = FMath::Lerp(Foot, Spread, In.GlideAmount);
		}
		if (In.LeapAmount > 0.f)
		{
			// In a leap the fore feet reach ahead and the hind ones push back.
			const FVector Stretch = Hip + C.Axis * ((Leg.bHind ? -0.75f : 0.75f) * Leg.Length) - C.TrunkUp * (0.3f * Leg.Length) + C.TrunkSide * (Leg.Side * 0.2f * Leg.Length);
			Foot = FMath::Lerp(Foot, Stretch, In.LeapAmount);
		}
		Leg.bPlanted = C.SwimMix <= 0.f && In.GlideAmount <= 0.f && In.LeapAmount <= 0.f && (C.Move <= 0.01f || Phase < Gait.Stance);
	}

	/** Share of a quick step done this frame: a fifth of a cycle, but no faster than a foot goes and no longer than a swing; by a body that stopped, the time to settle. */
	static float GetQuickStep(const FPoseContext& C, const FGait& Gait)
	{
		const float Pace = Gait.CycleStep / 0.2f, Dt = C.In.DeltaTime;
		if (Dt <= 0.f) { return Pace; }
		return FMath::Max3(Dt / FMath::Max(C.Look.Motion.SettleSeconds, 0.05f), Gait.CycleStep / (1.f - Gait.Stance), FMath::Min(Pace, Dt / QuickStepSeconds));
	}

	/**
	 * A planted foot stays where it touched down (planet coordinates); a swing leaves from where the foot was and lands on the cycle's target.
	 * Out of reach (tight turn, jump), or left in the air by a body that stops, the foot takes a quick step of its own.
	 */
	static void KeepContact(const FPoseContext& C, const FGait& Gait, FLeg& Leg)
	{
		const FEvoSkeletonInput& In = C.In;
		FEvoFootAnchors::FFoot& A = Gait.Anchors->Feet[FMath::Min(Leg.Pair * 2 + (Leg.Side > 0.f ? 0 : 1), 15)];
		const FVector& Hip = Leg.Hip;
		const float FootReach = Leg.Length * 1.04f;
		// In a turn the foot lands ahead on the arc by half the rotation of the stance to come: the body then turns
		// over it symmetrically, as it walks over it straight ahead.
		// Turned about the hip of the leg, so a long body turning hard never crosses its feet.
		const float Ahead = FMath::Clamp(In.TurnPerCycle, -2.f, 2.f) * Gait.Stance * 0.5f;
		const FVector FromHip(Leg.Foot.X - Hip.X, Leg.Foot.Y - Hip.Y, 0.f);
		FVector OnArc = FVector(Hip.X, Hip.Y, 0.f) + FQuat(FVector::UpVector, Ahead).RotateVector(FromHip) + FVector(0.f, 0.f, Leg.Foot.Z);
		// Held at a fixed point of the world, the foot is set on the support where it lands and its sole is what stays put
		// (the ankle turns over it as the body tilts).
		OnArc.Z = C.Ground(OnArc) + C.Ankle + Leg.LiftHeight;
		const FVector Sole(0.f, 0.f, C.Ankle);
		// The body stands still: what is on the ground stays on it, a foot in the air is put down from where it is.
		if (Gait.bHalted && A.bValid)
		{
			if (A.bPlanted && A.Rescue <= 0.f) { Leg.bPlanted = true; }
			else if (!A.bSettling)
			{
				A.Lift = A.Drawn;
				A.Rescue = 1e-3f;
				A.bSettling = true;
			}
		}
		if (A.Rescue > 0.f)
		{
			// A quick step from where the foot was to where the cycle wants it, lifted.
			A.Rescue = FMath::Min(1.f, A.Rescue + GetQuickStep(C, Gait) + 1e-3f);
			const FVector From = In.BodyToWorld.InverseTransformPosition(A.Lift) + Sole;
			// Put down, it goes to the ground wherever its step was, and does not rise more than it already is.
			const FVector To = A.bSettling ? OnArc - FVector(0.f, 0.f, Leg.LiftHeight) : OnArc;
			const float Rise = C.Look.StepHeight * Leg.Length;
			const float Lift = A.bSettling ? FMath::Max(0.f, Rise - FMath::Max(0.f, static_cast<float>(From.Z) - C.Ground(From) - C.Ankle)) : Rise;
			Leg.Foot = FMath::Lerp(From, To, Ease(A.Rescue)) + FVector(0.f, 0.f, Lift * FMath::Sin(PI * A.Rescue));
			Leg.bPlanted = false;
			if (A.Rescue >= 1.f)
			{
				A.Rescue = 0.f;
				A.bSettling = false;
				A.World = In.BodyToWorld.TransformPosition(To - Sole);
				A.bPlanted = true;
			}
		}
		else if (Leg.bPlanted)
		{
			if (!A.bValid || !A.bPlanted) { A.World = In.BodyToWorld.TransformPosition(OnArc - Sole); }
			const FVector Held = In.BodyToWorld.InverseTransformPosition(A.World) + Sole;
			// Out of reach, or about to pass under the body to the other side: lift and step rather than slide (counted).
			if (FVector::Dist(Held, Hip) > FootReach || Held.Y * Leg.Side < 0.1f * C.TrunkRadius)
			{
				++Gait.Anchors->Releases;
				A.Lift = A.World;
				A.Rescue = 1e-3f;
				Leg.bPlanted = false;
				Leg.Foot = Held;
			}
			else
			{
				Leg.Foot = Held;
				A.bPlanted = A.bValid = true;
			}
		}
		else if (A.bValid && A.bPlanted && Leg.SwingU > TooLateLift)
		{
			A.Lift = A.World;
			A.Rescue = 1e-3f;
			Leg.Foot = In.BodyToWorld.InverseTransformPosition(A.World) + Sole;
		}
		else
		{
			if (A.bValid && A.bPlanted)
			{
				A.Lift = A.World;
				A.LiftU = FMath::Max(0.f, Leg.SwingU);
			}
			A.bPlanted = false;
			if (A.bValid && Leg.SwingU >= 0.f)
			{
				FVector From = In.BodyToWorld.InverseTransformPosition(A.Lift) + Sole;
				if (FVector::Dist(From, Hip) > FootReach * 1.5f) { From = Hip + (From - Hip).GetClampedToMaxSize(FootReach * 1.5f); }
				const FVector Target = OnArc - FVector(0.f, 0.f, Leg.LiftHeight);
				float Swing = Leg.SwingU, Lift = Leg.LiftHeight;
				if (A.LiftU > LateLift)
				{
					Swing = FMath::Clamp((Leg.SwingU - A.LiftU) / FMath::Max(1.f - A.LiftU, 0.05f), 0.f, 1.f);
					Lift = SwingLift(C, Gait, Swing) * C.Leg * C.Move;
				}
				Leg.Foot = FMath::Lerp(From, Target, Ease(Swing)) + FVector(0.f, 0.f, Lift);
			}
			A.bValid = true;
		}
		if (In.DeltaTime > 0.f) { A.Drawn = In.BodyToWorld.TransformPosition(Leg.Foot - Sole); }
	}

	/** The leg down to its foot: haunch, thigh, shin, foot flat along the walk, and the surfaces it carries. One bone far from the camera. */
	static void DrawLeg(FPoseContext& C, const FLeg& Leg)
	{
		const FEvoSkeletonLook& Look = C.Look;
		FEvoSkeletonPose& Out = C.Out;
		const FVector& Hip = Leg.Hip;
		const FVector ToSole(0.f, 0.f, C.Ankle);
		if (!C.In.bDetail)
		{
			AddBone(Out, Hip, Leg.Foot - ToSole, C.LegRadius * 1.25f, Look.LegShade);
			Out.Marks.Add({ Out.Marks.Num(), Leg.Side, false, Leg.bPlanted, Hip, 0.5f * (Hip + Leg.Foot), Leg.Foot - ToSole, Leg.Length * 1.06f });
			return;
		}
		const float Thigh = C.LegRadius * Look.ThighScale;
		// Haunches and shoulders join the thighs to the trunk (small on many-legged bodies).
		if (Look.Haunches > 0.f)
		{
			const float Mass = Look.Haunches * (Leg.bHind ? 1.1f : 0.85f) * (C.Pairs >= 3 ? 0.6f : 1.f) * Thigh;
			FEvoSkeletonBead& Haunch = Out.Beads.AddDefaulted_GetRef();
			Haunch.Center = Hip + C.TrunkUp * (0.35f * Mass) - C.TrunkSide * (Leg.Side * 0.15f * Mass);
			Haunch.Rotation = FRotationMatrix::MakeFromXZ(C.Axis, C.TrunkUp).ToQuat();
			Haunch.Extent = FVector(1.35f * Mass, 0.95f * Mass, 1.3f * Mass);
			Haunch.Shade = Look.TrunkShade;
			Haunch.Tube = 0.4f;
		}
		// Elbows of front legs point back, knees of hind legs forward, many legs arch like a spider's.
		const float Bone = Leg.Length * 0.53f;
		FVector Knee, End;
		const FVector Pole = SolveTwoBone(Hip, Leg.Foot, Bone, Bone, C.Pairs >= 3 ? C.TrunkSide * Leg.Side + FVector::UpVector : (Leg.bHind ? C.Axis : -C.Axis), 0.1f, 0.999f, Knee, End);
		AddLimb(Out, Hip, Knee, Thigh, Look.LegShade, Pole);
		AddLimb(Out, Knee, End, C.LegRadius * Look.ShinScale, Look.LegShade, Pole);
		Out.Marks.Add({ Out.Marks.Num(), Leg.Side, false, Leg.bPlanted, Hip, Knee, End - ToSole, Bone + Bone });
		// Foot flat on the ground along the walk, toes dipping while it swings.
		FEvoSkeletonBead& Foot = Out.Beads.AddDefaulted_GetRef();
		const FQuat FootRotation = AlongX(FVector(C.Axis.X, C.Axis.Y, 0.f), FVector::UpVector) * FQuat(FVector::RightVector, Leg.Toe);
		Foot.Rotation = FootRotation;
		Foot.Center = End + FootRotation.RotateVector(FVector(C.FootHalf.X * 0.15f, 0.f, -C.FootHalf.Z * 0.4f));
		Foot.Extent = C.FootHalf;
		Foot.Shade = Look.LegShade;
		Foot.Piece = EEvoSkeletonPiece::Foot;
		// Surfaces of a bearing leg (phase 7D): webbed feet spread wide; a membrane runs from the leg back to the flank.
		if (C.B.bLegPlaces)
		{
			const float Webbing = FMath::Clamp(C.B.LegWebbing[Leg.Pair], 0.f, 1.f);
			const float Vane = FMath::Clamp(C.B.LegVane[Leg.Pair], 0.f, 1.f);
			if (Webbing > 0.f) { Foot.Extent.Y *= 1.f + 1.2f * Webbing; }
			if (Vane > 0.f) { AddSheet(Out, Hip, Knee, -C.Axis, Vane * 0.5f * Leg.Length, 0.08f * C.LegRadius, Look.TrunkShade); }
		}
	}
}

void EvoSkeletonLayers::StepLegs(FPoseContext& C)
{
	using namespace EvoSkeletonStepsPrivate;
	const FEvoSkeletonLook& Look = C.Look;
	const FEvoSkeletonInput& In = C.In;
	// Hips spread along the trunk, feet stepping on the ground, knees solved by two-bone IK.
	FGait Gait;
	Gait.Stride = Look.StrideScale * C.Leg * C.Move;
	Gait.Stance = FMath::Clamp(Look.StanceRatio, 0.2f, 0.9f);
	Gait.Splay = C.Leg * (Look.LegSplay + 0.05f * FMath::Max(0, C.Pairs - 2));
	// Contacts kept between frames: only near the camera, and reset when the legs drawn change.
	Gait.Anchors = In.Anchors && In.bDetail && C.SwimMix <= 0.f && In.GlideAmount <= 0.f && In.LeapAmount <= 0.f ? In.Anchors : nullptr;
	if (FEvoFootAnchors* Anchors = Gait.Anchors)
	{
		if (Anchors->Legs != C.Pairs) { Anchors->Reset(); Anchors->Legs = C.Pairs; }
		Gait.CycleStep = Anchors->bHasCycle ? FMath::Clamp(In.Cycle - Anchors->LastCycle, 0.f, 0.5f) : 0.f;
		Gait.bHalted = Anchors->bHasCycle && In.DeltaTime > 0.f && In.Cycle == Anchors->LastCycle;
		Anchors->LastCycle = In.Cycle;
		Anchors->bHasCycle = true;
	}
	for (int32 Pair = 0; Pair < C.Pairs; ++Pair)
	{
		const float X = C.bBiped ? 0.f : C.LegX(Pair);
		FLeg Leg;
		Leg.Pair = Pair;
		Leg.bHind = C.bBiped || X < 0.f;
		// Each leg its own length when the graph gives one (a pair still growing is shorter).
		Leg.Length = C.B.bLegPlaces ? FMath::Max(0.05f, C.B.LegSpan[Pair]) * C.G * Look.LegScale : C.Leg;
		for (const float Side : { 1.f, -1.f })
		{
			const FVector Root = C.bBiped ? C.Hips : C.Center + C.Axis * X;
			Leg.Side = Side;
			Leg.SwingU = -1.f;
			Leg.Hip = Root + C.TrunkSide * (Side * C.TrunkRadius * 0.6f) - C.TrunkUp * (C.TrunkRadius * 0.4f);
			PlaceFoot(C, Gait, Leg);
			if (Gait.Anchors) { KeepContact(C, Gait, Leg); }
			DrawLeg(C, Leg);
		}
	}
}
