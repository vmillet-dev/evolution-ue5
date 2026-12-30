// Evolution — reference bodies.

#include "Debug/EvoPodium.h"
#include "Core/EvoTypes.h"
#include "EngineUtils.h"
#include "Game/EvoPlayerController.h"
#include "Genetics/EvoBodyGraph.h"
#include "Genetics/EvoGenomeConfig.h"
#include "HAL/IConsoleManager.h"
#include "Planet/EvoOrbitCameraPawn.h"
#include "Planet/EvoPlanet.h"
#include "Planet/EvoSkyEnvironment.h"
#include "Simulation/EvoHexGrid.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationLab.h"

#if !UE_BUILD_SHIPPING
TArray<EvoPodium::FBody> EvoPodium::MakeBodies(const UEvoGenomeConfig& Config)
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
	Out.Add(Make(TEXT("Serpent"), 0, { { TEXT("BodyLength"), 0.7f }, { TEXT("TailLength"), 0.6f } }));
	// Buds on a crawling body: drawn, pushing, never lifting it.
	FBody Buds = Make(TEXT("Serpent à bourgeons"), 0, { { TEXT("BodyLength"), 0.7f }, { TEXT("TailLength"), 0.6f } });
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
	Out.Add(Make(TEXT("Saurien bas"), 2, { { TEXT("BodyLength"), 0.6f }, { TEXT("Proportions"), 0.15f }, { TEXT("TailLength"), 0.7f } }));
	FBody Quadruped = Make(TEXT("Quadrupède"), 2, {});
	Quadruped.Paths.Append({ EPath::Dig, EPath::ShoreIn, EPath::ShoreOut });
	Out.Add(Quadruped);
	Out.Add(Make(TEXT("Bipède à longue queue"), 1, { { TEXT("TailLength"), 0.85f }, { TEXT("Proportions"), 0.7f } }));
	Out.Add(Make(TEXT("Bipède à queue courte"), 1, { { TEXT("TailLength"), 0.2f }, { TEXT("Proportions"), 0.7f } }));
	Out.Add(Make(TEXT("Hexapode"), 3, { { TEXT("BodyLength"), 0.5f } }));
	Out.Add(Make(TEXT("Octopode"), 4, { { TEXT("BodyLength"), 0.8f } }));
	FBody Long = Make(TEXT("Long corps à huit paires"), 0, { { TEXT("BodyLength"), 1.f } });
	Long.Genome.BodyGraph = EvoBodyGraph::MakeLegacy(Config.BodyGraph, 8, true, false);
	Config.Sanitize(Long.Genome);
	Out.Add(Long);
	Out.Add(Make(TEXT("Long cou"), 2, { { TEXT("NeckLength"), 0.9f }, { TEXT("Proportions"), 0.65f } }));
	FBody Climber = Make(TEXT("Grimpeur"), 2, { { TEXT("Climbing"), 0.8f }, { TEXT("TailLength"), 0.7f } });
	Climber.Paths.Append({ EPath::Climb, EPath::Descend, EPath::Branch });
	Out.Add(Climber);
	FBody Glider = Make(TEXT("Planeur"), 2, { { TEXT("Climbing"), 0.7f } }, { { TEXT("Membrane"), 2 } });
	Glider.Paths.Append({ EPath::Glide, EPath::TakeOff, EPath::Landing });
	Out.Add(Glider);
	FBody Swimmer = Make(TEXT("Nageur"), 0, { { TEXT("BodyLength"), 0.6f }, { TEXT("TailLength"), 0.8f } }, { { TEXT("Fins"), 1 } });
	Swimmer.Paths.Append({ EPath::Swim, EPath::Dive, EPath::Surface, EPath::ShoreIn, EPath::ShoreOut });
	Out.Add(Swimmer);
	// Phase 7D: a biped balanced by its tail whose forelimbs no longer walk and end in hands (digits, a thumb, a claw).
	FBody Hands = Make(TEXT("Bipède à mains"), 1, { { TEXT("TailLength"), 0.85f }, { TEXT("Proportions"), 0.7f }, { TEXT("Climbing"), 0.6f } });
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
	FBody Winged = Make(TEXT("Bipède ailé"), 1, { { TEXT("TailLength"), 0.85f }, { TEXT("Proportions"), 0.6f }, { TEXT("Size"), 0.2f } });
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
	FBody Webbed = Make(TEXT("Quadrupède palmé"), 2, { { TEXT("TailLength"), 0.6f } });
	Config.MaterializeBodyGraph(Webbed.Genome);
	for (int32 I = 0; I < Webbed.Genome.BodyGraph.NumPairs; ++I) { Webbed.Genome.BodyGraph.Pairs[I].Webbing = 0.9f; }
	Config.Sanitize(Webbed.Genome);
	Webbed.Paths.Append({ EPath::Swim, EPath::ShoreIn, EPath::ShoreOut });
	Out.Add(Webbed);
	checkf(Out.Num() == UE_ARRAY_COUNT(Names), TEXT("Every body of the podium has its name in EvoPodium::Names"));
	for (int32 I = 0; I < Out.Num(); ++I) { check(Out[I].Name == Names[I]); }
	return Out;
}

