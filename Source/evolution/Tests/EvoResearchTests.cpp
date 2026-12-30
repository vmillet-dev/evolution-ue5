// Evolution — the research of a planet: milestones come from life born there, a path opens genes and tools, and nothing acquired is taken back.

#include "Tests/EvoTestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Genetics/EvoGenomeConfig.h"
#include "Powers/EvoPowerDefinition.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Research/EvoResearchTree.h"
#include "Save/EvoSaveGame.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoSimulationLab.h"
#include "Tests/EvoTestCompare.h"
#include "UI/EvoResearchTell.h"
#include "Engine/World.h"

BEGIN_DEFINE_SPEC(FEvoResearchSpec, "Evolution.Gameplay.Recherche", EvoTest::Quick)
	TUniquePtr<FEvoTestProfile> Profile;
	TUniquePtr<FEvoTestGame> Game;

	UEvoSimulation& Sim() const { return Game->Simulation(); }
	const UEvoResearchTree& Tree() const { return *Sim().GetResearchTree(); }
	void Grant(int32 Choices) { FEvoSimulationLab(Sim()).GrantChoices(Choices); }
	/** What could be chosen now. */
	TArray<const FEvoResearchNode*> ListOpen() const
	{
		TArray<const FEvoResearchNode*> Out;
		for (const FEvoResearchNode& Node : Tree().Nodes) { if (Sim().CanChooseNode(Node.Id)) { Out.Add(&Node); } }
		return Out;
	}
	/** Another day one with that many species of that many founders, on green land. */
	void Populate(int32 Species, int32 Members, bool bBornHere)
	{
		Game->Start(EvoTest::Sandbox, 1000);
		const FEvoGenome Founder = Sim().GetAllSpecies()[0].FounderGenome;
		TArray<int32> Green;
		for (int32 Cell = 0; Cell < Sim().GetNumCells(); ++Cell) { if (Sim().IsCellLayerOpen(Cell, 0) && Sim().GetBiomassCapacity()[Cell] > 30.f) { Green.Add(Cell); } }
		for (int32 S = 0; S < Species; ++S)
		{
			const int32 Id = S == 0 ? 0 : Sim().CreateSpecies(FText::GetEmpty(), Founder);
			for (int32 Left = Members; Left > 0; Left -= 10) { Sim().SpawnCreatures(Id, Founder, Green[(S * 97 + Left * 7) % Green.Num()], FMath::Min(10, Left), 2.f); }
		}
		if (bBornHere) { FEvoSimulationLab(Sim()).MakeNatives(); }
		Sim().RunFor(62.f);
	}
	/** Milestones reached for a number of animals (0), of species (1), or both (2). */
	int32 CountReached(int32 Kind) const
	{
		int32 Out = 0;
		for (const FName Id : Sim().GetResearch().Milestones)
		{
			const FEvoResearchMilestone* M = Tree().FindMilestone(Id);
			Out += M && (M->Species > 0 && M->Individuals > 0 ? 2 : M->Species > 0 ? 1 : 0) == Kind;
		}
		return Out;
	}
END_DEFINE_SPEC(FEvoResearchSpec)

