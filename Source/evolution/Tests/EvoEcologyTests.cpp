// Evolution — life in its places: gliding, species parted by a mountain or a strait, and everything animals do to each other on five planets.

#include "Tests/EvoTestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Genetics/EvoGenomeConfig.h"
#include "Genetics/EvoInnovationDefinition.h"
#include "Simulation/EvoHexGrid.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoSimulationLab.h"
#include "Simulation/EvoSimulationSnapshot.h"

BEGIN_DEFINE_SPEC(FEvoPlacesSpec, "Evolution.Simulation.Milieux", EvoTest::Quick)
END_DEFINE_SPEC(FEvoPlacesSpec)

void FEvoPlacesSpec::Define()
{
	It(TEXT("Chaque milieu accueille au moins un corps possible, et aucun ne les accueille tous"), [this]()
	{
		FEvoTestProfile Profile;
		FEvoTestGame Game;
		Game.Start();
		UEvoSimulation& Sim = Game.Simulation();
		const UEvoGenomeConfig& Genes = *Sim.GetGenomeConfig();
		FRandomStream Random(11);
		constexpr int32 Bodies = 300;
		int32 Welcome[EvoLayerCount] = {};
		for (int32 I = 0; I < Bodies; ++I)
		{
			FEvoCreature C = Sim.GetCreatures()[0];
			for (int32 G = 0; G < Genes.NumGenes(); ++G) { C.Genome.Genes[G] = Random.FRandRange(Genes.Genes[G].MinValue, Genes.Genes[G].MaxValue); }
			for (int32 M = 0; M < Genes.NumModules(); ++M) { C.Genome.SetModule(M, Random.RandRange(Genes.Modules[M].MinLevel, Genes.Modules[M].MaxLevel)); }
			C.Phenotype = Sim.ComputePhenotype(C.Genome, C.Archetype);
			C.Abilities = Sim.AbilitiesOf(C);
			for (int32 Layer = 0; Layer < EvoLayerCount; ++Layer)
			{
				for (int32 Cell = 0; Cell < Sim.GetNumCells(); ++Cell) { if (Sim.CanOccupy(C, Cell, static_cast<uint8>(Layer))) { ++Welcome[Layer]; break; } }
			}
		}
		for (int32 Layer = 0; Layer < EvoLayerCount; ++Layer)
		{
			const FString Name = StaticEnum<EEvoHabitatLayer>()->GetNameStringByValue(Layer);
			TestGreaterThan(Name + TEXT(", corps accueillis sur 300"), Welcome[Layer], 0);
			if (Layer != int32(EEvoHabitatLayer::Ground)) { TestLessThan(Name + TEXT(", corps accueillis sur 300"), Welcome[Layer], Bodies); }
		}
	});

	It(TEXT("S'élancer demande une membrane, des griffes pour grimper et des arbres, et met hors de portée des chasseurs"), [this]()
	{
		FEvoTestProfile Profile;
		FEvoTestGame Game;
		Game.Start();
		UEvoSimulation& Sim = Game.Simulation();
		const UEvoGenomeConfig& Genes = *Sim.GetGenomeConfig();
		const UEvoInnovationDefinition* Glide = Sim.GetConfig()->Gliding;
		const int32 Tree = Sim.GetTreeCover().IndexOfByPredicate([Glide](float Cover) { return Glide && Cover >= Glide->MinTreeCover; }), Bare = Sim.GetTreeCover().IndexOfByPredicate([](float Cover) { return Cover == 0.f; });
		if (!TestTrue(TEXT("Le vol plané est réglé, la planète a des arbres et des terres nues"), Glide && Tree != INDEX_NONE && Bare != INDEX_NONE)) { return; }
		// The best glider there can be: each gene at the end of its range that helps.
		FEvoGenome Best = Genes.MakeDefaultGenome();
		for (int32 G = 0; G < Genes.NumGenes(); ++G)
		{
			FEvoGenome Low = Best, High = Best;
			Low.Genes[G] = Genes.Genes[G].MinValue;
			High.Genes[G] = Genes.Genes[G].MaxValue;
			const float Gain = Genes.GetTraitValue(High, Glide->RequiredTrait) - Genes.GetTraitValue(Low, Glide->RequiredTrait);
			if (Gain != 0.f) { Best = Gain > 0.f ? High : Low; }
		}
		auto Make = [&](int32 Membrane, bool bClaws)
		{
			FEvoCreature C = Sim.GetCreatures()[0];
			C.Genome = Best;
			C.Genome.SetModule(Genes.FindModule(Glide->RequiredModule), Membrane);
			C.Genome.Set(Genes.FindGene(TEXT("Climbing")), bClaws ? 1.f : 0.f);
			C.Phenotype = Sim.ComputePhenotype(C.Genome, C.Archetype);
			C.Abilities = Sim.AbilitiesOf(C);
			C.Cell = Tree;
			C.Layer = C.TargetLayer = static_cast<uint8>(EEvoHabitatLayer::Canopy);
			C.State = EEvoCreatureState::Walking;
			return C;
		};
		const int32 Enough = Genes.Modules[Genes.FindModule(Glide->RequiredModule)].MaxLevel;
		const FEvoCreature Glider = Make(Enough, true), NoMembrane = Make(Glide->MinLevel - 1, true);
		TestTrue(TEXT("Avec tout ce qu'il faut, il s'élance"), Sim.CanLaunchGlide(Glider));
		TestFalse(TEXT("Sans assez de membrane, il s'élance"), Sim.CanLaunchGlide(NoMembrane));
		TestFalse(TEXT("Sans griffes, il s'élance"), Sim.CanLaunchGlide(Make(Enough, false)));
		FEvoCreature Grounded = Glider;
		Grounded.Cell = Bare;
		TestFalse(TEXT("Sans arbre, il s'élance"), Sim.CanLaunchGlide(Grounded));
		TestGreaterThan(TEXT("Dépense au repos avec la membrane"), Glider.Phenotype.BaseBurn, NoMembrane.Phenotype.BaseBurn, 0.f);
		FEvoCreature Flying = Glider;
		Flying.State = EEvoCreatureState::Gliding;
		TestGreaterThan(TEXT("Vitesse en vol, contre les branches"), Sim.GetCreatureMoveRate(Flying), Sim.GetCreatureMoveRate(Glider), 0.f);
		TestTrue(TEXT("Il n'est hors de portée d'un chasseur qu'en l'air"), !Flying.IsInHuntingReach(Flying.Layer) && Glider.IsInHuntingReach(Glider.Layer));
	});
}

