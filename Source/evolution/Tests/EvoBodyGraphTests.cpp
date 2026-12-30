// Evolution — the graph of a body: the bodies of before it are unchanged, growth is continuous, each limb has its role, structures mutate and are handed down.

#include "Tests/EvoTestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Genetics/EvoBodyGraph.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Save/EvoSaveGame.h"
#include "Simulation/EvoLifeTypes.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationLab.h"
#include "Simulation/EvoSpeciesArchetype.h"
#include "Tests/EvoTestCompare.h"
#include "UObject/Package.h"

namespace EvoTestBody
{
	static double ReadNumber(const FProperty* Property, const void* Struct)
	{
		const void* Value = Property->ContainerPtrToValuePtr<void>(Struct);
		if (const auto* Number = CastField<FNumericProperty>(Property)) { return Number->IsFloatingPoint() ? Number->GetFloatingPointPropertyValue(Value) : double(Number->GetSignedIntPropertyValue(Value)); }
		const auto* Enum = CastField<FEnumProperty>(Property);
		return Enum ? double(Enum->GetUnderlyingProperty()->GetSignedIntPropertyValue(Value)) : 0.;
	}

	/** The first field of two plans that differs, with both values (empty: none). Tolerance 0: bit for bit. bBefore: only what a body had before the graph. */
	static FString FindDifference(const FEvoBodyPlan& A, const FEvoBodyPlan& B, double Tolerance, bool bBefore = true)
	{
		static const TSet<FName> Added = { TEXT("ExpressedPairs"), TEXT("PrincipalPairs"), TEXT("FreePairs"), TEXT("Traction"), TEXT("Uprightness"), TEXT("CenterOfMass"), TEXT("Support") };
		for (TFieldIterator<FProperty> It(FEvoBodyPlan::StaticStruct()); It; ++It)
		{
			if (bBefore && Added.Contains(It->GetFName())) { continue; }
			const double X = ReadNumber(*It, &A), Y = ReadNumber(*It, &B);
			if (Tolerance <= 0. ? X != Y : FMath::Abs(X - Y) > Tolerance * FMath::Max(0.1, FMath::Max(FMath::Abs(X), FMath::Abs(Y)))) { return FString::Printf(TEXT("%s : %.9g contre %.9g"), *It->GetName(), X, Y); }
		}
		return FString();
	}

	/** The largest relative change of a number between two plans, and which one. */
	static double FindJump(const FEvoBodyPlan& A, const FEvoBodyPlan& B, FString& OutField)
	{
		double Worst = 0.;
		for (TFieldIterator<FProperty> It(FEvoBodyPlan::StaticStruct()); It; ++It)
		{
			if (!CastField<FFloatProperty>(*It)) { continue; }
			const double X = ReadNumber(*It, &A), Y = ReadNumber(*It, &B), Change = FMath::Abs(X - Y) / FMath::Max(1., FMath::Max(FMath::Abs(X), FMath::Abs(Y)));
			if (Change > Worst) { Worst = Change; OutField = It->GetName(); }
		}
		return Worst;
	}
}

