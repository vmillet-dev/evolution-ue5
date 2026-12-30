// Evolution — the pose of an animal, from what the simulation says it is doing.

#include "Creatures/EvoCreaturePose.h"
#include "Creatures/EvoCreatureLook.h"
#include "Ecology/EvoFoodResource.h"
#include "Simulation/EvoCreatureTypes.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationConfig.h"

namespace EvoPosesPrivate
{
	bool IsIn(const FEvoCreature& Creature, EEvoHabitatLayer Layer)
	{
		return Creature.Layer == static_cast<uint8>(Layer);
	}

	/** An animal being posed. Each step fills its part of the pose, and reads what those before it have written. */
	struct FPoser
	{
		const FEvoPoseFrame& Frame;
		const FEvoCreature& Creature;
		const FEvoCreatureLook& Look;
		const UEvoCreatureVisualSet& Set;
		FEvoCreatureMemory& Memory;
		FEvoCreaturePose& Pose;
		FEvoPoseNeeds& Needs;

		const bool bWalking;
		const bool bGliding;
		const float MoveRate;
		const float Progress;
		/** Turn of this frame around the local up (+ to the right), and what is left of it. */
		float Turned = 0.f;
		float ToTurn = 0.f;
		bool bLayerMove = false;
		/** In the arms of another. */
		const bool bCarried;
		/** Somewhere else since the last frame; drawn on its way to where the simulation has it. */
		bool bJumped = false;
		bool bDrifting = false;

		FPoser(const FEvoPoseFrame& InFrame, const FEvoCreature& InCreature, const FEvoCreatureLook& InLook, FEvoCreatureMemory& InMemory, FEvoCreaturePose& OutPose, FEvoPoseNeeds& OutNeeds)
			: Frame(InFrame), Creature(InCreature), Look(InLook), Set(*InLook.Set), Memory(InMemory), Pose(OutPose), Needs(OutNeeds)
			, bWalking(InCreature.TargetCell != INDEX_NONE), bGliding(InCreature.State == EEvoCreatureState::Gliding)
			, MoveRate(bWalking ? InFrame.Simulation->GetCreatureMoveRate(InCreature) : 0.f)
			, Progress(bWalking ? FMath::Min(1.f, InCreature.MoveProgress + MoveRate * InFrame.StepDt * InFrame.Alpha) : 0.f)
			, bCarried(InCreature.CarrierId != INDEX_NONE)
		{
		}

		float GetScale() const { return Look.GetScale(Creature.Genome, Pose.Growth, Pose.Fade, Frame.Placement.Spacing); }
		void DropAnchors()
		{
			if (Memory.bAnchors)
			{
				Needs.bDropAnchors = true;
				Memory.bAnchors = false;
			}
		}

		void Stand();
		void ShowActivity();
		void ReachAndHold();
		void ChangeLayer();
		void LieInArms(const FEvoCreatureMemory& Carrier);
		void Follow();
		void Step();
		void Ease();
		void ShowHeat();
	};

	/** What the springs of an animal show of each thing it does. */
	void ShowMotion(const FEvoPoseAmounts& Shown, FEvoCreatureMemory& Memory, FEvoCreaturePose& Pose)
	{
		Pose.WalkAmount = Shown.Walk;
		Pose.EatAmount = Shown.Eat;
		Pose.SwimAmount = Shown.Swim;
		Pose.AlertAmount = Shown.Alert;
		Pose.ReachAmount = Shown.Reach;
		Pose.HoldAmount = Shown.Hold;
		Pose.WrestleAmount = Shown.Wrestle;
		// Letting go of a trunk, it still holds the one it leaves.
		Pose.ClimbAmount = Shown.Climb;
		if (Pose.Grip > 0.f)
		{
			Memory.Grip = Pose.Grip;
		}
		else if (Shown.Climb > 0.f)
		{
			Pose.Grip = Memory.Grip;
		}
	}