/**
 * The first herd is shared between two valleys behind a ridge, or two islands. Once they are two species, the pass opens again (a land bridge): for three minutes they live side by side
 * and none of their young may have a parent in each.
 */
IMPLEMENT_COMPLEX_AUTOMATION_TEST(FEvoBarrierTest, "Evolution.Simulation.Barrieres", EvoTest::Long)

void FEvoBarrierTest::GetTests(TArray<FString>& OutNames, TArray<FString>& OutCommands) const
{
	for (const TCHAR* Kind : { TEXT("Montagne"), TEXT("Detroit") }) { OutNames.Add(Kind); OutCommands.Add(Kind); }
}

bool FEvoBarrierTest::RunTest(const FString& Kind)
{
	const bool bSea = Kind == TEXT("Detroit");
	const EEvoSplitKind Expected = bSea ? EEvoSplitKind::Island : EEvoSplitKind::Geographic;
	int32 Parted = 0;
	for (const int32 Seed : { 1000, 8919, 16838, 24757, 32676 })
	{
		const FString Where = FString::Printf(TEXT("Graine %d, "), Seed);
		FEvoTestProfile Profile;
		FEvoTestGame Game;
		Game.StartAlone(Seed);
		UEvoSimulation& Sim = Game.Simulation();
		FEvoSimulationSnapshot World;
		Sim.CaptureSnapshot(World);

		// Fliers cross a ridge and swimmers a strait: everyone stays on the ground.
		TArray<FEvoHabitat>& Habitats = Sim.GetConfig()->Habitats;
		TGuardValue<TArray<FEvoHabitat>> Restore(Habitats, TArray<FEvoHabitat>(Habitats));
		for (FEvoHabitat& H : Habitats) { if (H.Requires == EEvoAdaptation::Flight || (bSea && H.Requires == EEvoAdaptation::Swimming)) { H.MaxMass = 0.f; } }

		// Two grassy valleys with small lakes, which keep both food webs alive, under the same rain. No genome and no threshold is touched.
		World.Rainfall.Reset();
		TArray<int32> Valley[2], Pass;
		for (int32 Cell = 0; Cell < Sim.GetGrid().Num(); ++Cell)
		{
			const FVector3f P = Sim.GetGrid().GetCellCenter(Cell);
			if (P.X < 0.76f) { continue; }
			if (P.X < 0.84f || FMath::Abs(P.Y) < 0.05f)
			{
				World.Altitude[Cell] = bSea ? -0.3f : 0.95f;
				if (P.X >= 0.84f) { Pass.Add(Cell); }
				continue;
			}
			if (Cell % 6 == 0) { World.Altitude[Cell] = -0.15f; continue; }
			Valley[P.Y > 0.f].Add(Cell);
			World.Altitude[Cell] = 0.18f;
			World.Fertility[Cell] = 1.f;
			World.Temperature[Cell] = 20.f;
			World.TemperatureOffset[Cell] = -5.f;
			World.Humidity[Cell] = 0.65f;
			World.HumidityOffset[Cell] = 0.35f;
			World.Biomass[Cell] = Sim.GetConfig()->MaxBiomass;
		}
		for (int32 I = 0; I < World.Creatures.Num(); ++I) { World.Creatures[I].Cell = Valley[I % 2][(I / 2) % Valley[I % 2].Num()]; }
		Sim.RestoreSnapshot(Sim.GetLevel(), World);
		for (int32 Minute = 0; Minute < 60 && Sim.GetAllSpecies().Num() == 1 && Sim.GetTotalPopulation() > 0; ++Minute) { Sim.RunFor(60.f); }
		const FEvoSpecies* Daughter = Sim.FindSpecies(1);
		if (!Daughter || Daughter->SplitKind != Expected)
		{
			AddInfo(Where + (Daughter ? TEXT("la séparation a une autre cause : ") + StaticEnum<EEvoSplitKind>()->GetNameStringByValue(int64(Daughter->SplitKind)) : FString(TEXT("aucune séparation en une heure"))));
			continue;
		}
		++Parted;
		TestGreaterEqual(Where + TEXT("différence de forme à la séparation"), Daughter->SplitMorphology, Sim.GetConfig()->MorphologyGap, 0.f);

		TArray<float> Heights;
		Heights.Init(0.18f, Pass.Num());
		Sim.SetAltitudes(Pass, Heights);
		Sim.AddBiomass(Pass, {}, 1.f);
		TMap<int32, int32> SpeciesOf;
		for (const FEvoCreature& C : Sim.GetCreatures()) { SpeciesOf.Add(C.Id, C.SpeciesId); }
		int32 Meetings = 0, Crossed = 0, OfTwo = 0;
		for (int32 Step = FMath::CeilToInt(180.f / Sim.GetStepDuration()); Step > 0; --Step)
		{
			Sim.RunFor(Sim.GetStepDuration());
			TMap<int32, int32> There;
			for (const FEvoCreature& C : Sim.GetCreatures())
			{
				const int32 Place = EvoLayerCount * C.Cell + C.Layer;
				const int32* Other = There.Find(Place);
				Meetings += Other && *Other != C.SpeciesId;
				There.Add(Place, C.SpeciesId);
				if (SpeciesOf.Contains(C.Id) || C.OtherParentId == INDEX_NONE) { continue; }
				++OfTwo;
				Crossed += SpeciesOf.FindRef(C.ParentId) != SpeciesOf.FindRef(C.OtherParentId);
			}
			// As it stands now: another split may give an animal another species.
			for (const FEvoCreature& C : Sim.GetCreatures()) { SpeciesOf.Add(C.Id, C.SpeciesId); }
		}
		TestGreaterThan(Where + TEXT("rencontres des deux espèces"), Meetings, 0);
		TestGreaterThan(Where + TEXT("petits de deux parents"), OfTwo, 0);
		TestEqual(Where + TEXT("petits d'un parent de chaque espèce"), Crossed, 0);
		TestGreaterEqual(Where + TEXT("espèces vivantes après trois minutes ensemble"), Sim.GetLivingSpeciesCount(), 2);
	}
	TestGreaterThan(TEXT("Planètes où la barrière a fait deux espèces, sur cinq"), Parted, 0);
	return !HasAnyErrors();
}