BEGIN_DEFINE_SPEC(FEvoBodyGraphSpec, "Evolution.Genetique.Corps", EvoTest::Quick)
	TUniquePtr<FEvoTestProfile> Profile;
	TUniquePtr<FEvoTestGame> Game;
	int32 Legs = INDEX_NONE;
	/** A long body without legs, on which pairs are grown. */
	FEvoGenome Long;

	UEvoSimulation& Sim() const { return Game->Simulation(); }
	UEvoGenomeConfig& Config() const { return *Sim().GetGenomeConfig(); }
	FEvoPhenotype Develop(const FEvoGenome& Genome) const { return Sim().ComputePhenotype(Genome, 0); }
	FEvoGenome WithPairs(FEvoGenome Genome, int32 Pairs) const { Genome.SetModule(Legs, Pairs); return Genome; }

	FEvoGenome Grow(FEvoGenome Genome, float Position, float Growth, float Robustness = 0.5f) const
	{
		Config().MaterializeBodyGraph(Genome);
		FEvoBodyGenome& Body = Genome.BodyGraph;
		const uint8 Key = Body.FreePairKey();
		FEvoAppendageGene& Pair = Body.Pairs[Body.NumPairs++];
		Pair = FEvoAppendageGene();
		Pair.Key = Key;
		Pair.Identity = Pair.Ancestral = EEvoAppendageIdentity::Leg;
		Pair.Origin = EEvoAppendageOrigin::Test;
		Pair.Growth = Growth;
		Pair.Robustness = Robustness;
		EvoBodyGraph::PlaceOnTrunk(Body, Pair, Position);
		Config().Sanitize(Genome);
		return Genome;
	}

	/** The settings of the game with a single class of structural mutations, certain. */
	const UEvoGenomeConfig& Only(TFunctionRef<void(FEvoBodyGraphTuning&)> Set) const
	{
		UEvoGenomeConfig* Copy = DuplicateObject<UEvoGenomeConfig>(&Config(), GetTransientPackage());
		FEvoBodyGraphTuning& T = Copy->BodyGraph;
		T.BudChance = T.GrowthChance = T.RobustnessChance = T.PositionChance = T.LossChance = T.WakeChance = T.DuplicationChance = T.DeletionChance = T.IdentityChance = T.TipChance = T.DigitChance = 0.f;
		Set(T);
		for (FEvoGeneDefinition& Gene : Copy->Genes) { Gene.MutationSigma = 0.f; }
		return *Copy;
	}

	/** The founders, every level of every module, and a thousand bodies drawn at random, a quarter of them at the limits of the genes. */
	TArray<FEvoGenome> MakeBodiesOfBefore() const
	{
		const UEvoGenomeConfig& C = Config();
		const FEvoGenome Default = C.MakeDefaultGenome();
		TArray<FEvoGenome> Out = { Default };
		for (int32 A = 0; A < Sim().GetNumArchetypes(); ++A) { if (const UEvoSpeciesArchetype* One = Sim().GetArchetype(A)) { Out.Add(C.MakeGenome(One->FounderGenes, One->FounderLegPairs)); } }
		for (int32 M = 0; M < C.NumModules(); ++M) { for (int32 Level = C.Modules[M].MinLevel; Level <= C.Modules[M].MaxLevel; ++Level) { Out.Add(Default); Out.Last().SetModule(M, Level); } }
		FRandomStream Random(4242);
		for (int32 I = 0; I < 1000; ++I)
		{
			FEvoGenome G = Default;
			for (int32 Gene = 0; Gene < C.NumGenes(); ++Gene)
			{
				const FEvoGeneDefinition& D = C.Genes[Gene];
				G.Genes[Gene] = I % 4 == 0 ? (Random.FRand() < 0.5f ? D.MinValue : D.MaxValue) : Random.FRandRange(D.MinValue, D.MaxValue);
			}
			for (int32 M = 0; M < C.NumModules(); ++M) { G.SetModule(M, Random.RandRange(C.Modules[M].MinLevel, C.Modules[M].MaxLevel)); }
			Out.Add(G);
		}
		return Out;
	}
END_DEFINE_SPEC(FEvoBodyGraphSpec)