void FEvoResearchSpec::Define()
{
	BeforeEach([this]()
	{
		Profile = MakeUnique<FEvoTestProfile>();
		Game = MakeUnique<FEvoTestGame>();
		Game->Start(EvoTest::Sandbox, 1000);
		TestTrue(TEXT("La recherche est active"), Sim().IsResearchActive() && Sim().GetResearchTree());
	});

	It(TEXT("Un gène ou une structure verrouillés ne changent chez personne en sept minutes"), [this]()
	{
		const UEvoGenomeConfig& Genes = *Sim().GetGenomeConfig();
		const FEvoGenome Founder = Sim().GetAllSpecies()[0].FounderGenome;
		Sim().RunFor(420.f);
		int32 Locked = 0;
		for (int32 G = 0; G < Genes.NumGenes(); ++G)
		{
			if (!Sim().IsGeneLocked(G)) { continue; }
			++Locked;
			const FEvoCreature* Changed = Sim().GetCreatures().FindByPredicate([&](const FEvoCreature& C) { return C.Genome.Genes[G] != Founder.Genes[G]; });
			if (Changed) { AddError(FString::Printf(TEXT("L'animal %d porte %s = %.4f, verrouillé à %.4f"), Changed->Id, *Genes.Genes[G].Id.ToString(), Changed->Genome.Genes[G], Founder.Genes[G])); }
		}
		for (int32 M = 0; M < Genes.NumModules(); ++M)
		{
			if (!Sim().IsModuleLocked(M)) { continue; }
			++Locked;
			// The legs of a body with a graph follow its pairs, which have their own locks.
			const bool bLegs = M == Genes.FindModule(Genes.LegsModule);
			const FEvoCreature* Changed = Sim().GetCreatures().FindByPredicate([&](const FEvoCreature& C) { return C.Genome.GetModule(M) != Founder.GetModule(M) && !(bLegs && C.Genome.BodyGraph.IsPresent()); });
			if (Changed) { AddError(FString::Printf(TEXT("L'animal %d a la structure %s au niveau %d, verrouillée à %d"), Changed->Id, *Genes.Modules[M].Id.ToString(), Changed->Genome.GetModule(M), Founder.GetModule(M))); }
		}
		TestGreaterEqual(TEXT("Gènes et structures verrouillés"), Locked, 15);
	});

	It(TEXT("Une piste demande un choix et celles qui la précèdent, ouvre son outil et la planète, sans toucher aux vivants"), [this]()
	{
		Sim().RunFor(420.f);
		TArray<FEvoGenome> Before;
		for (const FEvoCreature& C : Sim().GetCreatures()) { Before.Add(C.Genome); }
		const int32 Capacity = Sim().GetCapacity();
		Grant(-Sim().GetResearch().Choices);
		TestFalse(TEXT("Une piste sans choix"), Sim().ChooseNode(TEXT("Seeds")));
		Grant(2);
		TestFalse(TEXT("Une piste avant celle dont elle dépend"), Sim().ChooseNode(TEXT("Cactus")));
		TestTrue(TEXT("Les deux dans l'ordre"), Sim().ChooseNode(TEXT("Seeds")) && Sim().ChooseNode(TEXT("Cactus")));
		int32 Changed = 0;
		for (int32 I = 0; I < Before.Num(); ++I) { Changed += FMemory::Memcmp(Before[I].Genes, Sim().GetCreatures()[I].Genome.Genes, sizeof(Before[I].Genes)) != 0; }
		TestEqual(TEXT("Vivants changés par le choix"), Changed, 0);
		TestGreaterThan(TEXT("Animaux que la planète peut porter"), Sim().GetCapacity(), Capacity);
		auto Locked = [this](const TCHAR* Tool) { return Game->Powers().IsToolLocked(Game->FindTool(Tool)); };
		TestFalse(TEXT("Les cactus sont encore verrouillés"), Locked(TEXT("DA_Tool_Cacti")));
		TestTrue(TEXT("Les lichens attendent leur piste"), Locked(TEXT("DA_Tool_Lichen")));
		Sim().RunFor(420.f);
		TestTrue(TEXT("Le choix est dans l'histoire"), Sim().GetEvents().ContainsByPredicate([](const FEvoEvent& E) { return E.Type == EEvoEventType::ResearchNode; }));
		for (const FEvoTraitSpread& T : Sim().GetResearch().Traits)
		{
			TestTrue(FString::Printf(TEXT("%s se répand après sa piste, par des naissances"), *T.Trait.ToString()), T.Births >= T.Inherited && (T.AppearedTime < 0.f || (T.AppearedTime >= T.UnlockedTime && T.Births > 0)));
		}
	});

	It(TEXT("Une piste qui ouvre un outil du monde sait lequel montrer"), [this]()
	{
		int32 Tools = 0;
		for (const FEvoResearchNode& Node : Tree().Nodes)
		{
			const bool bHere = Node.Tools.ContainsByPredicate([this](const UEvoPowerDefinition* Tool) { return Tool && Game->Powers().FindTool(Tool->GetPathName()); });
			if (!bHere) { continue; }
			++Tools;
			TestNotEqual(FString::Printf(TEXT("Rang de l'outil ouvert par %s"), *Node.Id.ToString()), EvoResearchTell::FindTool(Game->GetWorld(), Node), int32(INDEX_NONE));
		}
		TestGreaterThan(TEXT("Pistes qui ouvrent un outil"), Tools, 0);
	});

	It(TEXT("Trois idées se proposent : possibles, de branches différentes, chacune avec son prix, et les mêmes si on redemande"), [this]()
	{
		Sim().RunFor(420.f);
		Grant(1);
		const uint32 World = Sim().ComputeStateChecksum();
		FEvoReasonReader Reader, Again;
		const TArray<int32> Ideas = EvoResearchTell::GetIdeas(Sim(), Reader, 3);
		TestTrue(TEXT("Une seconde lecture donne les mêmes, dans le même ordre"), EvoResearchTell::GetIdeas(Sim(), Again, 3) == Ideas);
		TSet<EEvoResearchLimb> Possible, Offered;
		for (const FEvoResearchNode* Node : ListOpen()) { Possible.Add(EvoResearchTell::GetLimb(*Node)); }
		TestEqual(TEXT("Idées"), Ideas.Num(), FMath::Min(3, ListOpen().Num()));
		float Strongest = 0.f;
		for (int32 I = 0; I < Ideas.Num(); ++I)
		{
			const FEvoResearchNode& Node = Tree().Nodes[Ideas[I]];
			const FString Name = Node.Id.ToString();
			Offered.Add(EvoResearchTell::GetLimb(Node));
			TestTrue(Name + TEXT(" peut être choisie"), Sim().CanChooseNode(Node.Id));
			TestFalse(Name + TEXT(" ne dit pas ce qu'elle coûte"), EvoResearchTell::GetPrice(Sim(), Node).IsEmpty());
			const TArray<FEvoReasonReading> Reasons = Reader.Read(Sim(), Node);
			if (Reasons.IsEmpty()) { continue; }
			TestFalse(Name + TEXT(" : une raison sans mots"), Reasons[0].Text.IsEmpty());
			TestTrue(Name + TEXT(" : la raison montre un animal qui n'existe pas"), Reasons[0].Creature == INDEX_NONE || Sim().FindCreature(Reasons[0].Creature));
			// Beyond three times the number from which it is told, a reason is as good as another.
			const float Weight = FMath::Min(Reasons[0].Weight, 3.f);
			if (I == 0) { Strongest = Weight; }
			TestLessEqual(Name + TEXT(" passe après une raison plus forte"), Weight, Strongest);
		}
		TestEqual(TEXT("Branches de l'arbre proposées"), Offered.Num(), FMath::Min(Possible.Num(), Ideas.Num()));
		TestEqual(TEXT("Le monde après cette lecture"), Sim().ComputeStateChecksum(), World);
	});

	It(TEXT("Un jalon vient de la vie née ici, par son nombre, ses espèces ou les deux, jamais d'un lâcher"), [this]()
	{
		Populate(4, 80, false);
		TestEqual(TEXT("Jalons d'un grand lâcher"), Sim().GetResearch().Milestones.Num(), 0);
		Populate(1, 190, true);
		TestTrue(TEXT("Une espèce nombreuse atteint des jalons de nombre seulement"), CountReached(0) > 0 && CountReached(1) == 0 && CountReached(2) == 0);
		Populate(3, 17, true);
		TestTrue(TEXT("Trois petites espèces atteignent des jalons d'espèces, aucun des deux à la fois"), CountReached(1) > 0 && CountReached(2) == 0);
		Populate(3, 75, true);
		TestTrue(TEXT("Trois espèces nombreuses atteignent les trois sortes"), CountReached(0) > 0 && CountReached(1) > 0 && CountReached(2) > 0);
	});

	It(TEXT("Une reprise garde l'ordre des pistes, et une catastrophe ne reprend rien"), [this]()
	{
		Populate(3, 75, true);
		TestTrue(TEXT("Les jalons donnent de quoi choisir"), Sim().ChooseNode(TEXT("Trunk")) && Sim().ChooseNode(TEXT("Browse")));
		const TArray<FName> Order = Sim().GetResearch().Nodes, Reached = Sim().GetResearch().Milestones;
		const int32 Left = Sim().GetResearch().Choices;
		const TStrongObjectPtr<UEvoSaveGame> Kept(EvoTest::WriteAndRead(*Game));
		if (!TestTrue(TEXT("La partie est reprise"), Kept && Sim().RestoreSnapshot(Sim().GetLevel(), Kept->Simulation))) { return; }
		TestTrue(TEXT("Pistes et choix restants"), Sim().GetResearch().Nodes == Order && Sim().GetResearch().Choices == Left);
		TArray<int32> All;
		TArray<float> Weights;
		for (int32 Cell = 0; Cell < Sim().GetNumCells(); ++Cell) { All.Add(Cell); Weights.Add(1.f); }
		Sim().KillCreaturesInArea(All, Weights, 0.97f, EEvoDeathCause::Catastrophe);
		Sim().RunFor(5.f);
		// So many deaths may bring a new one of their own, after these.
		const TArray<FName>& Now = Sim().GetResearch().Nodes;
		TestTrue(TEXT("Les pistes acquises sont là, dans l'ordre"), Now.Num() >= Order.Num() && TArray<FName>(Now.GetData(), Order.Num()) == Order);
		for (const FName Id : Reached) { TestTrue(FString::Printf(TEXT("Le jalon %s est toujours acquis"), *Id.ToString()), Sim().GetResearch().Milestones.Contains(Id)); }
		TestEqual(TEXT("Jalons différents, contre le nombre de jalons"), TSet<FName>(Sim().GetResearch().Milestones).Num(), Sim().GetResearch().Milestones.Num());
	});

	It(TEXT("Chaque choix offre des natures différentes ; les mêmes choix refont la même planète, d'autres en font une autre"), [this]()
	{
		uint32 Ends[3] = {};
		for (int32 Play = 0; Play < 3; ++Play)
		{
			Game->Start(EvoTest::Sandbox, 1000);
			for (int32 Turn = 0; Turn < 6; ++Turn)
			{
				Sim().RunFor(60.f);
				Grant(1);
				const TArray<const FEvoResearchNode*> Open = ListOpen();
				TSet<EEvoResearchNature> Natures;
				for (const FEvoResearchNode* Node : Open) { Natures.Add(Node->Nature); }
				TestGreaterEqual(FString::Printf(TEXT("Natures offertes au choix n° %d"), Turn + 1), Natures.Num(), 2);
				if (!Open.IsEmpty()) { Sim().ChooseNode((Play == 1 ? Open.Last() : Open[0])->Id); }
			}
			Sim().RunFor(120.f);
			Ends[Play] = Sim().ComputeStateChecksum();
		}
		TestEqual(TEXT("La planète des mêmes choix"), Ends[2], Ends[0]);
		TestNotEqual(TEXT("La planète des choix contraires"), Ends[1], Ends[0]);
	});

	It(TEXT("Aucune piste n'est hors d'atteinte : celles qui restent attendent qu'un animal porte un caractère"), [this]()
	{
		for (int32 Turn = 0; Turn < Tree().Nodes.Num(); ++Turn)
		{
			Grant(1);
			const TArray<const FEvoResearchNode*> Open = ListOpen();
			if (Open.IsEmpty()) { break; }
			Sim().ChooseNode(Open[0]->Id);
		}
		TFunction<bool(const FEvoResearchNode&, int32)> WaitsForLife = [&](const FEvoResearchNode& Node, int32 Depth)
		{
			return !Node.Traits.IsEmpty() || (Depth <= 16 && Node.Requires.ContainsByPredicate([&](const FName Id)
			{
				const FEvoResearchNode* Before = Tree().FindNode(Id);
				return Before && !Sim().GetResearch().Nodes.Contains(Id) && WaitsForLife(*Before, Depth + 1);
			}));
		};
		for (const FEvoResearchNode& Node : Tree().Nodes)
		{
			if (Node.Branch == EEvoResearchBranch::Biological && !Sim().GetResearch().Nodes.Contains(Node.Id)) { TestTrue(FString::Printf(TEXT("%s attend un caractère vivant"), *Node.Id.ToString()), WaitsForLife(Node, 0)); }
		}
	});

	AfterEach([this]()
	{
		Game.Reset();
		Profile.Reset();
	});
}

