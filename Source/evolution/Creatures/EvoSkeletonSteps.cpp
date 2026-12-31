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
	/** Seconds a foot takes to go from where its support left it to where a body that swims, flies or leaps has it, or to another support. */
	static constexpr float LetGoSeconds = 0.12f;
	/** Steeper than this from one frame to the next, and higher than this many girths, what a foot goes to is no longer the same support. */
	static constexpr float OtherSlope = 2.f, OtherStep = 0.15f;
	/** Farther than this under the hip, in leg lengths, the ground is out of reach (a body that stands up along a trunk): the foot hangs, a leg nearly straight below its hip. */
	static constexpr float FarthestGround = 1.25f, Hanging = 0.9f;

	/** What the steps of one body share this frame. */
	struct FGait
	{
		float Stride = 0.f;
		float Stance = 0.6f;
		float Splay = 0.f;
		/** Contacts kept between frames: only near the camera. */
		FEvoFootAnchors* Anchors = nullptr;
		/** On a support that holds the feet: not in the water, in the air or in the foliage. */
		bool bHeld = false;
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
		bool bHangs = false;
	};

	/** Where the leg is in its own step: pairs alternate diagonally (trot, tripod), four pairs or more in a wave, bipeds side by side. */
	static float PhaseOffset(const FEvoPoseContext& C, int32 Pair, float Side)
	{
		const float Other = Side > 0.f ? 0.f : 0.5f;
		return C.bBiped ? Other : C.Pairs <= 3 ? (Pair % 2) * 0.5f + Other : Pair * 0.25f + Other;
	}

	/** Height of a foot along its swing (0..1), in leg lengths. */
	static float SwingLift(const FEvoPoseContext& C, const FGait& Gait, float U)
	{
		return FMath::Max(0.f, Curve(C.Look.Gait.FootLift, Gait.Stance + U * (1.f - Gait.Stance), C.Look.StepHeight * FMath::Sin(PI * U)));
	}

	/** Where the gait wants the foot, whatever it touches: stepping, paddling, spread in a glide, stretched in a leap. */
	static void PlaceFoot(const FEvoPoseContext& C, const FGait& Gait, FLeg& Leg)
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
		if (In.Grip > 0.f) { Foot.Y = FMath::Lerp(static_cast<float>(Foot.Y), Leg.Side * FMath::Min(FMath::Abs(static_cast<float>(Foot.Y)), In.Grip), In.ClimbAmount); }
		const FVector Paddle = Hip + FVector(0.35f * C.Leg * FMath::Sin(2.f * PI * Phase), Leg.Side * Gait.Splay, -0.75f * C.Leg);
		if (C.bSwim)
		{
			Foot = Paddle;
		}
		else
		{
			const float Under = C.Ground(Foot);
			Leg.bHangs = Hip.Z - Under - C.Ankle > FarthestGround * Leg.Length;
			Foot.Z = Leg.bHangs ? Hip.Z - Hanging * Leg.Length + Leg.LiftHeight : Under + Leg.LiftHeight + C.Ankle;
			if (C.SwimMix > 0.f) { Foot = FMath::Lerp(Foot, Paddle, C.SwimMix); }
		}
		if (In.GlideAmount > 0.f)
		{
			// Legs that carry a wing membrane beat with it in powered flight.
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
		Leg.bPlanted = C.SwimMix <= 0.f && In.GlideAmount <= 0.f && In.LeapAmount <= 0.f && !Leg.bHangs && (C.Move <= 0.01f || Phase < Gait.Stance);
	}

	/** A foot left behind goes to its place little by little. */
	static void CatchUp(const FEvoPoseContext& C, FEvoFootAnchors::FFoot& A)
	{
		if (A.Behind.IsZero()) { return; }
		if (A.Behind.IsNearlyZero(1e-3f * C.Leg) && A.BehindRate.IsNearlyZero(1e-2f * C.Leg)) { A.Behind = A.BehindRate = FVector3f::ZeroVector; return; }
		FMath::CriticallyDampedSmoothing(A.Behind, A.BehindRate, FVector3f::ZeroVector, FVector3f::ZeroVector, C.In.DeltaTime, LetGoSeconds);
	}

	/** Share of a quick step done this frame: a fifth of a cycle, but no faster than a foot goes and no longer than a swing; by a body that stopped, the time to settle. */
	static float GetQuickStep(const FEvoPoseContext& C, const FGait& Gait)
	{
		const float Pace = Gait.CycleStep / 0.2f, Dt = C.In.DeltaTime;
		if (Dt <= 0.f) { return Pace; }
		return FMath::Max3(Dt / FMath::Max(C.Look.Motion.SettleSeconds, 0.05f), Gait.CycleStep / (1.f - Gait.Stance), FMath::Min(Pace, Dt / QuickStepSeconds));
	}

	/**
	 * A planted foot stays where it touched down (planet coordinates); a swing leaves from where the foot was and lands on the cycle's target.
	 * Out of reach (tight turn, jump), or left in the air by a body that stops or lands, the foot takes a quick step of its own.
	 */
	static void KeepContact(const FEvoPoseContext& C, const FGait& Gait, FLeg& Leg, FEvoFootAnchors::FFoot& A)
	{
		const FEvoSkeletonInput& In = C.In;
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
		// Swinging fast over the ground, it does not follow its edges; the nearer it is to landing, the more it goes by the ground as it is.
		const float Lowest = Hip.Z - FarthestGround * Leg.Length - C.Ankle;
		const float Under = FMath::Max(C.Ground(OnArc), Lowest);
		const float Level = Leg.SwingU >= 0.f && Leg.SwingU < 1.f ? FMath::Lerp(FMath::Max(C.Relief(OnArc), Lowest), Under, Ease(Leg.SwingU)) : Under;
		const FVector Sole(0.f, 0.f, C.Ankle);
		OnArc.Z = Level + C.Ankle + Leg.LiftHeight;
		// It puts the foot down from where it is.
		auto PutDown = [&A]()
		{
			A.Lift = A.Drawn;
			A.Rescue = 1e-3f;
			A.bSettling = true;
			A.Behind = A.BehindRate = FVector3f::ZeroVector;
		};
		bool bOther = false;
		if (!A.bHeld)
		{
			A.Behind = A.BehindRate = FVector3f::ZeroVector;
			if (A.bDrawn)
			{
				PutDown();
				A.bValid = true;
			}
		}
		else if (In.DeltaTime > 0.f)
		{
			// The bark at last, the edge of a ledge: what it goes to is suddenly somewhere else.
			const FVector Last = In.BodyToWorld.InverseTransformPosition(A.Goal);
			bOther = FMath::Abs(Level - static_cast<float>(Last.Z)) > OtherSlope * FVector::Dist2D(OnArc, Last) + OtherStep * C.G;
		}
		A.bHeld = true;
		A.Goal = In.BodyToWorld.TransformPosition(FVector(OnArc.X, OnArc.Y, Level));
		const bool bThere = !bOther && FMath::Abs(A.Behind.Z) < 0.02f * C.Leg;
		// The body stands still: what is on the ground stays on it, a foot in the air is put down from where it is.
		if (Gait.bHalted && A.bValid)
		{
			if (A.bPlanted && A.Rescue <= 0.f) { Leg.bPlanted = true; }
			else if (!A.bSettling) { PutDown(); }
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
			if (A.Rescue >= 1.f && bThere)
			{
				A.Rescue = 0.f;
				A.bSettling = false;
				A.World = In.BodyToWorld.TransformPosition(To - Sole);
				A.bPlanted = true;
			}
		}
		else if (Leg.bPlanted && !bThere && A.bValid && !A.bPlanted)
		{
			// Time to land, and what it lands on has just changed.
			PutDown();
			Leg.bPlanted = false;
			Leg.Foot = In.BodyToWorld.InverseTransformPosition(A.Drawn) + Sole;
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
		// It goes there from where it was drawn, not at once.
		if (Leg.bPlanted) { A.Behind = A.BehindRate = FVector3f::ZeroVector; }
		else
		{
			if (bOther) { A.Behind = FVector3f(0.f, 0.f, static_cast<float>(In.BodyToWorld.InverseTransformPosition(A.Drawn).Z) + C.Ankle - static_cast<float>(Leg.Foot.Z)); }
			CatchUp(C, A);
			Leg.Foot.Z += A.Behind.Z;
		}
	}

	/** Its support gone (into the water, off the bark, taking off), a foot goes little by little from where it was to where its motion has it. */
	static void LetGo(const FEvoPoseContext& C, FLeg& Leg, FEvoFootAnchors::FFoot& A)
	{
		if (A.bHeld)
		{
			const FVector Drawn = A.Drawn;
			const bool bDrawn = A.bDrawn;
			A = FEvoFootAnchors::FFoot();
			if (bDrawn) { A.Behind = FVector3f(C.In.BodyToWorld.InverseTransformPosition(Drawn) + FVector(0.f, 0.f, C.Ankle) - Leg.Foot); }
		}
		CatchUp(C, A);
		Leg.Foot += FVector(A.Behind);
	}

	/** The leg down to its foot: haunch, thigh, shin, foot flat along the walk, and the surfaces it carries. One bone far from the camera. */
	static void DrawLeg(FEvoPoseContext& C, const FLeg& Leg)
	{
		const FEvoSkeletonLook& Look = C.Look;
		FEvoSkeletonPose& Out = C.Out;
		const FVector& Hip = Leg.Hip;
		const FVector ToSole(0.f, 0.f, C.Ankle);
		if (!C.In.bDetail)
		{
			AddBone(Out, Hip, Leg.Foot - ToSole, C.LegRadius * 1.25f, Look.LegShade);
			Out.Marks.Add({ Out.Marks.Num(), Leg.Side, false, Leg.bPlanted, Hip, 0.5f * (Hip + Leg.Foot), Leg.Foot - ToSole, Leg.Length * 1.06f, AlongX(FVector(C.Axis.X, C.Axis.Y, 0.f), FVector::UpVector), !Leg.bHind });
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
		// Foot flat on the ground along the walk, toes dipping while it swings.
		const FQuat FootRotation = AlongX(FVector(C.Axis.X, C.Axis.Y, 0.f), FVector::UpVector) * FQuat(FVector::RightVector, Leg.Toe);
		Out.Marks.Add({ Out.Marks.Num(), Leg.Side, false, Leg.bPlanted, Hip, Knee, End - ToSole, Bone + Bone, FootRotation, !Leg.bHind });
		FEvoSkeletonBead& Foot = Out.Beads.AddDefaulted_GetRef();
		Foot.Rotation = FootRotation;
		Foot.Center = End + FootRotation.RotateVector(FVector(C.FootHalf.X * 0.15f, 0.f, -C.FootHalf.Z * 0.4f));
		Foot.Extent = C.FootHalf;
		Foot.Shade = Look.LegShade;
		Foot.Piece = EEvoSkeletonPiece::Foot;
		// Surfaces of a bearing leg: webbed feet spread wide; a membrane runs from the leg back to the flank.
		if (C.B.bLegPlaces)
		{
			const float Webbing = FMath::Clamp(C.B.LegWebbing[Leg.Pair], 0.f, 1.f);
			const float Vane = FMath::Clamp(C.B.LegVane[Leg.Pair], 0.f, 1.f);
			if (Webbing > 0.f) { Foot.Extent.Y *= 1.f + 1.2f * Webbing; }
			if (Vane > 0.f) { AddSheet(Out, Hip, Knee, -C.Axis, Vane * 0.5f * Leg.Length, 0.08f * C.LegRadius, Look.TrunkShade); }
		}
	}
}

void EvoSkeletonLayers::StepLegs(FEvoPoseContext& C)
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
	Gait.Anchors = In.bDetail ? In.Anchors : nullptr;
	Gait.bHeld = Gait.Anchors && In.GroundHeight && C.SwimMix <= 0.f && In.GlideAmount <= 0.f && In.LeapAmount <= 0.f;
	if (FEvoFootAnchors* Anchors = Gait.Anchors)
	{
		for (FEvoFootAnchors::FFoot& Foot : Anchors->Feet)
		{
			if (Anchors->Legs != C.Pairs) { Foot = FEvoFootAnchors::FFoot(); }
			// Moved by hand, by a probe: nothing follows little by little.
			else if (In.DeltaTime <= 0.f && !C.IsPaused()) { Foot.Behind = Foot.BehindRate = FVector3f::ZeroVector; }
		}
		Anchors->Legs = C.Pairs;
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
			Leg.bHangs = false;
			Leg.Hip = Root + C.TrunkSide * (Side * C.TrunkRadius * 0.6f) - C.TrunkUp * (C.TrunkRadius * 0.4f);
			PlaceFoot(C, Gait, Leg);
			FEvoFootAnchors::FFoot* Kept = Gait.Anchors ? &Gait.Anchors->Feet[FMath::Min(Pair * 2 + (Side > 0.f ? 0 : 1), 15)] : nullptr;
			if (Kept && Gait.bHeld && !Leg.bHangs) { KeepContact(C, Gait, Leg, *Kept); }
			else if (Kept) { LetGo(C, Leg, *Kept); }
			DrawLeg(C, Leg);
			if (Kept && In.DeltaTime > 0.f)
			{
				// As far as the leg went.
				Kept->Drawn = In.BodyToWorld.TransformPosition(C.Out.Marks.Last().Tip);
				Kept->bDrawn = true;
			}
		}
	}
}
