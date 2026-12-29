// Evolution — self-test of the free limbs (phase 7D-2): taking food and eating it from the hand with the balance of the stocks,
// interruptions, two rivals, a save in the middle of a grasp, carrying a young (one carrier, no cycle, counted once, put down
// legally), wrestling in a hunt, and the milestones of body forms (appearance, first use, transmission, chronicle after the
// event left the history, reload). PASSED / FAILED in the log. Plays in the current world and puts it back at the end.

#include "Core/EvoTypes.h"
#include "Ecology/EvoFoodResource.h"
#include "Genetics/EvoBodyGraph.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Simulation/EvoChronicleDefinition.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationSnapshot.h"
#include "Simulation/EvoSimulationLab.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoSpeciesArchetype.h"
#include "Simulation/EvoHexGrid.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"

#if !UE_BUILD_SHIPPING
namespace EvoActionTests
{
	static constexpr uint8 Ground = static_cast<uint8>(EEvoHabitatLayer::Ground);
	static constexpr uint8 Canopy = static_cast<uint8>(EEvoHabitatLayer::Canopy);

	static void Run(const TArray<FString>& Args, UWorld* World)
	{
		UEvoSimulation* Sim = UEvoSimulation::Get(World);
		UEvoGenomeConfig* GenomeConfig = Sim ? Sim->GetGenomeConfig() : nullptr;
		UEvoSimulationConfig* Config = Sim ? Sim->GetConfig() : nullptr;
		if (!GenomeConfig || !Config || !Sim->HasWorld()) { UE_LOG(LogEvolution, Display, TEXT("evo.TestActions: FAILED (no world)")); return; }
		const UEvoGenomeConfig& G = *GenomeConfig;
		int32 Failures = 0, Checks = 0;
		auto Check = [&](bool bCondition, const FString& What)
		{
			++Checks;
			if (!bCondition) { ++Failures; UE_LOG(LogEvolution, Warning, TEXT("  actions: %s"), *What); }
		};
		// The world is put back at the end; the tips do not mutate meanwhile (transmission must be read on what was handed down).
		FEvoSimulationSnapshot Original;
		Sim->CaptureSnapshot(Original);
		const float TipChance = GenomeConfig->BodyGraph.TipChance, DigitChance = GenomeConfig->BodyGraph.DigitChance, SurfaceChance = GenomeConfig->BodyGraph.SurfaceChance;
		const int32 MaxEvents = Config->MaxEvents;
		GenomeConfig->BodyGraph.TipChance = GenomeConfig->BodyGraph.DigitChance = GenomeConfig->BodyGraph.SurfaceChance = 0.f;
		Sim->SetExperiment(false);

		// --- Bodies: a biped balanced by its tail with free arms in front; the same arms still walking (knuckles); a quadruped.
		const int32 Legs = G.FindModule(G.LegsModule);
		const FEvoGenome Default = G.MakeDefaultGenome();
		FEvoGenome Quadruped = Default;
		G.MaterializeBodyGraph(Quadruped);
		auto Biped = [&](EEvoAppendageIdentity Front, float Growth, float Claw, float Dexterity, int32 Digits, float Opposition)
		{
			FEvoGenome Out = Default;
			if (Legs != INDEX_NONE) { Out.SetModule(Legs, 1); }
			Out.Set(G.FindGene(G.BodyPlan.TailLengthTrait), 0.85f);
			G.MaterializeBodyGraph(Out);
			FEvoBodyGenome& Body = Out.BodyGraph;
			FEvoAppendageGene& Arm = Body.Pairs[Body.NumPairs];
			Arm = FEvoAppendageGene();
			Arm.Key = Body.FreePairKey();
			Arm.Identity = Arm.Ancestral = Front;
			Arm.Origin = EEvoAppendageOrigin::Test;
			Arm.Growth = Growth;
			Arm.Claw = Claw;
			Arm.Dexterity = Dexterity;
			Arm.Digits = static_cast<uint8>(Digits);
			Arm.Opposition = Opposition;
			EvoBodyGraph::PlaceOnTrunk(Body, Arm, 0.34f);
			++Body.NumPairs;
			return Out;
		};
		const FEvoGenome Hands = Biped(EEvoAppendageIdentity::Arm, 0.7f, 0.5f, 0.8f, 5, 0.9f);
		const FEvoGenome Knuckles = Biped(EEvoAppendageIdentity::Leg, 0.7f, 0.5f, 0.8f, 5, 0.9f);
		const FEvoGenome PlainBiped = Biped(EEvoAppendageIdentity::Arm, 0.7f, 0.f, 0.f, 0, 0.f);
		const FEvoPhenotype HandsP = Sim->ComputePhenotype(Hands, 0), KnucklesP = Sim->ComputePhenotype(Knuckles, 0), QuadP = Sim->ComputePhenotype(Quadruped, 0);
		Check(HandsP.Body.CarryGrasp >= Config->MinCarryGrasp, FString::Printf(TEXT("free hands hold %.3f on the move"), HandsP.Body.CarryGrasp));
		Check(KnucklesP.Body.CarryGrasp < Config->MinCarryGrasp, FString::Printf(TEXT("hands that walk still hold %.3f on the move"), KnucklesP.Body.CarryGrasp));
		Check(QuadP.Body.CarryGrasp == 0.f, TEXT("a quadruped holds something on the move"));
		UE_LOG(LogEvolution, Display, TEXT("  actions: carry grasp: free hands %.3f, walking hands %.3f (grasp still %.3f), quadruped %.3f"), HandsP.Body.CarryGrasp, KnucklesP.Body.CarryGrasp, KnucklesP.Body.Grasp, QuadP.Body.CarryGrasp);

		// --- Places: the grassiest open cell, and a forest cell with a canopy.
		const FEvoHexGrid& Grid = Sim->GetGrid();
		const int32 GrassFood = Sim->FindFood(TEXT("Grass"));
		int32 Meadow = INDEX_NONE, Forest = INDEX_NONE;
		for (int32 Cell = 0; Cell < Grid.Num(); ++Cell)
		{
			if (Sim->GetAltitudes()[Cell] < 0.f) { continue; }
			if (!Sim->HasCanopy(Cell) && (Meadow == INDEX_NONE || Sim->GetBiomass()[Cell] > Sim->GetBiomass()[Meadow])) { Meadow = Cell; }
			if (Sim->HasCanopy(Cell) && Forest == INDEX_NONE) { Forest = Cell; }
		}
		if (GrassFood == INDEX_NONE || Meadow == INDEX_NONE)
		{
			UE_LOG(LogEvolution, Display, TEXT("evo.TestActions: FAILED (no grass or no meadow)"));
			return;
		}
		auto Get = [Sim](int32 Id) -> const FEvoCreature*
		{
			const int32 Index = Sim->FindCreatureIndex(Id);
			return Index != INDEX_NONE && Sim->GetCreatures()[Index].bAlive ? &Sim->GetCreatures()[Index] : nullptr;
		};
		auto Spawn = [&](const FEvoGenome& Genome, int32 Cell, int32 SpeciesId = 0) -> int32
		{
			if (Sim->SpawnCreatures(SpeciesId, Genome, Cell, 1, 1.f) != 1) { return INDEX_NONE; }
			const int32 Id = Sim->GetCreatures().Last().Id;
			FEvoSimulationLab(*Sim).SetGenome(Id, Genome);
			FEvoSimulationLab(*Sim).Place(Id, Cell, Ground);
			return Id;
		};
		auto StockSum = [&](int32 Food)
		{
			double Sum = 0.0;
			for (int32 Cell = 0; Cell < Grid.Num(); ++Cell) { Sum += Sim->GetFoodAmount(Food, Cell); }
			return Sum;
		};
		auto Held = [&](int32 Food)
		{
			double Sum = 0.0;
			for (const FEvoCreature& C : Sim->GetCreatures())
			{
				if (C.bAlive && C.Action.Kind == EEvoActionKind::Food && C.Action.IsHolding() && C.Action.Food == Food) { Sum += C.Action.Amount; }
			}
			return Sum;
		};
		const int32 Reach = Config->ApproachSteps + FMath::Max(1, Config->GraspSteps);

		// --- 1. Take, carry, eat from the hand; two rivals at the same stock; a flight and a death in the middle. The stocks
		// change only through the animals here (creatures alone), so initial = final + held + eaten + lost, exactly.
		{
			const double Stock0 = StockSum(GrassFood), Held0 = Held(GrassFood);
			const FEvoCarryLedger L0 = Sim->GetCarryLedger();
			const int32 A = Spawn(Hands, Meadow), B = Spawn(Hands, Meadow);
			Check(A != INDEX_NONE && B != INDEX_NONE, TEXT("could not place the two rivals"));
			FEvoSimulationLab(*Sim).SetEnergy(A, 0.5f);
			FEvoSimulationLab(*Sim).SetEnergy(B, 0.5f);
			const float CellBefore = Sim->GetFoodAmount(GrassFood, Meadow);
			Check(FEvoSimulationLab(*Sim).TakeFood(A, GrassFood) && FEvoSimulationLab(*Sim).TakeFood(B, GrassFood), TEXT("free hands do not reach for the grass"));
			Check(!FEvoSimulationLab(*Sim).TakeFood(Spawn(Quadruped, Meadow), GrassFood), TEXT("a quadruped takes food away"));
			FEvoSimulationLab(*Sim).StepCreatures(Reach);
			const FEvoCreature* CA = Get(A);
			const FEvoCreature* CB = Get(B);
			// Held (and, hungry, already being eaten from the hand).
			const bool bHolding = CA && CB && CA->Action.Kind == EEvoActionKind::Food && CB->Action.Kind == EEvoActionKind::Food && CA->Action.IsHolding() && CB->Action.IsHolding();
			Check(bHolding, FString::Printf(TEXT("the hands did not close after %d steps (phases %d, %d)"), Reach, CA ? (int32)CA->Action.Phase : -1, CB ? (int32)CB->Action.Phase : -1));
			if (bHolding)
			{
				const float Capacity = Sim->GetCarryCapacity(*CA);
				Check(CA->Action.Amount > 0.f && CA->Action.Amount <= Capacity + 1e-4f, FString::Printf(TEXT("a handful of %.3f for a capacity of %.3f"), CA->Action.Amount, Capacity));
				Check(Sim->GetFoodAmount(GrassFood, Meadow) < CellBefore, TEXT("the stock is not debited at the grasp"));
				UE_LOG(LogEvolution, Display, TEXT("  actions: two rivals took %.3f and %.3f (capacity %.3f, %.2f s of eating), cell %.2f -> %.2f, load %.2f"),
					CA->Action.Amount, CB->Action.Amount, Capacity, Config->CarrySeconds, CellBefore, Sim->GetFoodAmount(GrassFood, Meadow), Sim->GetLoadShare(*CA));
			}
			// Eaten from the hand: energy credited at ingestion only.
			const float EnergyHeld = CA ? CA->Energy : 0.f;
			FEvoSimulationLab(*Sim).StepCreatures(3);
			CA = Get(A);
			Check(CA && CA->Energy > EnergyHeld && Sim->GetCarryLedger().HandEaten[GrassFood] > L0.HandEaten[GrassFood], TEXT("nothing eaten from the hand"));
			// B flees: what it holds falls back to the stock (up to its room), the rest is lost.
			const double Deposited0 = Sim->GetCarryLedger().Deposited[GrassFood] + Sim->GetCarryLedger().Lost[GrassFood];
			FEvoSimulationLab(*Sim).Flee(B);
			CB = Get(B);
			Check(CB && !CB->Action.IsBusy() && Sim->GetCarryLedger().Deposited[GrassFood] + Sim->GetCarryLedger().Lost[GrassFood] > Deposited0, TEXT("food held is not dropped in a flight"));
			// A takes again and dies holding it.
			FEvoSimulationLab(*Sim).StepCreatures(40);
			if (Get(A) && !Get(A)->Action.IsBusy()) { FEvoSimulationLab(*Sim).SetEnergy(A, 0.5f); FEvoSimulationLab(*Sim).TakeFood(A, GrassFood); FEvoSimulationLab(*Sim).StepCreatures(Reach); }
			const int32 Drops = Sim->GetCarryLedger().Drops;
			const bool bAHolds = Get(A) && Get(A)->Action.IsHolding();
			FEvoSimulationLab(*Sim).Kill(A);
			Check(!bAHolds || Sim->GetCarryLedger().Drops == Drops + 1, TEXT("food held is not dropped at death"));
			FEvoSimulationLab(*Sim).StepCreatures(20);
			const FEvoCarryLedger& L1 = Sim->GetCarryLedger();
			const double Stock1 = StockSum(GrassFood), Held1 = Held(GrassFood);
			const double Eaten = (L1.StockEaten[GrassFood] - L0.StockEaten[GrassFood]) + (L1.HandEaten[GrassFood] - L0.HandEaten[GrassFood]);
			const double Lost = L1.Lost[GrassFood] - L0.Lost[GrassFood];
			const double Residual = (Stock0 + Held0) - (Stock1 + Held1 + Eaten + Lost);
			Check(FMath::Abs(Residual) <= 1e-5 * Stock0 + 1e-2, FString::Printf(TEXT("stocks do not balance: residual %.5f of %.1f"), Residual, Stock0));
			Check(L1.Grasps - L0.Grasps >= 2 && L1.Taken[GrassFood] > L0.Taken[GrassFood], TEXT("no grasp counted"));
			UE_LOG(LogEvolution, Display, TEXT("  actions: balance of the grass %.2f + held %.3f = %.2f + held %.3f + eaten %.3f (from the hand %.3f) + lost %.3f, residual %.6f; grasps %d, drops %d"),
				Stock0, Held0, Stock1, Held1, Eaten, L1.HandEaten[GrassFood] - L0.HandEaten[GrassFood], Lost, Residual, L1.Grasps - L0.Grasps, L1.Drops - L0.Drops);
		}

		// --- 2. A save in the middle of a grasp: the hand still holds the same after loading, and a run reloaded in the middle
		// ends like the uninterrupted one.
		{
			const int32 C = Spawn(Hands, Meadow);
			FEvoSimulationLab(*Sim).SetEnergy(C, 0.99f);
			FEvoSimulationLab(*Sim).TakeFood(C, GrassFood);
			FEvoSimulationLab(*Sim).StepCreatures(Reach);
			const FEvoCreature* Before = Get(C);
			const FEvoAction Saved = Before ? Before->Action : FEvoAction();
			Check(Saved.IsHolding(), TEXT("no grasp to save"));
			FEvoSimulationSnapshot Middle;
			Sim->CaptureSnapshot(Middle);
			const uint32 AtSave = Sim->ComputeStateChecksum();
			FEvoSimulationLab(*Sim).StepCreatures(30);
			const uint32 Straight = Sim->ComputeStateChecksum();
			Sim->RestoreSnapshot(Sim->GetLevel(), Middle);
			const FEvoCreature* After = Get(C);
			Check(After && After->Action.Kind == Saved.Kind && After->Action.Phase == Saved.Phase && After->Action.Food == Saved.Food && After->Action.Amount == Saved.Amount && After->Action.Origin == Saved.Origin,
				TEXT("the grasp is not the same after loading"));
			Check(Sim->ComputeStateChecksum() == AtSave, FString::Printf(TEXT("the world reads back differently in the middle of a grasp (%08x, %08x)"), AtSave, Sim->ComputeStateChecksum()));
			FEvoSimulationLab(*Sim).StepCreatures(30);
			Check(Sim->ComputeStateChecksum() == Straight, FString::Printf(TEXT("a run reloaded in the middle of a grasp ends differently (%08x, %08x)"), Straight, Sim->ComputeStateChecksum()));
		}

		// --- 3. A young carried: one carrier, no cycle, counted once, follows cell and layer, makes no move of its own, out of
		// reach of hunters; let go of at its age, at the carrier's death, and put down legally.
		{
			const int32 Cell = Forest != INDEX_NONE ? Forest : Meadow;
			const int32 Parent = Spawn(Hands, Cell), Other = Spawn(Hands, Cell), Young = Spawn(PlainBiped, Cell);
			FEvoSimulationLab(*Sim).MakeYoung(Young, Parent, 0.05f);
			const FEvoCreature* Y = Get(Young);
			const FEvoCreature* P = Get(Parent);
			if (Y && P) { UE_LOG(LogEvolution, Display, TEXT("  actions: young of mass %.3f (x%.2f grown), carrier mass %.3f carry grasp %.3f"), Y->Phenotype.BodyMass, 0.35f, P->Phenotype.BodyMass, P->Phenotype.Body.CarryGrasp); }
			Check(FEvoSimulationLab(*Sim).TakeYoung(Parent, Young), TEXT("a parent with free hands does not take its young"));
			Check(!FEvoSimulationLab(*Sim).TakeYoung(Other, Young), TEXT("a stranger takes the young"));
			FEvoSimulationLab(*Sim).StepCreatures(Reach);
			Y = Get(Young);
			P = Get(Parent);
			Check(Y && P && Y->CarrierId == Parent && P->Action.Kind == EEvoActionKind::Young && P->Action.Phase == EEvoActionPhase::Transport, TEXT("the young is not held"));
			Check(Y && !Y->IsInHuntingReach(Y->Layer), TEXT("a young held is within a hunter's reach"));
			Check(!FEvoSimulationLab(*Sim).TakeYoung(Other, Young) && !FEvoSimulationLab(*Sim).TakeYoung(Young, Parent), TEXT("a second carrier, or a cycle"));
			int32 Alive = 0, Counted = 0;
			auto Census = [&]()
			{
				Alive = Counted = 0;
				for (const FEvoCreature& C : Sim->GetCreatures()) { Alive += C.bAlive; }
				for (const uint16 Count : Sim->GetCreatureCounts()) { Counted += Count; }
			};
			// The carrier walks to a neighbour (and climbs, in a forest): the young comes along, counted once.
			const int32 Next = Grid.GetNeighbors(Cell)[0];
			const uint8 NextLayer = Sim->GetAltitudes()[Next] >= 0.f ? Ground : Ground;
			FEvoSimulationLab(*Sim).StartMove(Parent, Next, NextLayer);
			for (int32 Step = 0; Step < 200 && Get(Parent) && Get(Parent)->TargetCell != INDEX_NONE; ++Step) { FEvoSimulationLab(*Sim).StepCreatures(1); }
			Y = Get(Young);
			P = Get(Parent);
			Census();
			Check(Y && P && Y->Cell == P->Cell && Y->Layer == P->Layer && Y->CarrierId == Parent, FString::Printf(TEXT("the young did not follow (cells %d, %d)"), Y ? Y->Cell : -1, P ? P->Cell : -1));
			Check(Y && Y->TargetCell == INDEX_NONE, TEXT("the young moves on its own"));
			Check(Alive == Counted, FString::Printf(TEXT("animals counted %d times for %d alive"), Counted, Alive));
			if (P && Sim->HasCanopy(P->Cell) && P->Phenotype.Climbing >= Config->MinClimbAbility)
			{
				FEvoSimulationLab(*Sim).StartMove(Parent, P->Cell, Canopy);
				for (int32 Step = 0; Step < 300 && Get(Parent) && Get(Parent)->TargetCell != INDEX_NONE; ++Step) { FEvoSimulationLab(*Sim).StepCreatures(1); }
				Y = Get(Young);
				Check(Y && Get(Parent) && Y->Layer == Get(Parent)->Layer, TEXT("the young did not go up the tree with its carrier"));
				UE_LOG(LogEvolution, Display, TEXT("  actions: carried up the tree: young in layer %d"), Y ? Y->Layer : -1);
			}
			// Save while carried: the link is rebuilt by Id.
			FEvoSimulationSnapshot Carried;
			Sim->CaptureSnapshot(Carried);
			Sim->RestoreSnapshot(Sim->GetLevel(), Carried);
			Y = Get(Young);
			P = Get(Parent);
			Check(Y && P && Y->CarrierId == Parent && P->Action.Target == Young && Y->Cell == P->Cell, TEXT("the young and its carrier are no longer linked after loading"));
			// The carrier dies: the young is put down alive, then stands in a layer it can live in.
			FEvoSimulationLab(*Sim).Kill(Parent);
			Y = Get(Young);
			Check(Y && Y->CarrierId == INDEX_NONE, TEXT("the young is still held by a dead carrier"));
			FEvoSimulationLab(*Sim).StepCreatures(2);
			Y = Get(Young);
			Check(!Y || Sim->CanOccupy(*Y, Y->Cell, Y->Layer), TEXT("the young was put down where it cannot stand"));
			Census();
			Check(Alive == Counted, FString::Printf(TEXT("after the release: animals counted %d times for %d alive"), Counted, Alive));
			// Let go of at its age.
			const int32 Second = Spawn(Hands, Cell), Small = Spawn(PlainBiped, Cell);
			FEvoSimulationLab(*Sim).MakeYoung(Small, Second, 0.05f);
			FEvoSimulationLab(*Sim).TakeYoung(Second, Small);
			FEvoSimulationLab(*Sim).StepCreatures(Reach);
			FEvoSimulationLab(*Sim).MakeYoung(Small, Second, Config->CarryYoungAge + 0.05f);
			FEvoSimulationLab(*Sim).StepCreatures(1);
			Check(Get(Small) && Get(Small)->CarrierId == INDEX_NONE && Get(Second) && !Get(Second)->Action.IsBusy(), TEXT("a grown young is still carried"));
			UE_LOG(LogEvolution, Display, TEXT("  actions: young taken %d, released %d"), Sim->GetCarryLedger().YoungTaken, Sim->GetCarryLedger().YoungReleased);
		}

		// --- 4. Wrestling: a hunter meets a prey with free hands; both pay. Nothing between bodies without them.
		{
			int32 Carnivores = INDEX_NONE;
			for (int32 Index = 0; Index < Sim->GetNumArchetypes(); ++Index)
			{
				if (Sim->GetArchetype(Index)->Diet == EEvoDiet::Carnivore) { Carnivores = Index; break; }
			}
			if (Carnivores != INDEX_NONE)
			{
				const int32 Wrestles = Sim->GetCarryLedger().Wrestles;
				const FEvoGenome Founder = Sim->MakeFounderGenome(Carnivores);
				const int32 Hunters = Sim->CreateSpecies(FText::GetEmpty(), Founder, Carnivores);
				const int32 Hunter = Spawn(Founder, Meadow, Hunters);
				const int32 Prey = Spawn(Hands, Meadow);
				FEvoSimulationLab(*Sim).SetEnergy(Hunter, 0.2f);
				for (int32 Step = 0; Step < 100 && Sim->GetCarryLedger().Wrestles == Wrestles && Get(Hunter); ++Step) { FEvoSimulationLab(*Sim).StepCreatures(1); }
				Check(Sim->GetCarryLedger().Wrestles > Wrestles, TEXT("a hunt against free hands is not a wrestle"));
				UE_LOG(LogEvolution, Display, TEXT("  actions: wrestles %d (prey %s)"), Sim->GetCarryLedger().Wrestles - Wrestles, Get(Prey) ? TEXT("alive") : TEXT("caught"));
				FEvoSimulationLab(*Sim).Kill(Hunter);
			}
		}

		// --- 5. Milestones of body forms: predicates, then appearance, first use, transmission from a parent showing it.
		{
			FEvoMilestoneMeasure M[EvoMilestones::Count];
			const uint8 HandBits = Sim->EvaluateMilestones(Hands, HandsP, M);
			Check((HandBits & EvoMilestones::PrehensileHands) && M[2].PairKey != 0, FString::Printf(TEXT("free hands are not prehensile (bits %d, grasp %.3f)"), HandBits, M[2].First));
			Check((HandBits & EvoMilestones::Upright) != 0, FString::Printf(TEXT("a biped balanced by its tail is not upright (uprightness %.2f, balance %.2f)"), HandsP.Body.Uprightness, HandsP.Body.Balance));
			Check(!(Sim->EvaluateMilestones(Knuckles, KnucklesP, M) & EvoMilestones::PrehensileHands), TEXT("hands that walk are counted as free"));
			Check(Sim->EvaluateMilestones(Quadruped, QuadP, M) == 0, TEXT("the quadruped shows a milestone"));
			FEvoGenome Regained = Quadruped, Bud = Quadruped;
			for (FEvoGenome* Genome : { &Regained, &Bud })
			{
				FEvoAppendageGene& Front = Genome->BodyGraph.Pairs[0];
				Front.Origin = EEvoAppendageOrigin::Reexpressed;
				Front.OriginCarrier = 7;
			}
			Bud.BodyGraph.Pairs[0].Growth = 0.2f;
			Check((Sim->EvaluateMilestones(Regained, Sim->ComputePhenotype(Regained, 0), M) & EvoMilestones::RegainedLegs) && M[0].OriginCarrier == 7, TEXT("a pair woken up and bearing is not legs regained"));
			Check(!(Sim->EvaluateMilestones(Bud, Sim->ComputePhenotype(Bud, 0), M) & EvoMilestones::RegainedLegs), TEXT("a woken bud that bears nothing counts as legs regained"));

			// Births from a parent with hands: appearance (unless recorded before), transmission, then the use by a grasp.
			const int32 Parent = Spawn(Hands, Meadow);
			const int32 Births0 = Get(Parent) ? Get(Parent)->Offspring : 0;
			// A mate without arms may give a young without hands: breed until a young shows them and got them handed down, and at
			// least one young of this parent (an animal spawned by an earlier part may have handed its hands down already).
			for (int32 Try = 0; Try < 40 && Get(Parent) && (Get(Parent)->Offspring <= Births0 || !Sim->GetLifeRegistry().FindMilestone(TEXT("PrehensileHands"), EEvoMilestoneStage::Transmission)); ++Try)
			{
				FEvoSimulationLab(*Sim).ReadyToBreed(Parent);
				FEvoSimulationLab(*Sim).StepCreatures(1);
			}
			Check(Get(Parent) && Get(Parent)->Offspring > Births0, TEXT("the parent with hands had no young"));
			// The grasps of part 1 came before any newborn with hands: no use was counted then. One now.
			Check(!Sim->GetLifeRegistry().FindMilestone(TEXT("PrehensileHands"), EEvoMilestoneStage::FirstUse) || Sim->GetLifeRegistry().FindMilestone(TEXT("PrehensileHands"), EEvoMilestoneStage::Appearance),
				TEXT("a use of hands counted before their appearance"));
			if (Get(Parent))
			{
				// The grassiest open cell now (the meadow was eaten down above).
				int32 Grassy = Meadow;
				for (int32 Cell = 0; Cell < Grid.Num(); ++Cell)
				{
					if (Sim->GetAltitudes()[Cell] >= 0.f && !Sim->HasCanopy(Cell) && Sim->GetBiomass()[Cell] > Sim->GetBiomass()[Grassy]) { Grassy = Cell; }
				}
				FEvoSimulationLab(*Sim).Place(Parent, Grassy, Ground);
				FEvoSimulationLab(*Sim).SetEnergy(Parent, 0.5f);
				FEvoSimulationLab(*Sim).TakeFood(Parent, GrassFood);
				FEvoSimulationLab(*Sim).StepCreatures(Reach);
			}
			const FEvoLifeRegistry& Life = Sim->GetLifeRegistry();
			// Copies: the registry grows while the world runs on.
			auto Copy = [&Life](EEvoMilestoneStage Stage)
			{
				const FEvoBodyMilestone* Found = Life.FindMilestone(TEXT("PrehensileHands"), Stage);
				return Found ? TOptional<FEvoBodyMilestone>(*Found) : TOptional<FEvoBodyMilestone>();
			};
			const TOptional<FEvoBodyMilestone> AppearanceRecord = Copy(EEvoMilestoneStage::Appearance), HandedRecord = Copy(EEvoMilestoneStage::Transmission), UsedRecord = Copy(EEvoMilestoneStage::FirstUse);
			const FEvoBodyMilestone* Appearance = AppearanceRecord.GetPtrOrNull();
			const FEvoBodyMilestone* Handed = HandedRecord.GetPtrOrNull();
			const FEvoBodyMilestone* Used = UsedRecord.GetPtrOrNull();
			Check(Appearance && Appearance->Genome.BodyGraph.IsPresent() && Appearance->First >= Config->HandsMinGrasp, TEXT("no appearance of hands recorded"));
			Check(Handed && Handed->ParentId != INDEX_NONE && Handed->Ancestors.Num() > 0 && Handed->Ancestors[0] == Handed->ParentId, TEXT("no transmission of hands recorded, or without its line"));
			Check(Used != nullptr, TEXT("no first use of hands recorded (grasps were made)"));
			const FEvoEvent* Event = Appearance ? Sim->FindEvent(Appearance->EventId) : nullptr;
			Check(!Appearance || !Event || (Event->Type == EEvoEventType::BodyMilestone && Event->Consequence.Trait == TEXT("PrehensileHands") && Event->Consequence.Count == 0), TEXT("the event of the appearance is not a body milestone"));
			if (Appearance)
			{
				UE_LOG(LogEvolution, Display, TEXT("  actions: hands appear in #%d (parent #%d, gen %d, cell %d, step %lld, grasp %.3f, thumb %.2f, %d ancestors); handed down #%d; first used by #%d"),
					Appearance->CreatureId, Appearance->ParentId, Appearance->Generation, Appearance->Cell, Appearance->Step, Appearance->First, Appearance->Second, Appearance->Ancestors.Num(),
					Handed ? Handed->CreatureId : -1, Used ? Used->CreatureId : -1);
			}
			const int32 Records = Life.Milestones.Num();

			// The event leaves the history before the chronicle sees it: the first is still written, from the proof.
			const bool bChronicle = Sim->GetChronicleDefinition() && Sim->GetChronicleDefinition()->FindFirst(TEXT("PrehensileHands"));
			Check(bChronicle, TEXT("the chronicle has no first for prehensile hands (DA_Chronicle not upgraded)"));
			const bool bWritten = Sim->GetChronicle().Firsts.ContainsByPredicate([](const FEvoFirstRecord& R) { return R.Id == TEXT("PrehensileHands"); });
			if (bChronicle && !bWritten)
			{
				Config->MaxEvents = 16;
				for (int32 I = 0; I < 40; ++I)
				{
					FEvoEvent Filler;
					Filler.Type = EEvoEventType::Custom;
					Filler.Importance = EEvoEventImportance::Major;
					Sim->RecordEvent(Filler);
				}
				Check(!Appearance || !Sim->FindEvent(Appearance->EventId), TEXT("the event did not leave the history"));
				Config->MaxEvents = MaxEvents;
				Sim->RunFor(1.f);
				const FEvoFirstRecord* First = Sim->GetChronicle().Firsts.FindByPredicate([](const FEvoFirstRecord& R) { return R.Id == TEXT("PrehensileHands"); });
				const FEvoEvent* Announce = First ? Sim->FindEvent(First->EventId) : nullptr;
				Check(First && Appearance && FMath::IsNearlyEqual(First->Time, Appearance->Time), TEXT("the first is not written once the event left the history"));
				Check(Announce && Appearance && Announce->GetSpecies(EEvoEventRole::Subject) == Appearance->SpeciesId && Announce->Context.Cell == Appearance->Cell, TEXT("the first does not say who and where"));
				Config->MaxEvents = MaxEvents;
			}
			// Reload: the proofs stay, and nothing is recorded twice.
			FEvoSimulationSnapshot Reloaded;
			Sim->CaptureSnapshot(Reloaded);
			Sim->RestoreSnapshot(Sim->GetLevel(), Reloaded);
			Check(Sim->GetLifeRegistry().Milestones.Num() == Records, TEXT("milestones lost or added at loading"));
			const int32 Again = Spawn(Hands, Meadow);
			for (int32 Try = 0; Try < 10; ++Try) { FEvoSimulationLab(*Sim).ReadyToBreed(Again); FEvoSimulationLab(*Sim).StepCreatures(1); }
			int32 Appearances = 0;
			for (const FEvoBodyMilestone& R : Sim->GetLifeRegistry().Milestones) { Appearances += R.Id == TEXT("PrehensileHands") && R.Stage == EEvoMilestoneStage::Appearance; }
			Check(Appearances == 1, FString::Printf(TEXT("%d appearances of hands recorded"), Appearances));
			// Upright: births from a balanced biped.
			const int32 Standing = Spawn(PlainBiped, Meadow);
			for (int32 Try = 0; Try < 20 && !Sim->GetLifeRegistry().FindMilestone(TEXT("Upright"), EEvoMilestoneStage::Transmission); ++Try) { FEvoSimulationLab(*Sim).ReadyToBreed(Standing); FEvoSimulationLab(*Sim).StepCreatures(1); }
			Check(Sim->GetLifeRegistry().FindMilestone(TEXT("Upright"), EEvoMilestoneStage::Appearance) != nullptr, TEXT("no upright form recorded from a balanced biped"));
		}

		GenomeConfig->BodyGraph.TipChance = TipChance;
		GenomeConfig->BodyGraph.DigitChance = DigitChance;
		GenomeConfig->BodyGraph.SurfaceChance = SurfaceChance;
		Config->MaxEvents = MaxEvents;
		Sim->RestoreSnapshot(Sim->GetLevel(), Original);
		UE_LOG(LogEvolution, Display, TEXT("evo.TestActions: %s (%d checks, %d failed)"), Failures == 0 ? TEXT("PASSED") : TEXT("FAILED"), Checks, Failures);
	}

