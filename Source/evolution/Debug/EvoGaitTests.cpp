// Evolution — podium of the gaits (phase 7C): twelve reference bodies walked along imposed paths at fixed frame rates,
// the skeleton built as the renderer builds it, and its contacts measured (slip, penetration, joint limits, jerk).

#include "Core/EvoTypes.h"
#include "Creatures/EvoCreatureSkeleton.h"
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
	enum class EPath : uint8 { Walk, StartStop, Turn, Slope, Swim, Glide, Count };
	static const TCHAR* PathNames[] = { TEXT("walk"), TEXT("start-stop"), TEXT("turn"), TEXT("slope"), TEXT("swim"), TEXT("glide") };

	struct FBody
	{
		FString Name;
		FEvoGenome Genome;
		TArray<EPath> Paths;
	};

	/** Thresholds of the instruction (7C, C3): slip and penetration in limb lengths. */
	static constexpr float MaxSlipP95 = 0.03f, MaxDepthP95 = 0.02f, MaxDepth = 0.05f, MinKnee = 15.f, BoundKnee = 177.f, MaxBoundShare = 0.01f;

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
		Out.Add(Make(TEXT("4 quadruped"), 2, {}));
		Out.Add(Make(TEXT("5a biped long tail"), 1, { { TEXT("TailLength"), 0.85f }, { TEXT("Proportions"), 0.7f } }));
		Out.Add(Make(TEXT("5b biped short tail"), 1, { { TEXT("TailLength"), 0.2f }, { TEXT("Proportions"), 0.7f } }));
		Out.Add(Make(TEXT("6 hexapod"), 3, { { TEXT("BodyLength"), 0.5f } }));
		Out.Add(Make(TEXT("7 octopod"), 4, { { TEXT("BodyLength"), 0.8f } }));
		FBody Long = Make(TEXT("8 long axis, eight pairs"), 0, { { TEXT("BodyLength"), 1.f } });
		Long.Genome.BodyGraph = EvoBodyGraph::MakeLegacy(Config.BodyGraph, 8, true, false);
		Config.Sanitize(Long.Genome);
		Out.Add(Long);
		Out.Add(Make(TEXT("9 long neck"), 2, { { TEXT("NeckLength"), 0.9f }, { TEXT("Proportions"), 0.65f } }));
		Out.Add(Make(TEXT("10 climber"), 2, { { TEXT("Climbing"), 0.8f }, { TEXT("TailLength"), 0.7f } }));
		FBody Glider = Make(TEXT("11 glider"), 2, { { TEXT("Climbing"), 0.7f } }, { { TEXT("Membrane"), 2 } });
		Glider.Paths.Add(EPath::Glide);
		Out.Add(Glider);
		FBody Swimmer = Make(TEXT("12 swimmer"), 0, { { TEXT("BodyLength"), 0.6f }, { TEXT("TailLength"), 0.8f } }, { { TEXT("Fins"), 1 } });
		Swimmer.Paths.Add(EPath::Swim);
		Out.Add(Swimmer);
		return Out;
	}

	struct FResult
	{
		int32 Samples = 0, Planted = 0, Limits = 0, Bounded = 0, Bent = 0, Inversions = 0, NaN = 0, Anchors = 0, Releases = 0;
		TArray<float> Slip, Depth, Belly, Jerk;
	};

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

	static void Run(const TArray<FString>& Args, UWorld* World)
	{
		const auto* Sim = World ? World->GetSubsystem<UEvoSimulationSubsystem>() : nullptr;
		const UEvoGenomeConfig* Config = Sim ? Sim->GetGenomeConfig() : nullptr;
		const UEvoSpeciesArchetype* Archetype = Sim ? Sim->GetArchetype(0) : nullptr;
		if (!Config || !Archetype || !Archetype->Visuals) { UE_LOG(LogEvolution, Display, TEXT("evo.TestGaits: FAILED (no genome config or visual set)")); return; }
		const UEvoCreatureVisualSet& Set = *Archetype->Visuals;
		FString Csv = TEXT("body,path,fps,samples,anchors,releases,slip_p95,slip_max,depth_p95,depth_max,belly_p95,knee_out,knee_bound_share,jerk_p95,inversions,nan,verdict\n");
		int32 Failed = 0, Rows = 0;
		TArray<FString> Worst;
		for (const FBody& Body : MakeBodies(*Config))
		{
			const FEvoPhenotype P = Sim->ComputePhenotype(Body.Genome, 0);
			for (const EPath Path : Body.Paths)
			{
				for (const float Fps : { 30.f, 60.f, 120.f, 144.f })
				{
					FResult R = Walk(Set, *Config, Body, P, Path, Fps);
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
					Csv += FString::Printf(TEXT("%s,%s,%.0f,%d,%d,%d,%.4f,%.4f,%.4f,%.4f,%.4f,%d,%.4f,%.1f,%d,%d,%s\n"), *Body.Name, PathNames[static_cast<int32>(Path)], Fps, R.Samples, R.Anchors, R.Releases,
						SlipP95, SlipMax, DepthP95, DepthMax, BellyP95, R.Limits, BoundShare, JerkP95, R.Inversions, R.NaN, bPass ? TEXT("pass") : TEXT("fail"));
				}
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
		auto Cover = [Sim](const FEvoCreature& Who)
		{
			float Sum = 4.f * Sim->GetTreeCover()[Who.Cell];
			for (const int32 Near : Sim->GetGrid().GetNeighbors(Who.Cell)) { Sum += Sim->GetTreeCover()[Near] + (Sim->GetAltitudes()[Near] < 0.f ? 0.5f : 0.f); }
			return Sum;
		};
		for (const FEvoCreature& C : Sim->GetCreatures())
		{
			if (!C.bAlive || C.Archetype != 0 || C.Layer != static_cast<uint8>(EEvoHabitatLayer::Ground)) { continue; }
			if (!Model || Cover(C) < Cover(*Model)) { Model = &C; }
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

	static FAutoConsoleCommandWithWorldAndArgs PodiumCommand(TEXT("evo.Podium"), TEXT("evo.Podium <body> [altitude]: gives a body of the gait podium to a living adult and follows it (disposable world)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Podium));

	static FAutoConsoleCommandWithWorldAndArgs Command(TEXT("evo.TestGaits"), TEXT("evo.TestGaits: twelve reference bodies walked, started and stopped, turned, on a slope, swimming and gliding at 30, 60, 120 and 144 fps; slip, penetration, joint limits and jerk of every limb (Saved/Gaits/gaits.csv)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Run));
}
#endif
