// Evolution — how the bodies move: sixteen reference bodies along imposed paths and from one thing to the next, drawn as the game draws them near the
// camera, their contacts and their jolts measured.

#include "Tests/EvoTestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Creatures/EvoCreatureMotion.h"
#include "Creatures/EvoCreatureSkeleton.h"
#include "Creatures/EvoCreatureVisualSet.h"
#include "Creatures/EvoLayerMoves.h"
#include "Debug/EvoPodium.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSpeciesArchetype.h"
#include "Tests/EvoTestPose.h"

namespace EvoGaits
{
	using EPath = EvoPodium::EPath;
	static const TCHAR* PathNames[] = { TEXT("marche"), TEXT("départ et arrêt"), TEXT("virage"), TEXT("pente"), TEXT("nage"), TEXT("vol plané"), TEXT("montée d'un arbre"), TEXT("descente d'un arbre"),
		TEXT("branche"), TEXT("creusement"), TEXT("envol"), TEXT("atterrissage"), TEXT("plongée"), TEXT("remontée"), TEXT("entrée dans l'eau"), TEXT("sortie de l'eau") };

	/** Slip and penetration in limb lengths, angles of the knee in degrees. */
	static constexpr float MaxSlipP95 = 0.03f, MaxDepthP95 = 0.02f, MaxDepth = 0.05f, MinKnee = 15.f;
	/** Largest change of motion from one frame to the next at 60 a second: head and tail in girths, feet in limb lengths (0.1 touching down, twice that in a
	 *  quick step on short legs). */
	static constexpr float MaxJolt = 0.15f, MaxFootJolt = 0.25f;

	static float Percentile(TArray<float>& Values, float P)
	{
		if (Values.IsEmpty()) { return 0.f; }
		Values.Sort();
		return Values[FMath::Clamp(FMath::FloorToInt(P * (Values.Num() - 1)), 0, Values.Num() - 1)];
	}

	struct FResult
	{
		int32 Limits = 0, Inversions = 0, NaN = 0;
		TArray<float> Slip, Depth, Belly;
		/** Moves between layers: the part of the path of the worst slip, foot depth and belly (EvoLayerMoves stages). */
		int32 SlipStage = 0, DepthStage = 0, BellyStage = 0;
		float WorstSlip = 0.f, WorstDepth = 0.f, WorstBelly = 0.f;
	};

