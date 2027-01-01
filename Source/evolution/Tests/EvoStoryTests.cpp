// Evolution — what the planet remembers: gestures and what followed them, firsts and eras, families, and the last of a species.

#include "Tests/EvoTestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Genetics/EvoGenomeConfig.h"
#include "Powers/EvoPowerAction.h"
#include "Powers/EvoPowerDefinition.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Save/EvoSaveGame.h"
#include "Simulation/EvoChronicleTypes.h"
#include "Simulation/EvoHexGrid.h"
#include "Simulation/EvoLifeTypes.h"
#include "Simulation/EvoSimulation.h"
#include "Tests/EvoTestCompare.h"

BEGIN_DEFINE_SPEC(FEvoStorySpec, "Evolution.Simulation.Memoire", EvoTest::Quick)
	TUniquePtr<FEvoTestProfile> Profile;
	TUniquePtr<FEvoTestGame> Game;

	UEvoSimulation& Sim() const { return Game->Simulation(); }
	bool Stroke(const TCHAR* Tool, int32 Cell, float Radius, float Strength, int32 Passes)
	{
		bool bDone = true;
		Game->Powers().BeginStroke();
		for (int32 Pass = 0; Pass < Passes; ++Pass) { bDone &= Game->Use(Tool, Cell, Radius, Strength); }
		Game->Powers().EndStroke();
		return TestTrue(FString::Printf(TEXT("Le geste de %s est accepté"), Tool), bDone);
	}
	/** What a gesture changed at once, or later. */
	static const FEvoFollowUp* FindFollowUp(const FEvoIntervention& G, EEvoTracked Quantity, bool bLater)
	{
		return G.FollowUps.FindByPredicate([&](const FEvoFollowUp& F) { return F.Quantity == Quantity && (F.Time > G.Time) == bLater; });
	}
	/** The best place for a brush of three cells on open land. */
	int32 FindOpenPlace(TFunctionRef<float(const FEvoZoneSample&)> Score) const
	{
		int32 Best = INDEX_NONE;
		float BestScore = 0.f;
		for (int32 Cell = 0; Cell < Sim().GetNumCells(); ++Cell)
		{
			TArray<int32> Cells;
			TArray<float> Weights;
			Sim().GetGrid().GatherCellsInRadius(Cell, 3.f, Cells, Weights);
			const FEvoZoneSample S = Sim().SampleZone(Cells);
			const float Here = S.Water > 4 || S.Trees > 0.35f * S.Cells ? 0.f : Score(S);
			if (Here > BestScore) { BestScore = Here; Best = Cell; }
		}
		return Best;
	}
	bool Resume()
	{
		const TStrongObjectPtr<UEvoSaveGame> Kept(EvoTest::WriteAndRead(*Game));
		return TestTrue(TEXT("La partie est reprise"), Kept && Sim().RestoreSnapshot(Sim().GetLevel(), Kept->Simulation));
	}
END_DEFINE_SPEC(FEvoStorySpec)

