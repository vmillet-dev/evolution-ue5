// Evolution — what limbs that no longer walk are used for: holding food, carrying a young, wrestling; and the milestones they write in the chronicle.

#include "Tests/EvoTestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Genetics/EvoBodyGraph.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Simulation/EvoChronicleDefinition.h"
#include "Simulation/EvoHexGrid.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoSimulationLab.h"
#include "Simulation/EvoSimulationSnapshot.h"
#include "Simulation/EvoSpeciesArchetype.h"

BEGIN_DEFINE_SPEC(FEvoFreeLimbsSpec, "Evolution.Simulation.MembresLibres", EvoTest::Quick)
	TUniquePtr<FEvoTestProfile> Profile;
	TUniquePtr<FEvoTestGame> Game;
	/** The tips of the limbs do not mutate meanwhile: what a young shows was handed down. */
	float Chances[3] = {};

	FEvoGenome Quadruped, Hands, Knuckles, PlainBiped;
	int32 Meadow = INDEX_NONE, Forest = INDEX_NONE, Grass = INDEX_NONE;
	/** Steps a grasp takes, from the decision to the closed hand. */
	int32 Reach = 0;

	UEvoSimulation& Sim() const { return Game->Simulation(); }
	FEvoSimulationLab Lab() const { return FEvoSimulationLab(Sim()); }

	/** A body on two legs, balanced by its tail, with a pair in front: free arms, or legs that still walk. */
	FEvoGenome MakeBiped(EEvoAppendageIdentity Front, float Claw, float Dexterity, int32 Digits, float Opposition) const
	{
		const UEvoGenomeConfig& G = *Sim().GetGenomeConfig();
		FEvoGenome Out = G.MakeDefaultGenome();
		Out.SetModule(G.FindModule(G.LegsModule), 1);
		Out.Set(G.FindGene(G.BodyPlan.TailLengthTrait), 0.85f);
		G.MaterializeBodyGraph(Out);
		FEvoBodyGenome& Body = Out.BodyGraph;
		FEvoAppendageGene& Arm = Body.Pairs[Body.NumPairs];
		Arm = FEvoAppendageGene();
		Arm.Key = Body.FreePairKey();
		Arm.Identity = Arm.Ancestral = Front;
		Arm.Origin = EEvoAppendageOrigin::Test;
		Arm.Growth = 0.7f;
		Arm.Claw = Claw;
		Arm.Dexterity = Dexterity;
		Arm.Digits = static_cast<uint8>(Digits);
		Arm.Opposition = Opposition;
		EvoBodyGraph::PlaceOnTrunk(Body, Arm, 0.34f);
		++Body.NumPairs;
		return Out;
	}

	const FEvoCreature* Find(int32 Id) const
	{
		const FEvoCreature* C = Sim().FindCreature(Id);
		return C && C->bAlive ? C : nullptr;
	}

	/** An animal of that body on the ground of a cell. */
	int32 Spawn(const FEvoGenome& Genome, int32 Cell, int32 Species = 0)
	{
		if (!TestEqual(TEXT("Animaux posés"), Sim().SpawnCreatures(Species, Genome, Cell, 1, 1.f), 1)) { return INDEX_NONE; }
		const int32 Id = Sim().GetCreatures().Last().Id;
		Lab().SetGenome(Id, Genome);
		Lab().Place(Id, Cell, static_cast<uint8>(EEvoHabitatLayer::Ground));
		return Id;
	}

	int32 FindMeadow() const
	{
		int32 Best = INDEX_NONE;
		for (int32 Cell = 0; Cell < Sim().GetGrid().Num(); ++Cell)
		{
			if (Sim().GetAltitudes()[Cell] >= 0.f && !Sim().HasCanopy(Cell) && (Best == INDEX_NONE || Sim().GetBiomass()[Cell] > Sim().GetBiomass()[Best])) { Best = Cell; }
		}
		return Best;
	}

	/** Every grass of the planet, on the ground and in the hands. */
	double CountGrass() const
	{
		double Sum = 0.;
		for (int32 Cell = 0; Cell < Sim().GetGrid().Num(); ++Cell) { Sum += Sim().GetFoodAmount(Grass, Cell); }
		for (const FEvoCreature& C : Sim().GetCreatures()) { if (C.bAlive && C.Action.Kind == EEvoActionKind::Food && C.Action.IsHolding() && C.Action.Food == Grass) { Sum += C.Action.Amount; } }
		return Sum;
	}

	void TestCensus(const TCHAR* When)
	{
		int32 Alive = 0, Counted = 0;
		for (const FEvoCreature& C : Sim().GetCreatures()) { Alive += C.bAlive; }
		for (const uint16 Count : Sim().GetCreatureCounts()) { Counted += Count; }
		TestEqual(FString::Printf(TEXT("Animaux comptés par case, %s"), When), Counted, Alive);
	}

	void Walk(int32 Id, int32 Cell, EEvoHabitatLayer Layer)
	{
		Lab().StartMove(Id, Cell, static_cast<uint8>(Layer));
		for (int32 Step = 0; Step < 300 && Find(Id) && Find(Id)->TargetCell != INDEX_NONE; ++Step) { Lab().StepCreatures(1); }
	}

	TOptional<FEvoBodyMilestone> FindHands(EEvoMilestoneStage Stage) const
	{
		const FEvoBodyMilestone* Found = Sim().GetLifeRegistry().FindMilestone(TEXT("PrehensileHands"), Stage);
		return Found ? TOptional<FEvoBodyMilestone>(*Found) : TOptional<FEvoBodyMilestone>();
	}
	const FEvoFirstRecord* FindFirst() const { return Sim().GetChronicle().Firsts.FindByPredicate([](const FEvoFirstRecord& R) { return R.Id == TEXT("PrehensileHands"); }); }

	/** A parent with hands has young until one of them shows hands handed down. */
	int32 BreedHands()
	{
		const int32 Parent = Spawn(Hands, Meadow);
		for (int32 Try = 0; Try < 40 && Find(Parent) && !FindHands(EEvoMilestoneStage::Transmission); ++Try)
		{
			Lab().ReadyToBreed(Parent);
			Lab().StepCreatures(1);
		}
		return Parent;
	}