void FEvoBodyGraphSpec::Define()
{
	using namespace EvoTestBody;

	BeforeEach([this]()
	{
		Profile = MakeUnique<FEvoTestProfile>();
		Game = MakeUnique<FEvoTestGame>();
		Game->Start();
		const UEvoGenomeConfig& C = Config();
		Legs = C.FindModule(C.LegsModule);
		Long = WithPairs(C.MakeDefaultGenome(), 0);
		Long.Set(C.FindGene(C.BodyPlan.BodyLengthTrait), 0.7f);
		Long.Set(C.FindGene(C.BodyPlan.TailLengthTrait), 0.6f);
		Long.Set(C.FindGene(C.BodyPlan.LegLengthTrait), 0.3f);
	});

	It(TEXT("Un corps d'avant le graphe se développe au bit près comme avant, porte son poids et reste viable"), [this]()
	{
		int32 Changed = 0, Total = 0;
		for (const FEvoGenome& G : MakeBodiesOfBefore())
		{
			++Total;
			const FEvoPhenotype P = Develop(G);
			FEvoGenome Explicit = G;
			Config().MaterializeBodyGraph(Explicit);
			const FEvoPhenotype Q = Develop(Explicit);
			FString Why = FindDifference(P.Body, Config().ComputeOracleBodyPlan(G), 0.);
			if (Why.IsEmpty()) { Why = FindDifference(P.Body, Q.Body, 0., false); }
			if (Why.IsEmpty() && (P.BaseBurn != Q.BaseBurn || P.Speed != Q.Speed || P.BodyMass != Q.BodyMass || P.MoveBurn != Q.MoveBurn || P.Climbing != Q.Climbing)) { Why = TEXT("ses capacités changent quand son graphe est écrit"); }
			if (Why.IsEmpty() && !(P.Developed.bConverted && P.Developed.bCanonical)) { Why = TEXT("il n'est pas canonique"); }
			if (Why.IsEmpty() && P.Developed.NumPairs > 0 && P.Developed.Support < 1.f) { Why = FString::Printf(TEXT("ses %d paires ne le portent pas (%.3f)"), P.Developed.NumPairs, P.Developed.Support); }
			float Seconds = 0.f;
			if (Why.IsEmpty() && !Config().IsViable(P, &Seconds)) { Why = FString::Printf(TEXT("ses réserves ne tiennent que %.1f s"), Seconds); }
			if (!Why.IsEmpty() && ++Changed <= 5) { AddError(FString::Printf(TEXT("Corps n° %d, %d paires : %s"), Total, Config().GetLegPairs(G), *Why)); }
		}
		TestEqual(FString::Printf(TEXT("Corps changés sur %d"), Total), Changed, 0);
	});

	It(TEXT("Couper le tronc en deux ne change ni son volume, ni son équilibre, ni ses pattes"), [this]()
	{
		FEvoGenome Whole = WithPairs(Config().MakeDefaultGenome(), 2);
		Config().MaterializeBodyGraph(Whole);
		FEvoGenome Split = Whole;
		FEvoBodyGenome& Body = Split.BodyGraph;
		const float Places[2] = { EvoBodyGraph::TrunkPosition(Body, Body.Pairs[0]), EvoBodyGraph::TrunkPosition(Body, Body.Pairs[1]) };
		constexpr int32 Trunk = 1;
		for (int32 I = Body.NumSegments; I > Trunk + 1; --I) { Body.Segments[I] = Body.Segments[I - 1]; }
		Body.Segments[Trunk].Weight = 0.4f;
		Body.Segments[Trunk + 1] = Body.Segments[Trunk];
		Body.Segments[Trunk + 1].Key = EvoBodyKeys::Segment(EEvoAxialRegion::Trunk, 1);
		Body.Segments[Trunk + 1].Weight = 0.6f;
		++Body.NumSegments;
		for (int32 I = 0; I < 2; ++I) { EvoBodyGraph::PlaceOnTrunk(Body, Body.Pairs[I], Places[I]); }
		Config().Sanitize(Split);
		const FEvoPhenotype A = Develop(Whole), B = Develop(Split);
		TestEqual(TEXT("Segments"), B.Developed.NumSegments, A.Developed.NumSegments + 1);
		TestNearlyEqual(TEXT("Volume"), B.Developed.Volume, A.Developed.Volume, 1e-5f * A.Developed.Volume);
		TestNearlyEqual(TEXT("Centre de masse"), B.Developed.CenterOfMass, A.Developed.CenterOfMass, 1e-4f);
		TestEqual(TEXT("Différence du corps"), FindDifference(A.Body, B.Body, 1e-5, false), FString());
		TestTrue(TEXT("Les pattes gardent leur clé"), B.Developed.Pairs[0].Key == A.Developed.Pairs[0].Key && B.Developed.Pairs[1].Key == A.Developed.Pairs[1].Key);
	});

	It(TEXT("Une paire de pattes grandit sans à-coup, du bourgeon à l'adulte"), [this]()
	{
		const FEvoPhenotype Zero = Develop(Grow(Long, 0.34f, 0.f));
		TestEqual(TEXT("Différence d'un corps sans pattes et d'une paire de taille nulle"), FindDifference(Develop(Long).Body, Zero.Body, 1e-6), FString());
		FString Field;
		TestLessThan(TEXT("Saut entre une taille nulle et un millième"), FindJump(Zero.Body, Develop(Grow(Long, 0.34f, 1e-3f)).Body, Field), 1e-2);
		for (const float Position : { 0.34f, Config().BodyGraph.PelvisPosition })
		{
			FEvoBodyPlan Before = Zero.Body;
			double Worst = 0.;
			FString Where;
			for (int32 Step = 1; Step <= 200; ++Step)
			{
				const FEvoBodyPlan Next = Develop(Grow(Long, Position, Step / 200.f)).Body;
				const double Now = FindJump(Before, Next, Field);
				if (Now > Worst) { Worst = Now; Where = Field; }
				Before = Next;
			}
			TestLessThan(FString::Printf(TEXT("Plus grand saut d'un deux-centième de croissance, à %.2f du tronc (%s)"), Position, *Where), Worst, 0.05);
		}
	});

	It(TEXT("Un bourgeon pousse sans porter, une paire adulte au bassin relève le corps"), [this]()
	{
		const float Pelvis = Config().BodyGraph.PelvisPosition;
		const FEvoPhenotype None = Develop(Long), Bud = Develop(Grow(Long, 0.34f, 0.15f)), Small = Develop(Grow(Long, Pelvis, 0.3f)), Adult = Develop(Grow(Long, Pelvis, 1.f)), Front = Develop(Grow(Long, 0.34f, 1.f));
		TestTrue(TEXT("Un bourgeon est un appui secondaire, qui ne porte rien"), Bud.Developed.NumPairs == 1 && Bud.Developed.Pairs[0].Role == EEvoLimbRole::Auxiliary && Bud.Developed.Pairs[0].Bearing == 0.f && Bud.Body.LegPairs == 0);
		TestTrue(TEXT("Il aide à avancer, à s'agripper et à creuser"), Bud.Body.Traction > 0.f && Bud.Body.Grip > None.Body.Grip && Bud.Body.BurrowGait > None.Body.BurrowGait);
		const float Leg = Develop(WithPairs(Long, 1)).BaseBurn - None.BaseBurn;
		TestTrue(TEXT("Il coûte un peu, bien moins qu'une patte adulte, et freine"), Bud.BaseBurn > None.BaseBurn && Bud.BaseBurn - None.BaseBurn < 0.05f * Leg && Bud.Body.MoveCost > None.Body.MoveCost);
		TestTrue(TEXT("Une petite paire seule ne soulève pas le tronc"), Small.Body.LegPairs == 0 && Small.Body.PrincipalPairs < 0.01f && Small.Body.HipHeight < 0.05f);
		TestTrue(TEXT("Une paire adulte au bassin met le corps debout"), Adult.Body.LegPairs == 1 && Adult.Body.Uprightness == 1.f);
		TestEqual(TEXT("Différence avec le bipède d'avant le graphe"), FindDifference(Adult.Body, Develop(WithPairs(Long, 1)).Body, 1e-5), FString());
		TestTrue(TEXT("Une seule paire à l'avant ne le met pas debout"), Front.Body.LegPairs == 1 && Front.Body.Uprightness < 0.5f && Front.Body.HeadHeight < Adult.Body.HeadHeight && Front.Body.GroundGait < Adult.Body.GroundGait);

		FEvoGenome Heavy = Long, Light = Long;
		const int32 Size = Config().FindGene(TEXT("Size")), Speed = Config().FindGene(TEXT("Speed"));
		Heavy.Set(Size, 1.f); Heavy.Set(Speed, 0.f);
		Light.Set(Size, 0.f); Light.Set(Speed, 1.f);
		const FEvoBodyPlan Sags = Develop(Grow(Heavy, Pelvis, 1.f, 0.2f)).Body, Holds = Develop(Grow(Light, Pelvis, 1.f, 0.2f)).Body;
		TestTrue(TEXT("Des pattes fines portent mal un corps lourd et peu musclé"), Sags.Support < 1.f && Sags.Support < Holds.Support && Sags.PrincipalPairs < Holds.PrincipalPairs);
	});

	It(TEXT("Une patte perdue dort sous sa clé, et le corps tient sur ce qui reste"), [this]()
	{
		FEvoGenome G = WithPairs(Config().MakeDefaultGenome(), 2);
		Config().MaterializeBodyGraph(G);
		const uint8 FrontKey = G.BodyGraph.Pairs[0].Key;
		G.BodyGraph.Pairs[1].Identity = EEvoAppendageIdentity::None;
		Config().Sanitize(G);
		const FEvoPhenotype P = Develop(G);
		TestTrue(TEXT("La paire perdue est gardée endormie"), P.Developed.DormantPairs == 1 && G.BodyGraph.Pairs[1].IsDormant() && G.BodyGraph.Pairs[0].Key == FrontKey);
		TestTrue(TEXT("Le corps marche sur sa paire avant"), P.Body.LegPairs == 1 && P.Body.Uprightness < 1.f && G.GetModule(Legs) == 1);
		TestEqual(TEXT("Clé donnée à la prochaine paire"), int32(G.BodyGraph.FreePairKey()), 3);
	});

	It(TEXT("Huit paires se développent, le module des pattes sature et le plafond tient"), [this]()
	{
		FEvoGenome G = WithPairs(Config().MakeDefaultGenome(), 0);
		G.Set(Config().FindGene(Config().BodyPlan.BodyLengthTrait), 1.f);
		G.BodyGraph = EvoBodyGraph::MakeLegacy(Config().BodyGraph, 8, true, false);
		Config().Sanitize(G);
		const FEvoBodyPlan Body = Develop(G).Body;
		TestTrue(TEXT("Les huit paires portent"), Body.ExpressedPairs == 8 && Body.LegPairs == 8 && Body.PrincipalPairs == 8.f);
		TestEqual(TEXT("Module des pattes"), G.GetModule(Legs), int32(Config().Modules[Legs].MaxLevel));
		G.BodyGraph.NumPairs = 200;
		Config().Sanitize(G);
		TestLessEqual(TEXT("Paires gardées sur deux cents"), int32(G.BodyGraph.NumPairs), FMath::Min(Config().Complexity.MaxAppendagePairs, EvoCapAppendagePairs));
	});

	It(TEXT("Un graphe abîmé est réparé et donne un corps aux nombres finis"), [this]()
	{
		FEvoGenome G = WithPairs(Config().MakeDefaultGenome(), 2);
		Config().MaterializeBodyGraph(G);
		G.BodyGraph.Segments[1].Region = EEvoAxialRegion::Tail;
		G.BodyGraph.Pairs[1].Key = G.BodyGraph.Pairs[0].Key;
		G.BodyGraph.Pairs[0].Growth = std::numeric_limits<float>::quiet_NaN();
		G.BodyGraph.Pairs[0].Position = 7.f;
		Config().Sanitize(G);
		TestTrue(TEXT("Un tronc, une paire par clé, des valeurs dans leurs bornes"), G.BodyGraph.CountRegion(EEvoAxialRegion::Trunk) == 1 && G.BodyGraph.NumPairs == 1 && FMath::IsFinite(G.BodyGraph.Pairs[0].Growth) && G.BodyGraph.Pairs[0].Position <= 1.f);
		const FEvoPhenotype P = Develop(G);
		TestTrue(TEXT("Nombres finis"), FMath::IsFinite(P.BaseBurn) && FMath::IsFinite(P.Body.MassScale) && FMath::IsFinite(P.Developed.CenterOfMass));
	});

	It(TEXT("La tête porte des yeux et des oreilles par paires, et un museau"), [this]()
	{
		const FEvoDevelopedBody Body = Develop(Config().MakeDefaultGenome()).Developed;
		int32 Eyes = 0, Ears = 0, Snouts = 0;
		for (int32 I = 0; I < Body.NumAnchors; ++I)
		{
			const FEvoHeadAnchor& A = Body.Anchors[I];
			Eyes += A.Kind == EEvoSenseSlotKind::Eye && A.bPaired;
			Ears += A.Kind == EEvoSenseSlotKind::Ear;
			Snouts += A.Kind == EEvoSenseSlotKind::Snout && !A.bPaired;
			TestGreaterThan(FString::Printf(TEXT("Place du sens n° %d, contre le début de la tête"), I), A.X, Body.Segments[0].Start);
		}
		TestTrue(TEXT("Yeux, oreilles et museau"), Eyes > 0 && Ears > 0 && Snouts > 0);
	});

	Describe(TEXT("L'héritage"), [this]()
	{
		It(TEXT("d'un corps sans graphe n'en crée pas et ne tire rien de plus au hasard"), [this]()
		{
			FRandomStream First(77), Second(77);
			const FEvoGenome A = WithPairs(Config().MakeDefaultGenome(), 2), B = WithPairs(Config().MakeDefaultGenome(), 1);
			const FEvoGenome Child = Config().Recombine(A, B, First);
			Config().Recombine(A, B, Second);
			TestTrue(TEXT("Même hasard, pas de graphe"), !Child.BodyGraph.IsPresent() && First.GetCurrentSeed() == Second.GetCurrentSeed());
		});

		It(TEXT("donne à la moitié des petits le bourgeon d'un seul parent, et dit duquel il vient"), [this]()
		{
			const FEvoGenome WithBud = Grow(Long, 0.34f, 0.15f);
			FEvoGenome Plain = Long;
			Config().MaterializeBodyGraph(Plain);
			constexpr int32 Crosses = 4000;
			int32 Handed = 0, Right = 0;
			FRandomStream Random(5);
			for (int32 I = 0; I < Crosses; ++I)
			{
				const bool bFromFather = I % 2 == 0;
				FEvoGeneOrigins Origins;
				const FEvoGenome Young = Config().Recombine(bFromFather ? Plain : WithBud, bFromFather ? WithBud : Plain, Random, &Origins);
				const int32 Bud = Young.BodyGraph.FindPair(WithBud.BodyGraph.Pairs[0].Key);
				if (Bud == INDEX_NONE) { continue; }
				++Handed;
				Right += (((Origins.PairsFather >> Bud) & 1) == 1) == bFromFather;
			}
			TestTrue(FString::Printf(TEXT("Petits avec le bourgeon : %d sur %d"), Handed, Crosses), Handed > Crosses * 0.45f && Handed < Crosses * 0.55f);
			TestEqual(TEXT("Petits dont le bon parent est nommé"), Right, Handed);
		});

		It(TEXT("garde dix générations une patte endormie, avec ce qu'elle était"), [this]()
		{
			FRandomStream Random(17);
			const FEvoGenome Lost = Only([](FEvoBodyGraphTuning& T) { T.LossChance = 1.f; }).Mutate(WithPairs(Config().MakeDefaultGenome(), 2), Random, 1.f);
			FEvoGenome Line = Lost;
			for (int32 Generation = 0; Generation < 10; ++Generation) { Line = Config().Recombine(Line, Lost, Random); }
			TestTrue(TEXT("Deux paires endormies, des pattes autrefois"), Line.BodyGraph.NumPairs == 2 && Line.BodyGraph.Pairs[0].IsDormant() && Line.BodyGraph.Pairs[0].Ancestral == EEvoAppendageIdentity::Leg);
		});
	});

	Describe(TEXT("Une mutation de structure"), [this]()
	{
		It(TEXT("fait naître un petit bourgeon, jamais un membre adulte"), [this]()
		{
			const FEvoBodyGraphTuning& T = Config().BodyGraph;
			int32 Buds = 0, Adults = 0;
			FRandomStream Random(13);
			for (int32 I = 0; I < 20000; ++I)
			{
				const FEvoBodyGenome Body = Config().Mutate(Long, Random, 1.f).BodyGraph;
				for (int32 P = 0; P < Body.NumPairs; ++P)
				{
					Buds += Body.Pairs[P].Origin == EEvoAppendageOrigin::Mutation && Body.Pairs[P].OriginCarrier == EvoBodyThisBirth;
					Adults += Body.Pairs[P].Growth > T.BudGrowth + 6.f * T.GrowthSigma;
				}
			}
			TestGreaterThan(TEXT("Bourgeons en vingt mille naissances sans pattes"), Buds, 0);
			TestEqual(TEXT("Membres nés adultes"), Adults, 0);
		});

		It(TEXT("endort une patte sous sa clé, puis la réveille en bourgeon marqué comme un retour"), [this]()
		{
			FRandomStream Random(11);
			const FEvoGenome Lost = Only([](FEvoBodyGraphTuning& T) { T.LossChance = 1.f; }).Mutate(WithPairs(Config().MakeDefaultGenome(), 2), Random, 1.f);
			const FEvoBodyGenome& Sleeping = Lost.BodyGraph;
			TestTrue(TEXT("Les deux paires dorment sous leur clé, le module suit"), Sleeping.NumPairs == 2 && Sleeping.Pairs[0].IsDormant() && Sleeping.Pairs[1].IsDormant() && Sleeping.Pairs[0].Key == 1 && Sleeping.Pairs[1].Key == 2 && Lost.GetModule(Legs) == 0);
			const UEvoGenomeConfig& Waking = Only([](FEvoBodyGraphTuning& T) { T.WakeChance = 1.f; });
			FEvoGenome Woken = Waking.Mutate(Lost, Random, 1.f);
			const FEvoAppendageGene Back = Woken.BodyGraph.Pairs[0];
			TestTrue(TEXT("La patte revient petite, comme un retour"), Back.Identity == EEvoAppendageIdentity::Leg && Back.Growth == Config().BodyGraph.WakeGrowth && Back.Origin == EEvoAppendageOrigin::Reexpressed && Back.OriginCarrier == EvoBodyThisBirth);
			FEvoGeneOrigins Origins;
			Waking.MarkMutations(Lost, Woken, Origins);
			TestTrue(TEXT("Les deux retours sont marqués"), Origins.PairsReexpressed == 3 && Origins.PairsMutated == 3);
			EvoBodyGraph::StampCarrier(Woken.BodyGraph, 42);
			TestTrue(TEXT("Le premier porteur est écrit"), Woken.BodyGraph.Pairs[0].OriginCarrier == 42 && Woken.BodyGraph.Pairs[1].OriginCarrier == 42);
		});

		It(TEXT("ne dépasse pas le plafond, garde le corps en doublant le tronc et n'enlève jamais le dernier"), [this]()
		{
			FRandomStream Random(11);
			const FEvoGenome Quadruped = WithPairs(Config().MakeDefaultGenome(), 2);
			FEvoGenome Full = Config().MakeDefaultGenome();
			Full.BodyGraph = EvoBodyGraph::MakeLegacy(Config().BodyGraph, 8, true, false);
			const UEvoGenomeConfig& Budding = Only([](FEvoBodyGraphTuning& T) { T.BudChance = 1.f; });
			TestEqual(TEXT("Paires d'un corps plein après un bourgeon"), int32(Budding.Mutate(Full, Random, 1.f).BodyGraph.NumPairs), 8);
			TestEqual(TEXT("Paires d'un quadrupède après un bourgeon"), int32(Budding.Mutate(Quadruped, Random, 1.f).BodyGraph.NumPairs), 3);
			const FEvoGenome Doubled = Only([](FEvoBodyGraphTuning& T) { T.DuplicationChance = 1.f; }).Mutate(Quadruped, Random, 1.f);
			TestEqual(TEXT("Segments du tronc doublé"), Doubled.BodyGraph.CountRegion(EEvoAxialRegion::Trunk), 2);
			TestEqual(TEXT("Différence du corps au tronc doublé"), FindDifference(Develop(Doubled).Body, Develop(Quadruped).Body, 1e-5), FString());
			const UEvoGenomeConfig& Merging = Only([](FEvoBodyGraphTuning& T) { T.DeletionChance = 1.f; });
			TestEqual(TEXT("Segments après une fusion"), Merging.Mutate(Doubled, Random, 1.f).BodyGraph.CountRegion(EEvoAxialRegion::Trunk), 1);
			TestFalse(TEXT("Le dernier segment du tronc peut disparaître"), Merging.Mutate(Quadruped, Random, 1.f).BodyGraph.IsPresent());
		});

		It(TEXT("verrouillée, n'arrive pas et ne change pas le hasard des autres"), [this]()
		{
			const UEvoGenomeConfig& Everything = Only([](FEvoBodyGraphTuning& T) { T.BudChance = T.GrowthChance = T.RobustnessChance = T.PositionChance = T.LossChance = T.DuplicationChance = T.DeletionChance = 1.f; });
			const FEvoGenome Quadruped = WithPairs(Config().MakeDefaultGenome(), 2);
			FRandomStream Open(23), Shut(23);
			TestTrue(TEXT("Sans verrou, le corps change"), Everything.Mutate(Quadruped, Open, 1.f).BodyGraph.IsPresent());
			TestFalse(TEXT("Verrouillé, il change"), Everything.Mutate(Quadruped, Shut, 1.f, 0, 0, 0xFFFFFFFFu).BodyGraph.IsPresent());
			TestEqual(TEXT("Hasard après les deux naissances"), Shut.GetCurrentSeed(), Open.GetCurrentSeed());
		});

		It(TEXT("laisse le module des pattes accordé au corps"), [this]()
		{
			const FEvoGenome WithBud = Grow(Long, 0.34f, 0.15f);
			FRandomStream Random(91);
			int32 Off = 0;
			for (int32 I = 0; I < 2000; ++I)
			{
				const FEvoGenome Mutant = Config().Mutate(WithBud, Random, 30.f);
				FEvoGenome Synced = Mutant;
				Config().SyncBodyProjection(Synced);
				Off += Synced.GetModule(Legs) != Mutant.GetModule(Legs);
			}
			TestEqual(TEXT("Mutants au module faux sur deux mille"), Off, 0);
		});
	});

	Describe(TEXT("Dans une partie"), [this]()
	{
		It(TEXT("une conception qui ne se développe pas ne compte ni comme une naissance ni comme un mort de plus"), [this]()
		{
			Sim().RunFor(60.f);
			auto Count = [this](int32& Population, int32& Births) { Population = Births = 0; for (const FEvoSpecies& S : Sim().GetAllSpecies()) { Population += S.Population; Births += S.TotalBirths; } };
			int32 Before = 0, BirthsBefore = 0, After = 0, Births = 0, Failed = 0;
			Count(Before, BirthsBefore);
			{
				TGuardValue<float> Impossible(Config().BodyGraph.MinReserveSeconds, 1e6f);
				Sim().RunFor(60.f);
			}
			Count(After, Births);
			for (const FEvoSpecies& S : Sim().GetAllSpecies()) { Failed += S.DeathsByCause.IsValidIndex(EvoDeath::Development()) ? S.DeathsByCause[EvoDeath::Development()] : 0; }
			TestGreaterThan(TEXT("Conceptions sans suite en une minute"), Failed, 0);
			TestEqual(TEXT("Naissances"), Births, BirthsBefore);
			TestLessEqual(TEXT("Population"), After, Before);
			TestFalse(TEXT("Cette cause de mort n'a pas de nom"), Sim().GetDeathCauseName(EvoDeath::Development()).IsEmpty());
		});

		It(TEXT("la lignée d'un bourgeon remonte de parent en parent jusqu'à l'animal où il est apparu"), [this]()
		{
			Game->StartFree();
			{
				TGuardValue<float> Often(Config().BodyGraph.BudChance, 0.3f);
				Sim().RunFor(240.f);
			}
			const FEvoLifeRegistry& Life = Sim().GetLifeRegistry();
			TestTrue(TEXT("Les bourgeons sont au registre avec leur génome"), Life.BodyChanges.ContainsByPredicate([](const FEvoBodyChange& One) { return One.Kind == EEvoBodyOperation::Bud && One.Genome.BodyGraph.FindPair(One.Key) != INDEX_NONE; }));
			int32 Traced = 0, Broken = 0;
			for (const FEvoCreature& C : Sim().GetCreatures())
			{
				for (int32 P = 0; P < C.Genome.BodyGraph.NumPairs && Traced < 20; ++P)
				{
					const FEvoAppendageGene& Pair = C.Genome.BodyGraph.Pairs[P];
					TArray<int32> Path;
					if (Pair.OriginCarrier < 0 || Pair.OriginCarrier == C.Id || !Sim().TraceBodyPair(C.Id, Pair.Key, Path)) { continue; }
					++Traced;
					bool bWhole = Path.Num() >= 2 && Path[0] == Pair.OriginCarrier && Path.Last() == C.Id;
					for (int32 K = 1; K < Path.Num() && bWhole; ++K)
					{
						const int32 Child = Life.Find(Path[K]);
						bWhole = Child != INDEX_NONE && (Life.Mothers[Child] == Path[K - 1] || Life.Fathers[Child] == Path[K - 1]);
					}
					Broken += !bWhole;
				}
			}
			TestGreaterThan(TEXT("Paires remontées"), Traced, 0);
			TestEqual(TEXT("Lignées rompues"), Broken, 0);
		});

		It(TEXT("huit paires dont une endormie survivent à une sauvegarde"), [this]()
		{
			const int32 Id = Sim().GetCreatures()[0].Id;
			FEvoGenome Wide = Sim().GetCreatures()[0].Genome;
			Wide.BodyGraph = EvoBodyGraph::MakeLegacy(Config().BodyGraph, 8, true, true);
			Wide.BodyGraph.Pairs[3].Identity = EEvoAppendageIdentity::None;
			Config().Sanitize(Wide);
			FEvoSimulationLab(Sim()).SetGenome(Id, Wide);
			const TStrongObjectPtr<UEvoSaveGame> Kept(EvoTest::WriteAndRead(*Game));
			if (!TestTrue(TEXT("La partie est écrite, relue et remise en place"), Kept && Sim().RestoreSnapshot(Sim().GetLevel(), Kept->Simulation))) { return; }
			const FEvoCreature* Back = Sim().FindCreature(Id);
			TestTrue(TEXT("Le graphe est le même"), Back && Back->Genome.BodyGraph == Wide.BodyGraph);
			TestTrue(TEXT("Sept paires s'expriment, une dort"), Back && Back->Phenotype.Body.ExpressedPairs == 7 && Back->Phenotype.Developed.DormantPairs == 1);
		});
	});

	AfterEach([this]()
	{
		Game.Reset();
		Profile.Reset();
	});
}

#endif
