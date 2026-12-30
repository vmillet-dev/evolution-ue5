// Evolution — moves between habitat layers as they are drawn.

#include "Creatures/EvoLayerMoves.h"
#include "Core/EvoTypes.h"

namespace EvoLayerMovesPrivate
{
	/** Direction projected on the plane of Up, or Fallback when it is (nearly) along Up. */
	static FVector Flat(const FVector& Dir, const FVector& Up, const FVector& Fallback)
	{
		const FVector Out = Dir - Up * (Dir | Up);
		return Out.SizeSquared() > 1e-8 ? Out.GetSafeNormal() : Fallback;
	}

	/** A direction of travel with its slope bounded (bodies do not fly or swim straight up). */
	static FVector Pitched(const FVector& Dir, const FVector& Up, const FVector& Fallback, float MaxPitch)
	{
		const FVector Across = Flat(Dir, Up, Fallback);
		const float Pitch = FMath::Clamp(FMath::Atan2(Dir | Up, (Dir - Up * (Dir | Up)).Size()), -MaxPitch, MaxPitch);
		return Across * FMath::Cos(Pitch) + Up * FMath::Sin(Pitch);
	}

	static float Ease(float X) { X = FMath::Clamp(X, 0.f, 1.f); return X * X * (3.f - 2.f * X); }

	/** From one heading to another around Up, by the short way, where a straight blend of two opposite ones would flip. Never further than MostTurned. */
	static FVector Swing(const FVector& From, const FVector& To, const FVector& Up, float Alpha, float MostTurned = PI)
	{
		const float Angle = static_cast<float>(FMath::Atan2((From ^ To) | Up, From | To));
		return FQuat(Up, FMath::Clamp(Angle, -MostTurned, MostTurned) * Alpha).RotateVector(From);
	}

	/** The simulation goes along a move at one pace from its first instant to its last; a body sets off and slows down over this share of it at each end. */
	static constexpr float SetOff = 0.15f;
	static float Ramp(float T)
	{
		const float Pace = 1.f / (1.f - SetOff);
		if (T < SetOff) { return Pace * T * T / (2.f * SetOff); }
		return T > 1.f - SetOff ? 1.f - Pace * FMath::Square(1.f - T) / (2.f * SetOff) : Pace * (T - 0.5f * SetOff);
	}
}

float FEvoLayerSupport::HeightAt(const FTransform& BodyToWorld, const FVector& Local, float Ceiling, float Miss) const
{
	const FVector From = BodyToWorld.TransformPosition(FVector(Local.X, Local.Y, Ceiling));
	const FVector Down = -BodyToWorld.GetRotation().GetAxisZ();
	double Best = TNumericLimits<double>::Max();
	if (bPlane)
	{
		const double Above = (From - PlanePoint) | PlaneNormal;
		const double Rate = Down | PlaneNormal;
		if (Above <= 0.0) { Best = 0.0; }
		else if (Rate < -1e-4) { Best = FMath::Min(Best, -Above / Rate); }
	}
	if (bTrunk && TrunkRadius > 0.f)
	{
		const FVector W = From - TrunkBase;
		const double Along = W | TrunkDir;
		const FVector Wp = W - TrunkDir * Along;
		const FVector Dp = Down - TrunkDir * (Down | TrunkDir);
		const double C = Wp.SizeSquared() - FMath::Square(static_cast<double>(TrunkRadius));
		if (C <= 0.0 && Along >= 0.0 && Along <= TrunkLength)
		{
			Best = 0.0;
		}
		else
		{
			const double A = Dp.SizeSquared(), B = 2.0 * (Wp | Dp);
			const double Disc = B * B - 4.0 * A * C;
			if (A > 1e-10 && Disc >= 0.0)
			{
				const double T = (-B - FMath::Sqrt(Disc)) / (2.0 * A);
				const double At = Along + T * (Down | TrunkDir);
				if (T >= 0.0 && At >= 0.0 && At <= TrunkLength) { Best = FMath::Min(Best, T); }
			}
		}
	}
	return Best < TNumericLimits<double>::Max() ? static_cast<float>(Ceiling - Best) : Miss;
}

