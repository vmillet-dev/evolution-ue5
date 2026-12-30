// Evolution — the tip and the surfaces of a limb: what a claw, a hand, a wing or a fin gives, what it takes from running, and how it mutates.

#include "Tests/EvoTestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Ecology/EvoFoodResource.h"
#include "Genetics/EvoBodyGraph.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Simulation/EvoHexGrid.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationConfig.h"
#include "UObject/Package.h"

BEGIN_DEFINE_SPEC(FEvoLimbTipsSpec, "Evolution.Genetique.Membres", EvoTest::Quick)
	struct FTip { float Claw = 0.f; float Dexterity = 0.f; int32 Digits = 0; float Opposition = 0.f; };

	TUniquePtr<FEvoTestProfile> Profile;
	TUniquePtr<FEvoTestGame> Game;
	/** The first animal, the same on two legs, and on two legs with a long tail and free arms in front. */
	FEvoGenome Quadruped, Biped, WithArms;

	UEvoSimulation& Sim() const { return Game->Simulation(); }
	const UEvoGenomeConfig& Config() const { return *Sim().GetGenomeConfig(); }
	FEvoPhenotype Develop(const FEvoGenome& Genome) const { return Sim().ComputePhenotype(Genome, 0); }

	static FEvoAppendageGene& FrontPair(FEvoGenome& G)
	{
		int32 Best = 0;
		for (int32 I = 1; I < G.BodyGraph.NumPairs; ++I) { if (EvoBodyGraph::TrunkPosition(G.BodyGraph, G.BodyGraph.Pairs[I]) > EvoBodyGraph::TrunkPosition(G.BodyGraph, G.BodyGraph.Pairs[Best])) { Best = I; } }
		return G.BodyGraph.Pairs[Best];
	}
	static FEvoGenome WithTip(FEvoGenome G, const FTip& Tip)
	{
		FEvoAppendageGene& P = FrontPair(G);
		P.Claw = Tip.Claw;
		P.Dexterity = Tip.Dexterity;
		P.Digits = static_cast<uint8>(Tip.Digits);
		P.Opposition = Tip.Opposition;
		return G;
	}
	static FEvoGenome WithSurface(FEvoGenome G, float Vane, float Webbing, float Dexterity = 0.f)
	{
		FEvoAppendageGene& P = FrontPair(G);
		P.Vane = Vane;
		P.Webbing = Webbing;
		P.Dexterity = Dexterity;
		return G;
	}
	static FEvoGenome AddArms(FEvoGenome G)
	{
		FEvoBodyGenome& Body = G.BodyGraph;
		FEvoAppendageGene& Arm = Body.Pairs[Body.NumPairs];
		Arm = FEvoAppendageGene();
		Arm.Key = Body.FreePairKey();
		Arm.Identity = Arm.Ancestral = EEvoAppendageIdentity::Arm;
		Arm.Origin = EEvoAppendageOrigin::Test;
		Arm.Growth = 0.7f;
		EvoBodyGraph::PlaceOnTrunk(Body, Arm, 0.34f);
		++Body.NumPairs;
		return G;
	}
	FEvoGenome WithTaste(FEvoGenome G, const TCHAR* Diet) const { G.Set(Config().FindGene(Diet), 0.8f); return G; }

	/**
	 * Four thousand births of the quadruped, with the mutations of the tips or of the surfaces, without them, and locked: they must draw from a stream of their own, so
	 * that everything else of the birth is the same.
	 */
	void TestOwnStream(int32 FirstSeed, TFunctionRef<void(FEvoBodyGraphTuning&)> Silence, uint32 Locks, TFunctionRef<bool(const FEvoAppendageGene&)> Shows)
	{
		UEvoGenomeConfig* Silent = DuplicateObject<UEvoGenomeConfig>(&Config(), GetTransientPackage());
		Silence(Silent->BodyGraph);
		constexpr int32 Births = 4000;
		int32 Same = 0, Changed = 0, WhileLocked = 0;
		auto Any = [&Shows](const FEvoGenome& G) { for (int32 P = 0; P < G.BodyGraph.NumPairs; ++P) { if (Shows(G.BodyGraph.Pairs[P])) { return true; } } return false; };
		for (int32 I = 0; I < Births; ++I)
		{
			FRandomStream With(FirstSeed + I), Without(FirstSeed + I), Shut(FirstSeed + I);
			Changed += Any(Config().Mutate(Quadruped, With, 1.f));
			Silent->Mutate(Quadruped, Without, 1.f);
			WhileLocked += Any(Config().Mutate(Quadruped, Shut, 1.f, 0, 0, Locks));
			Same += With.GetCurrentSeed() == Without.GetCurrentSeed() && Shut.GetCurrentSeed() == With.GetCurrentSeed();
		}
		TestEqual(TEXT("Naissances dont le hasard commun est resté le même"), Same, Births);
		TestGreaterThan(TEXT("Naissances où il a muté"), Changed, 0);
		TestEqual(TEXT("Naissances où il a muté malgré le verrou"), WhileLocked, 0);
	}
