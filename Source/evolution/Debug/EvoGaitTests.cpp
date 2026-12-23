// Evolution — podium of the gaits (phase 7C): twelve reference bodies walked along imposed paths at fixed frame rates,
// the skeleton built as the renderer builds it, and its contacts measured (slip, penetration, joint limits, jerk).

#include "Core/EvoTypes.h"
#include "Creatures/EvoCreatureMotion.h"
#include "Creatures/EvoCreatureSkeleton.h"
#include "Creatures/EvoLayerMoves.h"
#include "Creatures/EvoCreatureVisualSet.h"
#include "Creatures/EvoSpeciesArchetype.h"
#include "Debug/EvoBodyProbe.h"
#include "Genetics/EvoBodyGraph.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Core/EvoOrbitCameraPawn.h"
#include "Core/EvoPlayerController.h"
#include "Planet/EvoHexGrid.h"
#include "Planet/EvoPlanet.h"
#include "Planet/EvoSkyEnvironment.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

#if !UE_BUILD_SHIPPING
namespace EvoGaitTests
{
	enum class EPath : uint8 { Walk, StartStop, Turn, Slope, Swim, Glide, Climb, Descend, Branch, Dig, TakeOff, Landing, Dive, Surface, ShoreIn, ShoreOut, Count };
	static const TCHAR* PathNames[] = { TEXT("walk"), TEXT("start-stop"), TEXT("turn"), TEXT("slope"), TEXT("swim"), TEXT("glide"), TEXT("climb"), TEXT("descend"),
		TEXT("branch"), TEXT("dig"), TEXT("take-off"), TEXT("landing"), TEXT("dive"), TEXT("surface"), TEXT("shore-in"), TEXT("shore-out") };
	static_assert(UE_ARRAY_COUNT(PathNames) == static_cast<int32>(EPath::Count), "a name per path");

	struct FBody
	{
		FString Name;
		FEvoGenome Genome;
		TArray<EPath> Paths;
	};

	/** Thresholds of the instruction (7C, C3): slip and penetration in limb lengths. */
	static constexpr float MaxSlipP95 = 0.03f, MaxDepthP95 = 0.02f, MaxDepth = 0.05f, MinKnee = 15.f, BoundKnee = 177.f, MaxBoundShare = 0.01f;
	/** Largest change of motion in one frame at 60 fps: head and tail in girths (a body whose gestures start at once does more than 1), feet in limb
	 *  lengths (0.1 touching down, twice that in a quick step on short legs). */
	static constexpr float MaxJolt = 0.15f, MaxFootJolt = 0.25f;

	static float Percentile(TArray<float>& Values, float P)
	{
		if (Values.IsEmpty()) { return 0.f; }
		Values.Sort();
		return Values[FMath::Clamp(FMath::FloorToInt(P * (Values.Num() - 1)), 0, Values.Num() - 1)];
	}