	void FPoser::Stand()
	{
		const FEvoStance Stance = Frame.Placement.FindStance(FEvoCreatureWay::Of(Creature, Progress));
		Pose.Ground = Stance.Ground;
		Pose.Up = Stance.Up;
		// Arrived in the cell it was facing, it has nothing more to turn to: every animal at rest would face the same point of the compass.
		FVector Wanted = Stance.Forward;
		if (Memory.Frame == 0 || (bWalking && Creature.TargetCell != Creature.Cell) || Creature.FacingCell != Creature.Cell)
		{
			Memory.Facing = Wanted;
		}
		else
		{
			Wanted = (Memory.Facing - Pose.Up * (Memory.Facing | Pose.Up)).GetSafeNormal(UE_SMALL_NUMBER, Wanted);
		}
		if (Memory.Frame == 0)
		{
			Memory.Forward = Wanted;
		}
		// It turns little by little.
		if (Frame.bEased)
		{
			const FEvoMotionLook& Motion = Set.Skeleton.Motion;
			Turned = EvoMotion::Turn(Memory.Forward, Wanted, Pose.Up, Motion.TurnSeconds, Motion.MaxTurnRate, Frame.EaseDt, Memory.TurnRate, ToTurn);
		}
		else
		{
			FVector Smoothed = Memory.Forward - Pose.Up * (Memory.Forward | Pose.Up);
			Smoothed = FMath::Lerp(Smoothed.GetSafeNormal(), Wanted, Frame.TurnAlpha).GetSafeNormal();
			const FVector Previous = Memory.Forward;
			Memory.Forward = Smoothed.IsNearlyZero() ? Wanted : Smoothed;
			Turned = FMath::Atan2((Previous ^ Memory.Forward) | Pose.Up, Previous | Memory.Forward);
		}
		if (bWalking && !Look.bSkeleton)
		{
			Memory.WalkPhase += 2.f * PI * Set.StridesPerCell * Creature.Phenotype.Speed * Frame.AnimScale * Frame.DeltaTime;
		}
		Memory.Frame = Frame.Number;
		Needs.bVisible = Creature.Id == Frame.FollowedId || Frame.IsAboveHorizon(Pose.Ground);
		Pose.Forward = Memory.Forward;
	}

	void FPoser::ShowActivity()
	{
		Pose.WalkAmount = bWalking && !bGliding ? 1.f : 0.f;
		Pose.GlideAmount = bGliding ? FMath::SmoothStep(0.f, 0.22f, FMath::Min(Progress, 1.f - Progress)) : 0.f;
		if (IsIn(Creature, EEvoHabitatLayer::Air))
		{
			Pose.WalkAmount = 0.f;
			Pose.GlideAmount = 0.83f + 0.17f * FMath::Sin(Creature.Age * 14.f);
			Pose.FlyAmount = 1.f;
		}
		Pose.EatAmount = Creature.State == EEvoCreatureState::Eating ? 1.f : 0.f;
		Pose.WrestleAmount = FMath::Clamp(1.f - (Frame.RealTime - Memory.WrestleTime) / 0.8f, 0.f, 1.f);
		Pose.Time = Frame.RealTime;
		Pose.Growth = Look.GetGrowth(Creature.Age, Creature.Phenotype.MaturityAge);
		Pose.Id = Creature.Id;
		// Swimmers float at the surface, sentinels keep their head up for a moment after an attack.
		Pose.SwimAmount = IsIn(Creature, EEvoHabitatLayer::Water) ? 1.f : 0.f;
		Pose.AlertAmount = FMath::Clamp(1.f - (Frame.RealTime - Memory.AlertTime) / FMath::Max(Set.AlertSeconds, 0.1f), 0.f, 1.f);
		Pose.Cell = Creature.Cell;
		Pose.bDetail = FVector::DistSquared(Pose.Ground, Frame.Camera) < FMath::Square(Set.Skeleton.DetailDistance * Frame.Placement.Spacing);
		Pose.bOnGround = IsIn(Creature, EEvoHabitatLayer::Ground) || IsIn(Creature, EEvoHabitatLayer::Seabed);
	}