	/**
	 * A move between layers on the podium (flat world, Z up), as the renderer draws it near the camera: the path of
	 * EvoLayerMoves, the feet on the bark, the ground at the foot of the tree or the relief, anchors kept between frames.
	 * Sizes in body radii, as in the game (a tree about five radii high, crowns at 0.89 of it, air 5.5 radii up).
	 */
	static FResult Transit(const UEvoCreatureVisualSet& Set, const UEvoGenomeConfig& Config, const EvoPodium::FBody& Body, const FEvoPhenotype& P, EPath Path, float Fps)
	{
		FResult R;
		const FEvoSkeletonLook& Look = Set.Skeleton;
		const FEvoBodyPlan& B = P.Body;
		const float G = Look.GirthScale;
		const float Length = G * (FMath::Max(0.3f, B.TrunkLength) + 0.5f * B.NeckLength);
		const float Height = G * (B.LegPairs > 0 ? B.LegLength * Look.LegScale : 0.f) + 0.5f * G * FMath::Max(0.2f, B.Girth);
		const float Cycle = EvoSkeleton::CycleLength(Look, B, 1.f);
		// The shore: land rising behind x = 0, the sea floor going down ahead, the water surface at z = 0.
		auto GroundZ = [Path](float X) { return Path == EPath::ShoreIn || Path == EPath::ShoreOut ? -0.3f * X : Path == EPath::Dive || Path == EPath::Surface ? -3.f : 0.f; };
		FEvoLayerMoveInput M;
		M.bFlat = true;
		M.BodyLength = Length;
		M.BodyHeight = Height;
		M.Look = Look.LayerMoves;
		M.FrontReach = G * (0.5f * FMath::Max(0.3f, B.TrunkLength) + 0.5f * B.NeckLength) + 0.25f * G * FMath::Max(0.2f, B.Girth);
		M.Heading = FVector::ForwardVector;
		const float Tree = 5.f;
		const FVector Crown(3.f * Length + 0.1f, 0.05f, 0.89f * Tree);
		M.TreeBase = FVector(3.f * Length, 0.f, 0.f);
		M.TreeTop = M.TreeBase + FVector(0.f, 0.f, 0.89f * Tree);
		M.TrunkRadius = 0.045f * Tree;
		const FVector Ground0 = FVector::ZeroVector;
		switch (Path)
		{
		case EPath::Climb: M.Kind = EEvoLayerMove::Climb; M.Start = Ground0; M.End = Crown; break;
		case EPath::Descend: M.Kind = EEvoLayerMove::Climb; M.bReverse = true; M.Start = Crown; M.End = Ground0; break;
		case EPath::Branch: M.Kind = EEvoLayerMove::Branch; M.Start = FVector(0.f, 0.f, 0.89f * Tree); M.End = FVector(2.5f * Length, 0.3f, 0.92f * Tree); break;
		case EPath::Dig: M.Kind = EEvoLayerMove::Dig; M.Start = Ground0; M.End = FVector(0.f, 0.f, -0.6f); break;
		case EPath::TakeOff: M.Kind = EEvoLayerMove::Flight; M.Start = Ground0; M.End = FVector(0.f, 0.f, 5.5f); break;
		case EPath::Landing: M.Kind = EEvoLayerMove::Flight; M.bReverse = true; M.Start = FVector(0.f, 0.f, 5.5f); M.End = Ground0; break;
		case EPath::Dive: M.Kind = EEvoLayerMove::Dive; M.Start = Ground0; M.End = FVector(0.f, 0.f, -3.f); break;
		case EPath::Surface: M.Kind = EEvoLayerMove::Dive; M.bReverse = true; M.Start = FVector(0.f, 0.f, -3.f); M.End = Ground0; break;
		case EPath::ShoreIn: M.Kind = EEvoLayerMove::Shore; M.Start = FVector(-2.f * Length, 0.f, GroundZ(-2.f * Length)); M.End = FVector(4.f * Length, 0.f, 0.f); break;
		case EPath::ShoreOut: M.Kind = EEvoLayerMove::Shore; M.bReverse = true; M.Start = FVector(4.f * Length, 0.f, 0.f); M.End = FVector(-2.f * Length, 0.f, GroundZ(-2.f * Length)); break;
		default: return R;
		}
		// The length of the path sets the duration: about one step cycle per second, as on the other paths.
		float PathLength = 0.f;
		FVector Last;
		for (int32 I = 0; I <= 400; ++I)
		{
			FEvoLayerMovePose Probe;
			M.Progress = I / 400.f;
			EvoLayerMoves::Solve(M, Probe);
			if (I > 0) { PathLength += FVector::Dist(Probe.Origin, Last); }
			Last = Probe.Origin;
		}
		const float Duration = FMath::Max(2.f, PathLength / FMath::Max(Cycle, 1e-3f));
		const float Dt = 1.f / Fps;
		struct FTrack { bool bPlanted = false; FVector Anchor; };
		TMap<int32, FTrack> Tracks;
		FEvoSkeletonPose Pose;
		FEvoFootAnchors Contacts;
		float Cycles = 0.f;
		FVector LastOrigin = FVector::ZeroVector;
		for (int32 Frame = 0; Frame * Dt <= Duration; ++Frame)
		{
			const float T = Frame * Dt;
			FEvoLayerMovePose Move;
			M.Progress = FMath::Clamp(T / Duration, 0.f, 1.f);
			EvoLayerMoves::Solve(M, Move);
			if (Frame > 0) { Cycles += FMath::Min(FVector::Dist(Move.Origin, LastOrigin) / FMath::Max(Cycle, 1e-3f), 0.5f); }
			LastOrigin = Move.Origin;
			const FQuat Rotation = FRotationMatrix::MakeFromXZ(Move.Forward, Move.Up).ToQuat();
			const FTransform BodyToWorld(Rotation, Move.Origin);
			FEvoSkeletonInput In = EvoProbe::MakeInput(Set, Config, Body.Genome, P, EvoProbe::EAction::Walk, Cycles, true);
			In.WalkAmount = Move.Walk;
			In.SwimAmount = Move.Swim;
			In.GlideAmount = Move.Glide;
			// Taking off and landing: the wings of the body graph beat as they open.
			In.FlyAmount = M.Kind == EEvoLayerMove::Flight ? Move.Glide : 0.f;
			In.LeapAmount = Move.Leap;
			In.Grip = Move.Grip;
			In.Time = T;
			In.BodyToWorld = BodyToWorld;
			In.GroundHeight = nullptr;
			const bool bSupport = Move.Support.IsSet();
			const float Ceiling = G * B.LegLength * Look.LegScale + 1.f;
			if (bSupport)
			{
				In.GroundHeight = [Support = Move.Support, BodyToWorld, Ceiling](const FVector& Local) { return Support.HeightAt(BodyToWorld, Local, Ceiling, 0.f); };
				In.PushOut = [Support = Move.Support, BodyToWorld](const FVector& Local, float Radius) { return BodyToWorld.InverseTransformPosition(Support.PushOut(BodyToWorld.TransformPosition(Local), Radius)); };
			}
			else if (Move.bRelief)
			{
				In.GroundHeight = [BodyToWorld, GroundZ](const FVector& Local)
				{
					const FVector World = BodyToWorld.TransformPosition(FVector(Local.X, Local.Y, 0.f));
					return BodyToWorld.InverseTransformPosition(FVector(World.X, World.Y, GroundZ(World.X))).Z;
				};
			}
			if (In.GroundHeight) { In.Anchors = &Contacts; }
			else { Contacts.Reset(); }
			EvoSkeleton::Build(Look, In, Pose);
			// Height of a world point above what it stands on (negative: inside the ground or the trunk).
			auto Clearance = [&](const FVector& World) { return bSupport ? Move.Support.Clearance(World) : World.Z - GroundZ(World.X); };
			const bool bContacts = bSupport || Move.bRelief;
			for (const FEvoLimbMark& Mark : Pose.Marks)
			{
				if (Mark.Tip.ContainsNaN() || Mark.Joint.ContainsNaN() || Mark.Root.ContainsNaN()) { ++R.NaN; continue; }
				if (Mark.bStub) { continue; }
				const int32 Key = Mark.Index * 2 + (Mark.Side > 0.f ? 1 : 0);
				FTrack& Track = Tracks.FindOrAdd(Key);
				const float L = FMath::Max(Mark.Length, 1e-3f);
				const FVector A = (Mark.Root - Mark.Joint).GetSafeNormal(), Bv = (Mark.Tip - Mark.Joint).GetSafeNormal();
				const float Knee = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(A | Bv, -1.f, 1.f)));
				R.Limits += Knee < MinKnee;
				R.Inversions += Mark.Tip.Y * Mark.Side < -0.05f * L;
				const FVector World = BodyToWorld.TransformPosition(Mark.Tip);
				if (bContacts)
				{
					const float FootDepth = FMath::Max(0.f, -Clearance(World)) / L;
					R.Depth.Add(FootDepth);
					if (FootDepth > R.WorstDepth) { R.WorstDepth = FootDepth; R.DepthStage = Move.Stage; }
					if (Mark.bPlanted)
					{
						if (!Track.bPlanted) { Track.Anchor = World; }
						const float Slip = FVector::Dist(World, Track.Anchor) / L;
						R.Slip.Add(Slip);
						if (Slip > R.WorstSlip) { R.WorstSlip = Slip; R.SlipStage = Move.Stage; }
					}
					Track.bPlanted = Mark.bPlanted;
				}
				else { Track.bPlanted = false; }
			}
			// The body against its support: the underside of the spine on the bark or the ground, not in it.
			if (bContacts)
			{
				const float Girth = G * FMath::Max(0.2f, B.Girth);
				for (const FEvoSkeletonBead& Bead : Pose.Beads)
				{
					if (Bead.Piece != EEvoSkeletonPiece::Segment) { continue; }
					const float Radius = FMath::Min(Bead.Extent.Y, Bead.Extent.Z);
					const float Belly = FMath::Max(0.f, Radius - Clearance(BodyToWorld.TransformPosition(Bead.Center))) / Girth;
					R.Belly.Add(Belly);
					if (Belly > R.WorstBelly) { R.WorstBelly = Belly; R.BellyStage = Move.Stage; }
				}
			}
		}
		return R;
	}

	/** Walks one body along one path at one frame rate, as the renderer would draw it near the camera. */
	static FResult Walk(const UEvoCreatureVisualSet& Set, const UEvoGenomeConfig& Config, const EvoPodium::FBody& Body, const FEvoPhenotype& P, EPath Path, float Fps)
	{
		FResult R;
		const FEvoSkeletonLook& Look = Set.Skeleton;
		const float Dt = 1.f / Fps, Duration = 4.f;
		const float Cycle = EvoSkeleton::CycleLength(Look, P.Body, 1.f);
		const float Speed = Cycle; // one step cycle per second
		const float Slope = Path == EPath::Slope ? 0.25f : 0.f;
		FVector2D Position = FVector2D::ZeroVector;
		float Heading = 0.f, Distance = 0.f;
		struct FTrack { bool bPlanted = false; FVector2D Anchor; };
		TMap<int32, FTrack> Tracks;
		FEvoSkeletonPose Pose;
		// The contacts the renderer keeps near the camera.
		FEvoFootAnchors Contacts;
		for (int32 Frame = 0; Frame * Dt <= Duration; ++Frame)
		{
			const float T = Frame * Dt;
			float V = Speed;
			if (Path == EPath::StartStop) { V = Speed * (T < 1.f ? T : T < 2.f ? 1.f : T < 3.f ? 3.f - T : 0.f); }
			const float Turn = Path == EPath::Turn ? FMath::DegreesToRadians(60.f) : 0.f;
			if (Frame > 0)
			{
				Heading += Turn * Dt;
				Position += FVector2D(FMath::Cos(Heading), FMath::Sin(Heading)) * (V * Dt);
				Distance += V * Dt;
			}
			const FQuat Rotation(FVector::UpVector, Heading);
			auto GroundWorld = [Slope](const FVector2D& XY) { return Slope * XY.X; };
			const float Base = GroundWorld(Position);
			const EvoProbe::EAction Action = Path == EPath::Swim ? EvoProbe::EAction::Swim : Path == EPath::Glide ? EvoProbe::EAction::Glide : EvoProbe::EAction::Walk;
			FEvoSkeletonInput In = EvoProbe::MakeInput(Set, Config, Body.Genome, P, Action, Distance / FMath::Max(Cycle, 1e-3f), true);
			In.WalkAmount = Path == EPath::Glide ? 0.f : V > 0.f ? 1.f : 0.f;
			In.Time = T;
			In.GroundHeight = [Position, Rotation, Base, GroundWorld](const FVector& Local)
			{
				const FVector World = Rotation.RotateVector(Local);
				return GroundWorld(Position + FVector2D(World.X, World.Y)) - Base;
			};
			In.Anchors = &Contacts;
			// Heading change per step cycle: the turn rate over the cycles per second at that speed.
			In.TurnPerCycle = V > 0.f ? Turn * Cycle / V : 0.f;
			In.BodyToWorld = FTransform(Rotation, FVector(Position.X, Position.Y, Base));
			EvoSkeleton::Build(Look, In, Pose);
			const bool bContacts = Path != EPath::Swim && Path != EPath::Glide;
			for (const FEvoLimbMark& M : Pose.Marks)
			{
				if (M.Tip.ContainsNaN() || M.Joint.ContainsNaN() || M.Root.ContainsNaN()) { ++R.NaN; continue; }
				if (M.bStub) { continue; }
				const int32 Key = M.Index * 2 + (M.Side > 0.f ? 1 : 0);
				FTrack& Track = Tracks.FindOrAdd(Key);
				const float L = FMath::Max(M.Length, 1e-3f);
				// Knee: inside its limits once solved; nearly straight counts as a target at the edge of reach.
				const FVector A = (M.Root - M.Joint).GetSafeNormal(), B = (M.Tip - M.Joint).GetSafeNormal();
				const float Knee = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(A | B, -1.f, 1.f)));
				R.Limits += Knee < MinKnee;
				// A foot past the midline of the body, on the other side, is a left/right inversion.
				R.Inversions += M.Tip.Y * M.Side < -0.05f * L;
				if (bContacts)
				{
					R.Depth.Add(FMath::Max(0.f, In.GroundHeight(M.Tip) - M.Tip.Z) / L);
					const FVector World = Rotation.RotateVector(M.Tip);
					const FVector2D XY = Position + FVector2D(World.X, World.Y);
					if (M.bPlanted)
					{
						if (!Track.bPlanted) { Track.Anchor = XY; }
						R.Slip.Add(FVector2D::Distance(XY, Track.Anchor) / L);
					}
					Track.bPlanted = M.bPlanted;
				}
			}
			// Belly of a body without bearing legs: the underside of the spine on the ground, not in it.
			if (bContacts && P.Body.LegPairs == 0)
			{
				const float Girth = Look.GirthScale * FMath::Max(0.2f, P.Body.Girth);
				for (const FEvoSkeletonBead& Bead : Pose.Beads)
				{
					if (Bead.Piece != EEvoSkeletonPiece::Segment) { continue; }
					const FVector Bottom = Bead.Center - FVector(0.f, 0.f, Bead.Extent.Z);
					R.Belly.Add(FMath::Max(0.f, In.GroundHeight(Bead.Center) - Bottom.Z) / Girth);
				}
			}
		}
		return R;
	}

	/** The motion of a part of the body: carried by the body, carried without turning with it, and in the world. */
	struct FTrace
	{
		FVector Last[3], Step[3];
		int32 Seen = 0;

		/** How much its motion changed since the last frame, in the frame of reference where it changed least: a part that follows the body or stays on the
		 *  ground is steady; one that jumps is not, however short the jump. */
		float Jolt(const FVector& Local, const FTransform& BodyToWorld)
		{
			const FVector World = BodyToWorld.TransformPosition(Local);
			const FVector Now[3] = { Local, World - BodyToWorld.GetLocation(), World };
			float Out = UE_BIG_NUMBER;
			for (int32 I = 0; I < 3; ++I)
			{
				const FVector Move = Now[I] - Last[I];
				Out = FMath::Min(Out, static_cast<float>(FVector::Dist(Move, Step[I])));
				Last[I] = Now[I];
				Step[I] = Move;
			}
			return ++Seen > 2 ? Out : 0.f;
		}
	};

	struct FPassing
	{
		/** The largest jolts. */
		float Head = 0.f, Tail = 0.f, Foot = 0.f;
		TArray<float> Slip, Depth;
		int32 NaN = 0, Limits = 0, InTheAir = 0;
	};

	/**
	 * An animal that sets off, turns to the next cell, stops, eats, looks up at an alarm and sets off again, near the camera: what the renderer
	 * does with it, with the springs of EvoMotion or (bEased off) with every thing it does starting and stopping at once.
	 */
	static FPassing Pass(const UEvoCreatureVisualSet& Set, const UEvoGenomeConfig& Config, const EvoPodium::FBody& Body, const FEvoPhenotype& P, bool bEased)
	{
		FPassing R;
		const FEvoSkeletonLook& Look = Set.Skeleton;
		const float Dt = 1.f / 60.f, G = Look.GirthScale, Cycle = EvoSkeleton::CycleLength(Look, P.Body, 1.f);
		FEvoMotionState Motion;
		FEvoFootAnchors Contacts;
		FEvoSkeletonPose Pose;
		TMap<int32, FVector> Planted;
		TMap<int32, FTrace> Feet;
		FTrace Head, Tail;
		FVector Position = FVector::ZeroVector, Forward = FVector::ForwardVector;
		float Cycles = 0.f, TurnPerCycle = 0.f, TurnRate = 0.f;
		auto Angle = [](const FVector& From, const FVector& To) { return static_cast<float>(FMath::Atan2((From ^ To).Z, From | To)); };
		for (int32 Frame = 0; Frame * Dt <= 6.5f; ++Frame)
		{
			const float T = Frame * Dt;
			const bool bWalks = (T >= 0.5f && T < 2.77f) || T >= 5.5f;
			FEvoMotionInput Now;
			Now.Now.Walk = bWalks ? 1.f : 0.f;
			Now.Now.Eat = T >= 3.5f && T < 4.7f ? 1.f : 0.f;
			Now.Now.Alert = T >= 4.7f ? FMath::Clamp(1.f - (T - 4.7f) / 1.5f, 0.f, 1.f) : 0.f;
			// The heading the simulation asks for changes at once with the next cell; the body turns towards it.
			const float Aim = T < 1.4f ? 0.f : UE_PI / 3.f;
			const FVector Wanted(FMath::Cos(Aim), FMath::Sin(Aim), 0.f), Before = Forward;
			if (bEased) { Now.Turned = EvoMotion::Turn(Forward, Wanted, FVector::UpVector, 1.f / 8.f, Look.Motion.MaxTurnRate, Dt, TurnRate, Now.ToTurn); }
			else
			{
				Forward = FMath::Lerp(Forward, Wanted, 1.f - FMath::Exp(-8.f * Dt)).GetSafeNormal();
				Now.Turned = Angle(Before, Forward);
			}
			Now.DeltaTime = Dt;
			if (bWalks)
			{
				// One step cycle per second, along the way it faces.
				Position += Forward * (Cycle * Dt);
				Cycles += Dt;
				TurnPerCycle = FMath::Lerp(TurnPerCycle, FMath::Clamp(Now.Turned / Dt, -2.f, 2.f), 0.2f);
			}
			Now.TurnPerCycle = TurnPerCycle;

			FEvoSkeletonInput In = EvoProbe::MakeInput(Set, Config, Body.Genome, P, EvoProbe::EAction::Rest, Cycles, true);
			FEvoPoseAmounts Amounts = Now.Now;
			if (bEased)
			{
				EvoMotion::Advance(Look.Motion, Now, Motion, Amounts, In.Sway);
				In.DeltaTime = Dt;
			}
			In.WalkAmount = Amounts.Walk;
			In.EatAmount = Amounts.Eat;
			In.AlertAmount = Amounts.Alert;
			In.Time = T;
			In.TurnPerCycle = TurnPerCycle;
			In.Anchors = &Contacts;
			In.BodyToWorld = FTransform(FQuat(FVector::UpVector, Angle(FVector::ForwardVector, Forward)), Position);
			EvoSkeleton::Build(Look, In, Pose);
			// The spine starts at the tip of the tail.
			const FVector TailTip = Pose.Beads[Pose.SpineFirst].Center;
			if (Pose.Head.Origin.ContainsNaN() || TailTip.ContainsNaN()) { ++R.NaN; continue; }

			R.Head = FMath::Max(R.Head, Head.Jolt(Pose.Head.Origin, In.BodyToWorld) / G);
			R.Tail = FMath::Max(R.Tail, Tail.Jolt(TailTip, In.BodyToWorld) / G);
			for (const FEvoLimbMark& M : Pose.Marks)
			{
				if (M.Tip.ContainsNaN()) { ++R.NaN; continue; }
				if (M.bStub) { continue; }
				const int32 Key = M.Index * 2 + (M.Side > 0.f ? 1 : 0);
				const float L = FMath::Max(M.Length, 1e-3f);
				const FVector World = In.BodyToWorld.TransformPosition(M.Tip);
				R.Foot = FMath::Max(R.Foot, Feet.FindOrAdd(Key).Jolt(M.Tip, In.BodyToWorld) / L);
				const FVector A = (M.Root - M.Joint).GetSafeNormal(), B = (M.Tip - M.Joint).GetSafeNormal();
				R.Limits += FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(A | B, -1.f, 1.f))) < MinKnee;
				R.Depth.Add(FMath::Max(0.f, static_cast<float>(-M.Tip.Z)) / L);
				if (M.bPlanted) { R.Slip.Add(static_cast<float>(FVector::Dist2D(World, Planted.FindOrAdd(Key, World))) / L); }
				else { Planted.Remove(Key); }
				// Standing for a while, every foot is on the ground.
				if (T > 4.f && T < 5.4f && M.Tip.Z > 0.02f * L) { ++R.InTheAir; }
			}
		}
		return R;
	}

	/** A body of the podium on a planet of its own, with the drawing settings of the first founder, which they all wear. */
	struct FSubject
	{
		FEvoTestProfile Profile;
		FEvoTestGame Game;
		const UEvoGenomeConfig* Genes = nullptr;
		const UEvoCreatureVisualSet* Look = nullptr;
		EvoPodium::FBody Body;
		FEvoPhenotype Phenotype;

		FSubject()
		{
			Game.Start();
			const UEvoSimulation& Sim = Game.Simulation();
			Genes = Sim.GetGenomeConfig();
			Look = Sim.GetArchetype(0) ? Sim.GetArchetype(0)->Visuals.Get() : nullptr;
		}

		bool Take(FAutomationTestBase& Test, const FString& Name)
		{
			const TArray<EvoPodium::FBody> Bodies = EvoPodium::MakeBodies(*Genes);
			const EvoPodium::FBody* Found = Bodies.FindByPredicate([&Name](const EvoPodium::FBody& One) { return One.Name == Name; });
			if (!Test.TestNotNull(FString::Printf(TEXT("Le corps « %s » du podium"), *Name), Found) || !Test.TestNotNull(TEXT("L'apparence de la première espèce"), Look)) { return false; }
			Body = *Found;
			Phenotype = Game.Simulation().ComputePhenotype(Body.Genome, 0);
			return true;
		}
	};
}