END_DEFINE_SPEC(FEvoLimbTipsSpec)

void FEvoLimbTipsSpec::Define()
{
	BeforeEach([this]()
	{
		Profile = MakeUnique<FEvoTestProfile>();
		Game = MakeUnique<FEvoTestGame>();
		Game->Start();
		const UEvoGenomeConfig& C = Config();
		Quadruped = Biped = WithArms = C.MakeDefaultGenome();
		Biped.SetModule(C.FindModule(C.LegsModule), 1);
		WithArms = Biped;
		WithArms.Set(C.FindGene(C.BodyPlan.TailLengthTrait), 0.85f);
		for (FEvoGenome* One : { &Quadruped, &Biped, &WithArms }) { C.MaterializeBodyGraph(*One); }
		WithArms = AddArms(WithArms);
	});

	It(TEXT("Une patte sans extrémité particulière ne change rien au premier animal"), [this]()
	{
		const FEvoPhenotype A = Develop(Config().MakeDefaultGenome()), B = Develop(Quadruped);
		TestTrue(TEXT("Mêmes capacités, sans prise ni griffe"), A.Speed == B.Speed && A.BaseBurn == B.BaseBurn && A.BodyMass == B.BodyMass && A.Climbing == B.Climbing && B.Body.Grasp == 0.f && B.Body.Dig == 0.f);
		const FEvoBodyGraphTuning& T = Config().BodyGraph;
		auto Yield = [&T](int32 Digits) { return EvoBodyGraph::DigitYield(T, Digits); };
		TestTrue(TEXT("Chaque doigt de plus apporte moins que le précédent, cinq suffisent"), Yield(0) == FMath::Clamp(T.PawYield, 0.f, 1.f) && FMath::IsNearlyEqual(Yield(5), 1.f, 1e-5f) && Yield(2) - Yield(1) < Yield(1) - Yield(0));
	});

	It(TEXT("Une patte qui saisit court moins bien et coûte de l'énergie"), [this]()
	{
		const FEvoPhenotype Plain = Develop(Quadruped), Little = Develop(WithTip(Quadruped, { 0.f, 0.2f })), Some = Develop(WithTip(Quadruped, { 0.f, 0.4f })), Much = Develop(WithTip(Quadruped, { 0.f, 0.8f }));
		TestTrue(TEXT("Elle tient sur place, presque rien en marchant"), Some.Body.Grasp > 0.f && Some.Body.CarryGrasp < 0.05f * Some.Body.Grasp + 1e-4f);
		TestTrue(TEXT("Elle ralentit et coûte"), Some.Speed < Plain.Speed && Some.Body.StrideSpent > 0.f && Some.BaseBurn > Plain.BaseBurn);
		TestTrue(TEXT("Plus elle saisit, moins elle court"), Much.Speed < Little.Speed && Much.Body.Grasp > Little.Body.Grasp);
	});

	It(TEXT("Chaque étape d'une main saisit mieux, et on ne l'appelle main qu'avec des doigts et un pouce"), [this]()
	{
		struct FStep { const TCHAR* Name; FTip Tip; };
		const FStep Steps[] = { { TEXT("un bras nu"), {} }, { TEXT("une griffe qui saisit"), { 0.5f, 0.35f } }, { TEXT("des doigts"), { 0.5f, 0.35f, 4 } }, { TEXT("un pouce"), { 0.5f, 0.35f, 4, 0.6f } }, { TEXT("une main habile"), { 0.5f, 0.8f, 5, 0.9f } } };
		FEvoPhenotype Before;
		for (int32 I = 0; I < UE_ARRAY_COUNT(Steps); ++I)
		{
			const FEvoPhenotype Now = Develop(WithTip(WithArms, Steps[I].Tip));
			const bool bHand = Steps[I].Tip.Digits >= Config().BodyGraph.HandDigits && Steps[I].Tip.Opposition >= Config().BodyGraph.HandOpposition;
			TestEqual(FString::Printf(TEXT("Mains avec %s"), Steps[I].Name), Now.Body.Hands > 0, bHand);
			TestNearlyEqual(FString::Printf(TEXT("Prise en marchant avec %s, contre la prise sur place"), Steps[I].Name), Now.Body.CarryGrasp, Now.Body.Grasp, 1e-4f);
			if (I == 0) { TestEqual(TEXT("Prise d'un bras nu"), Now.Body.Grasp, 0.f); }
			else
			{
				TestGreaterThan(FString::Printf(TEXT("Prise avec %s"), Steps[I].Name), Now.Body.Grasp, Before.Body.Grasp);
				if (Steps[I].Tip.Dexterity > Steps[I - 1].Tip.Dexterity) { TestGreaterThan(FString::Printf(TEXT("Dépense avec %s"), Steps[I].Name), Now.BaseBurn, Before.BaseBurn, 0.f); }
			}
			Before = Now;
		}
		const FEvoPhenotype Clawed = Develop(WithTip(WithArms, { 0.8f }));
		TestTrue(TEXT("Une griffe creuse sans saisir"), Clawed.Body.Dig > 0.f && Clawed.Body.Grasp == 0.f);
		TestGreaterThan(TEXT("Accroche d'une main sur les troncs"), Develop(WithTip(WithArms, Steps[3].Tip)).Body.Grip, Develop(WithArms).Body.Grip);
	});

	It(TEXT("Une main cueille les fruits plus vite et jusqu'aux derniers, sans rien changer pour les autres"), [this]()
	{
		const int32 Fruit = Sim().FindFood(TEXT("Fruit"));
		if (!TestNotEqual(TEXT("Rang des fruits"), Fruit, int32(INDEX_NONE))) { return; }
		const UEvoFoodResource& Food = *Sim().GetFood(Fruit);
		FEvoFoodAccess Before, Hand, Plain;
		auto Read = [this, Fruit](const FEvoPhenotype& P, FEvoFoodAccess& Out) { return Sim().EvaluateFoodAccess(P, 0, Fruit, INDEX_NONE, static_cast<uint8>(EEvoHabitatLayer::Canopy), Out); };
		const FEvoPhenotype Eater = Develop(WithTaste(Config().MakeDefaultGenome(), TEXT("FruitDiet")));
		TestTrue(TEXT("Tous atteignent les fruits de la canopée"), Read(Eater, Before) && Read(Develop(WithTaste(WithTip(WithArms, { 0.5f, 0.35f, 4, 0.6f }), TEXT("FruitDiet"))), Hand) && Read(Develop(WithTaste(WithArms, TEXT("FruitDiet"))), Plain));
		TestTrue(TEXT("Le premier animal mange comme avant"), Before.Kind == EEvoFoodAccessKind::Direct && Before.RateScale == 1.f && Before.Handling == 0.f && Before.Digestion == Eater.GetTrait(Config().FindTrait(Food.DigestionTrait), Food.DefaultDigestion)
			&& Before.Worth == Before.DietScale * Before.Digestion * Food.EnergyValue && Before.Value == Sim().GetFoodValue(Eater, 0, Fruit));
		TestTrue(TEXT("La main cueille"), Hand.Kind == EEvoFoodAccessKind::Reach && Hand.Handling > 0.f);
		TestGreaterThan(TEXT("Vitesse de la cueillette à la main"), Hand.RateScale, Plain.RateScale);
		TestLessThan(TEXT("Fruits laissés par la main"), Hand.Floor, Plain.Floor);
	});

	It(TEXT("Une main griffue déterre les tubercules là où le sol le permet"), [this]()
	{
		const int32 Tubers = Sim().FindFood(TEXT("Tubers"));
		if (!TestNotEqual(TEXT("Rang des tubercules"), Tubers, int32(INDEX_NONE))) { return; }
		auto Read = [this, Tubers](const FEvoGenome& G, int32 Cell, EEvoHabitatLayer Layer) { FEvoFoodAccess Out; Sim().EvaluateFoodAccess(Develop(G), 0, Tubers, Cell, static_cast<uint8>(Layer), Out); return Out; };
		const FEvoGenome Clawed = WithTip(WithArms, { 1.f, 0.6f, 4, 0.6f });
		TestTrue(TEXT("Sans griffes, la force manque"), Read(Quadruped, INDEX_NONE, EEvoHabitatLayer::Ground).Refusal == EEvoFoodRefusal::Strength);
		const FEvoFoodAccess Dug = Read(Clawed, INDEX_NONE, EEvoHabitatLayer::Ground);
		TestTrue(TEXT("Avec elles, ils sont extraits, au plus à la vitesse prévue"), Dug.Kind == EEvoFoodAccessKind::Extraction && Dug.RateScale > 0.f && Dug.RateScale <= Sim().GetFood(Tubers)->ExtractRate);
		TestGreaterThan(TEXT("Digestion d'un tubercule trouvé au terrier"), Read(Clawed, INDEX_NONE, EEvoHabitatLayer::Burrow).Digestion, Read(WithArms, INDEX_NONE, EEvoHabitatLayer::Burrow).Digestion);
		int32 Hard = 0, Soft = 0;
		for (int32 Cell = 0; Cell < Sim().GetGrid().Num(); ++Cell)
		{
			const FEvoFoodAccess There = Read(Clawed, Cell, EEvoHabitatLayer::Ground);
			Hard += There.Refusal == EEvoFoodRefusal::Substrate;
			Soft += There.Refusal == EEvoFoodRefusal::None && There.Kind == EEvoFoodAccessKind::Extraction;
		}
		TestTrue(FString::Printf(TEXT("Le sol décide : %d cases trop dures, %d creusables"), Hard, Soft), Hard > 0 && Soft > 0);
	});

	It(TEXT("Une aile ou une nageoire prend sa part de la patte : voler ou nager contre courir et saisir"), [this]()
	{
		const FEvoPhenotype Plain = Develop(Quadruped), Arm = Develop(WithArms), Walking = Develop(WithSurface(Quadruped, 1.f, 0.f)), Free = Develop(WithSurface(WithArms, 1.f, 0.f)), Handed = Develop(WithSurface(WithArms, 1.f, 0.f, 0.6f)), Webbed = Develop(WithSurface(Quadruped, 0.f, 1.f));
		FEvoGenome Freed = WithSurface(Quadruped, 1.f, 0.f);
		FrontPair(Freed).Identity = FrontPair(Freed).Ancestral = EEvoAppendageIdentity::Arm;
		TestTrue(TEXT("Sans surface, ni portance ni nage"), Plain.Body.Lift == 0.f && Plain.Body.Paddle == 0.f && Arm.Body.Lift == 0.f);
		TestTrue(TEXT("Une aile qui marche porte moins que la même libérée"), Walking.Body.Lift > 0.f && Develop(Freed).Body.Lift > Walking.Body.Lift);
		TestTrue(TEXT("Elle court moins vite"), Walking.Speed < Plain.Speed && Walking.Body.StrideSpent > 0.f);
		TestTrue(TEXT("La membrane pèse et coûte"), Free.BaseBurn > Arm.BaseBurn && Free.BodyMass > Arm.BodyMass);
		TestTrue(TEXT("Une main sur l'aile vole moins"), Handed.Body.Lift < Free.Body.Lift && Handed.Body.Grasp > 0.f);
		TestTrue(TEXT("Une palme nage mieux et court moins"), Webbed.Body.Paddle > 0.f && Webbed.Body.SwimGait > Plain.Body.SwimGait && Webbed.Speed < Plain.Speed);
		TestTrue(TEXT("Les ailes et les nageoires sont nommées"), Free.Body.WingPairs == 1 && Webbed.Body.FinPairs == 1 && Plain.Body.WingPairs == 0);
		const TArray<FEvoAdaptationRule>& Rules = Sim().GetConfig()->Adaptations;
		TestTrue(TEXT("Une règle fait voler les ailes, une autre fait nager les palmes"), Rules.ContainsByPredicate([](const FEvoAdaptationRule& R) { return R.Ability == EEvoAdaptation::Flight && R.MinLift > 0.f; })
			&& Rules.ContainsByPredicate([](const FEvoAdaptationRule& R) { return R.Ability == EEvoAdaptation::Swimming && R.MinPaddle > 0.f; }));
	});

	It(TEXT("Le poids des bras tire un bipède vers l'avant, une longue queue ou des pieds mieux placés le redressent"), [this]()
	{
		FEvoGenome Before = Config().MakeDefaultGenome();
		Before.SetModule(Config().FindModule(Config().LegsModule), 1);
		const FEvoPhenotype Old = Develop(Before), Same = Develop(Biped);
		TestTrue(TEXT("Le bipède d'avant le graphe ne change pas"), Same.Developed.BalanceLever == 0.f && Same.Body.Balance == Old.Body.Balance && Same.Speed == Old.Speed);
		const FEvoGenome Arms = AddArms(Biped);
		FEvoGenome Forward = Arms;
		for (int32 P = 0; P < Forward.BodyGraph.NumPairs; ++P) { EvoBodyGraph::PlaceOnTrunk(Forward.BodyGraph, Forward.BodyGraph.Pairs[P], EvoBodyGraph::TrunkPosition(Forward.BodyGraph, Forward.BodyGraph.Pairs[P]) + 0.08f); }
		const FEvoPhenotype Armed = Develop(Arms), Handed = Develop(WithTip(Arms, { 0.5f, 0.8f, 5, 0.9f })), Moved = Develop(Forward);
		TestTrue(TEXT("Des bras le déséquilibrent et le ralentissent"), Armed.Developed.BalanceLever > 0.f && Armed.Body.Balance < Old.Body.Balance && Armed.Speed < Old.Speed);
		TestTrue(TEXT("De lourdes mains encore plus"), Handed.Developed.BalanceLever > Armed.Developed.BalanceLever && Handed.Body.Balance < Armed.Body.Balance);
		TestEqual(TEXT("Équilibre avec une longue queue"), Develop(WithArms).Body.Balance, 1.f);
		TestTrue(TEXT("Des pieds avancés sous le poids le redressent"), Moved.Developed.BalanceLever < Armed.Developed.BalanceLever && Moved.Body.Balance > Armed.Body.Balance);
	});

	It(TEXT("Une extrémité mute sans changer le hasard du reste, et le verrou de la recherche la retient"), [this]()
	{
		TestOwnStream(1000, [](FEvoBodyGraphTuning& T) { T.TipChance = T.DigitChance = 0.f; }, 1u << static_cast<int32>(EEvoBodyOperation::Terminal), [](const FEvoAppendageGene& P) { return !P.HasPlainTip(); });
	});

	It(TEXT("Une aile ou une palme mute sans changer le hasard du reste, et le verrou de la recherche la retient"), [this]()
	{
		TestOwnStream(5000, [](FEvoBodyGraphTuning& T) { T.SurfaceChance = 0.f; }, (1u << static_cast<int32>(EEvoBodyOperation::Vane)) | (1u << static_cast<int32>(EEvoBodyOperation::Webbing)), [](const FEvoAppendageGene& P) { return P.HasSurface(); });
	});

	It(TEXT("Une extrémité changée est marquée comme une mutation, et reste dans ses bornes"), [this]()
	{
		for (const FEvoGenome& Changed : { WithTip(Quadruped, { 0.f, 0.1f }), WithSurface(Quadruped, 0.1f, 0.f) })
		{
			FEvoGeneOrigins Origins;
			Config().MarkMutations(Quadruped, Changed, Origins);
			TestNotEqual(TEXT("Paires marquées"), int32(Origins.PairsMutated), 0);
		}
		FEvoBodyGenome Wild = Quadruped.BodyGraph;
		Wild.Pairs[0].Digits = 9;
		Wild.Pairs[0].Opposition = 3.f;
		EvoBodyGraph::Sanitize(Wild, EvoCapAxialSegments, EvoCapAppendagePairs, EvoCapSenseSlots);
		TestTrue(TEXT("Neuf doigts et un pouce démesuré sont ramenés aux limites"), Wild.Pairs[0].Digits <= EvoCapDigits && Wild.Pairs[0].Opposition <= 1.f);
	});

	AfterEach([this]()
	{
		Game.Reset();
		Profile.Reset();
	});
}

#endif