END_DEFINE_SPEC(FEvoFreeLimbsSpec)

void FEvoFreeLimbsSpec::Define()
{
	BeforeEach([this]()
	{
		Profile = MakeUnique<FEvoTestProfile>();
		Game = MakeUnique<FEvoTestGame>();
		Game->Start();
		// The plants have grown.
		Sim().RunFor(120.f);
		FEvoBodyGraphTuning& Graph = Sim().GetGenomeConfig()->BodyGraph;
		Chances[0] = Graph.TipChance;
		Chances[1] = Graph.DigitChance;
		Chances[2] = Graph.SurfaceChance;
		Graph.TipChance = Graph.DigitChance = Graph.SurfaceChance = 0.f;
		Quadruped = Sim().GetGenomeConfig()->MakeDefaultGenome();
		Sim().GetGenomeConfig()->MaterializeBodyGraph(Quadruped);
		Hands = MakeBiped(EEvoAppendageIdentity::Arm, 0.5f, 0.8f, 5, 0.9f);
		Knuckles = MakeBiped(EEvoAppendageIdentity::Leg, 0.5f, 0.8f, 5, 0.9f);
		PlainBiped = MakeBiped(EEvoAppendageIdentity::Arm, 0.f, 0.f, 0, 0.f);
		Grass = Sim().FindFood(TEXT("Grass"));
		Meadow = FindMeadow();
		Forest = INDEX_NONE;
		for (int32 Cell = 0; Cell < Sim().GetGrid().Num() && Forest == INDEX_NONE; ++Cell) { if (Sim().HasCanopy(Cell) && Sim().GetAltitudes()[Cell] >= 0.f) { Forest = Cell; } }
		Reach = Sim().GetConfig()->ApproachSteps + FMath::Max(1, Sim().GetConfig()->GraspSteps);
		TestTrue(TEXT("La planète a de l'herbe, une prairie et une forêt"), Grass != INDEX_NONE && Meadow != INDEX_NONE && Forest != INDEX_NONE);
	});

	It(TEXT("Seule une main libérée de la marche tient quelque chose en se déplaçant"), [this]()
	{
		const float Least = Sim().GetConfig()->MinCarryGrasp;
		TestGreaterEqual(TEXT("Prise d'une main libre"), Sim().ComputePhenotype(Hands, 0).Body.CarryGrasp, Least);
		TestLessThan(TEXT("Prise de la même main quand elle marche"), Sim().ComputePhenotype(Knuckles, 0).Body.CarryGrasp, Least);
		TestEqual(TEXT("Prise d'un quadrupède"), Sim().ComputePhenotype(Quadruped, 0).Body.CarryGrasp, 0.f);
	});

	It(TEXT("Prendre, manger dans la main, fuir et mourir ne créent ni ne perdent d'herbe"), [this]()
	{
		const double Before = CountGrass();
		const FEvoCarryLedger First = Sim().GetCarryLedger();
		const float OnGround = Sim().GetFoodAmount(Grass, Meadow);
		const int32 A = Spawn(Hands, Meadow), B = Spawn(Hands, Meadow), Walker = Spawn(Quadruped, Meadow);
		for (const int32 Id : { A, B, Walker }) { Lab().SetEnergy(Id, 0.5f); }
		TestTrue(TEXT("Deux rivaux aux mains libres prennent l'herbe de la même case"), Lab().TakeFood(A, Grass) && Lab().TakeFood(B, Grass));
		TestFalse(TEXT("Un quadrupède en emporte"), Lab().TakeFood(Walker, Grass));
		Lab().StepCreatures(Reach);
		if (!TestTrue(TEXT("Les deux mains sont refermées"), Find(A) && Find(B) && Find(A)->Action.IsHolding() && Find(B)->Action.IsHolding())) { return; }
		TestTrue(TEXT("La poignée n'est pas vide et tient dans la main"), Find(A)->Action.Amount > 0.f && Find(A)->Action.Amount <= Sim().GetCarryCapacity(*Find(A)) + 1e-4f);
		TestLessThan(TEXT("Herbe laissée au sol au moment de la prise"), Sim().GetFoodAmount(Grass, Meadow), OnGround);

		const float Hungry = Find(A)->Energy;
		Lab().StepCreatures(3);
		TestTrue(TEXT("L'énergie vient quand l'herbe est mangée"), Find(A) && Find(A)->Energy > Hungry && Sim().GetCarryLedger().HandEaten[Grass] > First.HandEaten[Grass]);

		auto Dropped = [this]() { return Sim().GetCarryLedger().Deposited[Grass] + Sim().GetCarryLedger().Lost[Grass]; };
		const double Held = Dropped();
		Lab().Flee(B);
		TestTrue(TEXT("Celui qui fuit lâche ce qu'il tient"), Find(B) && !Find(B)->Action.IsBusy() && Dropped() > Held);

		Lab().StepCreatures(40);
		Lab().SetEnergy(A, 0.5f);
		Lab().TakeFood(A, Grass);
		Lab().StepCreatures(Reach);
		const bool bHolds = Find(A) && Find(A)->Action.IsHolding();
		const int32 Drops = Sim().GetCarryLedger().Drops;
		Lab().Kill(A);
		TestEqual(TEXT("Charges lâchées à la mort"), Sim().GetCarryLedger().Drops, Drops + (bHolds ? 1 : 0));
		Lab().StepCreatures(20);

		const FEvoCarryLedger& Last = Sim().GetCarryLedger();
		const double Eaten = (Last.StockEaten[Grass] - First.StockEaten[Grass]) + (Last.HandEaten[Grass] - First.HandEaten[Grass]), Lost = Last.Lost[Grass] - First.Lost[Grass];
		TestNearlyEqual(TEXT("Herbe au sol, tenue, mangée et perdue, contre l'herbe du début"), CountGrass() + Eaten + Lost, Before, 1e-5 * Before + 1e-2);
	});

	It(TEXT("Une partie reprise au milieu d'une prise se termine comme si elle n'avait pas été quittée"), [this]()
	{
		const int32 C = Spawn(Hands, Meadow);
		Lab().SetEnergy(C, 0.99f);
		Lab().TakeFood(C, Grass);
		Lab().StepCreatures(Reach);
		if (!TestTrue(TEXT("L'animal tient l'herbe"), Find(C) && Find(C)->Action.IsHolding())) { return; }
		const FEvoAction Saved = Find(C)->Action;
		FEvoSimulationSnapshot Middle;
		Sim().CaptureSnapshot(Middle);
		Lab().StepCreatures(30);
		const uint32 Straight = Sim().ComputeStateChecksum();
		Sim().RestoreSnapshot(Sim().GetLevel(), Middle);
		const FEvoAction Read = Find(C) ? Find(C)->Action : FEvoAction();
		TestTrue(TEXT("La prise relue est la même"), Read.Kind == Saved.Kind && Read.Phase == Saved.Phase && Read.Food == Saved.Food && Read.Amount == Saved.Amount && Read.Origin == Saved.Origin);
		Lab().StepCreatures(30);
		TestEqual(TEXT("État du monde trente pas plus tard"), Sim().ComputeStateChecksum(), Straight);
	});

	It(TEXT("Un petit porté suit son parent, compte une fois et redescend là où il peut vivre"), [this]()
	{
		const int32 Parent = Spawn(Hands, Forest), Other = Spawn(Hands, Forest), Young = Spawn(PlainBiped, Forest);
		Lab().MakeYoung(Young, Parent, 0.05f);
		TestTrue(TEXT("Le parent aux mains libres prend son petit"), Lab().TakeYoung(Parent, Young));
		TestFalse(TEXT("Un étranger le prend"), Lab().TakeYoung(Other, Young));
		Lab().StepCreatures(Reach);
		if (!TestTrue(TEXT("Le petit est porté"), Find(Young) && Find(Parent) && Find(Young)->CarrierId == Parent && Find(Parent)->Action.Phase == EEvoActionPhase::Transport)) { return; }
		TestFalse(TEXT("Un petit porté est à portée d'un chasseur"), Find(Young)->IsInHuntingReach(Find(Young)->Layer));
		TestFalse(TEXT("Un second porteur, ou un cercle, est possible"), Lab().TakeYoung(Other, Young) || Lab().TakeYoung(Young, Parent));

		auto Together = [this, Parent, Young]() { return Find(Young) && Find(Parent) && Find(Young)->CarrierId == Parent && Find(Young)->Cell == Find(Parent)->Cell && Find(Young)->Layer == Find(Parent)->Layer; };
		Walk(Parent, Sim().GetGrid().GetNeighbors(Forest)[0], EEvoHabitatLayer::Ground);
		TestTrue(TEXT("Le petit suit son parent dans la case voisine"), Together());
		TestTrue(TEXT("Il ne se déplace pas de lui-même"), Find(Young) && Find(Young)->TargetCell == INDEX_NONE);
		TestCensus(TEXT("pendant le transport"));
		if (Find(Parent) && Sim().HasCanopy(Find(Parent)->Cell) && Find(Parent)->Phenotype.Climbing >= Sim().GetConfig()->MinClimbAbility)
		{
			Walk(Parent, Find(Parent)->Cell, EEvoHabitatLayer::Canopy);
			TestTrue(TEXT("Il monte dans l'arbre avec lui"), Together());
		}

		FEvoSimulationSnapshot Carried;
		Sim().CaptureSnapshot(Carried);
		Sim().RestoreSnapshot(Sim().GetLevel(), Carried);
		TestTrue(TEXT("Le lien est retrouvé après une reprise"), Together() && Find(Parent)->Action.Target == Young);

		Lab().Kill(Parent);
		TestTrue(TEXT("La mort du parent libère le petit"), Find(Young) && Find(Young)->CarrierId == INDEX_NONE);
		Lab().StepCreatures(2);
		TestTrue(TEXT("Il est posé là où il peut vivre"), !Find(Young) || Sim().CanOccupy(*Find(Young), Find(Young)->Cell, Find(Young)->Layer));
		TestCensus(TEXT("après la mort du porteur"));
	});

	It(TEXT("Un petit devenu grand est posé"), [this]()
	{
		const int32 Parent = Spawn(Hands, Forest), Young = Spawn(PlainBiped, Forest);
		Lab().MakeYoung(Young, Parent, 0.05f);
		Lab().TakeYoung(Parent, Young);
		Lab().StepCreatures(Reach);
		TestTrue(TEXT("Il est d'abord porté"), Find(Young) && Find(Young)->CarrierId == Parent);
		Lab().MakeYoung(Young, Parent, Sim().GetConfig()->CarryYoungAge + 0.05f);
		Lab().StepCreatures(1);
		TestTrue(TEXT("Il ne l'est plus à l'âge prévu"), Find(Young) && Find(Young)->CarrierId == INDEX_NONE && Find(Parent) && !Find(Parent)->Action.IsBusy());
	});

	It(TEXT("Un chasseur doit lutter contre une proie aux mains libres"), [this]()
	{
		int32 Carnivore = 0;
		while (Carnivore < Sim().GetNumArchetypes() && Sim().GetArchetype(Carnivore)->Diet != EEvoDiet::Carnivore) { ++Carnivore; }
		if (!TestTrue(TEXT("Un carnivore existe parmi les espèces fondatrices"), Carnivore < Sim().GetNumArchetypes())) { return; }
		const FEvoGenome Founder = Sim().MakeFounderGenome(Carnivore);
		const int32 Hunter = Spawn(Founder, Meadow, Sim().CreateSpecies(FText::GetEmpty(), Founder, Carnivore));
		Spawn(Hands, Meadow);
		Lab().SetEnergy(Hunter, 0.2f);
		const int32 Before = Sim().GetCarryLedger().Wrestles;
		for (int32 Step = 0; Step < 100 && Sim().GetCarryLedger().Wrestles == Before && Find(Hunter); ++Step) { Lab().StepCreatures(1); }
		TestGreaterThan(TEXT("Luttes en cent pas de chasse"), Sim().GetCarryLedger().Wrestles, Before);
	});

	Describe(TEXT("Les jalons du corps"), [this]()
	{
		It(TEXT("reconnaissent la main libre, la station debout et les pattes revenues, pas leurs approches"), [this]()
		{
			FEvoMilestoneMeasure M[EvoMilestones::Count];
			auto Read = [this, &M](const FEvoGenome& Genome) { return Sim().EvaluateMilestones(Genome, Sim().ComputePhenotype(Genome, 0), M); };
			const uint8 Free = Read(Hands);
			TestTrue(TEXT("Des mains libres sont préhensiles"), (Free & EvoMilestones::PrehensileHands) && M[2].PairKey != 0);
			TestTrue(TEXT("Un bipède équilibré par sa queue est debout"), (Free & EvoMilestones::Upright) != 0);
			TestFalse(TEXT("Des mains qui marchent sont préhensiles"), (Read(Knuckles) & EvoMilestones::PrehensileHands) != 0);
			TestEqual(TEXT("Jalons d'un quadrupède"), int32(Read(Quadruped)), 0);
			FEvoGenome Regained = Quadruped;
			Regained.BodyGraph.Pairs[0].Origin = EEvoAppendageOrigin::Reexpressed;
			Regained.BodyGraph.Pairs[0].OriginCarrier = 7;
			TestTrue(TEXT("Une paire réveillée qui porte le corps est une patte revenue"), (Read(Regained) & EvoMilestones::RegainedLegs) && M[0].OriginCarrier == 7);
			Regained.BodyGraph.Pairs[0].Growth = 0.2f;
			TestFalse(TEXT("Un bourgeon réveillé qui ne porte rien en est une"), (Read(Regained) & EvoMilestones::RegainedLegs) != 0);
		});

		It(TEXT("sont écrits à l'apparition, à la transmission et au premier usage, une seule fois même après une reprise"), [this]()
		{
			const int32 Parent = BreedHands();
			TestTrue(TEXT("Aucun usage n'est compté avant l'apparition"), !FindHands(EEvoMilestoneStage::FirstUse) || FindHands(EEvoMilestoneStage::Appearance));
			Lab().Place(Parent, FindMeadow(), static_cast<uint8>(EEvoHabitatLayer::Ground));
			Lab().SetEnergy(Parent, 0.5f);
			Lab().TakeFood(Parent, Grass);
			Lab().StepCreatures(Reach);
			const TOptional<FEvoBodyMilestone> Shown = FindHands(EEvoMilestoneStage::Appearance), Handed = FindHands(EEvoMilestoneStage::Transmission);
			if (!TestTrue(TEXT("L'apparition et la transmission sont écrites"), Shown && Handed)) { return; }
			TestTrue(TEXT("L'apparition garde le corps et sa prise"), Shown->Genome.BodyGraph.IsPresent() && Shown->First >= Sim().GetConfig()->HandsMinGrasp);
			TestTrue(TEXT("La transmission garde sa lignée"), Handed->ParentId != INDEX_NONE && Handed->Ancestors.Num() > 0 && Handed->Ancestors[0] == Handed->ParentId);
			TestTrue(TEXT("Le premier usage est écrit"), FindHands(EEvoMilestoneStage::FirstUse).IsSet());
			const FEvoEvent* Event = Sim().FindEvent(Shown->EventId);
			TestTrue(TEXT("L'événement de l'apparition est un jalon du corps"), Event && Event->Type == EEvoEventType::BodyMilestone && Event->Consequence.Trait == TEXT("PrehensileHands"));

			const int32 Records = Sim().GetLifeRegistry().Milestones.Num();
			FEvoSimulationSnapshot Kept;
			Sim().CaptureSnapshot(Kept);
			Sim().RestoreSnapshot(Sim().GetLevel(), Kept);
			TestEqual(TEXT("Jalons après une reprise"), Sim().GetLifeRegistry().Milestones.Num(), Records);
			const int32 Again = Spawn(Hands, Meadow);
			for (int32 Try = 0; Try < 10; ++Try) { Lab().ReadyToBreed(Again); Lab().StepCreatures(1); }
			int32 Shows = 0;
			for (const FEvoBodyMilestone& R : Sim().GetLifeRegistry().Milestones) { Shows += R.Id == TEXT("PrehensileHands") && R.Stage == EEvoMilestoneStage::Appearance; }
			TestEqual(TEXT("Apparitions des mains"), Shows, 1);
		});

		It(TEXT("entrent dans la chronique même quand leur événement a déjà quitté l'historique"), [this]()
		{
			TestTrue(TEXT("La chronique connaît cette première"), Sim().GetChronicleDefinition() && Sim().GetChronicleDefinition()->FindFirst(TEXT("PrehensileHands")));
			BreedHands();
			const TOptional<FEvoBodyMilestone> Shown = FindHands(EEvoMilestoneStage::Appearance);
			if (!TestTrue(TEXT("L'apparition est écrite, la chronique ne l'a pas encore lue"), Shown && !FindFirst())) { return; }
			{
				TGuardValue<int32> Short(Sim().GetConfig()->MaxEvents, 16);
				for (int32 I = 0; I < 40; ++I)
				{
					FEvoEvent Filler;
					Filler.Type = EEvoEventType::Custom;
					Filler.Importance = EEvoEventImportance::Major;
					Sim().RecordEvent(Filler);
				}
			}
			TestNull(TEXT("L'événement de l'apparition dans l'historique"), Sim().FindEvent(Shown->EventId));
			Sim().RunFor(1.f);
			const FEvoFirstRecord* First = FindFirst();
			if (!TestNotNull(TEXT("La première est écrite d'après le registre"), First)) { return; }
			TestNearlyEqual(TEXT("Seconde de la première"), First->Time, Shown->Time);
			const FEvoEvent* Announce = Sim().FindEvent(First->EventId);
			TestTrue(TEXT("Elle dit qui et où"), Announce && Announce->GetSpecies(EEvoEventRole::Subject) == Shown->SpeciesId && Announce->Context.Cell == Shown->Cell);
		});

		It(TEXT("notent la station debout d'un bipède équilibré"), [this]()
		{
			const int32 Standing = Spawn(PlainBiped, Meadow);
			for (int32 Try = 0; Try < 20 && !Sim().GetLifeRegistry().FindMilestone(TEXT("Upright"), EEvoMilestoneStage::Transmission); ++Try) { Lab().ReadyToBreed(Standing); Lab().StepCreatures(1); }
			TestNotNull(TEXT("L'apparition de la station debout"), Sim().GetLifeRegistry().FindMilestone(TEXT("Upright"), EEvoMilestoneStage::Appearance));
		});
	});

	AfterEach([this]()
	{
		if (Game)
		{
			FEvoBodyGraphTuning& Graph = Sim().GetGenomeConfig()->BodyGraph;
			Graph.TipChance = Chances[0];
			Graph.DigitChance = Chances[1];
			Graph.SurfaceChance = Chances[2];
		}
		Game.Reset();
		Profile.Reset();
	});
}

#endif
