// Evolution — the results kept per starting planet: compared with the same start only, best first, as they were on the day the game was decided.

#include "Tests/EvoTestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Save/EvoSaveGame.h"
#include "Save/EvoSaveSubsystem.h"
#include "Simulation/EvoSimulation.h"
#include "Tests/EvoTestCompare.h"
#include "UI/EvoGameTell.h"
#include "UObject/StrongObjectPtr.h"

BEGIN_DEFINE_SPEC(FEvoRecordsSpec, "Evolution.Gameplay.Resultats", EvoTest::Quick)
	TUniquePtr<FEvoTestProfile> Profile;
	TUniquePtr<FEvoTestGame> Game;

	UEvoSimulation& Sim() const { return Game->Simulation(); }
	/** Another game on that planet, played that long, then written among the results. */
	FEvoGameRecord Play(int32 Seed, float Seconds, bool bWon)
	{
		Game->Start(EvoTest::Glaciation, Seed);
		Sim().RunFor(Seconds);
		if (bWon) { Sim().SetOutcome(EEvoGameOutcome::Won, EEvoLossReason::None); }
		Game->Saves().RecordGame(Game->GetWorld());
		return UEvoSaveSubsystem::Describe(Sim());
	}
END_DEFINE_SPEC(FEvoRecordsSpec)

void FEvoRecordsSpec::Define()
{
	BeforeEach([this]()
	{
		Profile = MakeUnique<FEvoTestProfile>();
		Game = MakeUnique<FEvoTestGame>();
	});

	It(TEXT("Une partie gagnée garde les nombres du jour où elle l'a été, même continuée puis reprise"), [this]()
	{
		const FEvoGameRecord Won = Play(5, 120.f, true);
		const int32 Day = Sim().GetTotalPopulation(), Kinds = Sim().GetLivingSpeciesCount(1);
		Sim().RunFor(240.f);
		const TStrongObjectPtr<UEvoSaveGame> Kept(EvoTest::WriteAndRead(*Game));
		if (!TestTrue(TEXT("La partie est reprise"), Kept && Sim().RestoreSnapshot(Sim().GetLevel(), Kept->Simulation))) { return; }
		TestNotEqual(TEXT("Animaux quatre minutes plus tard, contre ceux du jour"), Sim().GetTotalPopulation(), Day);
		const FEvoGameRecord Now = UEvoSaveSubsystem::Describe(Sim());
		TestEqual(TEXT("Animaux du résultat"), Now.LivingIndividuals, Day);
		TestEqual(TEXT("Espèces du résultat"), Now.LivingSpecies, Kinds);
		Game->Saves().RecordGame(Game->GetWorld());
		TestEqual(TEXT("Résultats de cette seule partie, écrite deux fois"), Game->Saves().GetRecords(Won).Num(), 1);
	});

	It(TEXT("La meilleure partie vient en premier, et la page de la planète s'y compare"), [this]()
	{
		const FEvoGameRecord Won = Play(5, 120.f, true);
		Play(5, 60.f, false);
		const TArray<FEvoGameRecord> Found = Game->Saves().GetRecords(Won);
		TestTrue(TEXT("Deux résultats, la victoire d'abord"), Found.Num() == 2 && Found[0].Outcome == EEvoGameOutcome::Won);
		const TArray<FEvoGameLine> Lines = EvoGameTell::Games(Sim(), Game->Saves(), 5);
		TestTrue(TEXT("La partie en cours, puis la meilleure"), Lines.Num() == 2 && Lines[0].bNow && Lines[1].Record.Outcome == EEvoGameOutcome::Won);
	});

	It(TEXT("Deux planètes ne se comparent pas, et chacune garde huit parties : la meilleure et les plus récentes"), [this]()
	{
		const FEvoGameRecord First = Play(5, 5.f, false);
		FEvoGameRecord Other;
		for (int32 I = 0; I < 12; ++I) { Other = Play(6, 5.f, I == 3); }
		TestEqual(TEXT("Résultats de la première planète"), Game->Saves().GetRecords(First).Num(), 1);
		const TArray<FEvoGameRecord> Found = Game->Saves().GetRecords(Other);
		TestEqual(TEXT("Résultats de la seconde après douze parties"), Found.Num(), 8);
		TestTrue(TEXT("Sa seule victoire n'a pas été poussée dehors"), Found.Num() > 0 && Found[0].Outcome == EEvoGameOutcome::Won);
	});

	AfterEach([this]()
	{
		Game.Reset();
		Profile.Reset();
	});
}

#endif