/**
 * Five planets for thirty minutes, hunters from the fifth: nothing impossible may happen. What the animals do of their lives is not written anywhere: a way of living that none of the
 * five shows is a warning, to be looked at after a change of the rules.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvoEcologyTest, "Evolution.Simulation.Ecologie", EvoTest::Long)

bool FEvoEcologyTest::RunTest(const FString&)
{
	int32 Seen[EvoLayerCount] = {}, Abilities = 0;
	FEvoEcologyRecord All;
	int32 Routes = 0, Outbreaks = 0;
	for (const int32 Seed : { 1000, 8919, 16838, 32676, 64352 })
	{
		const FString Where = FString::Printf(TEXT("Graine %d, "), Seed);
		FEvoTestProfile Profile;
		FEvoTestGame Game;
		Game.StartAlone(Seed);
		UEvoSimulation& Sim = Game.Simulation();
		int32 Miscounted = 0, Impossible = 0;
		bool bHunters = false;
		for (int32 Minute = 0; Minute < 30; ++Minute)
		{
			if (!bHunters && Minute >= 5 && Sim.GetTotalPopulation() >= 60)
			{
				Game.AddHunters();
				bHunters = true;
			}
			Sim.RunFor(60.f);
			TArray<int32> Counts;
			Counts.Init(0, Sim.GetNumCells());
			for (const FEvoCreature& C : Sim.GetCreatures())
			{
				++Counts[C.Cell];
				const bool bPlaced = C.Layer < EvoLayerCount && C.TargetLayer < EvoLayerCount;
				Impossible += !bPlaced || !FMath::IsFinite(C.Energy) || C.Ecology.Trail.Num() > 24;
				if (bPlaced) { ++Seen[C.Layer]; }
			}
			for (int32 Cell = 0; Cell < Counts.Num(); ++Cell) { Miscounted += Counts[Cell] != Sim.GetCreatureCounts()[Cell]; }
		}
		TestEqual(Where + TEXT("cases mal comptées en trente minutes"), Miscounted, 0);
		TestEqual(Where + TEXT("animaux dans un état impossible"), Impossible, 0);
		for (const FEvoSpecies& S : Sim.GetAllSpecies())
		{
			const FEvoEcologyRecord& E = S.Ecology;
			TestLessEqual(Where + TEXT("chemins de migration retenus par une espèce"), E.Routes.Num(), 8);
			for (const FEvoRoute& Route : E.Routes)
			{
				TestGreaterEqual(Where + TEXT("animaux d'une migration"), int32(Route.Group), int32(Sim.GetConfig()->MigrationGroup));
				for (int32 I = 1; I < Route.Cells.Num(); ++I) { if (!Sim.GetGrid().GetNeighbors(Route.Cells[I - 1]).Contains(Route.Cells[I])) { AddError(Where + TEXT("une migration saute par-dessus une case")); break; } }
			}
			Abilities |= E.Discoveries;
			Routes += E.Routes.Num();
			Outbreaks += E.LastOutbreak >= 0.f;
			All.Dispersals += E.Dispersals;
			All.ContestedEnergy += E.ContestedEnergy;
			All.SharedRemains += E.SharedRemains;
			All.Transmissions += E.Transmissions;
			All.Recoveries += E.Recoveries;
			All.Infestations += E.Infestations;
			All.Drained += E.Drained;
			All.HerdMoves += E.HerdMoves;
			All.PackHunts += E.PackHunts;
			All.Watches += E.Watches;
		}
	}
	FString Places;
	for (int32 L = 0; L < EvoLayerCount; ++L) { Places += FString::Printf(TEXT(" %s %d"), *StaticEnum<EEvoHabitatLayer>()->GetNameStringByValue(L), Seen[L]); }
	AddInfo(TEXT("Animaux vus dans chaque milieu, un relevé par minute :") + Places);
	for (int32 A = 1; A <= 5; ++A) { if ((Abilities >> A & 1) == 0) { AddWarning(TEXT("Aucune espèce des cinq planètes n'a découvert cette aptitude : ") + StaticEnum<EEvoAdaptation>()->GetNameStringByValue(A)); } }
	struct FSeen { const TCHAR* What; double Count; };
	for (const FSeen& One : { FSeen{ TEXT("migrations"), double(Routes) }, { TEXT("graines semées par les animaux"), double(All.Dispersals) }, { TEXT("nourriture disputée"), double(All.ContestedEnergy) }, { TEXT("restes partagés"), double(All.SharedRemains) },
		{ TEXT("épidémies"), double(Outbreaks) }, { TEXT("contagions"), double(All.Transmissions) }, { TEXT("guérisons"), double(All.Recoveries) }, { TEXT("parasites"), double(All.Infestations) }, { TEXT("énergie prise par eux"), double(All.Drained) },
		{ TEXT("déplacements en troupeau"), double(All.HerdMoves) }, { TEXT("chasses en meute"), double(All.PackHunts) }, { TEXT("guets"), double(All.Watches) } })
	{
		if (One.Count <= 0.) { AddWarning(FString::Printf(TEXT("Rien sur les cinq planètes : %s"), One.What)); }
	}
	// A better body wins more often, each step less than the one before.
	const auto Edge = &FEvoPhenotype::RelativeAdvantage;
	TestTrue(TEXT("L'avantage d'un corps sur un autre s'amortit"), Edge(0.5f, 0.5f) == 0.f && Edge(0.75f, 0.5f) > Edge(0.75f, 0.65f) && Edge(1.f, 0.5f) - Edge(0.75f, 0.5f) < Edge(0.75f, 0.5f) - Edge(0.5f, 0.5f));
	return !HasAnyErrors();
}

#endif
