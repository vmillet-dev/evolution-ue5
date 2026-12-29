// Evolution — checks and measures of the research tree (phase 6C). Test worlds only.

#include "Core/EvoTypes.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Simulation/EvoLevelDefinition.h"
#include "Simulation/EvoHexGrid.h"
#include "Powers/EvoPowerDefinition.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Research/EvoResearchTree.h"
#include "Save/EvoSaveSubsystem.h"
#include "Simulation/EvoSimulationCVars.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationLab.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"

#if !UE_BUILD_SHIPPING
namespace EvoResearchTests
{
	struct FRig
	{
		UWorld* World = nullptr;
		UEvoSimulation* Sim = nullptr;
		UEvoPowerSubsystem* Powers = nullptr;
		UEvoLevelDefinition* Level = nullptr;
		const UEvoResearchTree* Tree = nullptr;
		const TCHAR* Step = TEXT("");
		bool bOK = true;

		void Check(bool bCondition, const FString& What)
		{
			if (!bCondition)
			{
				bOK = false;
				UE_LOG(LogEvolution, Warning, TEXT("  %s: %s"), Step, *What);
			}
		}
		/** New game with the tree, whatever the default of the scripts. */
		void Start(int32 Seed)
		{
			const int32 Previous = EvoCVars::FreeEvolution.GetValueOnGameThread();
			EvoCVars::FreeEvolution->Set(0, ECVF_SetByConsole);
			Sim->StartNewGame(Level, Seed);
			Powers->InitializeForLevel(Level);
			UEvoSimulationSubsystem::Get(Sim)->SetTimeSpeed(EEvoTimeSpeed::Paused);
			EvoCVars::FreeEvolution->Set(Previous, ECVF_SetByConsole);
		}
		/** Nodes the player could choose with one more choice. */
		TArray<const FEvoResearchNode*> Open() const
		{
			TArray<const FEvoResearchNode*> Out;
			for (const FEvoResearchNode& Node : Tree->Nodes) { if (Sim->CanChooseNode(Node.Id)) { Out.Add(&Node); } }
			return Out;
		}
	};