IMPLEMENT_COMPLEX_AUTOMATION_TEST(FEvoGaitTest, "Evolution.Creatures.Demarches", EvoTest::Quick)

void FEvoGaitTest::GetTests(TArray<FString>& OutNames, TArray<FString>& OutCommands) const
{
	for (const TCHAR* Name : EvoPodium::Names) { OutNames.Add(Name); OutCommands.Add(Name); }
}

/** On every path of that body and at four frame rates: the feet stay where they are planted, out of the ground, and no knee nor side is turned inside out. */
bool FEvoGaitTest::RunTest(const FString& Name)
{
	using namespace EvoGaits;
	FSubject Subject;
	if (!Subject.Take(*this, Name)) { return false; }
	for (const EPath Path : Subject.Body.Paths)
	{
		for (const float Fps : { 30.f, 60.f, 120.f, 144.f })
		{
			FResult R = (Path >= EPath::Climb ? &Transit : &Walk)(*Subject.Look, *Subject.Genes, Subject.Body, Subject.Phenotype, Path, Fps);
			auto Says = [&](const TCHAR* What, int32 Stage) { return FString::Printf(TEXT("%s, %s à %.0f images/s%s"), What, PathNames[int32(Path)], Fps, Path >= EPath::Climb ? *FString::Printf(TEXT(", étape %d"), Stage) : TEXT("")); };
			TestLessEqual(Says(TEXT("Glissement de 95 % des appuis, en longueurs de patte"), R.SlipStage), Percentile(R.Slip, 0.95f), MaxSlipP95, 0.f);
			TestLessEqual(Says(TEXT("Enfoncement de 95 % des pieds"), R.DepthStage), Percentile(R.Depth, 0.95f), MaxDepthP95, 0.f);
			TestLessEqual(Says(TEXT("Enfoncement du pire pied"), R.DepthStage), Percentile(R.Depth, 1.f), MaxDepth, 0.f);
			TestLessEqual(Says(TEXT("Enfoncement de 95 % du ventre"), R.BellyStage), Percentile(R.Belly, 0.95f), MaxDepthP95, 0.f);
			TestEqual(Says(TEXT("Genoux trop pliés"), 0), R.Limits, 0);
			TestEqual(Says(TEXT("Pieds passés de l'autre côté du corps"), 0), R.Inversions, 0);
			TestEqual(Says(TEXT("Nombres non finis"), 0), R.NaN, 0);
		}
	}
	return !HasAnyErrors();
}