namespace EvoPodiumCommands
{
	/** Gives a podium body to a living adult in the open and follows it (disposable world): its gait as the game draws it. */
	static void Podium(const TArray<FString>& Args, UWorld* World)
	{
		auto* Sim = UEvoSimulation::Get(World);
		const UEvoGenomeConfig* Config = Sim ? Sim->GetGenomeConfig() : nullptr;
		if (!Config) { return; }
		const TArray<EvoPodium::FBody> Bodies = EvoPodium::MakeBodies(*Config);
		const int32 Wanted = Args.Num() ? FCString::Atoi(*Args[0]) : INDEX_NONE;
		if (!Bodies.IsValidIndex(Wanted))
		{
			for (int32 I = 0; I < Bodies.Num(); ++I) { UE_LOG(LogEvolution, Display, TEXT("evo.Podium %d: %s"), I, *Bodies[I].Name); }
			return;
		}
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
		FEvoSimulationLab(*Sim).SetGenome(Id, Bodies[Wanted].Genome);
		const FVector Direction = Planet->GetCellNormal(Cell);
		for (TActorIterator<AEvoSkyEnvironment> It(World); It; ++It) { It->PointSunAt((Direction + FVector(0.f, 0.f, 0.35f)).GetSafeNormal()); }
		if (AEvoPlayerController* Controller = Cast<AEvoPlayerController>(World->GetFirstPlayerController()))
		{
			if (AEvoOrbitCameraPawn* Camera = Cast<AEvoOrbitCameraPawn>(Controller->GetPawn())) { Camera->JumpTo(Direction, Args.IsValidIndex(1) ? FCString::Atof(*Args[1]) : 0.022f); }
			Controller->FollowCreature(Id);
		}
		UE_LOG(LogEvolution, Display, TEXT("evo.Podium %d: %s on creature %d"), Wanted, *Bodies[Wanted].Name, Id);
	}

	static FAutoConsoleCommandWithWorldAndArgs PodiumCommand(TEXT("evo.Podium"), TEXT("evo.Podium <body> [altitude] [forest|shore]: gives a body of reference to a living adult (in the open, in a forest or on a shore) and follows it (disposable world). Without a body: their list"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Podium));

	/** Sends the followed animal to another layer (disposable world): up its tree, down, to the next crown, into the sea... */
	static void PodiumMove(const TArray<FString>& Args, UWorld* World)
	{
		using L = EEvoHabitatLayer;
		auto* Sim = UEvoSimulation::Get(World);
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
		const bool bStarted = Cell != INDEX_NONE && FEvoSimulationLab(*Sim).StartMove(C->Id, Cell, static_cast<uint8>(Layer));
		UE_LOG(LogEvolution, Display, TEXT("evo.PodiumMove %s: creature %d from cell %d layer %d to cell %d layer %d %s"), *What, C->Id, C->Cell, C->Layer, Cell,
			static_cast<int32>(Layer), bStarted ? TEXT("started") : TEXT("refused (moving, or no such neighbour)"));
	}

	static FAutoConsoleCommandWithWorldAndArgs PodiumMoveCommand(TEXT("evo.PodiumMove"), TEXT("evo.PodiumMove canopy|ground|branch|burrow|air|water|seabed: sends the followed animal to another layer (disposable world)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&PodiumMove));
}
#endif