	static void Locks(FRig& R)
	{
		R.Start(1000);
		const UEvoGenomeConfig* Genome = R.Sim->GetGenomeConfig();
		R.Check(R.Sim->IsResearchActive(), TEXT("no research in this game"));
		const FEvoGenome Founder = R.Sim->GetAllSpecies()[0].FounderGenome;
		R.Sim->RunFor(420.f);
		int32 Moved = 0, Locked = 0;
		for (int32 G = 0; G < Genome->NumGenes(); ++G)
		{
			if (!R.Sim->IsGeneLocked(G)) { continue; }
			++Locked;
			for (const FEvoCreature& C : R.Sim->GetCreatures())
			{
				if (C.Genome.Genes[G] == Founder.Genes[G]) { continue; }
				++Moved;
				UE_LOG(LogEvolution, Display, TEXT("  locks: creature %d (species %d, generation %d) carries %s = %.4f, founder %.4f"), C.Id, C.SpeciesId, C.Generation,
					*Genome->Genes[G].Id.ToString(), C.Genome.Genes[G], Founder.Genes[G]);
			}
		}
		UE_LOG(LogEvolution, Display, TEXT("  locks: after 420 s, %d choices, milestones %s, nodes %s"), R.Sim->GetResearch().Choices,
			*FString::JoinBy(R.Sim->GetResearch().Milestones, TEXT(" "), [](FName N) { return N.ToString(); }), *FString::JoinBy(R.Sim->GetResearch().Nodes, TEXT(" "), [](FName N) { return N.ToString(); }));
		// The legs of a body with a graph are the projection of its pairs: a pair lost into dormancy (phase 7B, never locked) moves
		// them without any mutation of the module. Its own changes of structure have their own locks (BodyOperations).
		const int32 LegsModule = Genome->FindModule(TEXT("Legs"));
		for (int32 M = 0; M < Genome->NumModules(); ++M)
		{
			if (!R.Sim->IsModuleLocked(M)) { continue; }
			++Locked;
			for (const FEvoCreature& C : R.Sim->GetCreatures())
			{
				if (C.Genome.GetModule(M) == Founder.GetModule(M) || (M == LegsModule && C.Genome.BodyGraph.Version > 0)) { continue; }
				++Moved;
				UE_LOG(LogEvolution, Display, TEXT("  locks: creature %d (species %d, generation %d) carries module %s at %d, founder %d (body graph %s)"), C.Id, C.SpeciesId, C.Generation,
					*Genome->Modules[M].Id.ToString(), C.Genome.GetModule(M), Founder.GetModule(M), C.Genome.BodyGraph.Version > 0 ? TEXT("present") : TEXT("absent"));
			}
		}
		R.Check(Locked >= 15 && Moved == 0, FString::Printf(TEXT("%d traits locked, %d animals carry a locked mutation"), Locked, Moved));

		// Choosing changes no living genome; the gene then appears by chance and is handed down.
		TArray<FEvoGenome> Before;
		for (const FEvoCreature& C : R.Sim->GetCreatures()) { Before.Add(C.Genome); }
		const int32 Room = R.Sim->GetCapacity();
		// Milestones the herd reached meanwhile (forty inhabitants...) earned choices: spent first, so that none is left.
		FEvoSimulationLab(*R.Sim).GrantChoices(-R.Sim->GetResearch().Choices);
		R.Check(!R.Sim->ChooseNode(TEXT("Seeds")), TEXT("a node was chosen without a choice"));
		FEvoSimulationLab(*R.Sim).GrantChoices(2);
		R.Check(!R.Sim->ChooseNode(TEXT("Cactus")), TEXT("a node was chosen before the one it needs"));
		R.Check(R.Sim->ChooseNode(TEXT("Seeds")) && R.Sim->ChooseNode(TEXT("Cactus")), TEXT("a ready node was refused"));
		bool bSame = Before.Num() == R.Sim->GetCreatures().Num();
		for (int32 I = 0; bSame && I < Before.Num(); ++I) { bSame = FMemory::Memcmp(Before[I].Genes, R.Sim->GetCreatures()[I].Genome.Genes, sizeof(Before[I].Genes)) == 0; }
		R.Check(bSame, TEXT("choosing a node changed living genomes"));
		R.Check(R.Sim->GetCapacity() > Room, TEXT("the capacity did not grow"));
		// The element that came with the node can be placed, the others still wait.
		FText Node;
		int32 Open = 0, Waiting = 0;
		for (int32 I = 0; I < R.Powers->GetAvailablePowers().Num(); ++I)
		{
			const bool bLocked = R.Powers->IsToolLocked(R.Powers->GetAvailablePowers()[I], &Node);
			Open += !bLocked;
			Waiting += bLocked;
			if (R.Powers->GetToolKey(I).Contains(TEXT("DA_Tool_Cacti"))) { R.Check(!bLocked, TEXT("the cacti are still locked")); }
			if (R.Powers->GetToolKey(I).Contains(TEXT("DA_Tool_Lichen"))) { R.Check(bLocked, TEXT("the lichens are open too early")); }
			if (I < 20) { R.Check(!bLocked, TEXT("a tool of the first twenty is locked")); }
		}
		R.Check(Waiting > 3, TEXT("nothing left to open"));
		R.Sim->RunFor(420.f);
		for (const FEvoTraitSpread& T : R.Sim->GetResearch().Traits)
		{
			R.Check(T.Births >= T.Inherited && (T.AppearedTime < 0.f || (T.AppearedTime >= T.UnlockedTime && T.Births > 0)), FString::Printf(TEXT("%s: inconsistent diffusion"), *T.Trait.ToString()));
			UE_LOG(LogEvolution, Display, TEXT("  %s: unlocked %.0f s, appeared %.0f s, %d births, %d inherited, %d alive"), *T.Trait.ToString(), T.UnlockedTime, T.AppearedTime, T.Births, T.Inherited, T.Living);
		}
		R.Check(R.Sim->GetEvents().ContainsByPredicate([](const FEvoEvent& E) { return E.Type == EEvoEventType::ResearchNode; }), TEXT("the choice is not in the journal"));
	}