	static TArray<FBody> MakeBodies(const UEvoGenomeConfig& Config)
	{
		const FEvoGenome Default = Config.MakeDefaultGenome();
		const int32 Legs = Config.FindModule(Config.LegsModule);
		auto Make = [&](const TCHAR* Name, int32 Pairs, std::initializer_list<TPair<const TCHAR*, float>> Genes, std::initializer_list<TPair<const TCHAR*, int32>> Modules = {})
		{
			FBody B;
			B.Name = Name;
			B.Genome = Default;
			if (Legs != INDEX_NONE) { B.Genome.SetModule(Legs, Pairs); }
			for (const TPair<const TCHAR*, float>& Gene : Genes) { B.Genome.Set(Config.FindGene(Gene.Key), Gene.Value); }
			for (const TPair<const TCHAR*, int32>& Module : Modules) { B.Genome.SetModule(Config.FindModule(Module.Key), Module.Value); }
			B.Paths = { EPath::Walk, EPath::StartStop, EPath::Turn, EPath::Slope };
			return B;
		};
		TArray<FBody> Out;
		Out.Add(Make(TEXT("1 serpent"), 0, { { TEXT("BodyLength"), 0.7f }, { TEXT("TailLength"), 0.6f } }));
		// Buds on a crawling body: drawn, pushing, never lifting it.
		FBody Buds = Make(TEXT("2 serpent with buds"), 0, { { TEXT("BodyLength"), 0.7f }, { TEXT("TailLength"), 0.6f } });
		Config.MaterializeBodyGraph(Buds.Genome);
		for (const float Place : { 0.34f, -0.34f })
		{
			FEvoBodyGenome& G = Buds.Genome.BodyGraph;
			const uint8 Key = G.FreePairKey();
			FEvoAppendageGene& P = G.Pairs[G.NumPairs++];
			P = FEvoAppendageGene();
			P.Key = Key;
			P.Identity = P.Ancestral = EEvoAppendageIdentity::Leg;
			P.Origin = EEvoAppendageOrigin::Test;
			P.Growth = 0.2f;
			EvoBodyGraph::PlaceOnTrunk(G, P, Place);
		}
		Config.Sanitize(Buds.Genome);
		Out.Add(Buds);
		Out.Add(Make(TEXT("3 low saurian"), 2, { { TEXT("BodyLength"), 0.6f }, { TEXT("Proportions"), 0.15f }, { TEXT("TailLength"), 0.7f } }));
		FBody Quadruped = Make(TEXT("4 quadruped"), 2, {});
		Quadruped.Paths.Append({ EPath::Dig, EPath::ShoreIn, EPath::ShoreOut });
		Out.Add(Quadruped);
		Out.Add(Make(TEXT("5a biped long tail"), 1, { { TEXT("TailLength"), 0.85f }, { TEXT("Proportions"), 0.7f } }));
		Out.Add(Make(TEXT("5b biped short tail"), 1, { { TEXT("TailLength"), 0.2f }, { TEXT("Proportions"), 0.7f } }));
		Out.Add(Make(TEXT("6 hexapod"), 3, { { TEXT("BodyLength"), 0.5f } }));
		Out.Add(Make(TEXT("7 octopod"), 4, { { TEXT("BodyLength"), 0.8f } }));
		FBody Long = Make(TEXT("8 long axis, eight pairs"), 0, { { TEXT("BodyLength"), 1.f } });
		Long.Genome.BodyGraph = EvoBodyGraph::MakeLegacy(Config.BodyGraph, 8, true, false);
		Config.Sanitize(Long.Genome);
		Out.Add(Long);
		Out.Add(Make(TEXT("9 long neck"), 2, { { TEXT("NeckLength"), 0.9f }, { TEXT("Proportions"), 0.65f } }));
		FBody Climber = Make(TEXT("10 climber"), 2, { { TEXT("Climbing"), 0.8f }, { TEXT("TailLength"), 0.7f } });
		Climber.Paths.Append({ EPath::Climb, EPath::Descend, EPath::Branch });
		Out.Add(Climber);
		FBody Glider = Make(TEXT("11 glider"), 2, { { TEXT("Climbing"), 0.7f } }, { { TEXT("Membrane"), 2 } });
		Glider.Paths.Append({ EPath::Glide, EPath::TakeOff, EPath::Landing });
		Out.Add(Glider);
		FBody Swimmer = Make(TEXT("12 swimmer"), 0, { { TEXT("BodyLength"), 0.6f }, { TEXT("TailLength"), 0.8f } }, { { TEXT("Fins"), 1 } });
		Swimmer.Paths.Append({ EPath::Swim, EPath::Dive, EPath::Surface, EPath::ShoreIn, EPath::ShoreOut });
		Out.Add(Swimmer);
		// Phase 7D: a biped balanced by its tail whose forelimbs no longer walk and end in hands (digits, a thumb, a claw).
		FBody Hands = Make(TEXT("13 biped with hands"), 1, { { TEXT("TailLength"), 0.85f }, { TEXT("Proportions"), 0.7f }, { TEXT("Climbing"), 0.6f } });
		Config.MaterializeBodyGraph(Hands.Genome);
		{
			FEvoBodyGenome& G = Hands.Genome.BodyGraph;
			const uint8 Key = G.FreePairKey();
			FEvoAppendageGene& P = G.Pairs[G.NumPairs++];
			P = FEvoAppendageGene();
			P.Key = Key;
			P.Identity = P.Ancestral = EEvoAppendageIdentity::Arm;
			P.Origin = EEvoAppendageOrigin::Test;
			P.Growth = 0.75f;
			P.Digits = 5;
			P.Opposition = 0.7f;
			P.Claw = 0.3f;
			P.Dexterity = 0.7f;
			EvoBodyGraph::PlaceOnTrunk(G, P, 0.34f);
		}
		Config.Sanitize(Hands.Genome);
		Hands.Paths.Append({ EPath::Climb, EPath::Descend });
		Out.Add(Hands);
		// Phase 7D: a light biped whose free forelimbs carry a wing membrane (flies), and a quadruped with webbed feet (swims).
		FBody Winged = Make(TEXT("14 winged biped"), 1, { { TEXT("TailLength"), 0.85f }, { TEXT("Proportions"), 0.6f }, { TEXT("Size"), 0.2f } });
		Config.MaterializeBodyGraph(Winged.Genome);
		{
			FEvoBodyGenome& G = Winged.Genome.BodyGraph;
			const uint8 Key = G.FreePairKey();
			FEvoAppendageGene& P = G.Pairs[G.NumPairs++];
			P = FEvoAppendageGene();
			P.Key = Key;
			P.Identity = P.Ancestral = EEvoAppendageIdentity::Arm;
			P.Origin = EEvoAppendageOrigin::Test;
			P.Growth = 1.f;
			P.Vane = 1.f;
			EvoBodyGraph::PlaceOnTrunk(G, P, 0.34f);
		}
		Config.Sanitize(Winged.Genome);
		Winged.Paths.Append({ EPath::TakeOff, EPath::Landing });
		Out.Add(Winged);
		FBody Webbed = Make(TEXT("15 webbed quadruped"), 2, { { TEXT("TailLength"), 0.6f } });
		Config.MaterializeBodyGraph(Webbed.Genome);
		for (int32 I = 0; I < Webbed.Genome.BodyGraph.NumPairs; ++I) { Webbed.Genome.BodyGraph.Pairs[I].Webbing = 0.9f; }
		Config.Sanitize(Webbed.Genome);
		Webbed.Paths.Append({ EPath::Swim, EPath::ShoreIn, EPath::ShoreOut });
		Out.Add(Webbed);
		return Out;
	}

	struct FResult
	{
		int32 Samples = 0, Planted = 0, Limits = 0, Bounded = 0, Bent = 0, Inversions = 0, NaN = 0, Anchors = 0, Releases = 0;
		TArray<float> Slip, Depth, Belly, Jerk;
		/** Moves between layers: the part of the path of the worst slip, foot depth and belly (EvoLayerMoves stages). */
		int32 SlipStage = 0, DepthStage = 0, BellyStage = 0;
		float WorstSlip = 0.f, WorstDepth = 0.f, WorstBelly = 0.f, WorstBellyProgress = 0.f;
		FVector WorstBellyAt = FVector::ZeroVector;
	};

