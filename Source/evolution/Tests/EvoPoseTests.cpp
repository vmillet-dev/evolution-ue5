// Evolution — the pose of a body: extreme bodies hold together, damaged poses are refused, and the names of the forms only read.

#include "Tests/EvoTestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Creatures/EvoCreatureVisualSet.h"
#include "Charter/EvoBodyQuantities.h"
#include "Charter/EvoFormCatalog.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSpeciesArchetype.h"
#include "Tests/EvoTestPose.h"
#include <limits>

BEGIN_DEFINE_SPEC(FEvoPoseSpec, "Evolution.Creatures.Poses", EvoTest::Quick)
	TUniquePtr<FEvoTestProfile> Profile;
	TUniquePtr<FEvoTestGame> Game;

	UEvoSimulation& Sim() const { return Game->Simulation(); }
	const UEvoGenomeConfig& Config() const { return *Sim().GetGenomeConfig(); }

	/** Body number Index: at the limits of every gene, drawn at random, after many strong mutations, extreme for one gene, or for its lengths only. */
	FEvoGenome MakeExtreme(int32 Index, FString& OutKind) const
	{
		static const TCHAR* Kinds[] = { TEXT("tous les gènes aux limites"), TEXT("gènes au hasard"), TEXT("longue suite de mutations"), TEXT("un gène à sa limite"), TEXT("longueurs aux limites") };
		const int32 Kind = Index % UE_ARRAY_COUNT(Kinds);
		OutKind = Kinds[Kind];
		const UEvoGenomeConfig& C = Config();
		FRandomStream Random(int32(HashCombine(GetTypeHash(7), GetTypeHash(Index * 7919 + 13))));
		FEvoGenome G = C.MakeDefaultGenome();
		auto Limit = [&](int32 Gene) { G.Genes[Gene] = Random.FRand() < 0.5f ? C.Genes[Gene].MinValue : C.Genes[Gene].MaxValue; };
		auto Level = [&](int32 M, bool bLimit) { const FEvoModuleDefinition& D = C.Modules[M]; G.SetModule(M, bLimit ? (Random.FRand() < 0.5f ? D.MinLevel : D.MaxLevel) : Random.RandRange(D.MinLevel, D.MaxLevel)); };
		if (Kind == 0) { for (int32 I = 0; I < C.NumGenes(); ++I) { Limit(I); } for (int32 M = 0; M < C.NumModules(); ++M) { Level(M, true); } }
		else if (Kind == 1) { for (int32 I = 0; I < C.NumGenes(); ++I) { G.Genes[I] = Random.FRandRange(C.Genes[I].MinValue, C.Genes[I].MaxValue); } for (int32 M = 0; M < C.NumModules(); ++M) { Level(M, false); } }
		else if (Kind == 2) { for (int32 Left = Random.RandRange(1, 120); Left > 0; --Left) { G = C.Mutate(G, Random, 4.f); } }
		else if (Kind == 3) { Limit(Random.RandRange(0, C.NumGenes() - 1)); Level(Random.RandRange(0, C.NumModules() - 1), true); }
		else
		{
			for (const FName Length : { C.BodyPlan.BodyLengthTrait, C.BodyPlan.NeckLengthTrait, C.BodyPlan.TailLengthTrait, C.BodyPlan.LegLengthTrait }) { Limit(C.FindGene(Length)); }
			for (const FName Module : { C.LegsModule, C.BodyPlan.TailModule }) { Level(C.FindModule(Module), false); }
		}
		C.Sanitize(G);
		return G;
	}

	/** What is wrong with the numbers of a body (empty: nothing). */
	FString FindBadNumber(const FEvoGenome& Genome, const FEvoPhenotype& P) const
	{
		for (const TConstArrayView<FName> Names : { TConstArrayView<FName>(EvoBody::GetBodyPlanNames()), EvoBody::GetPhysiologyNames() })
		{
			for (const FName Name : Names)
			{
				float Value = 0.f;
				EvoBody::Read(Name, Config(), Genome, P, Value);
				if (!FMath::IsFinite(Value) || FMath::Abs(Value) > 1e6f) { return FString::Printf(TEXT("%s vaut %g"), *Name.ToString(), Value); }
			}
		}
		if (P.BodyMass <= 0.f || P.BaseBurn <= 0.f || P.MaxEnergy <= 0.f || P.Speed <= 0.f || P.Lifespan <= 0.f || P.LitterSize < 1) { return TEXT("une capacité vitale est nulle ou négative"); }
		return P.Body.LegPairs > Config().Complexity.MaxAppendagePairs ? TEXT("plus de paires que permis") : FString();
	}