	/** Founders of each species around as many places, all counted as born here. */
	static void Populate(FRig& R, int32 SpeciesCount, int32 Members, bool bNatives)
	{
		R.Start(1000);
		const FEvoGenome Founder = R.Sim->GetAllSpecies()[0].FounderGenome;
		TArray<int32> Places;
		for (int32 Cell = 0; Cell < R.Sim->GetNumCells(); ++Cell)
		{
			if (R.Sim->IsCellLayerOpen(Cell, 0) && R.Sim->GetBiomassCapacity()[Cell] > 30.f) { Places.Add(Cell); }
		}
		for (int32 S = 0; S < SpeciesCount; ++S)
		{
			const int32 Id = S == 0 ? 0 : R.Sim->CreateSpecies(FText::GetEmpty(), Founder);
			for (int32 Left = Members; Left > 0; Left -= 10) { R.Sim->SpawnCreatures(Id, Founder, Places[(S * 97 + Left * 7) % Places.Num()], FMath::Min(10, Left), 2.f); }
		}
		if (bNatives) { FEvoSimulationLab(*R.Sim).MakeNatives(); }
	}

	static void Planets(FRig& R)
	{
		auto Reached = [&R](int32 Kind)
		{
			int32 Count = 0;
			for (const FName Id : R.Sim->GetResearch().Milestones)
			{
				const FEvoResearchMilestone* M = R.Tree->FindMilestone(Id);
				Count += M && (M->Species > 0 && M->Individuals > 0 ? 2 : M->Species > 0 ? 1 : 0) == Kind;
			}
			return Count;
		};
		// A release alone, however large, reaches nothing.
		Populate(R, 4, 80, false);
		R.Sim->RunFor(62.f);
		R.Check(R.Sim->GetResearch().Milestones.IsEmpty(), FString::Printf(TEXT("a release reached %d milestones"), R.Sim->GetResearch().Milestones.Num()));
		// One crowded species, several small ones, then both.
		int32 Found[3][3] = {};
		const FIntPoint Cases[] = { FIntPoint(1, 190), FIntPoint(3, 17), FIntPoint(3, 75) };
		for (int32 I = 0; I < 3; ++I)
		{
			Populate(R, Cases[I].X, Cases[I].Y, true);
			R.Sim->RunFor(62.f);
			for (int32 Kind = 0; Kind < 3; ++Kind) { Found[I][Kind] = Reached(Kind); }
			UE_LOG(LogEvolution, Display, TEXT("  %d species of %d: %d individual, %d species, %d combined milestones (%d alive)"), Cases[I].X, Cases[I].Y, Found[I][0], Found[I][1], Found[I][2], R.Sim->GetTotalPopulation());
		}
		R.Check(Found[0][0] > 0 && Found[0][1] == 0 && Found[0][2] == 0, TEXT("a single crowded species"));
		R.Check(Found[1][1] > 0 && Found[1][2] == 0, TEXT("several small species"));
		R.Check(Found[2][0] > 0 && Found[2][1] > 0 && Found[2][2] > 0, TEXT("both at once"));

		// A fall takes nothing back, and coming back earns nothing twice. The order of the choices survives the save.
		const int32 Before = R.Sim->GetResearch().Milestones.Num(), Choices = R.Sim->GetResearch().Choices;
		R.Check(R.Sim->ChooseNode(TEXT("Trunk")) && R.Sim->ChooseNode(TEXT("Browse")), TEXT("choices of the milestones"));
		const TArray<FName> Order = R.Sim->GetResearch().Nodes;
		UEvoSaveSubsystem* Saves = R.World->GetGameInstance()->GetSubsystem<UEvoSaveSubsystem>();
		const uint32 Sum = R.Sim->ComputeStateChecksum();
		R.Check(Saves->SaveWorldToSlot(R.World, TEXT("EvoEditTest")) && Saves->LoadWorldFromSlot(R.World, TEXT("EvoEditTest")), TEXT("save or load"));
		UEvoSimulationSubsystem::Get(R.Sim)->SetTimeSpeed(EEvoTimeSpeed::Paused);
		R.Check(R.Sim->GetResearch().Nodes == Order && R.Sim->GetResearch().Choices == Choices - 2 && R.Sim->ComputeStateChecksum() == Sum, TEXT("the research changed after loading"));
		TArray<int32> All;
		TArray<float> Weights;
		for (int32 Cell = 0; Cell < R.Sim->GetNumCells(); ++Cell) { All.Add(Cell); Weights.Add(1.f); }
		R.Sim->KillCreaturesInArea(All, Weights, 0.97f, EEvoDeathCause::Catastrophe);
		R.Sim->RunFor(5.f);
		// The deaths may open a node of their own (manna): those already acquired must all still be there, in order.
		TArray<FName> Kept = R.Sim->GetResearch().Nodes;
		Kept.SetNum(FMath::Min(Kept.Num(), Order.Num()));
		R.Check(R.Sim->GetResearch().Milestones.Num() >= Before && Kept == Order, TEXT("a fall took back an acquired node"));
		TSet<FName> Unique(R.Sim->GetResearch().Milestones);
		R.Check(Unique.Num() == R.Sim->GetResearch().Milestones.Num(), TEXT("a milestone was earned twice"));
	}