	/** The milestones of body forms of this world, with their proofs (life registry), and what the free limbs did so far. */
	static void ListMilestones(const TArray<FString>& Args, UWorld* World)
	{
		const UEvoSimulation* Sim = UEvoSimulation::Get(World);
		if (!Sim) { return; }
		const FEvoLifeRegistry& Life = Sim->GetLifeRegistry();
		static const TCHAR* Stages[3] = { TEXT("appearance"), TEXT("first use"), TEXT("transmission") };
		for (const FEvoBodyMilestone& M : Life.Milestones)
		{
			FString Line;
			for (const int32 Ancestor : M.Ancestors) { Line += FString::Printf(TEXT(" #%d"), Ancestor); }
			const FEvoCreature* Alive = Sim->FindCreature(M.CreatureId);
			UE_LOG(LogEvolution, Display, TEXT("evo.Milestones: %s %s: #%d (%s) species %d, gen %d, parents #%d #%d, cell %d, step %lld (minute %.1f), measures %.3f %.3f, pair %d first carried by #%d, event %d (%s); mothers:%s"),
				*M.Id.ToString(), Stages[FMath::Clamp(static_cast<int32>(M.Stage), 0, 2)], M.CreatureId, Alive && Alive->bAlive ? TEXT("alive") : Life.Find(M.CreatureId) != INDEX_NONE ? TEXT("in the registry") : TEXT("genome kept"),
				M.SpeciesId, M.Generation, M.ParentId, M.OtherParentId, M.Cell, M.Step, M.Time / 60.f, M.First, M.Second, M.PairKey, M.OriginCarrier,
				M.EventId, Sim->FindEvent(M.EventId) ? TEXT("in the history") : TEXT("left the history"), *Line);
		}
		const FEvoCarryLedger& L = Sim->GetCarryLedger();
		UE_LOG(LogEvolution, Display, TEXT("evo.Milestones: %d records; since loading: %d grasps, %d drops, %d young taken, %d released, %d wrestles, food held now %.2f"),
			Life.Milestones.Num(), L.Grasps, L.Drops, L.YoungTaken, L.YoungReleased, L.Wrestles, Sim->GetHeldFood());
	}

	static FAutoConsoleCommandWithWorldAndArgs MilestonesCommand(TEXT("evo.Milestones"), TEXT("evo.Milestones: milestones of body forms (legs regained, upright, hands) with their witnesses, and what the free limbs did"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&ListMilestones));

	static FAutoConsoleCommandWithWorldAndArgs Command(TEXT("evo.TestActions"), TEXT("evo.TestActions: free limbs (grasp, carry, eat from the hand, balance of the stocks, save in a grasp, a young carried, wrestling) and milestones of body forms (PASSED / FAILED)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Run));
}
#endif