IMPLEMENT_COMPLEX_AUTOMATION_TEST(FEvoPassingTest, "Evolution.Creatures.Passages", EvoTest::Quick)

void FEvoPassingTest::GetTests(TArray<FString>& OutNames, TArray<FString>& OutCommands) const
{
	for (const TCHAR* Name : EvoPodium::Names) { OutNames.Add(Name); OutCommands.Add(Name); }
}

/** An animal sets off, turns, stops, eats and is alarmed without a jolt: nothing in its pose starts or stops at once, and its feet still hold the ground. */
bool FEvoPassingTest::RunTest(const FString& Name)
{
	using namespace EvoGaits;
	FSubject Subject;
	if (!Subject.Take(*this, Name)) { return false; }
	FPassing R = Pass(*Subject.Look, *Subject.Genes, Subject.Body, Subject.Phenotype, true);
	const FPassing AtOnce = Pass(*Subject.Look, *Subject.Genes, Subject.Body, Subject.Phenotype, false);
	AddInfo(FString::Printf(TEXT("Plus fort à-coup à 60 images/s, avec les ressorts puis sans : tête %.3f et %.3f épaisseur de corps, queue %.3f et %.3f, pieds %.3f et %.3f longueur de patte"), R.Head, AtOnce.Head, R.Tail, AtOnce.Tail, R.Foot, AtOnce.Foot));
	TestLessEqual(TEXT("À-coup de la tête, en épaisseurs de corps"), R.Head, MaxJolt, 0.f);
	TestLessEqual(TEXT("À-coup du bout de la queue, en épaisseurs de corps"), R.Tail, MaxJolt, 0.f);
	TestLessEqual(TEXT("À-coup des pieds, en longueurs de patte"), R.Foot, MaxFootJolt, 0.f);
	TestGreaterThan(TEXT("Un animal sans ressorts est vu sursauter, tête"), AtOnce.Head, MaxJolt, 0.f);
	TestLessEqual(TEXT("Glissement de 95 % des appuis, en longueurs de patte"), Percentile(R.Slip, 0.95f), MaxSlipP95, 0.f);
	TestLessEqual(TEXT("Enfoncement de 95 % des pieds"), Percentile(R.Depth, 0.95f), MaxDepthP95, 0.f);
	TestEqual(TEXT("Pieds laissés en l'air à l'arrêt"), R.InTheAir, 0);
	TestEqual(TEXT("Genoux trop pliés"), R.Limits, 0);
	TestEqual(TEXT("Nombres non finis"), R.NaN, 0);
	return !HasAnyErrors();
}

