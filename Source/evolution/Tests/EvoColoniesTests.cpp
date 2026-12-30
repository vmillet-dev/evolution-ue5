// Evolution — the experiments a player sets up: two twin colonies, a zone with a climate of its own, a blessing.

#include "Tests/EvoTestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Powers/EvoPowerDefinition.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Save/EvoSaveGame.h"
#include "Simulation/EvoExperimentTypes.h"
#include "Simulation/EvoHexGrid.h"
#include "Simulation/EvoSimulation.h"
#include "Tests/EvoTestCompare.h"
#include "UObject/StrongObjectPtr.h"

BEGIN_DEFINE_SPEC(FEvoColoniesSpec, "Evolution.Gameplay.Colonies", EvoTest::Quick)
	TUniquePtr<FEvoTestProfile> Profile;
	TUniquePtr<FEvoTestGame> Game;
	/** Where the first herd stands, and the green place most like it on the other side of the planet. */
	int32 Here = INDEX_NONE, There = INDEX_NONE;

	UEvoSimulation& Sim() const { return Game->Simulation(); }
	bool ReleaseTwins()
	{
		Game->Powers().FirstSite = Here;
		Game->Powers().ReleaseSpecies = 0;
		return TestTrue(TEXT("Les deux colonies sont lâchées"), Game->Use(TEXT("DA_Power_Pair"), There));
	}
	FEvoPopulationComparison Compare()
	{
		FEvoPopulationComparison Out;
		TestTrue(TEXT("Les deux colonies se comparent"), Sim().ComparePopulations(0, Out));
		return Out;
	}
	bool Resume()
	{
		const TStrongObjectPtr<UEvoSaveGame> Kept(EvoTest::WriteAndRead(*Game));
		return TestTrue(TEXT("La partie est reprise"), Kept && Sim().RestoreSnapshot(Sim().GetLevel(), Kept->Simulation));
	}
END_DEFINE_SPEC(FEvoColoniesSpec)