	/** The nodes offered together differ in nature, all the way through the tree; two orders give two planets, one order a replay. */
	static void Orders(FRig& R)
	{
		uint32 Sums[3] = {};
		for (int32 Play = 0; Play < 3; ++Play)
		{
			R.Start(1000);
			const bool bReverse = Play == 1;
			for (int32 Turn = 0; Turn < 6; ++Turn)
			{
				R.Sim->RunFor(60.f);
				FEvoSimulationLab(*R.Sim).GrantChoices(1);
				const TArray<const FEvoResearchNode*> Open = R.Open();
				if (Open.IsEmpty()) { continue; }
				TSet<EEvoResearchNature> Natures;
				for (const FEvoResearchNode* Node : Open) { Natures.Add(Node->Nature); }
				R.Check(Natures.Num() >= 2, FString::Printf(TEXT("choice %d offers a single nature"), Turn));
				R.Sim->ChooseNode((bReverse ? Open.Last() : Open[0])->Id);
			}
			R.Sim->RunFor(120.f);
			Sums[Play] = R.Sim->ComputeStateChecksum();
			FString Path;
			for (const FName Id : R.Sim->GetResearch().Nodes) { Path += Id.ToString() + TEXT(" "); }
			UE_LOG(LogEvolution, Display, TEXT("  order %d: %08x, %d alive, %s"), Play, Sums[Play], R.Sim->GetTotalPopulation(), *Path);
		}
		R.Check(Sums[0] == Sums[2], TEXT("the same decisions do not replay"));
		R.Check(Sums[0] != Sums[1], TEXT("two orders give the same planet"));
		// The whole tree: nobody is left out, and the last nodes still make a choice.
		R.Start(1000);
		for (int32 Turn = 0; Turn < R.Tree->Nodes.Num(); ++Turn)
		{
			FEvoSimulationLab(*R.Sim).GrantChoices(1);
			const TArray<const FEvoResearchNode*> Open = R.Open();
			if (Open.IsEmpty()) { break; }
			R.Sim->ChooseNode(Open[0]->Id);
		}
		FText Reason;
		// A node may wait for living carriers of a trait, its own or those of a prerequisite still waiting.
		TFunction<bool(const FEvoResearchNode&, int32)> WaitsForLife = [&](const FEvoResearchNode& Node, int32 Depth)
		{
			if (!Node.Traits.IsEmpty()) { return true; }
			if (Depth > 16) { return false; }
			for (const FName Id : Node.Requires)
			{
				const FEvoResearchNode* Before = R.Tree->FindNode(Id);
				if (Before && !R.Sim->GetResearch().Nodes.Contains(Id) && WaitsForLife(*Before, Depth + 1)) { return true; }
			}
			return false;
		};
		for (const FEvoResearchNode& Node : R.Tree->Nodes)
		{
			if (Node.Branch == EEvoResearchBranch::Biological && !R.Sim->GetResearch().Nodes.Contains(Node.Id))
			{
				R.Check(WaitsForLife(Node, 0), FString::Printf(TEXT("%s can never be chosen"), *Node.Id.ToString()));
				R.Sim->CanChooseNode(Node.Id, &Reason);
				UE_LOG(LogEvolution, Display, TEXT("  %s waits: %s"), *Node.Id.ToString(), *Reason.ToString());
			}
		}
	}