void FEvoStorySpec::Define()
{
	BeforeEach([this]()
	{
		Profile = MakeUnique<FEvoTestProfile>();
		Game = MakeUnique<FEvoTestGame>();
	});

	Describe(TEXT("La chronique"), [this]()
	{
		It(TEXT("raconte un détroit : les cases noyées, la terre coupée en deux, et le lieu revu plus tard"), [this]()
		{
			Game->StartFree(1000);
			Sim().RunFor(60.f);
			int32 Isthmus = 0;
			for (; Isthmus < Sim().GetNumCells(); ++Isthmus)
			{
				if (Sim().GetAltitudes()[Isthmus] < 0.f || Sim().GetAltitudes()[Isthmus] > 0.3f) { continue; }
				TArray<float> Cut = Sim().GetAltitudes(), Weights;
				TArray<int32> Cells;
				Sim().GetGrid().GatherCellsInRadius(Isthmus, 1.f, Cells, Weights);
				for (const int32 Cell : Cells) { Cut[Cell] = -0.1f; }
				if (Sim().FindLands(Cut).Num() > Sim().GetLands().Num())
				{
					break;
				}
			}
			if (!TestLessThan(TEXT("Rang d'un isthme"), Isthmus, Sim().GetNumCells()) || !Stroke(TEXT("DA_Power_Water"), Isthmus, 1.f, 3.f, 3)) { return; }
			TestEqual(TEXT("Gestes racontés pour un seul trait"), Sim().GetChronicle().Interventions.Num(), 1);
			Sim().RunFor(430.f);
			const FEvoIntervention& G = Sim().GetChronicle().Interventions[0];
			const FEvoFollowUp* Water = FindFollowUp(G, EEvoTracked::Water, false);
			const FEvoFollowUp* Lands = FindFollowUp(G, EEvoTracked::Lands, false);
			TestTrue(TEXT("L'eau gagnée est racontée comme certaine"), Water && Water->Certainty == EEvoLinkCertainty::Established && Water->After > Water->Before);
			TestTrue(TEXT("La terre coupée en deux est racontée"), Lands && Lands->After > Lands->Before);
			TestGreaterEqual(TEXT("Retours sur le lieu en sept minutes"), int32(G.Looks), 3);
		});

		It(TEXT("raconte une forêt plantée là où le climat n'en veut pas : sûre le jour même, puis les arbres repartis, sans certitude"), [this]()
		{
			Game->StartFree(8919);
			Sim().RunFor(60.f);
			const int32 Meadow = FindOpenPlace([](const FEvoZoneSample& S) { return S.Grass; });
			if (!TestNotEqual(TEXT("Rang d'une prairie"), Meadow, int32(INDEX_NONE)) || !Stroke(TEXT("DA_Power_Forest"), Meadow, 3.f, 1.f, 2)) { return; }
			Sim().RunFor(430.f);
			const FEvoIntervention& G = Sim().GetChronicle().Interventions.Last();
			const FEvoFollowUp* Planted = FindFollowUp(G, EEvoTracked::Trees, false);
			const FEvoFollowUp* Later = FindFollowUp(G, EEvoTracked::Trees, true);
			TestTrue(TEXT("Les arbres plantés sont racontés comme certains"), Planted && Planted->After > Planted->Before && Planted->Certainty == EEvoLinkCertainty::Established);
			TestTrue(TEXT("Leur recul est raconté, sans certitude"), Later && Later->After < Later->Before && Later->Certainty != EEvoLinkCertainty::Established);
		});

		It(TEXT("donne pour certain ce qu'un climat asséché fait à la chaleur et à l'herbe"), [this]()
		{
			Game->StartFree(8919);
			Sim().RunFor(60.f);
			// A meadow nobody grazes: its grass is held by the climate alone.
			const int32 Meadow = FindOpenPlace([](const FEvoZoneSample& S) { return S.Grazers == 0 ? S.Grass : 0.f; });
			UEvoPowerDefinition* Tool = Game->FindTool(TEXT("DA_Tool_Climate"));
			UEvoAction_SetClimate* Climate = Tool ? Tool->FindAction<UEvoAction_SetClimate>() : nullptr;
			if (!TestTrue(TEXT("Une prairie sans troupeau et l'outil de climat existent"), Meadow != INDEX_NONE && Climate)) { return; }
			Climate->Temperature = 45.f;
			Climate->Humidity = 0.f;
			if (!Stroke(TEXT("DA_Tool_Climate"), Meadow, 3.f, 3.f, 14)) { return; }
			Sim().RunFor(430.f);
			const FEvoIntervention& G = Sim().GetChronicle().Interventions.Last();
			const FEvoFollowUp* Heat = FindFollowUp(G, EEvoTracked::Temperature, true);
			const FEvoFollowUp* Grass = FindFollowUp(G, EEvoTracked::Grass, true);
			TestTrue(TEXT("La chaleur gagnée est racontée comme certaine"), Heat && Heat->After > Heat->Before && Heat->Certainty == EEvoLinkCertainty::Established);
			TestTrue(TEXT("L'herbe perdue est racontée comme certaine"), Grass && Grass->After < Grass->Before && Grass->Certainty == EEvoLinkCertainty::Established);
		});

		It(TEXT("ne donne jamais un troupeau parti ou venu comme un effet certain"), [this]()
		{
			Game->StartFree(48514);
			Sim().RunFor(900.f);
			const int32 Pasture = FindOpenPlace([](const FEvoZoneSample& S) { return float(S.Grazers); });
			if (!TestNotEqual(TEXT("Rang d'une prairie habitée"), Pasture, int32(INDEX_NONE)) || !Stroke(TEXT("DA_Power_Forest"), Pasture, 3.f, 1.f, 2)) { return; }
			Sim().RunFor(430.f);
			const FEvoIntervention& G = Sim().GetChronicle().Interventions.Last();
			const FEvoFollowUp* Herd = FindFollowUp(G, EEvoTracked::Grazers, true);
			TestTrue(TEXT("Le changement du troupeau est raconté, sans certitude"), Herd && Herd->Before == G.After.Grazers && Herd->Certainty != EEvoLinkCertainty::Established);
		});

		It(TEXT("écrit une seule fois chaque première et chaque ère, et une reprise n'en perd aucune"), [this]()
		{
			Game->StartFree(16838);
			Sim().RunFor(1500.f);
			const TArray<FEvoFirstRecord> Firsts = Sim().GetChronicle().Firsts;
			const int32 Eras = Sim().GetChronicle().Eras.Num();
			TestTrue(TEXT("Vingt-cinq minutes donnent des premières et des ères"), Firsts.Num() >= 2 && Eras >= 2);
			if (!Resume()) { return; }
			TestEqual(TEXT("Premières après la reprise"), Sim().GetChronicle().Firsts.Num(), Firsts.Num());
			TestEqual(TEXT("Ères après la reprise"), Sim().GetChronicle().Eras.Num(), Eras);
			Sim().RunFor(300.f);
			TSet<FName> Known;
			for (const FEvoFirstRecord& F : Sim().GetChronicle().Firsts)
			{
				bool bAgain = false;
				Known.Add(F.Id, &bAgain);
				TestFalse(FString::Printf(TEXT("%s est écrite deux fois"), *F.Id.ToString()), bAgain);
			}
			for (const FEvoFirstRecord& F : Firsts) { TestTrue(FString::Printf(TEXT("%s est toujours là"), *F.Id.ToString()), Known.Contains(F.Id)); }
		});
	});

	Describe(TEXT("Les familles"), [this]()
	{
		It(TEXT("disent de quel parent vient chaque gène, et le registre nomme parents, enfants et frères"), [this]()
		{
			Game->StartFree(8919);
			Sim().RunFor(900.f);
			const UEvoGenomeConfig& Genes = *Sim().GetGenomeConfig();
			const FEvoLifeRegistry& Life = Sim().GetLifeRegistry();
			int32 Young = 0, Read = 0, Mutated = 0, FromFather = 0;
			for (const FEvoCreature& C : Sim().GetCreatures())
			{
				const FEvoCreature* Mother = Sim().FindCreature(C.ParentId);
				const FEvoCreature* Father = Sim().FindCreature(C.OtherParentId);
				if (!C.bAlive || !Mother || !Father || !C.Origins.bKnown) { continue; }
				++Young;
				for (int32 G = 0; G < Genes.NumGenes(); ++G)
				{
					++Read;
					if (C.Origins.IsMutated(G)) { ++Mutated; continue; }
					const bool bFather = C.Origins.IsFather(G);
					FromFather += bFather;
					const FEvoGenome& From = bFather ? Father->Genome : Mother->Genome;
					const float Near = Genes.GetNotableMutation(G) + 1e-4f;
					if (FMath::Abs(C.Genome.Genes[G] - From.Genes[G]) > Near && !(Genes.Genes[G].bDiploid && FMath::Abs(C.Genome.Genes[G] - From.Latent[G]) <= Near))
					{
						AddError(FString::Printf(TEXT("Le gène %s de l'animal %d n'est pas celui de %s"), *Genes.Genes[G].Id.ToString(), C.Id, bFather ? TEXT("son père") : TEXT("sa mère")));
					}
				}
				const FEvoFamily Own = Sim().GetFamily(C.Id), Hers = Sim().GetFamily(C.ParentId);
				TestTrue(FString::Printf(TEXT("La famille de l'animal %d est au registre"), C.Id), Own.Self != INDEX_NONE && Own.Mother == Life.Find(C.ParentId) && Own.Father == Life.Find(C.OtherParentId) && Hers.Children.Contains(Own.Self) && Hers.LivingDescendants > 0);
				TestFalse(FString::Printf(TEXT("L'animal %d est son propre frère"), C.Id), Own.Siblings.Contains(Own.Self) || Own.HalfSiblings.Contains(Own.Self));
			}
			TestGreaterEqual(TEXT("Petits dont les deux parents vivent"), Young, 5);
			const float Share = float(FromFather) / FMath::Max(1, Read - Mutated);
			TestTrue(FString::Printf(TEXT("%.0f %% des gènes viennent du père"), 100.f * Share), Share > 0.35f && Share < 0.65f);
			TestTrue(FString::Printf(TEXT("%d gènes sur %d ont muté"), Mutated, Read), Mutated > 0 && Mutated < Read / 4);
		});

		It(TEXT("sont les mêmes après une reprise"), [this]()
		{
			Game->StartFree(8919);
			Sim().RunFor(600.f);
			const FEvoCreature* Young = Sim().GetCreatures().FindByPredicate([this](const FEvoCreature& C) { return C.bAlive && C.Origins.bKnown && C.OtherParentId != INDEX_NONE; });
			if (!TestNotNull(TEXT("Un petit de deux parents"), Young)) { return; }
			const int32 Id = Young->Id, Records = Sim().GetLifeRegistry().Num();
			const FEvoGeneOrigins Origins = Young->Origins;
			if (!Resume()) { return; }
			const FEvoCreature* Again = Sim().FindCreature(Id);
			TestTrue(TEXT("Il sait encore d'où viennent ses gènes"), Again && Again->Origins.bKnown && Again->Origins.Father == Origins.Father && Again->Origins.Mutated == Origins.Mutated);
			TestEqual(TEXT("Animaux au registre"), Sim().GetLifeRegistry().Num(), Records);
		});
	});

	It(TEXT("Une espèce garde son premier animal, et une espèce éteinte son dernier avec la cause de sa mort"), [this]()
	{
		for (const int32 Seed : { 88109, 103947, 40595, 175218 })
		{
			Game->StartFree(Seed);
			Sim().RunFor(1800.f);
			if (Sim().GetAllSpecies().ContainsByPredicate([](const FEvoSpecies& S) { return S.bExtinct; })) { break; }
		}
		int32 Gone = 0;
		for (const FEvoSpecies& S : Sim().GetAllSpecies())
		{
			const FString Name = S.Name.ToString();
			auto Find = [&S](EEvoSpecimenKind Kind) { return S.Specimens.FindByPredicate([Kind](const FEvoSpecimenRecord& One) { return One.Kind == Kind; }); };
			const FEvoSpecimenRecord* First = Find(EEvoSpecimenKind::First);
			TestTrue(Name + TEXT(" garde son premier"), S.TotalBirths == 0 || First);
			if (!S.bExtinct) { continue; }
			++Gone;
			const FEvoSpecimenRecord* Last = Find(EEvoSpecimenKind::Last);
			TestTrue(Name + TEXT(", éteinte, garde son dernier"), Last && First && Last->DeathCause != INDEX_NONE && Last->Time <= S.ExtinctTime + 1.f && Last->Time > First->Time);
		}
		TestGreaterThan(TEXT("Espèces éteintes en une demi-heure, sur quatre planètes au plus"), Gone, 0);
	});

	AfterEach([this]()
	{
		Game.Reset();
		Profile.Reset();
	});
}

#endif
