// Evolution — springs of the bodies: easing from one thing to the next, head first and tail last in a turn.

#include "Creatures/EvoCreatureMotion.h"

namespace EvoMotionPrivate
{
	/** Closer than this to its target and as slow, a spring has arrived: most animals of a frame cost nothing. */
	static constexpr float Arrived = 1e-3f;

	/** Follows an amount without passing it (critically damped); at once when it has no time to take. */
	static float Follow(FEvoSpring& Spring, float Target, float Seconds, float DeltaTime)
	{
		if (Seconds <= 0.f || (FMath::Abs(Target - Spring.Value) < Arrived && FMath::Abs(Spring.Rate) < Arrived)) { Spring.Set(Target); }
		else { FMath::CriticallyDampedSmoothing(Spring.Value, Spring.Rate, Target, 0.f, DeltaTime, Seconds); }
		return Spring.Value;
	}

	static float Amount(FEvoSpring& Spring, float Target, float Seconds, float DeltaTime) { return FMath::Clamp(Follow(Spring, Target, Seconds, DeltaTime), 0.f, 1.f); }
}

float EvoMotion::Turn(FVector& Forward, const FVector& Wanted, const FVector& Up, float Seconds, float MaxRate, float DeltaTime, float& Rate, float& OutToTurn)
{
	OutToTurn = 0.f;
	const FVector From = (Forward - Up * (Forward | Up)).GetSafeNormal();
	if (From.IsNearlyZero())
	{
		Forward = Wanted;
		Rate = 0.f;
		return 0.f;
	}
	const FVector Right = Up ^ From;
	const float ToTurn = static_cast<float>(FMath::Atan2(Right | Wanted, From | Wanted));
	float Turned = ToTurn;
	if (Seconds > 0.f && (FMath::Abs(ToTurn) >= EvoMotionPrivate::Arrived || FMath::Abs(Rate) >= EvoMotionPrivate::Arrived))
	{
		Turned = 0.f;
		FMath::CriticallyDampedSmoothing(Turned, Rate, ToTurn, 0.f, DeltaTime, Seconds);
		if (MaxRate > 0.f)
		{
			Turned = FMath::Clamp(Turned, -MaxRate * DeltaTime, MaxRate * DeltaTime);
			Rate = FMath::Clamp(Rate, -MaxRate, MaxRate);
		}
	}
	else { Rate = 0.f; }
	Forward = From * FMath::Cos(Turned) + Right * FMath::Sin(Turned);
	OutToTurn = ToTurn - Turned;
	return Turned;
}

void EvoMotion::Advance(const FEvoMotionLook& Look, const FEvoMotionInput& In, FEvoMotionState& State, FEvoPoseAmounts& OutAmounts, FEvoBodySway& OutSway)
{
	using namespace EvoMotionPrivate;
	OutSway = FEvoBodySway();
	const bool bAtOnce = In.bSnap || !State.bSeen;
	const float Dt = In.DeltaTime;
	auto Seconds = [bAtOnce](float Wanted) { return bAtOnce ? 0.f : Wanted; };
	OutAmounts.Walk = Amount(State.Walk, In.Now.Walk, In.bOnPath ? 0.f : Seconds(Look.WalkSeconds), Dt);
	OutAmounts.Swim = Amount(State.Swim, In.Now.Swim, In.bOnPath ? 0.f : Seconds(Look.SwimSeconds), Dt);
	OutAmounts.Eat = Amount(State.Eat, In.Now.Eat, Seconds(Look.EatSeconds), Dt);
	OutAmounts.Alert = Amount(State.Alert, In.Now.Alert, Seconds(Look.AlertSeconds), Dt);
	OutAmounts.Reach = Amount(State.Reach, In.Now.Reach, Seconds(Look.LimbSeconds), Dt);
	OutAmounts.Hold = Amount(State.Hold, In.Now.Hold, Seconds(Look.LimbSeconds), Dt);
	OutAmounts.Wrestle = Amount(State.Wrestle, In.Now.Wrestle, Seconds(Look.LimbSeconds), Dt);
	State.bSeen = true;
	if (bAtOnce)
	{
		State.Head.Set(0.f);
		State.Tail.Set(0.f);
		return;
	}

	// Setting off lifts the nose and stopping dips it: the speed of the steps' own easing, which is highest in the middle of the change. At its
	// fastest a critically damped spring covers 2 / e of its way per smoothing time.
	const float SettingOff = State.Walk.Rate * Look.WalkSeconds * 1.36f;
	OutSway.Pitch = FMath::DegreesToRadians(Look.StartPitch) * FMath::Clamp(SettingOff, -1.f, 1.f);
	OutSway.Roll = FMath::DegreesToRadians(Look.TurnLean) * FMath::Clamp(In.TurnPerCycle, -2.f, 2.f) * OutAmounts.Walk;

	// The head already looks along part of the turn to come. The tail stays behind in the turn, then swings back past the body.
	const float Bend = FMath::Max(Look.MaxBend, 0.f);
	OutSway.Head = Follow(State.Head, FMath::Clamp(In.ToTurn * Look.HeadLead, -Bend, Bend), Look.HeadSeconds, Dt);
	State.Tail.Value += In.Turned * Look.TailDrag;
	if (Look.TailRate <= 0.f || (FMath::Abs(State.Tail.Value) < Arrived && FMath::Abs(State.Tail.Rate) < Arrived)) { State.Tail.Set(0.f); }
	else { FMath::SpringDamper(State.Tail.Value, State.Tail.Rate, 0.f, 0.f, Dt, Look.TailRate, Look.TailDamping); }
	// The further it is left behind, the more it stiffens: it never gets to Bend.
	OutSway.Tail = Bend > 0.f ? State.Tail.Value * FMath::InvSqrt(1.f + FMath::Square(State.Tail.Value / Bend)) : 0.f;
}