END_DEFINE_SPEC(FEvoPoseSpec)

void FEvoPoseSpec::Define()
{
	BeforeEach([this]()
	{
		Profile = MakeUnique<FEvoTestProfile>();
		Game = MakeUnique<FEvoTestGame>();
		Game->Start();
	});

	It(TEXT("Cinq cents corps extrêmes tiennent ensemble dans tous leurs gestes, sous toutes les apparences"), [this]()
	{
		for (int32 I = 0; I < 500; ++I)
		{
			FString Kind;
			const FEvoGenome Genome = MakeExtreme(I, Kind);
			for (int32 A = 0; A < Sim().GetNumArchetypes(); ++A)
			{
				const UEvoSpeciesArchetype* Archetype = Sim().GetArchetype(A);
				if (!Archetype || !Archetype->Visuals) { continue; }
				const FEvoPhenotype P = Sim().ComputePhenotype(Genome, A);
				TArray<FString> Errors = EvoProbe::CheckBody(*Archetype->Visuals, Config(), Genome, P).Errors;
				if (const FString Bad = FindBadNumber(Genome, P); !Bad.IsEmpty()) { Errors.Insert(Bad, 0); }
				if (!Errors.IsEmpty()) { AddError(FString::Printf(TEXT("Corps n° %d (%s), apparence %s : %s"), I, *Kind, *Archetype->Id.ToString(), *FString::Join(Errors, TEXT(" ; ")))); }
				if (ExecutionInfo.GetErrorTotal() >= 10) { return; }
			}
		}
	});

	It(TEXT("Le contrôle des poses accepte un corps sain et refuse chaque dommage"), [this]()
	{
		const UEvoCreatureVisualSet& Look = *Sim().GetArchetype(0)->Visuals;
		const FEvoGenome Genome = Config().MakeDefaultGenome();
		const FEvoSkeletonInput In = EvoProbe::MakeInput(Look, Config(), Genome, Sim().ComputePhenotype(Genome, 0), EvoProbe::EAction::Rest, 0.f, true);
		FEvoSkeletonPose Sound;
		EvoSkeleton::Build(Look.Skeleton, In, Sound);
		auto CountErrors = [&](const FEvoSkeletonPose& Pose, int32 MaxPieces) { EvoProbe::FPoseReport Report; EvoProbe::CheckPose(Look.Skeleton, In, Pose, EvoProbe::EAction::Rest, MaxPieces, Report); return Report.Errors.Num(); };
		const int32 Pieces = Config().Complexity.MaxBeadsNear;
		TestEqual(TEXT("Défauts d'un corps sain"), CountErrors(Sound, Pieces), 0);
		TestGreaterThan(TEXT("Défauts du même avec une pièce de trop"), CountErrors(Sound, Sound.Beads.Num() - 1), 0);

		using EPiece = EEvoSkeletonPiece;
		auto First = [](FEvoSkeletonPose& Pose, EPiece Piece) -> FEvoSkeletonBead& { return *Pose.Beads.FindByPredicate([Piece](const FEvoSkeletonBead& B) { return B.Piece == Piece; }); };
		const FVector Far(0., 0., 3. * In.Scale * Look.Skeleton.GirthScale);
		struct FDamage { const TCHAR* Name; TFunction<void(FEvoSkeletonPose&)> Do; };
		const FDamage Damages[] = {
			{ TEXT("un nombre non fini"), [&](auto& P) { First(P, EPiece::Segment).Center.X = std::numeric_limits<double>::quiet_NaN(); } },
			{ TEXT("une rotation non normée"), [&](auto& P) { First(P, EPiece::Foot).Rotation = FQuat(1., 1., 1., 1.); } },
			{ TEXT("une pièce plate"), [&](auto& P) { First(P, EPiece::Limb).Extent.Y = 0.; } },
			{ TEXT("un pied manquant"), [&](auto& P) { P.Beads.RemoveAt(P.Beads.IndexOfByPredicate([](const FEvoSkeletonBead& B) { return B.Piece == EPiece::Foot; })); } },
			{ TEXT("deux têtes"), [&](auto& P) { const FEvoSkeletonBead Head = First(P, EPiece::Head); P.Beads.Add(Head); } },
			{ TEXT("des pattes loin du tronc"), [&](auto& P) { for (FEvoSkeletonBead& B : P.Beads) { if (B.Piece == EPiece::Limb) { B.Center += Far; } } } },
			{ TEXT("un genou cassé"), [&](auto& P) { int32 Limb = 0; for (FEvoSkeletonBead& B : P.Beads) { if (B.Piece == EPiece::Limb && Limb++ % 2) { B.Center += 0.5 * Far; } } } },
			{ TEXT("une tête loin du cou"), [&](auto& P) { P.Head.Origin += Far; } },
			{ TEXT("un côté différent de l'autre"), [&](auto& P) { First(P, EPiece::Foot).Center.X += 0.1 * Far.Z; } } };
		for (const FDamage& Damage : Damages)
		{
			FEvoSkeletonPose Pose = Sound;
			Damage.Do(Pose);
			TestGreaterThan(FString::Printf(TEXT("Défauts vus avec %s"), Damage.Name), CountErrors(Pose, Pieces), 0);
		}
	});

	Describe(TEXT("Les noms des formes"), [this]()
	{
		It(TEXT("parlent de pattes revenues seulement après une vraie histoire"), [this]()
		{
			const UEvoFormCatalog* Catalog = Config().FormCatalog.LoadSynchronous();
			const FName Regained = TEXT("LegsRegained");
			if (!TestTrue(TEXT("Le catalogue connaît les pattes revenues"), Catalog && Catalog->Find(Regained))) { return; }
			FEvoGenome Walker = Config().MakeDefaultGenome(), Crawler = Walker;
			Walker.SetModule(Config().FindModule(Config().LegsModule), 2);
			Crawler.SetModule(Config().FindModule(Config().LegsModule), 0);
			const FEvoPhenotype WalkerBody = Sim().ComputePhenotype(Walker, 0), CrawlerBody = Sim().ComputePhenotype(Crawler, 0);
			const FEvoFormSubject W{ &Walker, &WalkerBody }, C{ &Crawler, &CrawlerBody };
			auto Named = [&](const FEvoFormSubject& Who, const TArray<FEvoFormSubject>& Ancestors) { return EvoForms::Classify(*Catalog, Config(), Who, Ancestors).Contains(Regained); };
			TestTrue(TEXT("Perdues puis retrouvées"), Named(W, { W, C }));
			TestFalse(TEXT("Jamais perdues"), Named(W, { W, W }));
			TestFalse(TEXT("Les toutes premières"), Named(W, { C, C }));
			TestFalse(TEXT("Un corps sans pattes"), Named(C, { W, C }));
			TestFalse(TEXT("Sans histoire connue"), Named(W, {}));
			for (const FEvoFormRule& Rule : Catalog->Rules) { if (Rule.bDraft) { TestFalse(FString::Printf(TEXT("La forme « %s », encore au brouillon, est donnée"), *Rule.Id.ToString()), EvoForms::Classify(*Catalog, Config(), W).Contains(Rule.Id)); } }
		});

		It(TEXT("ne changent rien au monde qu'ils décrivent"), [this]()
		{
			const UEvoFormCatalog* Catalog = Config().FormCatalog.LoadSynchronous();
			int32 Given = 0;
			uint32 Ends[2] = {};
			for (const bool bNames : { true, false })
			{
				FEvoTestGame One;
				One.StartFree(8919);
				for (int32 Turn = 0; Turn < 30; ++Turn)
				{
					One.Simulation().RunFor(10.f);
					if (bNames) { for (const FEvoCreature& C : One.Simulation().GetCreatures()) { Given += EvoForms::Classify(*Catalog, Config(), { &C.Genome, &C.Phenotype }).Num(); } }
				}
				Ends[bNames] = One.Simulation().ComputeStateChecksum();
			}
			TestGreaterThan(TEXT("Noms donnés en cinq minutes"), Given, 0);
			TestEqual(TEXT("État du monde avec les noms, contre le même sans eux"), Ends[1], Ends[0]);
		});
	});

	AfterEach([this]()
	{
		Game.Reset();
		Profile.Reset();
	});
}

#endif