float FEvoLayerSupport::Clearance(const FVector& World) const
{
	float Out = UE_BIG_NUMBER;
	if (bPlane) { Out = FMath::Min(Out, static_cast<float>((World - PlanePoint) | PlaneNormal)); }
	if (bTrunk && TrunkRadius > 0.f)
	{
		const FVector W = World - TrunkBase;
		const double Along = W | TrunkDir;
		if (Along >= 0.0 && Along <= TrunkLength) { Out = FMath::Min(Out, static_cast<float>((W - TrunkDir * Along).Size()) - TrunkRadius); }
	}
	return Out;
}

FVector FEvoLayerSupport::PushOut(const FVector& World, float Radius) const
{
	FVector P = World;
	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		if (bPlane)
		{
			const float Above = static_cast<float>((P - PlanePoint) | PlaneNormal) - Radius;
			if (Above < 0.f) { P -= PlaneNormal * Above; }
		}
		if (bTrunk && TrunkRadius > 0.f)
		{
			const FVector W = P - TrunkBase;
			const double Along = W | TrunkDir;
			if (Along >= 0.0 && Along <= TrunkLength)
			{
				const FVector Across = W - TrunkDir * Along;
				const float Distance = static_cast<float>(Across.Size());
				if (Distance < TrunkRadius + Radius)
				{
					const FVector Away = Distance > 1e-4f ? Across / Distance : FVector(TrunkDir.Z, TrunkDir.X, TrunkDir.Y);
					P += Away * (TrunkRadius + Radius - Distance);
				}
			}
		}
	}
	return P;
}

EEvoLayerMove EvoLayerMoves::Classify(uint8 From, uint8 To, bool bSameCell, bool bGliding, bool& bOutReverse)
{
	using L = EEvoHabitatLayer;
	bOutReverse = false;
	if (bGliding) { return EEvoLayerMove::None; }
	const L A = static_cast<L>(From), B = static_cast<L>(To);
	if (A == B) { return A == L::Canopy && !bSameCell ? EEvoLayerMove::Branch : EEvoLayerMove::None; }
	auto Floor = [](L X) { return X == L::Ground || X == L::Understory; };
	if (B == L::Canopy && Floor(A)) { return EEvoLayerMove::Climb; }
	if (A == L::Canopy && Floor(B)) { bOutReverse = true; return EEvoLayerMove::Climb; }
	if (B == L::Burrow) { return EEvoLayerMove::Dig; }
	if (A == L::Burrow) { bOutReverse = true; return EEvoLayerMove::Dig; }
	if (B == L::Air) { return EEvoLayerMove::Flight; }
	if (A == L::Air) { bOutReverse = true; return EEvoLayerMove::Flight; }
	if (A == L::Water && B == L::Seabed) { return EEvoLayerMove::Dive; }
	if (A == L::Seabed && B == L::Water) { bOutReverse = true; return EEvoLayerMove::Dive; }
	if (B == L::Water && Floor(A)) { return EEvoLayerMove::Shore; }
	if (A == L::Water && Floor(B)) { bOutReverse = true; return EEvoLayerMove::Shore; }
	return EEvoLayerMove::None;
}

const TCHAR* EvoLayerMoves::GetName(EEvoLayerMove Kind)
{
	switch (Kind)
	{
	case EEvoLayerMove::Climb: return TEXT("climb");
	case EEvoLayerMove::Branch: return TEXT("branch");
	case EEvoLayerMove::Dig: return TEXT("dig");
	case EEvoLayerMove::Flight: return TEXT("flight");
	case EEvoLayerMove::Dive: return TEXT("dive");
	case EEvoLayerMove::Shore: return TEXT("shore");
	default: return TEXT("none");
	}
}

