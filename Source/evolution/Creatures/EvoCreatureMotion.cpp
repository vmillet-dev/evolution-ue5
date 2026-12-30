// Evolution — springs of the bodies: easing from one thing to the next, head first and tail last in a turn.

#include "Creatures/EvoCreatureMotion.h"

namespace EvoMotionPrivate
{
	/** Closer than this to its target and as slow, a spring has arrived: most animals of a frame cost nothing. */
	static constexpr float Arrived = 1e-3f;

	/** Faster than this (radians per second), a path does not turn a body: it asks for another stance at once. */
	static constexpr float AtOnce = 20.f;

	/** Follows an amount without passing it (critically damped); at once when it has no time to take. */
	static float Follow(FEvoSpring& Spring, float Target, float Seconds, float DeltaTime)
	{
		if (Seconds <= 0.f || (FMath::Abs(Target - Spring.Value) < Arrived && FMath::Abs(Spring.Rate) < Arrived)) { Spring.Set(Target); }
		else { FMath::CriticallyDampedSmoothing(Spring.Value, Spring.Rate, Target, 0.f, DeltaTime, Seconds); }
		return Spring.Value;
	}

	static float Amount(FEvoSpring& Spring, float Target, float Seconds, float DeltaTime) { return FMath::Clamp(Follow(Spring, Target, Seconds, DeltaTime), 0.f, 1.f); }
}

FVector EvoMotion::Carry(const FVector& Drawn, const FVector& Place, bool bOnPath, float Seconds, float DeltaTime, FEvoCarriage& Carriage)
{
	FVector Out = Drawn;
	if (DeltaTime > 0.f)
	{
		// On a path it keeps up with its place; otherwise it stays that long behind, and never goes past a place where the animal stops.
		const FVector Pace = bOnPath ? (Place - Carriage.Followed) / DeltaTime : FVector::ZeroVector;
		FVector Behind = Drawn - (bOnPath ? Carriage.Followed : Place);
		FEvoSpring::Chase(Behind, Carriage.Rate, Pace, DeltaTime, Seconds);
		Out = Place + Behind;
	}
	Carriage.Followed = Place;
	return Out;
}

void EvoMotion::Stand(FVector& Forward, FVector& Up, bool bOnPath, float Seconds, float MaxRate, float DeltaTime, FEvoBearing& Bearing)
{
	const FVector WantedForward = Forward, WantedUp = Up;
	if ((bOnPath || Bearing.bFollows) && Seconds > 0.f && DeltaTime > 0.f)
	{
		auto Turned = [](const FVector& X, const FVector& Z) { return FRotationMatrix::MakeFromXZ(X, Z).ToQuat(); };
		auto Between = [](const FQuat& From, const FQuat& To) { FQuat Q = To * From.Inverse(); Q.EnforceShortestArcWith(FQuat::Identity); return Q.ToRotationVector(); };
		const FQuat Wanted = Turned(Forward, Up), Before = Turned(Bearing.WantedForward, Bearing.WantedUp);
		// It keeps up with the path as it turns, unless it turns at once: where it starts, and where it ends.
		FVector Pace = Between(Before, Wanted) / DeltaTime;
		const bool bSame = bOnPath && Bearing.bFollows && Pace.SizeSquared() < FMath::Square(EvoMotionPrivate::AtOnce);
		if (!bSame) { Pace = FVector::ZeroVector; }
		FVector Off = Between(bSame ? Before : Wanted, Turned(Bearing.Forward, Bearing.Up));
		// Pulled as in Turn: gently up to MaxRate, and no faster.
		const float Left = static_cast<float>(Off.Size()), Pull = MaxRate > 0.f ? FMath::Min(Left, MaxRate * Seconds) : Left;
		const FVector Rest = Off * (1.f - Pull / FMath::Max(Left, UE_SMALL_NUMBER));
		Off -= Rest;
		FEvoSpring::Chase(Off, Bearing.Rate, Pace, DeltaTime, Seconds);
		Off += Rest;
		Bearing.bFollows = bOnPath || Off.Size() > EvoMotionPrivate::Arrived || Bearing.Rate.Size() > EvoMotionPrivate::Arrived;
		const FQuat Out = FQuat::MakeFromRotationVector(Off) * Wanted;
		Forward = Out.GetAxisX();
		Up = Out.GetAxisZ();
	}
	else if (!Bearing.bFollows) { Bearing.Rate = FVector::ZeroVector; }
	Bearing.Forward = Forward;
	Bearing.Up = Up;
	Bearing.WantedForward = WantedForward;
	Bearing.WantedUp = WantedUp;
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
		// Pulled by an angle no larger than this, the spring never goes faster than MaxRate: it gets to it without a jerk, where a limit on the speed would be hit at once.
		const float Pull = MaxRate > 0.f ? FMath::Min(FMath::Abs(ToTurn), MaxRate * Seconds) : FMath::Abs(ToTurn);
		FMath::CriticallyDampedSmoothing(Turned, Rate, FMath::Sign(ToTurn) * Pull, 0.f, DeltaTime, Seconds);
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
	OutAmounts.Walk = Amount(State.Walk, In.Now.Walk, Seconds(Look.WalkSeconds), Dt);
	OutAmounts.Swim = Amount(State.Swim, In.Now.Swim, In.bOnPath ? 0.f : Seconds(Look.SwimSeconds), Dt);
	OutAmounts.Eat = Amount(State.Eat, In.Now.Eat, Seconds(Look.EatSeconds), Dt);
	OutAmounts.Alert = Amount(State.Alert, In.Now.Alert, Seconds(Look.AlertSeconds), Dt);
	OutAmounts.Reach = Amount(State.Reach, In.Now.Reach, Seconds(Look.LimbSeconds), Dt);
	OutAmounts.Hold = Amount(State.Hold, In.Now.Hold, Seconds(Look.LimbSeconds), Dt);
	OutAmounts.Wrestle = Amount(State.Wrestle, In.Now.Wrestle, Seconds(Look.LimbSeconds), Dt);
	OutAmounts.Climb = Amount(State.Climb, In.Now.Climb, Seconds(Look.LimbSeconds), Dt);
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