void FEvoColoniesSpec::Define()
{
	BeforeEach([this]()
	{
		Profile = MakeUnique<FEvoTestProfile>();
		Game = MakeUnique<FEvoTestGame>();
		Game->StartFree(EvoTest::Seed);
		Here = Sim().GetCreatures()[0].Cell;
		There = INDEX_NONE;
		float Closest = MAX_flt;
		for (int32 Cell = 0; Cell < Sim().GetNumCells(); ++Cell)
		{
			if (!Sim().IsCellLayerOpen(Cell, 0) || (Sim().GetGrid().GetCellCenter(Here) | Sim().GetGrid().GetCellCenter(Cell)) > 0.6f) { continue; }
			const float Gap = FMath::Abs(Sim().GetTemperatures()[Cell] - Sim().GetTemperatures()[Here]) + 100.f * FMath::Abs(Sim().GetHumidities()[Cell] - Sim().GetHumidities()[Here])
				+ FMath::Abs(Sim().GetBiomass()[Cell] - Sim().GetBiomass()[Here]);
			if (Gap < Closest) { Closest = Gap; There = Cell; }
		}
		TestNotEqual(TEXT("Rang du second lieu"), There, int32(INDEX_NONE));
	});

	Describe(TEXT("Deux colonies jumelles"), [this]()
	{
		It(TEXT("demandent deux lieux : un seul est refusé sans rien coûter"), [this]()
		{
			Game->Powers().FirstSite = Here;
			Game->Powers().ReleaseSpecies = 0;
			const float Energy = Game->Powers().GetEnergy();
			TestFalse(TEXT("Un lâcher au même lieu"), Game->Use(TEXT("DA_Power_Pair"), Here));
			TestEqual(TEXT("Énergie après le refus"), Game->Powers().GetEnergy(), Energy);
		});

		It(TEXT("partent des mêmes fondateurs, tiennent leur compte de vies, et une reprise les suit encore"), [this]()
		{
			if (!ReleaseTwins()) { return; }
			const FEvoPopulationComparison Start = Compare();
			TestTrue(TEXT("Dix fondateurs de chaque côté"), Start.A.Count == 10 && Start.B.Count == 10);
			TestEqual(TEXT("Écart entre les deux au premier jour"), Start.Divergence, 0.f);
			Sim().RunFor(120.f);
			const FEvoPopulationComparison Before = Compare();
			for (const FEvoPopulationGroup* One : { &Before.A, &Before.B })
			{
				TestEqual(TEXT("Vivants, contre fondateurs + naissances - morts"), One->Count, One->History.Founders + One->History.Births - One->History.Deaths);
				TestFalse(TEXT("Une colonie n'a rien mangé"), One->History.Meals.IsEmpty());
			}
			if (!Resume()) { return; }
			const FEvoPopulationComparison After = Compare();
			TestTrue(TEXT("Les mêmes vivants après la reprise"), After.A.Count == Before.A.Count && After.B.Count == Before.B.Count);
		});

		It(TEXT("montrent ce qu'une pluie change d'un seul côté, contre la même partie sans pluie"), [this]()
		{
			if (!ReleaseTwins()) { return; }
			FEvoSimulationSnapshot Start;
			Sim().CaptureSnapshot(Start);
			float Wet[2] = {}, Other[2] = {};
			for (int32 Trial = 0; Trial < 2; ++Trial)
			{
				Sim().RestoreSnapshot(Sim().GetLevel(), Start);
				if (Trial == 1) { TestTrue(TEXT("La pluie tombe"), Game->Use(TEXT("DA_Power_Rain"), Here)); }
				Sim().RunFor(120.f);
				Wet[Trial] = Sim().GetHumidities()[Here];
				Other[Trial] = Sim().GetHumidities()[There];
			}
			TestGreaterThan(TEXT("Humidité du lieu arrosé, contre le témoin"), Wet[1], Wet[0] + 0.05f);
			TestNearlyEqual(TEXT("Humidité de l'autre lieu, contre le témoin"), Other[1], Other[0], 0.005f);
		});
	});

	It(TEXT("Un froid, une nuit et un refuge posés sur le monde agissent aussitôt, reviennent après une reprise et s'arrêtent à leur heure"), [this]()
	{
		const int32 Herd = Game->GetCrowdedCell();
		const float Warm = Sim().GetTargetTemperature(There);
		TestGreaterThan(TEXT("Chasse possible autour du troupeau, avant"), Sim().HuntingOpportunity(Herd), 0.f);
		TestTrue(TEXT("Les trois gestes sont acceptés"), Game->Use(TEXT("DA_Power_Ice"), There) && Game->Use(TEXT("DA_Power_Dark"), There) && Game->Use(TEXT("DA_Power_Sanctuary"), Herd));
		auto ExpectAll = [&](const TCHAR* When)
		{
			TestLessThan(FString::Printf(TEXT("%s : température visée sous la glace"), When), Sim().GetTargetTemperature(There), Warm - 15.f);
			TestTrue(FString::Printf(TEXT("%s : il fait nuit"), When), Sim().IsCellNight(There));
			TestEqual(FString::Printf(TEXT("%s : chasse possible dans le refuge"), When), Sim().HuntingOpportunity(Herd), 0.f);
		};
		ExpectAll(TEXT("Aussitôt"));
		const int32 Zones = Sim().GetExperimentZones().Num();
		if (!Resume()) { return; }
		TestEqual(TEXT("Zones après la reprise"), Sim().GetExperimentZones().Num(), Zones);
		ExpectAll(TEXT("Après la reprise"));
		float Longest = 0.f;
		for (const FEvoExperimentZone& Zone : Sim().GetExperimentZones()) { Longest = FMath::Max(Longest, Zone.Remaining); }
		Sim().RunFor(Longest + 1.f);
		TestEqual(TEXT("Zones une fois leur temps passé"), Sim().GetExperimentZones().Num(), 0);
		TestGreaterThan(TEXT("Chasse possible autour du troupeau, après"), Sim().HuntingOpportunity(Game->GetCrowdedCell()), 0.f);
	});

	It(TEXT("Une bénédiction ne réécrit aucun génome : elle aide ceux qui portent déjà le caractère, puis s'arrête"), [this]()
	{
		Sim().RunFor(60.f);
		TArray<FEvoGenome> Before;
		for (const FEvoCreature& C : Sim().GetCreatures()) { Before.Add(C.Genome); }
		const int32 Herd = Game->GetCrowdedCell();
		if (!TestTrue(TEXT("La bénédiction est accordée"), Game->Use(TEXT("DA_Power_Bless"), Herd))) { return; }
		TestEqual(TEXT("Bénédictions accordées"), Sim().GetBlessingsGranted(), 1);
		int32 Rewritten = 0, Helped = 0;
		for (int32 I = 0; I < Before.Num(); ++I)
		{
			const FEvoCreature& C = Sim().GetCreatures()[I];
			Rewritten += FMemory::Memcmp(Before[I].Genes, C.Genome.Genes, sizeof(C.Genome.Genes)) != 0 || FMemory::Memcmp(Before[I].Latent, C.Genome.Latent, sizeof(C.Genome.Latent)) != 0
				|| FMemory::Memcmp(Before[I].Modules, C.Genome.Modules, sizeof(C.Genome.Modules)) != 0;
			Helped += Sim().GetBlessingFactor(C) < 1.f;
		}
		TestEqual(TEXT("Génomes réécrits"), Rewritten, 0);
		TestTrue(FString::Printf(TEXT("%d animaux aidés sur %d : une partie, jamais tous"), Helped, Before.Num()), Helped > 0 && Helped < Before.Num());
		float Longest = 0.f;
		for (const FEvoBlessing& One : Sim().GetBlessings()) { Longest = FMath::Max(Longest, One.Remaining); }
		Sim().RunFor(Longest + 1.f);
		TestTrue(TEXT("Elle s'arrête, et reste comptée"), Sim().GetBlessings().IsEmpty() && Sim().GetBlessingsGranted() == 1);
	});

	AfterEach([this]()
	{
		Game.Reset();
		Profile.Reset();
	});
}

#endif