void EvoLayerMoves::Solve(const FEvoLayerMoveInput& In, FEvoLayerMovePose& Out)
{
	using namespace EvoLayerMovesPrivate;
	Out = FEvoLayerMovePose();
	// The forward path runs from the lower layer to the upper one (ground to crown, surface to burrow...); a reversed move
	// runs it backwards, facing the way it goes.
	const float T = Ramp(FMath::Clamp(In.bReverse ? 1.f - In.Progress : In.Progress, 0.f, 1.f));
	const FVector From = In.bReverse ? In.End : In.Start;
	const FVector To = In.bReverse ? In.Start : In.End;
	const FVector Heading = In.bReverse ? -In.Heading : In.Heading;
	const float Length = FMath::Max(In.BodyLength, 1e-3f);
	FVector Forward = Heading, Up = In.UpAt(From);

	switch (In.Kind)
	{
	case EEvoLayerMove::Climb:
	{
		// To the foot of the trunk, a concave turn onto the bark, up the bark, a convex turn over the top, into the crown.
		const FVector Base = In.TreeBase;
		FVector Axis = In.TreeTop - Base;
		const float Height = FMath::Max(static_cast<float>(Axis.Size()), 1e-3f);
		Axis = Axis.SizeSquared() > 1e-8 ? Axis / Height : In.UpAt(Base);
		const float Radius = FMath::Max(In.TrunkRadius, 0.01f * Length);
		FVector Out_ = From - Base;
		Out_ -= Axis * (Out_ | Axis);
		const FVector Side = Out_.SizeSquared() > 1e-8 ? Out_.GetSafeNormal() : -Flat(Heading, Axis, FVector::ForwardVector);
		// Rearing up at the foot of the trunk like a ladder sliding down a wall: the hind feet on the ground, the fore feet on
		// the bark, the body along the chord between them, which stays above the corner. Its middle runs on a quarter circle
		// around the corner, of the radius from the hips to the front of the body.
		const FEvoLayerMoveLook& Look = In.Look;
		const float Rho = FMath::Max(In.FrontReach, 0.25f * Length) + Look.RearUpMargin * Length, Rho2 = FMath::Max(1.2f * Radius, Look.OverTopRadius * Length);
		const FVector Foot = Base + Side * Radius;
		const FVector Corner = Foot + Side * Rho;
		const float Top = FMath::Max(Rho + 0.05f * Length, static_cast<float>((To - Base) | Axis) - Rho2);
		const FVector C2 = Base + Axis * Top + Side * (Radius - Rho2);
		const FVector Over = C2 + Axis * Rho2;
		const float L1 = FVector::Dist(From, Corner), L2 = 0.5f * PI * Rho, L3 = Top - Rho, L4 = 0.5f * PI * Rho2, L5 = FVector::Dist(Over, To);
		float S = T * (L1 + L2 + L3 + L4 + L5);
		Out.Support.bPlane = true;
		Out.Support.PlanePoint = Base;
		Out.Support.PlaneNormal = In.UpAt(Base);
		Out.Support.bTrunk = true;
		Out.Support.TrunkBase = Base - Axis * Radius;
		Out.Support.TrunkDir = Axis;
		Out.Support.TrunkRadius = Radius;
		Out.Support.TrunkLength = Top + Rho2 + Radius;
		if (S < L1)
		{
			Out.Stage = 1;
			Out.Origin = FMath::Lerp(From, Corner, L1 > 0.f ? S / L1 : 1.f);
			// A tree that leans is met the way it stands.
			Up = FMath::Lerp(In.UpAt(Out.Origin), Axis, Ease(L1 > 0.f ? S / L1 : 1.f)).GetSafeNormal();
			Forward = Flat(-Side, Up, Heading);
			// Turning from the heading it had towards the trunk over the first steps (not when coming down: it walks off).
			if (!In.bReverse) { Forward = Swing(Flat(Heading, Up, Forward), Forward, Up, Ease(S / FMath::Max(FMath::Min(0.8f * Length, L1), 1e-3f))); }
			Out.bRelief = true;
			Out.Support = FEvoLayerSupport();
			break;
		}
		S -= L1;
		if (S < L2)
		{
			Out.Stage = 2;
			const float A = S / Rho;
			Up = Axis * FMath::Cos(A) + Side * FMath::Sin(A);
			Forward = Axis * FMath::Sin(A) - Side * FMath::Cos(A);
			Out.Origin = Foot + (Side * FMath::Cos(A) + Axis * FMath::Sin(A)) * Rho;
			break;
		}
		S -= L2;
		if (S < L3)
		{
			Out.Stage = 3;
			Out.Origin = Base + Axis * (Rho + S) + Side * Radius;
			Forward = Axis;
			Up = Side;
			Out.Grip = In.Look.BarkGrip * Radius;
			break;
		}
		S -= L3;
		if (S < L4)
		{
			// Over the top into the foliage: the feet follow their cycle (no bark under them any more).
			Out.Stage = 4;
			const float A = S / Rho2;
			Up = Side * FMath::Cos(A) + Axis * FMath::Sin(A);
			Forward = Axis * FMath::Cos(A) - Side * FMath::Sin(A);
			Out.Origin = C2 + Up * Rho2;
			Out.Support = FEvoLayerSupport();
			break;
		}
		S -= L4;
		Out.Stage = 5;
		// It leaves the top the way it came over it, and bends towards its place.
		const float In5 = L5 > 0.f ? FMath::Clamp(S / L5, 0.f, 1.f) : 1.f;
		Out.Origin = FMath::Lerp(FMath::Lerp(Over, Over - Side * (0.5f * L5), In5), FMath::Lerp(Over - Side * (0.5f * L5), To, In5), In5);
		Up = FMath::Lerp(Axis, In.UpAt(Out.Origin), Ease(In5)).GetSafeNormal();
		// In the foliage it settles sideways or backwards rather than spin around.
		const FVector Ahead = Flat(-Side, Up, Forward);
		Forward = Swing(Ahead, Flat(To - Over, Up, Ahead), Up, Ease(In5), 0.15f * PI);
		Out.Support = FEvoLayerSupport();
		break;
	}
	case EEvoLayerMove::Branch:
	{
		// Along the branch, a leap over the gap, along the next branch.
		const float Gap = FVector::Dist(From, To);
		const FVector Mid = FMath::Lerp(From, To, T);
		Up = In.UpAt(Mid);
		const float Arc = In.Look.LeapArc * Gap;
		Out.Origin = Mid + Up * (Arc * 4.f * T * (1.f - T));
		Forward = Pitched(((To - From) + Up * (Arc * 4.f * (1.f - 2.f * T))).GetSafeNormal(), Up, Heading, 0.6f);
		const FVector2D Window = In.Look.LeapWindow;
		const float Rise = FMath::Max(0.05f, 0.25f * (Window.Y - Window.X));
		Out.Leap = Ease((T - Window.X) / Rise) * (1.f - Ease((T - Window.Y + Rise) / Rise));
		Out.Walk = 1.f - Out.Leap;
		Out.Stage = Out.Leap > 0.5f ? 2 : 1;
		break;
	}
	case EEvoLayerMove::Dig:
	{
		// Nose down into the ground and the body after it; reversed, out nose first.
		const FVector Up0 = In.UpAt(From);
		const FVector F0 = Flat(Heading, Up0, FVector::ForwardVector);
		const float Bump = FMath::Sin(PI * T);
		const float Pitch = -FMath::DegreesToRadians(In.Look.DigPitchDegrees) * Bump;
		Out.Origin = FMath::Lerp(From, To, T) - Up0 * (In.Look.DigDepth * In.BodyHeight * Bump) + F0 * (In.Look.DigReach * Length * Bump);
		Forward = F0 * FMath::Cos(Pitch) + Up0 * FMath::Sin(Pitch);
		Up = Up0 * FMath::Cos(Pitch) - F0 * FMath::Sin(Pitch);
		Out.Stage = T < 0.5f ? 1 : 2;
		break;
	}
	case EEvoLayerMove::Flight:
	case EEvoLayerMove::Dive:
	{
		// A rising (or descending) turn that starts and ends where the layers put the body, along its heading.
		const bool bFlight = In.Kind == EEvoLayerMove::Flight;
		const FVector Up0 = In.UpAt(From);
		const FVector F0 = Flat(Heading, Up0, FVector::ForwardVector);
		const FVector S0 = (Up0 ^ F0).GetSafeNormal();
		const FEvoLayerMoveLook& Look = In.Look;
		// Going somewhere, it curves from the heading it has towards the place; it only circles to rise or go down where it is.
		const FVector Away = Flat(To - From, Up0, FVector::ZeroVector) * (To - From - Up0 * ((To - From) | Up0)).Size();
		const float Circle = (bFlight ? Look.FlightTurn : Look.DiveTurn) * Length, Far = static_cast<float>(Away.Size());
		const float Goes = Ease(Far / FMath::Max(3.f * Circle, 1e-3f)), Turn = Circle * (1.f - Goes);
		const float Settle = FMath::Max(Look.DiveSettle, 0.01f), Swimming = 1.f - Ease((T - (1.f - Settle)) / Settle);
		const float A = 2.f * PI * T;
		const FVector Offset = (F0 * FMath::Sin(A) + S0 * (1.f - FMath::Cos(A))) * Turn;
		// Going away, it leaves with the heading it had (at the end of the path that is run backwards).
		const FVector Bend = F0 * (0.8f * Far * Goes * (In.bReverse ? -1.f : 1.f));
		const float Bent = In.bReverse ? T * T * (1.f - T) : T * FMath::Square(1.f - T);
		// Rising and settling gently: the climb (or descent) eases in and out, so the body levels off at both ends.
		const float Rise = Ease(T);
		Out.Origin = FMath::Lerp(From, To, Rise) + Offset + Bend * Bent;
		Up = In.UpAt(Out.Origin);
		// Under water the body stays off the floor while it still swims (its float sink would bury it).
		if (!bFlight) { Out.Origin += Up * (Look.DiveClearance * In.BodyHeight * Ease(T / (1.f - Settle)) * Swimming); }
		// It has no speed at the very ends, but still a way to face.
		const float V = FMath::Clamp(T, 0.002f, 0.998f);
		const FVector Velocity = (To - From) * (6.f * V * (1.f - V)) + (F0 * FMath::Cos(A) + S0 * FMath::Sin(A)) * (2.f * PI * Turn)
			+ Bend * (In.bReverse ? V * (2.f - 3.f * V) : (1.f - V) * (1.f - 3.f * V));
		// Level again before touching the sea floor (a tilted body would bury its nose, its tail or a flank).
		const float Level = bFlight ? 1.f : 1.f - Ease((T - (0.75f - Settle)) / 0.25f);
		const float Ends = Turn > 0.f ? FMath::Lerp(1.f, Ease(FMath::Min(T, 1.f - T) / 0.2f), Goes) : Ease(FMath::Min(T, 1.f - T) / 0.2f);
		Forward = Pitched(Velocity.GetSafeNormal(), Up, F0, FMath::DegreesToRadians(bFlight ? Look.FlightPitchDegrees : Look.DivePitchDegrees * Level) * Ends);
		// Banked into the turn.
		const FVector Inward = Flat(S0 * Turn - Offset, Forward, S0);
		Up = (Up + Inward * (FMath::Tan(FMath::DegreesToRadians(Look.BankDegrees)) * FMath::Sin(PI * T) * Level * (1.f - Goes))).GetSafeNormal();
		if (bFlight)
		{
			// Off the ground from the first instant to the last, however fast it goes there: no step to take, even with its wings folded.
			Out.Glide = Ease(T / FMath::Max(Look.WingsOpen, 0.01f));
			Out.Walk = 0.f;
		}
		else
		{
			// Settling on the sea floor over the last strokes.
			Out.Swim = Swimming;
			Out.bRelief = Out.Swim < 1.f;
			Out.bUnderWater = true;
		}
		Out.Stage = T < 0.5f ? 1 : 2;
		break;
	}
	case EEvoLayerMove::Shore:
	{
		// Wading on the bottom (the body follows the relief under the line to the surface), then floating as the water
		// deepens: the skeleton fades the relief out as the swim comes in.
		Out.Origin = FMath::Lerp(From, To, T);
		const FVector2D Wade = In.Look.WadeWindow;
		Out.Swim = Ease((T - Wade.X) / FMath::Max(Wade.Y - Wade.X, 0.01f));
		Up = In.UpAt(Out.Origin);
		Forward = Flat(To - From, Up, Heading);
		Out.bRelief = Out.Swim < 1.f;
		Out.bUnderWater = true;
		Out.Stage = Out.Swim < 0.5f ? 1 : 2;
		break;
	}
	default:
		Out.Origin = FMath::Lerp(In.Start, In.End, In.Progress);
		Out.bRelief = true;
		break;
	}
	if (In.bReverse) { Forward = -Forward; }
	Out.Kind = In.Kind;
	Out.Forward = Forward.GetSafeNormal();
	if (Out.Forward.IsNearlyZero()) { Out.Forward = Flat(In.Heading, Up, FVector::ForwardVector); }
	Out.Up = (Up - Out.Forward * (Up | Out.Forward)).GetSafeNormal();
	if (Out.Up.IsNearlyZero()) { Out.Up = In.UpAt(Out.Origin); }
}