	/**
	 * A move between layers on the podium (flat world, Z up), as the renderer draws it near the camera: the path of
	 * EvoLayerMoves, the feet on the bark, the ground at the foot of the tree or the relief, anchors kept between frames.
	 * Sizes in body radii, as in the game (a tree about five radii high, crowns at 0.89 of it, air 5.5 radii up).
	 */
	static FResult Transit(const UEvoCreatureVisualSet& Set, const UEvoGenomeConfig& Config, const FBody& Body, const FEvoPhenotype& P, EPath Path, float Fps)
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
		struct FTrack { bool bPlanted = false; FVector Anchor; TArray<FVector, TInlineAllocator<4>> Last; };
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
			// Taking off and landing: the wings of the body graph beat as they open (phase 7D).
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
			++R.Samples;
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
				R.Bounded += Knee > BoundKnee;
				++R.Bent;
				R.Inversions += Mark.Tip.Y * Mark.Side < -0.05f * L;
				const FVector World = BodyToWorld.TransformPosition(Mark.Tip);
				if (bContacts)
				{
					const float FootDepth = FMath::Max(0.f, -Clearance(World)) / L;
					R.Depth.Add(FootDepth);
					if (FootDepth > R.WorstDepth) { R.WorstDepth = FootDepth; R.DepthStage = Move.Stage; }
					if (Mark.bPlanted)
					{
						++R.Planted;
						if (!Track.bPlanted) { Track.Anchor = World; ++R.Anchors; }
						const float Slip = FVector::Dist(World, Track.Anchor) / L;
						R.Slip.Add(Slip);
						if (Slip > R.WorstSlip) { R.WorstSlip = Slip; R.SlipStage = Move.Stage; }
					}
					Track.bPlanted = Mark.bPlanted;
				}
				else { Track.bPlanted = false; }
				Track.Last.Add(Mark.Tip);
				if (Track.Last.Num() > 4) { Track.Last.RemoveAt(0); }
				if (Track.Last.Num() == 4)
				{
					const FVector Third = Track.Last[3] - 3.f * Track.Last[2] + 3.f * Track.Last[1] - Track.Last[0];
					R.Jerk.Add(Third.Size() / (L * Dt * Dt * Dt));
				}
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
					if (Belly > R.WorstBelly) { R.WorstBelly = Belly; R.BellyStage = Move.Stage; R.WorstBellyAt = Bead.Center; R.WorstBellyProgress = M.Progress; }
				}
			}
		}
		R.Releases = Contacts.Releases;
		return R;
	}

	/** Walks one body along one path at one frame rate, as the renderer would draw it near the camera. */
	static FResult Walk(const UEvoCreatureVisualSet& Set, const UEvoGenomeConfig& Config, const FBody& Body, const FEvoPhenotype& P, EPath Path, float Fps)
	{
		FResult R;
		const FEvoSkeletonLook& Look = Set.Skeleton;
		const float Dt = 1.f / Fps, Duration = 4.f;
		const float Cycle = EvoSkeleton::CycleLength(Look, P.Body, 1.f);
		const float Speed = Cycle; // one step cycle per second
		const float Slope = Path == EPath::Slope ? 0.25f : 0.f;
		FVector2D Position = FVector2D::ZeroVector;
		float Heading = 0.f, Distance = 0.f;
		struct FTrack { bool bPlanted = false; FVector2D Anchor; TArray<FVector, TInlineAllocator<4>> Last; };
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
			++R.Samples;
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
				R.Bounded += Knee > BoundKnee;
				++R.Bent;
				// A foot past the midline of the body, on the other side, is a left/right inversion.
				R.Inversions += M.Tip.Y * M.Side < -0.05f * L;
				if (bContacts)
				{
					R.Depth.Add(FMath::Max(0.f, In.GroundHeight(M.Tip) - M.Tip.Z) / L);
					const FVector World = Rotation.RotateVector(M.Tip);
					const FVector2D XY = Position + FVector2D(World.X, World.Y);
					if (M.bPlanted)
					{
						++R.Planted;
						if (!Track.bPlanted) { Track.Anchor = XY; ++R.Anchors; }
						R.Slip.Add(FVector2D::Distance(XY, Track.Anchor) / L);
					}
					Track.bPlanted = M.bPlanted;
				}
				// Jerk of the foot in the body frame (the motion of the body taken away), per limb length and frame time cubed.
				Track.Last.Add(M.Tip);
				if (Track.Last.Num() > 4) { Track.Last.RemoveAt(0); }
				if (Track.Last.Num() == 4)
				{
					const FVector Third = Track.Last[3] - 3.f * Track.Last[2] + 3.f * Track.Last[1] - Track.Last[0];
					R.Jerk.Add(Third.Size() / (L * Dt * Dt * Dt));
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
		R.Releases = Contacts.Releases;
		return R;
	}

	/** The motion of a part of the body: carried by the body, carried without turning with it, and in the world. */
	struct FTrace
	{
		FVector Last[3], Step[3];
		int32 Seen = 0;

		/** How much its motion changed since the last frame, in the frame where it changed least: a part that follows the body or stays on the ground is
		 *  steady; one that jumps is not, however short the jump. */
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

	/** Largest changes of motion from one frame to the next: head and tip of the tail in girths, feet in limb lengths. */
	struct FPassing
	{
		float Head = 0.f, Tail = 0.f, Foot = 0.f;
		TArray<float> Slip, Depth;
		int32 NaN = 0, Limits = 0, InTheAir = 0;
	};

	/**
	 * An animal that sets off, turns to the next cell, stops, eats, looks up at an alarm and sets off again, near the camera: what the renderer
	 * does with it, with the springs of EvoMotion or (bEased off) with every thing it does starting and stopping at once.
	 */
	static FPassing Pass(const UEvoCreatureVisualSet& Set, const UEvoGenomeConfig& Config, const FBody& Body, const FEvoPhenotype& P, float Fps, bool bEased)
	{
		FPassing R;
		const FEvoSkeletonLook& Look = Set.Skeleton;
		const float Dt = 1.f / Fps, G = Look.GirthScale, Cycle = EvoSkeleton::CycleLength(Look, P.Body, 1.f);
		FEvoMotionState Motion;
		FEvoFootAnchors Contacts;
		FEvoSkeletonPose Pose;
		TMap<int32, FVector> Planted;
		TMap<int32, FTrace> Feet;
		FTrace Head, Tail;
		FVector Position = FVector::ZeroVector, Forward = FVector::ForwardVector;
		float Cycles = 0.f, TurnPerCycle = 0.f, TurnRate = 0.f;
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
			auto Angle = [](const FVector& From, const FVector& To) { return static_cast<float>(FMath::Atan2((From ^ To).Z, From | To)); };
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
			if (Pose.Head.Origin.ContainsNaN() || Pose.Tail.Origin.ContainsNaN()) { ++R.NaN; continue; }

			R.Head = FMath::Max(R.Head, Head.Jolt(Pose.Head.Origin, In.BodyToWorld) / G);
			R.Tail = FMath::Max(R.Tail, Tail.Jolt(Pose.Tail.Origin + Pose.Tail.Rotation.GetAxisX() * (2.f * Pose.Tail.Extent.X), In.BodyToWorld) / G);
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

	static void Run(const TArray<FString>& Args, UWorld* World)
	{
		const auto* Sim = World ? World->GetSubsystem<UEvoSimulationSubsystem>() : nullptr;
		const UEvoGenomeConfig* Config = Sim ? Sim->GetGenomeConfig() : nullptr;
		const UEvoSpeciesArchetype* Archetype = Sim ? Sim->GetArchetype(0) : nullptr;
		if (!Config || !Archetype || !Archetype->Visuals) { UE_LOG(LogEvolution, Display, TEXT("evo.TestGaits: FAILED (no genome config or visual set)")); return; }
		const UEvoCreatureVisualSet& Set = *Archetype->Visuals;
		FString Csv = TEXT("body,path,fps,samples,anchors,releases,slip_p95,slip_max,depth_p95,depth_max,belly_p95,knee_out,knee_bound_share,jerk_p95,inversions,nan,verdict,worst_stages\n");
		int32 Failed = 0, Rows = 0;
		TArray<FString> Worst;
		for (const FBody& Body : MakeBodies(*Config))
		{
			const FEvoPhenotype P = Sim->ComputePhenotype(Body.Genome, 0);
			for (const EPath Path : Body.Paths)
			{
				for (const float Fps : { 30.f, 60.f, 120.f, 144.f })
				{
					FResult R = Path >= EPath::Climb ? Transit(Set, *Config, Body, P, Path, Fps) : Walk(Set, *Config, Body, P, Path, Fps);
					const float SlipP95 = Percentile(R.Slip, 0.95f), SlipMax = R.Slip.IsEmpty() ? 0.f : R.Slip.Last();
					const float DepthP95 = Percentile(R.Depth, 0.95f), DepthMax = R.Depth.IsEmpty() ? 0.f : R.Depth.Last();
					const float BellyP95 = Percentile(R.Belly, 0.95f), JerkP95 = Percentile(R.Jerk, 0.95f);
					const float BoundShare = R.Bent > 0 ? static_cast<float>(R.Bounded) / R.Bent : 0.f;
					TArray<FString> Faults;
					if (SlipP95 > MaxSlipP95) { Faults.Add(FString::Printf(TEXT("slip p95 %.3f"), SlipP95)); }
					if (DepthP95 > MaxDepthP95 || DepthMax > MaxDepth) { Faults.Add(FString::Printf(TEXT("depth p95 %.3f max %.3f"), DepthP95, DepthMax)); }
					if (BellyP95 > MaxDepthP95) { Faults.Add(FString::Printf(TEXT("belly p95 %.3f"), BellyP95)); }
					if (R.Limits > 0) { Faults.Add(FString::Printf(TEXT("%d knees past their limit"), R.Limits)); }
					if (R.Inversions > 0) { Faults.Add(FString::Printf(TEXT("%d left/right inversions"), R.Inversions)); }
					if (R.NaN > 0) { Faults.Add(TEXT("NaN")); }
					const bool bPass = Faults.IsEmpty();
					Failed += !bPass;
					++Rows;
					if (BoundShare > MaxBoundShare) { UE_LOG(LogEvolution, Display, TEXT("  gaits: %s %s at %.0f fps: %.1f%% of knees at the edge of reach (alert)"), *Body.Name, PathNames[static_cast<int32>(Path)], Fps, 100.f * BoundShare); }
					if (!bPass && Fps == 60.f) { Worst.Add(FString::Printf(TEXT("%s %s: %s"), *Body.Name, PathNames[static_cast<int32>(Path)], *FString::Join(Faults, TEXT(", ")))); }
					Csv += FString::Printf(TEXT("%s,%s,%.0f,%d,%d,%d,%.4f,%.4f,%.4f,%.4f,%.4f,%d,%.4f,%.1f,%d,%d,%s,%s\n"), *Body.Name, PathNames[static_cast<int32>(Path)], Fps, R.Samples, R.Anchors, R.Releases,
						SlipP95, SlipMax, DepthP95, DepthMax, BellyP95, R.Limits, BoundShare, JerkP95, R.Inversions, R.NaN, bPass ? TEXT("pass") : TEXT("fail"),
						Path >= EPath::Climb ? *FString::Printf(TEXT("slip %d depth %d belly %d (max %.3f at %.2f; bead %.2f %.2f %.2f)"), R.SlipStage, R.DepthStage, R.BellyStage, R.WorstBelly, R.WorstBellyProgress, R.WorstBellyAt.X, R.WorstBellyAt.Y, R.WorstBellyAt.Z) : TEXT(""));
				}
			}
		}
		// From one thing to the next: nothing jolts, and the feet still hold the ground.
		for (const FBody& Body : MakeBodies(*Config))
		{
			const FEvoPhenotype P = Sim->ComputePhenotype(Body.Genome, 0);
			FPassing Before = Pass(Set, *Config, Body, P, 60.f, false), After = Pass(Set, *Config, Body, P, 60.f, true);
			const float Slip = Percentile(After.Slip, 0.95f), Depth = Percentile(After.Depth, 0.95f);
			const bool bPass = After.Head <= MaxJolt && After.Tail <= MaxJolt && After.Foot <= MaxFootJolt && Slip <= MaxSlipP95 && Depth <= MaxDepthP95 && After.NaN == 0 && After.Limits == 0 && After.InTheAir == 0;
			Failed += !bPass;
			++Rows;
			UE_LOG(LogEvolution, Display, TEXT("  passing: %s: largest jolt at 60 fps, head %.3f girths (at once %.3f), tail %.3f (%.3f), feet %.3f limb lengths (%.3f); slip p95 %.3f, depth p95 %.3f, feet left in the air %d (at once %d) (%s)"), *Body.Name,
				After.Head, Before.Head, After.Tail, Before.Tail, After.Foot, Before.Foot, Slip, Depth, After.InTheAir, Before.InTheAir, bPass ? TEXT("pass") : TEXT("fail"));
		}
		// A gesture made of curves plays while the animal does what it waits for, and leaves the body alone the rest of the time.
		{
			FEvoSkeletonLook Look = Set.Skeleton;
			FEvoGesture& Gesture = Look.AddedGestures.AddDefaulted_GetRef();
			Gesture.Cue = EEvoGestureCue::Idle;
			for (FRuntimeFloatCurve* Keys : { &Gesture.NeckYaw, &Gesture.TailYaw })
			{
				Keys->GetRichCurve()->AddKey(0.f, 0.f);
				Keys->GetRichCurve()->AddKey(0.5f, 40.f);
				Keys->GetRichCurve()->AddKey(1.f, 0.f);
			}
			float Played = 1.f, Else = 0.f;
			for (const int32 Pairs : { 0, 1, 2 })
			{
				FEvoGenome Genome = Config->MakeDefaultGenome();
				Genome.SetModule(Config->FindModule(Config->LegsModule), Pairs);
				const FEvoPhenotype P = Sim->ComputePhenotype(Genome, 0);
				float Head[2] = {}, Tail[2] = {};
				for (int32 Frame = 0; Frame < 60; ++Frame)
				{
					for (const bool bWalks : { false, true })
					{
						FEvoSkeletonInput In = EvoProbe::MakeInput(Set, *Config, Genome, P, bWalks ? EvoProbe::EAction::Walk : EvoProbe::EAction::Rest, Frame / 60.f, true);
						In.Time = Frame / 60.f;
						FEvoSkeletonPose With, Without;
						EvoSkeleton::Build(Look, In, With);
						EvoSkeleton::Build(Set.Skeleton, In, Without);
						Head[bWalks] = FMath::Max(Head[bWalks], static_cast<float>(FVector::Dist(With.Head.Origin, Without.Head.Origin)) / Look.GirthScale);
						// The bead at the tip of the tail comes first in the spine: the first segment that is no haunch.
						const auto IsSpine = [](const FEvoSkeletonBead& Bead) { return Bead.Piece == EEvoSkeletonPiece::Segment && Bead.Tube != 0.4f; };
						const FEvoSkeletonBead* A = With.Beads.FindByPredicate(IsSpine);
						const FEvoSkeletonBead* B = Without.Beads.FindByPredicate(IsSpine);
						if (A && B) { Tail[bWalks] = FMath::Max(Tail[bWalks], static_cast<float>(FVector::Dist(A->Center, B->Center)) / Look.GirthScale); }
					}
				}
				Played = FMath::Min(Played, FMath::Min(Head[0], Tail[0]));
				Else = FMath::Max(Else, FMath::Max(Head[1], Tail[1]));
			}
			const bool bAdded = Played > 0.2f && Else == 0.f;
			Failed += !bAdded;
			++Rows;
			UE_LOG(LogEvolution, Display, TEXT("  gestures: one made of curves moves the head and the tail by %.2f girths at least while the animal stands, %.2f while it walks (%s)"), Played, Else, bAdded ? TEXT("pass") : TEXT("fail"));
		}
		// Gestures of the hands and wings (phase 7D), measured on the posed limbs that do not bear: a hand reaches the mouth
		// while eating and goes back down, hands climb above the shoulders on a trunk, wings spread and beat in flight.
		{
			const TArray<FBody> Bodies = MakeBodies(*Config);
			const FBody* Hands = Bodies.FindByPredicate([](const FBody& B) { return B.Name.StartsWith(TEXT("13 ")); });
			const FBody* Winged = Bodies.FindByPredicate([](const FBody& B) { return B.Name.StartsWith(TEXT("14 ")); });
			auto Stubs = [](const FEvoSkeletonPose& Pose, TFunctionRef<void(const FEvoLimbMark&)> Visit) { for (const FEvoLimbMark& M : Pose.Marks) { if (M.bStub) { Visit(M); } } };
			FEvoSkeletonPose Pose;
			if (Hands)
			{
				const FEvoPhenotype P = Sim->ComputePhenotype(Hands->Genome, 0);
				float Nearest = UE_BIG_NUMBER, Farthest = 0.f, Reach = 0.f, ClimbHigh = -UE_BIG_NUMBER, ClimbLow = UE_BIG_NUMBER;
				for (int32 Frame = 0; Frame < 90; ++Frame)
				{
					FEvoSkeletonInput In = EvoProbe::MakeInput(Set, *Config, Hands->Genome, P, EvoProbe::EAction::Eat, 0.f, true);
					In.Time = Frame / 30.f;
					EvoSkeleton::Build(Set.Skeleton, In, Pose);
					Stubs(Pose, [&](const FEvoLimbMark& M)
					{
						const float D = FVector::Dist(M.Tip, Pose.Head.Origin) / FMath::Max(M.Length, 1e-3f);
						Nearest = FMath::Min(Nearest, D);
						Farthest = FMath::Max(Farthest, D);
						Reach = M.Length;
					});
					// On a trunk: the body upright (as EvoLayerMoves stands it), the hands reach along the trunk above the shoulders.
					FEvoSkeletonInput Up = EvoProbe::MakeInput(Set, *Config, Hands->Genome, P, EvoProbe::EAction::Walk, Frame / 30.f, true);
					Up.Grip = 0.3f * Reach;
					EvoSkeleton::Build(Set.Skeleton, Up, Pose);
					const FVector Along = Pose.Trunk.Rotation.GetAxisX();
					Stubs(Pose, [&](const FEvoLimbMark& M)
					{
						const float Ahead = ((M.Tip - M.Root) | Along) / FMath::Max(M.Length, 1e-3f);
						ClimbHigh = FMath::Max(ClimbHigh, Ahead);
						ClimbLow = FMath::Min(ClimbLow, Ahead);
					});
				}
				const bool bFeed = Nearest < 0.6f && Farthest > Nearest + 0.4f;
				const bool bClimb = ClimbHigh > 0.6f && ClimbHigh - ClimbLow > 0.2f;
				Failed += !bFeed + !bClimb;
				Rows += 2;
				UE_LOG(LogEvolution, Display, TEXT("  gestures: hand to mouth %.2f to %.2f arm lengths (%s); hand over hand on a trunk %.2f to %.2f arm lengths ahead of the shoulder (%s)"),
					Nearest, Farthest, bFeed ? TEXT("pass") : TEXT("fail"), ClimbLow, ClimbHigh, bClimb ? TEXT("pass") : TEXT("fail"));

				// Free limbs at work (phase 7D-2): the hand goes to its target (down to the ground, up to the tips of the branches)
				// much closer than at rest; the load is held in front of the chest with the hand closed on it; both arms push
				// forward in a wrestle.
				float Error[2] = {}, Rest[2] = {};
				for (int32 Side = 0; Side < 2; ++Side)
				{
					for (const bool bReaching : { false, true })
					{
						FEvoSkeletonInput In = EvoProbe::MakeInput(Set, *Config, Hands->Genome, P, EvoProbe::EAction::Rest, 0.f, true);
						In.ReachAmount = 1.f;
						In.ReachHigh = Side == 0 ? -1.f : 1.f;
						In.GraspClose = 1.f;
						EvoSkeleton::Build(Set.Skeleton, In, Pose);
						if (!Pose.bReach) { continue; }
						const FVector Target = Pose.ReachTarget;
						if (!bReaching)
						{
							In.ReachAmount = 0.f;
							EvoSkeleton::Build(Set.Skeleton, In, Pose);
							float RestTip = UE_BIG_NUMBER;
							Stubs(Pose, [&](const FEvoLimbMark& M) { if (M.Side > 0.f) { RestTip = FMath::Min(RestTip, FVector::Dist(M.Tip, Target) / FMath::Max(Reach, 1e-3f)); } });
							Rest[Side] = RestTip;
						}
						else { Error[Side] = FVector::Dist(Pose.ReachTip, Target) / FMath::Max(Reach, 1e-3f); }
					}
				}
				const bool bReach = Error[0] < 0.35f && Error[1] < 0.35f && Error[0] < Rest[0] - 0.2f && Error[1] < Rest[1] - 0.2f;
				FEvoSkeletonInput Holding = EvoProbe::MakeInput(Set, *Config, Hands->Genome, P, EvoProbe::EAction::Walk, 0.3f, true);
				Holding.HoldAmount = 1.f;
				Holding.GraspClose = 1.f;
				Holding.HeldSize = 0.2f;
				EvoSkeleton::Build(Set.Skeleton, Holding, Pose);
				const int32 HeldBeads = Pose.Beads.Num();
				const FVector Along = Pose.Trunk.Rotation.GetAxisX();
				const float Front = Pose.bHeld ? ((Pose.HeldPoint - Pose.Trunk.Origin) | Along) / FMath::Max(Reach, 1e-3f) : -1.f;
				const float Away = Pose.bHeld ? FVector::Dist(Pose.HeldPoint, Pose.Trunk.Origin) / FMath::Max(Reach, 1e-3f) : 99.f;
				Holding.HeldSize = 0.f;
				EvoSkeleton::Build(Set.Skeleton, Holding, Pose);
				const bool bHold = Front > 0.f && Away < 2.5f && HeldBeads == Pose.Beads.Num() + 1;
				FEvoSkeletonInput Push = EvoProbe::MakeInput(Set, *Config, Hands->Genome, P, EvoProbe::EAction::Rest, 0.f, true);
				Push.WrestleAmount = 1.f;
				EvoSkeleton::Build(Set.Skeleton, Push, Pose);
				float Forward = UE_BIG_NUMBER;
				Stubs(Pose, [&](const FEvoLimbMark& M) { Forward = FMath::Min(Forward, ((M.Tip - M.Root) | Pose.Trunk.Rotation.GetAxisX()) / FMath::Max(M.Length, 1e-3f)); });
				const bool bWrestle = Forward > 0.6f;
				Failed += !bReach + !bHold + !bWrestle;
				Rows += 3;
				UE_LOG(LogEvolution, Display, TEXT("  gestures: reach to the ground %.2f arm lengths from the target (rest %.2f), to the branch tips %.2f (rest %.2f) (%s); load held %.2f arm lengths in front of the trunk centre, %.2f from it (%s); wrestle arms %.2f ahead (%s)"),
					Error[0], Rest[0], Error[1], Rest[1], bReach ? TEXT("pass") : TEXT("fail"), Front, Away, bHold ? TEXT("pass") : TEXT("fail"), Forward, bWrestle ? TEXT("pass") : TEXT("fail"));
			}
			if (Winged)
			{
				const FEvoPhenotype P = Sim->ComputePhenotype(Winged->Genome, 0);
				float SpanRest = 0.f, SpanOpen = 0.f, High = -UE_BIG_NUMBER, Low = UE_BIG_NUMBER;
				for (int32 Frame = 0; Frame < 60; ++Frame)
				{
					for (const bool bFly : { false, true })
					{
						FEvoSkeletonInput In = EvoProbe::MakeInput(Set, *Config, Winged->Genome, P, bFly ? EvoProbe::EAction::Glide : EvoProbe::EAction::Rest, 0.f, true);
						In.FlyAmount = bFly ? 1.f : 0.f;
						In.Time = Frame / 60.f;
						EvoSkeleton::Build(Set.Skeleton, In, Pose);
						Stubs(Pose, [&](const FEvoLimbMark& M)
						{
							const float Span = FMath::Abs(M.Tip.Y - M.Root.Y) / FMath::Max(M.Length, 1e-3f);
							if (!bFly) { SpanRest = FMath::Max(SpanRest, Span); return; }
							SpanOpen = FMath::Max(SpanOpen, Span);
							const float Height = (M.Tip.Z - M.Root.Z) / FMath::Max(M.Length, 1e-3f);
							High = FMath::Max(High, Height);
							Low = FMath::Min(Low, Height);
						});
					}
				}
				const bool bWings = SpanOpen > 0.7f && SpanRest < SpanOpen - 0.2f && High - Low > 0.4f;
				Failed += !bWings;
				++Rows;
				UE_LOG(LogEvolution, Display, TEXT("  gestures: wings folded span %.2f, open %.2f arm lengths, beat %.2f to %.2f (%s)"), SpanRest, SpanOpen, Low, High, bWings ? TEXT("pass") : TEXT("fail"));
			}
		}
		const FString Folder = FPaths::ProjectSavedDir() / TEXT("Gaits");
		FFileHelper::SaveStringToFile(Csv, *(Folder / TEXT("gaits.csv")));
		for (const FString& Line : Worst) { UE_LOG(LogEvolution, Warning, TEXT("  gaits: %s"), *Line); }
		UE_LOG(LogEvolution, Display, TEXT("evo.TestGaits: %s (%d of %d body x path x frame rate rows within the thresholds: slip p95 <= %.2f, depth p95 <= %.2f and max <= %.2f limb lengths, no knee past %.0f deg) -> %s"),
			Failed == 0 ? TEXT("PASSED") : TEXT("FAILED"), Rows - Failed, Rows, MaxSlipP95, MaxDepthP95, MaxDepth, MinKnee, *FPaths::ConvertRelativePathToFull(Folder / TEXT("gaits.csv")));
	}

	/** Gives a podium body to a living adult in the open and follows it (disposable world): its gait as the game draws it. */
	static void Podium(const TArray<FString>& Args, UWorld* World)
	{
		auto* Sim = World ? World->GetSubsystem<UEvoSimulationSubsystem>() : nullptr;
		const UEvoGenomeConfig* Config = Sim ? Sim->GetGenomeConfig() : nullptr;
		if (!Config) { return; }
		const TArray<FBody> Bodies = MakeBodies(*Config);
		const int32 Wanted = Args.Num() ? FCString::Atoi(*Args[0]) : 0;
		if (!Bodies.IsValidIndex(Wanted)) { UE_LOG(LogEvolution, Display, TEXT("evo.Podium: %d bodies (0 to %d)"), Bodies.Num(), Bodies.Num() - 1); return; }
		const FEvoCreature* Model = nullptr;
		// Where: in the open (default), under a canopy with another canopy next to it (forest), or next to the sea (shore).
		const FString Place = Args.IsValidIndex(2) ? Args[2] : FString();
		const bool bForest = Place == TEXT("forest"), bShore = Place == TEXT("shore");
		auto Cover = [Sim](const FEvoCreature& Who)
		{
			float Sum = 4.f * Sim->GetTreeCover()[Who.Cell];
			for (const int32 Near : Sim->GetGrid().GetNeighbors(Who.Cell)) { Sum += Sim->GetTreeCover()[Near] + (Sim->GetAltitudes()[Near] < 0.f ? 0.5f : 0.f); }
			return Sum;
		};
		auto Fits = [Sim, bForest, bShore](const FEvoCreature& Who)
		{
			bool bNearCanopy = false, bNearSea = false;
			for (const int32 Near : Sim->GetGrid().GetNeighbors(Who.Cell)) { bNearCanopy |= Sim->HasCanopy(Near); bNearSea |= Sim->GetAltitudes()[Near] < 0.f; }
			return bForest ? Sim->HasCanopy(Who.Cell) && bNearCanopy : bShore ? bNearSea : true;
		};
		for (const FEvoCreature& C : Sim->GetCreatures())
		{
			if (!C.bAlive || C.Archetype != 0 || C.Layer != static_cast<uint8>(EEvoHabitatLayer::Ground) || !Fits(C)) { continue; }
			// In the open: the least wooded; in a forest: the most.
			if (!Model || (bForest ? Cover(C) > Cover(*Model) : Cover(C) < Cover(*Model))) { Model = &C; }
		}
		AEvoPlanet* Planet = nullptr;
		for (TActorIterator<AEvoPlanet> It(World); It; ++It) { Planet = *It; }
		if (!Model || !Planet) { return; }
		const int32 Id = Model->Id, Cell = Model->Cell;
		Sim->DevSetGenome(Id, Bodies[Wanted].Genome);
		const FVector Direction = Planet->GetCellNormal(Cell);
		for (TActorIterator<AEvoSkyEnvironment> It(World); It; ++It) { It->PointSunAt((Direction + FVector(0.f, 0.f, 0.35f)).GetSafeNormal()); }
		if (AEvoPlayerController* Controller = Cast<AEvoPlayerController>(World->GetFirstPlayerController()))
		{
			if (AEvoOrbitCameraPawn* Camera = Cast<AEvoOrbitCameraPawn>(Controller->GetPawn())) { Camera->JumpTo(Direction, Args.IsValidIndex(1) ? FCString::Atof(*Args[1]) : 0.022f); }
			Controller->FollowCreature(Id);
		}
		UE_LOG(LogEvolution, Display, TEXT("evo.Podium %d: %s on creature %d"), Wanted, *Bodies[Wanted].Name, Id);
	}

	static FAutoConsoleCommandWithWorldAndArgs PodiumCommand(TEXT("evo.Podium"), TEXT("evo.Podium <body> [altitude] [forest|shore]: gives a body of the gait podium to a living adult (in the open, in a forest or on a shore) and follows it (disposable world)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Podium));

	/** Sends the followed animal to another layer (disposable world): up its tree, down, to the next crown, into the sea... */
	static void PodiumMove(const TArray<FString>& Args, UWorld* World)
	{
		using L = EEvoHabitatLayer;
		auto* Sim = World ? World->GetSubsystem<UEvoSimulationSubsystem>() : nullptr;
		const AEvoPlayerController* Controller = World ? Cast<AEvoPlayerController>(World->GetFirstPlayerController()) : nullptr;
		const FEvoCreature* C = Sim && Controller ? Sim->FindCreature(Controller->GetFollowedCreature()) : nullptr;
		if (!C || Args.IsEmpty()) { UE_LOG(LogEvolution, Display, TEXT("evo.PodiumMove: follow an animal first (evo.Podium), then canopy|ground|branch|burrow|air|water|seabed")); return; }
		const FString What = Args[0];
		int32 Cell = C->Cell;
		L Layer = L::Ground;
		if (What == TEXT("canopy")) { Layer = L::Canopy; }
		else if (What == TEXT("burrow")) { Layer = L::Burrow; }
		else if (What == TEXT("air")) { Layer = L::Air; }
		else if (What == TEXT("seabed")) { Layer = L::Seabed; }
		else if (What == TEXT("water") && (C->Layer == static_cast<uint8>(L::Seabed) || C->Layer == static_cast<uint8>(L::Water))) { Layer = L::Water; }
		else if (What == TEXT("water") || What == TEXT("branch"))
		{
			// The next crown, or the nearest sea.
			Layer = What == TEXT("water") ? L::Water : L::Canopy;
			Cell = INDEX_NONE;
			for (const int32 Near : Sim->GetGrid().GetNeighbors(C->Cell))
			{
				if (Layer == L::Water ? Sim->GetAltitudes()[Near] < 0.f : Sim->HasCanopy(Near)) { Cell = Near; break; }
			}
		}
		const bool bStarted = Cell != INDEX_NONE && Sim->DevStartMove(C->Id, Cell, static_cast<uint8>(Layer));
		UE_LOG(LogEvolution, Display, TEXT("evo.PodiumMove %s: creature %d from cell %d layer %d to cell %d layer %d %s"), *What, C->Id, C->Cell, C->Layer, Cell,
			static_cast<int32>(Layer), bStarted ? TEXT("started") : TEXT("refused (moving, or no such neighbour)"));
	}

	static FAutoConsoleCommandWithWorldAndArgs PodiumMoveCommand(TEXT("evo.PodiumMove"), TEXT("evo.PodiumMove canopy|ground|branch|burrow|air|water|seabed: sends the followed animal to another layer (disposable world)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&PodiumMove));

	static FAutoConsoleCommandWithWorldAndArgs Command(TEXT("evo.TestGaits"), TEXT("evo.TestGaits: twelve reference bodies walked, started and stopped, turned, on a slope, swimming and gliding at 30, 60, 120 and 144 fps; slip, penetration, joint limits and jerk of every limb (Saved/Gaits/gaits.csv)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Run));
}
#endif