	/** Free limbs, from the action the simulation keeps: reach out, close the digits, hold in front of the chest. */
	void FPoser::ReachAndHold()
	{
		const UEvoSimulation& Simulation = *Frame.Simulation;
		const UEvoSimulationConfig* Config = Simulation.GetConfig();
		const float Approach = Config ? FMath::Max(1, Config->ApproachSteps) : 2.f;
		const float Close = Config ? FMath::Max(1, Config->GraspSteps) : 2.f;
		const float Part = FMath::Clamp(Frame.Alpha, 0.f, 1.f);
		const FEvoAction& Action = Creature.Action;
		switch (Action.Phase)
		{
		case EEvoActionPhase::Approach:
			Pose.ReachAmount = FMath::SmoothStep(0.f, 1.f, 1.f - (Action.Timer - Part) / Approach);
			break;
		case EEvoActionPhase::Grasp:
			Pose.ReachAmount = 1.f;
			Pose.GraspClose = FMath::Clamp(1.f - (Action.Timer - Part) / Close, 0.f, 1.f);
			break;
		default:
			Pose.HoldAmount = 1.f;
			Pose.GraspClose = 1.f;
			break;
		}
		const UEvoFoodResource* Food = Action.Kind == EEvoActionKind::Food ? Simulation.GetFood(Action.Food) : nullptr;
		// Up and out to the tips of the branches in a crown, down to the ground for grass and tubers.
		Pose.ReachHigh = Food && Food->Layer == EEvoHabitatLayer::Canopy ? 1.f : -1.f;
		if (Food && Action.IsHolding())
		{
			const float Capacity = Simulation.GetCarryCapacity(Creature);
			Pose.HeldSize = 0.12f + 0.12f * (Capacity > 0.f ? FMath::Clamp(Action.Amount / Capacity, 0.f, 1.f) : 1.f);
		}
	}

	/** A move between layers follows its own path (to the trunk and up the bark, into a burrow, the air or the sea), with the heading it began with. */
	void FPoser::ChangeLayer()
	{
		const uint64 Key = (uint64(uint32(Creature.Cell)) << 32) ^ (uint64(uint32(Creature.TargetCell)) << 8) ^ (uint64(Creature.Layer) << 4) ^ uint64(Creature.TargetLayer) ^ (1ull << 63);
		if (Memory.MoveKey != Key)
		{
			Memory.MoveKey = Key;
			Memory.MoveHeading = Memory.Forward;
			Memory.MoveBody = Look.MeasureForMoves(Creature.Phenotype.Body, GetScale());
		}
		FEvoLayerMovePose Move;
		if (!Frame.Placement.SolveLayerMove(Creature, Progress, Memory.MoveHeading, Memory.MoveBody, &Set.Skeleton.LayerMoves, Move))
		{
			return;
		}
		bLayerMove = true;
		Pose.Ground = Move.Origin;
		Pose.Forward = Move.Forward;
		Pose.Up = Move.Up;
		Pose.WalkAmount = Move.Walk;
		Pose.SwimAmount = Move.Swim;
		Pose.GlideAmount = Move.Glide * (0.83f + 0.17f * FMath::Sin(Creature.Age * 14.f));
		// Taking off into the air or landing from it: the wings beat as they open.
		const uint8 Air = static_cast<uint8>(EEvoHabitatLayer::Air);
		Pose.FlyAmount = Creature.Layer == Air || Creature.TargetLayer == Air ? Move.Glide : 0.f;
		Pose.LeapAmount = Move.Leap;
		Pose.Grip = Move.Grip;
		Pose.Support = Move.Support;
		Pose.bOnGround = Move.bRelief;
		Pose.bUnderWater = Move.bUnderWater;
		// The heading the path ends with stays after the move: no turn on arrival.
		const FVector Radial = Move.Origin.GetSafeNormal();
		const FVector Flat = Move.Forward - Radial * (Move.Forward | Radial);
		if (Flat.SizeSquared() > 0.09f)
		{
			Memory.Forward = Flat.GetSafeNormal();
		}
	}