BEGIN_DEFINE_SPEC(FEvoGestureSpec, "Evolution.Creatures.Gestes", EvoTest::Quick)
	TUniquePtr<EvoGaits::FSubject> Subject;
	FEvoSkeletonPose Pose;

	void Take(const TCHAR* Name) { Subject->Take(*this, Name); }
	/** The pose of an action, with what the test adds to it. */
	void Build(EvoProbe::EAction Action, float Cycle, TFunctionRef<void(FEvoSkeletonInput&)> Set)
	{
		FEvoSkeletonInput In = EvoProbe::MakeInput(*Subject->Look, *Subject->Genes, Subject->Body.Genome, Subject->Phenotype, Action, Cycle, true);
		Set(In);
		EvoSkeleton::Build(Subject->Look->Skeleton, In, Pose);
	}
	/** Limbs that do not bear, arms and wings, with their length. */
	void EachFree(TFunctionRef<void(const FEvoLimbMark&, float)> Visit) const { for (const FEvoLimbMark& M : Pose.Marks) { if (M.bStub) { Visit(M, FMath::Max(M.Length, 1e-3f)); } } }
	float GetArm() const { float Arm = 1e-3f; EachFree([&Arm](const FEvoLimbMark&, float Length) { Arm = Length; }); return Arm; }
	FVector GetForward() const { return Pose.Trunk.Rotation.GetAxisX(); }