/** How long a planet takes to grow its research, with a player who sows and waters the herd every minute. Five planets of an hour for each way of choosing. */
IMPLEMENT_COMPLEX_AUTOMATION_TEST(FEvoResearchExperiment, "Evolution.Experiences.Recherche", EvoTest::Long)

void FEvoResearchExperiment::GetTests(TArray<FString>& OutNames, TArray<FString>& OutCommands) const
{
	for (const TCHAR* Way : { TEXT("Premiere piste"), TEXT("Derniere piste"), TEXT("Natures variees") }) { OutNames.Add(Way); OutCommands.Add(Way); }
}

bool FEvoResearchExperiment::RunTest(const FString& Way)
{
	TArray<float> First, Gaps;
	int32 Nodes = 0, Milestones = 0, Alive = 0;
	for (int32 Index = 0; Index < 5; ++Index)
	{
		FEvoTestProfile Profile;
		FEvoTestGame Game;
		const int32 Seed = 1000 + Index * 7919;
		Game.Start(EvoTest::Sandbox, Seed);
		UEvoSimulation& Sim = Game.Simulation();
		EEvoResearchNature Last = EEvoResearchNature::Power;
		for (int32 Minute = 0; Minute < 60; ++Minute)
		{
			if (const int32 Herd = Game.GetCrowdedCell(); Herd != INDEX_NONE) { Game.Use(TEXT("DA_Power_Rain"), Herd); Game.Use(TEXT("DA_Power_Seed"), Herd); }
			while (Sim.GetResearch().Choices > 0)
			{
				TArray<const FEvoResearchNode*> Open;
				for (const FEvoResearchNode& Node : Sim.GetResearchTree()->Nodes) { if (Sim.CanChooseNode(Node.Id)) { Open.Add(&Node); } }
				if (Open.IsEmpty()) { break; }
				const FEvoResearchNode* Pick = Way.StartsWith(TEXT("Derniere")) ? Open.Last() : Open[0];
				if (Way.StartsWith(TEXT("Natures"))) { for (const FEvoResearchNode* Node : Open) { if (Node->Nature != Last) { Pick = Node; break; } } }
				Last = Pick->Nature;
				Sim.ChooseNode(Pick->Id);
			}
			Sim.RunFor(60.f);
		}
		const FEvoResearchState& State = Sim.GetResearch();
		FString Path;
		for (int32 I = 0; I < State.Milestones.Num(); ++I)
		{
			const float At = State.MilestoneTimes[I] / 60.f;
			Path += FString::Printf(TEXT(" %s %.1f"), *State.Milestones[I].ToString(), At);
			(I == 0 ? First : Gaps).Add(I == 0 ? At : At - State.MilestoneTimes[I - 1] / 60.f);
		}
		Nodes += State.Nodes.Num();
		Milestones += State.Milestones.Num();
		Alive += Sim.GetTotalPopulation() > 0;
		AddInfo(FString::Printf(TEXT("Graine %d : %d animaux, %d espèces, %d pistes, jalons en minutes :%s"), Seed, Sim.GetTotalPopulation(), Sim.GetLivingSpeciesCount(), State.Nodes.Num(), *Path));
	}
	auto Middle = [](TArray<float>& Values) { Values.Sort(); return Values.IsEmpty() ? 0.f : Values[Values.Num() / 2]; };
	AddInfo(FString::Printf(TEXT("%s : %d planètes vivantes sur 5, premier jalon à %.1f min, puis un toutes les %.1f min (médianes), %.1f jalons et %.1f pistes en moyenne"), *Way, Alive, Middle(First), Middle(Gaps), Milestones / 5.f, Nodes / 5.f));
	return true;
}

#endif