	/** A young held is drawn across the chest of its carrier, where the hand that holds it has just been drawn. */
	void FPoser::LieInArms(const FEvoCreatureMemory& Carrier)
	{
		Pose.Up = Carrier.Held.GetSafeNormal();
		const FVector Across = (Pose.Up ^ Carrier.Forward).GetSafeNormal();
		Pose.Forward = Across.IsNearlyZero() ? Carrier.Forward : Across;
		Pose.Ground = Carrier.Held - Pose.Up * (0.9f * GetScale());
		Pose.WalkAmount = 0.f;
		Pose.bOnGround = false;
		Pose.Support = FEvoLayerSupport();
		Memory.Forward = Pose.Forward;
	}

	/** The simulation stops an animal in every cell and starts it again at full speed: its body follows with its weight. */
	void FPoser::Follow()
	{
		// Somewhere else since the last frame (a teleport, a reload, time skipped): nothing of its motion goes on.
		bJumped = Memory.bHasLastGround && FVector::DistSquared(Pose.Ground, Memory.Carriage.Followed) > FMath::Square(2.f * Frame.Placement.Spacing);
		bDrifting = Frame.bEased && Memory.bHasLastGround && !bJumped && !bCarried && Needs.bVisible;
		if (!bDrifting)
		{
			Memory.Carriage = { Pose.Ground };
			Memory.Bearing = { Pose.Forward, Pose.Up, Pose.Forward, Pose.Up };
			return;
		}
		const FEvoMotionLook& Motion = Set.Skeleton.Motion;
		Pose.Ground = EvoMotion::Carry(Memory.LastGround, Pose.Ground, bLayerMove, Motion.MoveSeconds, Frame.PlanetDt, Memory.Carriage);
		if (!bLayerMove)
		{
			Pose.Up = Pose.Ground.GetSafeNormal();
		}
		// A path between layers faces its own way from its first instant: the body takes that way as it goes.
		EvoMotion::Stand(Pose.Forward, Pose.Up, bLayerMove, Motion.TurnSeconds, Motion.MaxTurnRate, Frame.EaseDt, Memory.Bearing);
	}

	/** Step cycles advance with the distance really covered: planted feet do not slip. An animal that has arrived still takes the steps that bring its body there. */
	void FPoser::Step()
	{
		if ((bWalking || bDrifting) && !bGliding)
		{
			const float Spacing = Frame.Placement.Spacing;
			float Distance = bWalking ? MoveRate * Spacing * Frame.AnimScale * Frame.DeltaTime : 0.f;
			// The distance the body is really drawn to cover, in the tangent plane on the ground (a turn, a slope bonus or a time speed above what the animal follows no
			// longer makes planted feet slip), along its path between layers (up the bark, into the water).
			if (Memory.bHasLastGround)
			{
				const FVector Moved = Pose.Ground - Memory.LastGround;
				const FVector Tangent = bLayerMove ? Moved : Moved - Pose.Up * (Moved | Pose.Up);
				if (Tangent.SizeSquared() < FMath::Square(2.f * Spacing))
				{
					Distance = Tangent.Size();
				}
				else
				{
					// A jump (new cell after a pause, a teleport, a reload) releases the feet instead of spinning the legs.
					DropAnchors();
				}
			}
			const float Cycle = EvoSkeleton::CycleLength(Set.Skeleton, Creature.Phenotype.Body, GetScale());
			if (bDrifting)
			{
				// More than a step every three seconds is still walking.
				if (!bWalking && Pose.SwimAmount <= 0.f && Pose.GlideAmount <= 0.f && Distance > 0.3f * Cycle * Frame.EaseDt)
				{
					Pose.WalkAmount = 1.f;
				}
				// Off the ground and out of the water, nothing steps nor swings with the steps.
				Distance *= FMath::Max(Pose.WalkAmount, Pose.SwimAmount);
			}
			// At most half a step per frame: beyond it no foot can be planted anyway (x100), the limbs are not stretched.
			const float Advance = FMath::Min(Distance / FMath::Max(Cycle, 1e-3f), 0.5f);
			Memory.WalkPhase += Advance;
			// Smoothed over a few frames (a single frame of turning is noise).
			const float Turn = !bLayerMove && Advance > 1e-4f ? FMath::Clamp(Turned / Advance, -2.f, 2.f) : 0.f;
			Memory.TurnPerCycle = FMath::Lerp(Memory.TurnPerCycle, Turn, 0.2f);
			Memory.WalkPhase = FMath::Fmod(Memory.WalkPhase, 1024.f);
		}
		// Far away the body follows the cycle and nothing is kept of its contacts. In the air or the water it still leaves the ground little by little.
		if (Pose.bDetail)
		{
			Needs.bWantAnchors = true;
			Memory.bAnchors = true;
		}
		else
		{
			DropAnchors();
		}
		Pose.TurnPerCycle = Memory.TurnPerCycle;
		Pose.DeltaTime = Frame.bEased ? Frame.DeltaTime * Frame.AnimScale : 0.f;
	}