END_DEFINE_SPEC(FEvoGestureSpec)

void FEvoGestureSpec::Define()
{
	using EAction = EvoProbe::EAction;

	BeforeEach([this]() { Subject = MakeUnique<EvoGaits::FSubject>(); });

	It(TEXT("Une main monte à la bouche en mangeant, puis redescend"), [this]()
	{
		Take(TEXT("Bipède à mains"));
		float Nearest = UE_BIG_NUMBER, Farthest = 0.f;
		for (int32 Frame = 0; Frame < 90; ++Frame)
		{
			Build(EAction::Eat, 0.f, [Frame](FEvoSkeletonInput& In) { In.Time = Frame / 30.f; });
			EachFree([&](const FEvoLimbMark& M, float Length) { const float Away = FVector::Dist(M.Tip, Pose.Head.Origin) / Length; Nearest = FMath::Min(Nearest, Away); Farthest = FMath::Max(Farthest, Away); });
		}
		TestLessThan(TEXT("Main la plus proche de la bouche, en longueurs de bras"), Nearest, 0.6f);
		TestGreaterThan(TEXT("Chemin de la main"), Farthest - Nearest, 0.4f);
	});

	It(TEXT("Sur un tronc, les mains passent l'une après l'autre au-dessus des épaules"), [this]()
	{
		Take(TEXT("Bipède à mains"));
		Build(EAction::Rest, 0.f, [](FEvoSkeletonInput&) {});
		const float Arm = GetArm();
		float High = -UE_BIG_NUMBER, Low = UE_BIG_NUMBER;
		for (int32 Frame = 0; Frame < 90; ++Frame)
		{
			Build(EAction::Walk, Frame / 30.f, [Arm](FEvoSkeletonInput& In) { In.Grip = 0.3f * Arm; });
			EachFree([&](const FEvoLimbMark& M, float Length) { const float Ahead = ((M.Tip - M.Root) | GetForward()) / Length; High = FMath::Max(High, Ahead); Low = FMath::Min(Low, Ahead); });
		}
		TestGreaterThan(TEXT("Main la plus haute au-dessus de l'épaule, en longueurs de bras"), High, 0.6f);
		TestGreaterThan(TEXT("Écart entre les deux mains"), High - Low, 0.2f);
	});

	It(TEXT("Une main va chercher au sol et au bout des branches"), [this]()
	{
		Take(TEXT("Bipède à mains"));
		for (const float High : { -1.f, 1.f })
		{
			Build(EAction::Rest, 0.f, [High](FEvoSkeletonInput& In) { In.ReachAmount = In.GraspClose = 1.f; In.ReachHigh = High; });
			if (!TestTrue(TEXT("Le geste a un but"), Pose.bReach)) { return; }
			const FVector Target = Pose.ReachTarget;
			const float Arm = GetArm(), Miss = FVector::Dist(Pose.ReachTip, Target) / Arm;
			Build(EAction::Rest, 0.f, [High](FEvoSkeletonInput& In) { In.ReachHigh = High; In.GraspClose = 1.f; });
			float Rest = UE_BIG_NUMBER;
			EachFree([&](const FEvoLimbMark& M, float) { if (M.Side > 0.f) { Rest = FMath::Min(Rest, float(FVector::Dist(M.Tip, Target)) / Arm); } });
			const TCHAR* Where = High < 0.f ? TEXT("au sol") : TEXT("aux branches");
			TestLessThan(FString::Printf(TEXT("Distance au but %s, en longueurs de bras"), Where), Miss, 0.35f);
			TestLessThan(FString::Printf(TEXT("Distance au but %s, contre la main au repos"), Where), Miss, Rest - 0.2f);
		}
	});

	It(TEXT("Une charge est tenue devant la poitrine"), [this]()
	{
		Take(TEXT("Bipède à mains"));
		Build(EAction::Walk, 0.3f, [](FEvoSkeletonInput& In) { In.HoldAmount = In.GraspClose = 1.f; });
		const int32 Empty = Pose.Beads.Num();
		Build(EAction::Walk, 0.3f, [](FEvoSkeletonInput& In) { In.HoldAmount = In.GraspClose = 1.f; In.HeldSize = 0.2f; });
		if (!TestTrue(TEXT("Elle est tenue"), Pose.bHeld)) { return; }
		TestEqual(TEXT("Pièces dessinées de plus"), Pose.Beads.Num() - Empty, 1);
		TestGreaterThan(TEXT("Avance sur le tronc"), float((Pose.HeldPoint - Pose.Trunk.Origin) | GetForward()), 0.f, 0.f);
		TestLessThan(TEXT("Distance au tronc, en longueurs de bras"), float(FVector::Dist(Pose.HeldPoint, Pose.Trunk.Origin)) / GetArm(), 2.5f);
	});

	It(TEXT("Les deux bras poussent vers l'avant dans une lutte"), [this]()
	{
		Take(TEXT("Bipède à mains"));
		Build(EAction::Rest, 0.f, [](FEvoSkeletonInput& In) { In.WrestleAmount = 1.f; });
		float Least = UE_BIG_NUMBER;
		EachFree([&](const FEvoLimbMark& M, float Length) { Least = FMath::Min(Least, float((M.Tip - M.Root) | GetForward()) / Length); });
		TestGreaterThan(TEXT("Bras le moins tendu, en longueurs de bras"), Least, 0.6f);
	});

	It(TEXT("Les ailes s'ouvrent et battent en vol, et se replient au sol"), [this]()
	{
		Take(TEXT("Bipède ailé"));
		float Folded = 0.f, Open = 0.f, High = -UE_BIG_NUMBER, Low = UE_BIG_NUMBER;
		for (int32 Frame = 0; Frame < 60; ++Frame)
		{
			Build(EAction::Rest, 0.f, [Frame](FEvoSkeletonInput& In) { In.Time = Frame / 60.f; });
			EachFree([&](const FEvoLimbMark& M, float Length) { Folded = FMath::Max(Folded, float(FMath::Abs(M.Tip.Y - M.Root.Y)) / Length); });
			Build(EAction::Glide, 0.f, [Frame](FEvoSkeletonInput& In) { In.Time = Frame / 60.f; In.FlyAmount = 1.f; });
			EachFree([&](const FEvoLimbMark& M, float Length)
			{
				const float Height = float(M.Tip.Z - M.Root.Z) / Length;
				Open = FMath::Max(Open, float(FMath::Abs(M.Tip.Y - M.Root.Y)) / Length);
				High = FMath::Max(High, Height);
				Low = FMath::Min(Low, Height);
			});
		}
		TestGreaterThan(TEXT("Envergure en vol, en longueurs d'aile"), Open, 0.7f);
		TestLessThan(TEXT("Envergure repliée, contre l'envergure en vol"), Folded, Open - 0.2f);
		TestGreaterThan(TEXT("Hauteur du battement"), High - Low, 0.4f);
	});

	It(TEXT("Un geste dessiné en courbes se joue quand l'animal fait ce qu'il attend, et laisse le corps tranquille le reste du temps"), [this]()
	{
		const TCHAR* Names[] = { TEXT("Serpent"), TEXT("Bipède à longue queue"), TEXT("Quadrupède") };
		for (const TCHAR* Name : Names)
		{
			Take(Name);
			FEvoSkeletonLook Look = Subject->Look->Skeleton;
			FEvoGesture& Gesture = Look.AddedGestures.AddDefaulted_GetRef();
			Gesture.Cue = EEvoGestureCue::Idle;
			for (FRuntimeFloatCurve* Keys : { &Gesture.NeckYaw, &Gesture.TailYaw })
			{
				Keys->GetRichCurve()->AddKey(0.f, 0.f);
				Keys->GetRichCurve()->AddKey(0.5f, 40.f);
				Keys->GetRichCurve()->AddKey(1.f, 0.f);
			}
			// How far the gesture takes the head and the tip of the tail from where they would be, in girths.
			auto Measure = [&](EAction Action)
			{
				FVector2f Away = FVector2f::ZeroVector;
				for (int32 Frame = 0; Frame < 60; ++Frame)
				{
					FEvoSkeletonInput In = EvoProbe::MakeInput(*Subject->Look, *Subject->Genes, Subject->Body.Genome, Subject->Phenotype, Action, Frame / 60.f, true);
					In.Time = Frame / 60.f;
					Build(Action, In.Cycle, [&In](FEvoSkeletonInput& Same) { Same = In; });
					FEvoSkeletonPose With;
					EvoSkeleton::Build(Look, In, With);
					Away.X = FMath::Max(Away.X, float(FVector::Dist(With.Head.Origin, Pose.Head.Origin)) / Look.GirthScale);
					Away.Y = FMath::Max(Away.Y, float(FVector::Dist(With.Beads[With.SpineFirst].Center, Pose.Beads[Pose.SpineFirst].Center)) / Look.GirthScale);
				}
				return Away;
			};
			const FVector2f Standing = Measure(EAction::Rest), Walking = Measure(EAction::Walk);
			TestGreaterThan(FString::Printf(TEXT("%s debout : chemin de la tête, en épaisseurs de corps"), Name), Standing.X, 0.2f);
			TestGreaterThan(FString::Printf(TEXT("%s debout : chemin de la queue"), Name), Standing.Y, 0.2f);
			TestEqual(FString::Printf(TEXT("%s en marche : chemin de la tête et de la queue"), Name), Walking.X + Walking.Y, 0.f, 0.f);
		}
	});

	AfterEach([this]() { Subject.Reset(); });
}

#endif