	static FAutoConsoleCommandWithWorldAndArgs TestCommand(TEXT("evo.TestResearch"), TEXT("evo.TestResearch locks|planets|orders (test worlds only)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			FRig R;
			R.World = World;
			R.Sim = UEvoSimulation::Get(World);
			R.Powers = UEvoPowerSubsystem::Get(World);
			R.Level = R.Sim ? R.Sim->GetLevel() : nullptr;
			R.Tree = R.Level ? R.Level->ResearchTree.Get() : nullptr;
			const FString Step = Args.IsEmpty() ? TEXT("locks") : Args[0];
			R.Step = *Step;
			R.Check(R.Tree && R.Powers, TEXT("this level has no research tree"));
			if (R.bOK)
			{
				if (Step == TEXT("locks")) { Locks(R); }
				else if (Step == TEXT("planets")) { Planets(R); }
				else if (Step == TEXT("orders")) { Orders(R); }
				else { R.bOK = false; }
			}
			UE_LOG(LogEvolution, Display, TEXT("evo.TestResearch %s: %s"), *Step, R.bOK ? TEXT("PASSED") : TEXT("FAILED"));
		}));

	/** Plays the current game for a while, choosing the first ready node at each milestone (captures of a planet that has a history). */
	static FAutoConsoleCommandWithWorldAndArgs GrowCommand(TEXT("evo.GrowTree"), TEXT("evo.GrowTree <seconds> [choices kept for the end]"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			FRig R;
			R.Sim = UEvoSimulation::Get(World);
			R.Level = R.Sim ? R.Sim->GetLevel() : nullptr;
			R.Tree = R.Level ? R.Level->ResearchTree.Get() : nullptr;
			if (!R.Tree || !R.Sim->IsResearchActive()) { return; }
			const int32 Keep = Args.IsValidIndex(1) ? FCString::Atoi(*Args[1]) : 0;
			for (float Left = Args.IsEmpty() ? 600.f : FCString::Atof(*Args[0]); Left > 0.f; Left -= 30.f)
			{
				R.Sim->RunFor(30.f);
				while (R.Sim->GetResearch().Choices > Keep)
				{
					const TArray<const FEvoResearchNode*> Open = R.Open();
					if (Open.IsEmpty()) { break; }
					R.Sim->ChooseNode(Open[0]->Id);
				}
			}
			UE_LOG(LogEvolution, Display, TEXT("evo.GrowTree: %d nodes, %d milestones, %d alive"), R.Sim->GetResearch().Nodes.Num(), R.Sim->GetResearch().Milestones.Num(), R.Sim->GetTotalPopulation());
		}));

	/**
	 * Time between milestones, seed by seed. Policy: 0 = first ready node, 1 = last one, 2 = changes nature each time.
	 * Care: a simple player who sows and waters around the herd every minute and places what each node brings.
	 */
	static void Bench(const TArray<FString>& Args, UWorld* World)
	{
		FRig R;
		R.World = World;
		R.Sim = UEvoSimulation::Get(World);
		R.Powers = UEvoPowerSubsystem::Get(World);
		R.Level = R.Sim ? R.Sim->GetLevel() : nullptr;
		R.Tree = R.Level ? R.Level->ResearchTree.Get() : nullptr;
		if (!R.Tree || !R.Powers) { return; }
		auto Number = [&Args](int32 I, int32 Default) { return Args.IsValidIndex(I) ? FCString::Atoi(*Args[I]) : Default; };
		const int32 Seeds = Number(0, 5), Minutes = Number(1, 60), Policy = Number(2, 2), bCare = Number(3, 1), PredatorMinute = Number(4, 0);
		TMap<FName, TArray<float>> Times;
		TArray<float> Firsts, Gaps, Finals;
		int32 Survivors = 0, MilestoneSum = 0, NodeSum = 0;
		for (int32 Index = 0; Index < Seeds; ++Index)
		{
			const int32 Seed = 1000 + Index * 7919;
			R.Start(Seed);
			EEvoResearchNature Last = EEvoResearchNature::Power;
			FText Error;
			FString Curve;
			for (int32 Minute = 0; Minute < Minutes; ++Minute)
			{
				const TArray<uint16>& Counts = R.Sim->GetCreatureCounts();
				int32 Herd = 0;
				for (int32 Cell = 0; Cell < Counts.Num(); ++Cell) { if (Counts[Cell] > Counts[Herd]) { Herd = Cell; } }
				auto Use = [&](const FString& Key, int32 Cell)
				{
					for (int32 I = 0; I < R.Powers->GetAvailablePowers().Num(); ++I)
					{
						if (R.Powers->GetToolKey(I).EndsWith(Key)) { return R.Powers->ExecutePower(R.Powers->GetAvailablePowers()[I], Cell, Error); }
					}
					return false;
				};
				if (bCare)
				{
					Use(TEXT("DA_Power_Rain"), Herd);
					Use(TEXT("DA_Power_Seed"), Herd);
				}
				if (bCare > 1 && Minute % 8 == 7 && R.Sim->GetCensus().Species < 4)
				{
					// Looks for diversity too: releases grazers on green land, far from the herds.
					int32 Best = INDEX_NONE;
					float BestScore = 0.f;
					for (int32 Cell = 0; Cell < Counts.Num(); ++Cell)
					{
						const float Far = FMath::Acos(FMath::Clamp(R.Sim->GetGrid().GetCellCenter(Cell) | R.Sim->GetGrid().GetCellCenter(Herd), -1.f, 1.f));
						const float Score = R.Sim->IsCellLayerOpen(Cell, 0) && R.Sim->GetLandSize(Cell) > 60 ? R.Sim->GetBiomass()[Cell] * FMath::Min(Far, 1.2f) : 0.f;
						if (Score > BestScore) { BestScore = Score; Best = Cell; }
					}
					if (Best != INDEX_NONE) { Use(TEXT("DA_Power_Life"), Best); }
				}
				if (PredatorMinute > 0 && Minute == PredatorMinute) { Use(TEXT("DA_Power_Predators"), Herd); }
				while (R.Sim->GetResearch().Choices > 0)
				{
					const TArray<const FEvoResearchNode*> Open = R.Open();
					if (Open.IsEmpty()) { break; }
					const FEvoResearchNode* Pick = Policy == 1 ? Open.Last() : Open[0];
					if (Policy == 2) { for (const FEvoResearchNode* Node : Open) { if (Node->Nature != Last) { Pick = Node; break; } } }
					Last = Pick->Nature;
					R.Sim->ChooseNode(Pick->Id);
					for (const UEvoPowerDefinition* Tool : Pick->Tools)
					{
						const auto* Plant = bCare && Tool ? Tool->FindAction<UEvoAction_Plant>() : nullptr;
						const FEvoPlanting* P = Plant ? R.Sim->FindPlanting(Plant->Planting) : nullptr;
						if (!P) { continue; }
						// The five best places for it, as a player reading the maps would choose.
						TArray<int32> Best;
						for (int32 Cell = 0; Cell < R.Sim->GetNumCells(); ++Cell) { Best.Add(Cell); }
						Best.Sort([&](int32 A, int32 B) { const float SA = R.Sim->GetPlantingSuitability(*P, A), SB = R.Sim->GetPlantingSuitability(*P, B); return SA != SB ? SA > SB : A < B; });
						for (int32 I = 0; I < 5; ++I) { Use(Tool->GetName(), Best[I * 7]); Use(Tool->GetName(), Best[I * 7]); }
					}
				}
				R.Sim->RunFor(60.f);
				if (Minute % 5 == 4) { Curve += FString::Printf(TEXT("%d/%d "), R.Sim->GetTotalPopulation(), R.Sim->GetCensus().CountedSpecies); }
			}
			const FEvoResearchState& State = R.Sim->GetResearch();
			FString Path;
			float Previous = 0.f;
			for (int32 I = 0; I < State.Milestones.Num(); ++I)
			{
				const float At = State.MilestoneTimes[I] / 60.f;
				Times.FindOrAdd(State.Milestones[I]).Add(At);
				Path += FString::Printf(TEXT("%s %.1f  "), *State.Milestones[I].ToString(), At);
				(I == 0 ? Firsts : Gaps).Add(I == 0 ? At : At - Previous);
				Previous = At;
			}
			Finals.Add(R.Sim->GetTotalPopulation());
			Survivors += R.Sim->GetTotalPopulation() > 0;
			MilestoneSum += State.Milestones.Num();
			NodeSum += State.Nodes.Num();
			UE_LOG(LogEvolution, Display, TEXT("Research seed %d: %d alive of %d, %d species (%d born here), %d milestones, %d nodes, %d choices left | population/species every 5 min: %s"), Seed, R.Sim->GetTotalPopulation(),
				R.Sim->GetCapacity(), R.Sim->GetCensus().Species, R.Sim->GetCensus().EvolvedSpecies, State.Milestones.Num(), State.Nodes.Num(), State.Choices, *Curve);
			UE_LOG(LogEvolution, Display, TEXT("  milestones (min): %s"), *Path);
			FString Spread;
			for (const FEvoTraitSpread& T : State.Traits) { if (T.AppearedTime >= 0.f) { Spread += FString::Printf(TEXT("%s +%.1f min %d/%d alive %d  "), *T.Trait.ToString(), (T.AppearedTime - T.UnlockedTime) / 60.f, T.Inherited, T.Births, T.Living); } }
			UE_LOG(LogEvolution, Display, TEXT("  traits (delay of appearance, inherited/births, alive): %s"), *Spread);
		}
		auto Stats = [](TArray<float> Values)
		{
			if (Values.IsEmpty()) { return FString(TEXT("-")); }
			Values.Sort();
			return FString::Printf(TEXT("%.1f [%.1f..%.1f]"), Values[Values.Num() / 2], Values[0], Values.Last());
		};
		UE_LOG(LogEvolution, Display, TEXT("Research summary: %d / %d planets alive, %.1f milestones, %.1f nodes; first milestone %s min, gap %s min, population %s"), Survivors, Seeds, float(MilestoneSum) / Seeds, float(NodeSum) / Seeds, *Stats(Firsts), *Stats(Gaps), *Stats(Finals));
		for (const FEvoResearchMilestone& M : R.Tree->Milestones)
		{
			const TArray<float>* Found = Times.Find(M.Id);
			UE_LOG(LogEvolution, Display, TEXT("  %-6s %2d / %d  %s min"), *M.Id.ToString(), Found ? Found->Num() : 0, Seeds, *Stats(Found ? *Found : TArray<float>()));
		}
	}

	static FAutoConsoleCommandWithWorldAndArgs BenchCommand(TEXT("evo.BenchResearch"), TEXT("evo.BenchResearch [seeds] [minutes] [policy 0 first|1 last|2 varied] [care 0 none|1 sows|2 releases too] [predatorMinute]: time between milestones with the research tree"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Bench));
}
#endif