	/** What the animal does now is where its springs go; its pose shows where they are. */
	void FPoser::Ease()
	{
		FEvoMotionInput Motion;
		Motion.Now.Walk = Pose.WalkAmount;
		Motion.Now.Eat = Pose.EatAmount;
		Motion.Now.Swim = Pose.SwimAmount;
		Motion.Now.Alert = Pose.AlertAmount;
		Motion.Now.Reach = Pose.ReachAmount;
		Motion.Now.Hold = Pose.HoldAmount;
		Motion.Now.Wrestle = Pose.WrestleAmount;
		Motion.Now.Climb = Pose.Grip > 0.f ? 1.f : 0.f;
		Motion.DeltaTime = Frame.EaseDt;
		// On a path between layers, or in the arms of another, the way it goes and faces is not its own.
		Motion.bOnPath = bLayerMove || bCarried;
		if (Motion.bOnPath)
		{
			Memory.TurnRate = 0.f;
		}
		else
		{
			Motion.Turned = Turned;
			Motion.ToTurn = ToTurn;
			Motion.TurnPerCycle = Memory.TurnPerCycle;
		}
		Motion.bSnap = bJumped || !Needs.bVisible;
		FEvoPoseAmounts Shown;
		EvoMotion::Advance(Set.Skeleton.Motion, Motion, Memory.Motion, Shown, Pose.Sway);
		ShowMotion(Shown, Memory, Pose);
	}

	/** What its regulation of heat does in this cell: the same response the metabolism applies. */
	void FPoser::ShowHeat()
	{
		const FEvoThermalResponse Thermal = Frame.Simulation->EvaluateThermal(Creature.Phenotype, Creature.Cell, Creature.Layer < EvoLayerCount ? Creature.Layer : 0);
		Pose.bThermal = true;
		Pose.Regulation = Thermal.Regulation;
		Pose.Cold = Thermal.Cold;
		Pose.Heat = Thermal.Heat;
	}
}

float EvoPoses::GetProgress(const UEvoSimulation& Simulation, const FEvoCreature& Creature, float StepDt, float Alpha)
{
	return Creature.TargetCell != INDEX_NONE ? FMath::Min(1.f, Creature.MoveProgress + Simulation.GetCreatureMoveRate(Creature) * StepDt * Alpha) : 0.f;
}

void EvoPoses::Make(const FEvoPoseFrame& Frame, const FEvoCreature& Creature, const FEvoCreatureLook& Look, const FEvoCreatureMemory* Carrier, FEvoCreatureMemory& Memory,
	FEvoCreaturePose& Out, FEvoPoseNeeds& OutNeeds)
{
	Out = FEvoCreaturePose();
	OutNeeds = FEvoPoseNeeds();
	EvoPosesPrivate::FPoser Poser(Frame, Creature, Look, Memory, Out, OutNeeds);
	Poser.Stand();
	Poser.ShowActivity();
	if (Creature.Action.IsBusy())
	{
		Poser.ReachAndHold();
	}
	// Only a change of layer or a leap between crowns takes a path of its own: most animals walk the ground (0.1 ms at 800 animals).
	const bool bLeap = EvoPosesPrivate::IsIn(Creature, EEvoHabitatLayer::Canopy) && Creature.TargetCell != Creature.Cell;
	if (Poser.bWalking && !Poser.bGliding && (Creature.TargetLayer != Creature.Layer || bLeap))
	{
		Poser.ChangeLayer();
	}
	else
	{
		Memory.MoveKey = 0;
	}
	if (Carrier && Carrier->HeldFrame == Frame.Number)
	{
		Poser.LieInArms(*Carrier);
	}
	Poser.Follow();
	if (Look.bSkeleton)
	{
		Poser.Step();
	}
	Memory.LastGround = Out.Ground;
	Memory.bHasLastGround = true;
	Out.WalkPhase = Memory.WalkPhase;
	if (Frame.bEased)
	{
		Poser.Ease();
	}
	OutNeeds.bNear = Creature.Id == Frame.FollowedId || FVector::DistSquared(Out.Ground, Frame.Camera) < FMath::Square(Look.Set->BehaviourDistance);
	if (OutNeeds.bVisible && Frame.bRegulation)
	{
		Poser.ShowHeat();
	}
}

void EvoPoses::MakeGhost(const FEvoPoseFrame& Frame, const FEvoDeathRecord& Record, const FEvoCreatureLook& Look, float Gone, FEvoCreatureMemory& Memory, FEvoCreaturePose& Out)
{
	const FEvoStance Stance = Frame.Placement.FindStance(FEvoCreatureWay::Of(Record));
	const EEvoHabitatLayer Layer = static_cast<EEvoHabitatLayer>(Record.Layer);
	const FEvoMotionLook& Motion = Look.Set->Skeleton.Motion;
	const float Spacing = Frame.Placement.Spacing;
	Out = FEvoCreaturePose();
	Out.Ground = Stance.Ground;
	Out.Up = Stance.Up;
	Out.GlideAmount = Record.bGliding || Layer == EEvoHabitatLayer::Air ? 1.f - Gone : 0.f;
	Out.FlyAmount = Layer == EEvoHabitatLayer::Air ? 1.f : 0.f;
	if (Frame.bEased && Memory.bHasLastGround && FVector::DistSquared(Out.Ground, Memory.LastGround) < FMath::Square(2.f * Spacing))
	{
		// It comes to rest where it died with the weight it had.
		Memory.LastGround = Out.Ground = EvoMotion::Carry(Memory.LastGround, Out.Ground, false, Motion.MoveSeconds, Frame.PlanetDt, Memory.Carriage);
		Out.Up = Out.Ground.GetSafeNormal();
	}
	Out.Forward = Memory.bHasLastGround ? (Memory.Forward - Out.Up * (Memory.Forward | Out.Up)).GetSafeNormal() : Stance.Forward;
	Out.Time = Frame.RealTime;
	Out.Growth = FMath::Lerp(Look.Set->NewbornScale, 1.f, Record.GrowthRatio);
	Out.Fade = 1.f - Gone;
	Out.Id = Record.CreatureId;
	Out.Cell = Record.Cell;
	if (Frame.bEased)
	{
		// It leaves what it was doing, drawn as closely as the frame before.
		EvoMotion::Stand(Out.Forward, Out.Up, false, Motion.TurnSeconds, Motion.MaxTurnRate, Frame.EaseDt, Memory.Bearing);
		FEvoMotionInput Input;
		Input.Now.Swim = Memory.Motion.Swim.Value;
		Input.DeltaTime = Frame.EaseDt;
		FEvoPoseAmounts Shown;
		EvoMotion::Advance(Motion, Input, Memory.Motion, Shown, Out.Sway);
		EvoPosesPrivate::ShowMotion(Shown, Memory, Out);
		Out.ReachHigh = Layer == EEvoHabitatLayer::Canopy ? 1.f : -1.f;
		Out.WalkPhase = Memory.WalkPhase;
		Out.DeltaTime = Frame.DeltaTime * Frame.AnimScale;
		Out.bDetail = FVector::DistSquared(Out.Ground, Frame.Camera) < FMath::Square(Look.Set->Skeleton.DetailDistance * Spacing);
		Out.bOnGround = Layer == EEvoHabitatLayer::Ground || Layer == EEvoHabitatLayer::Seabed;
	}
}
