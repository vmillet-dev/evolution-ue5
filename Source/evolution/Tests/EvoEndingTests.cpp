// Evolution — how a planet that goes silent is told: who was the last, how many died and were born since they were still numerous, and of what.

#include "Tests/EvoTestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Narrative/EvoNames.h"
#include "Simulation/EvoLifeTypes.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationLab.h"
#include "UI/EvoEndTell.h"

namespace
{
	struct FEnding { const TCHAR* Name; EEvoDeathCause Cause; };
	/** A cold that comes for good, as in the long winter (Count: nobody is chosen, the climate does it); then one cause at a time, one animal after the other. */
	const FEnding Endings[] = { { TEXT("Le froid"), EEvoDeathCause::Count }, { TEXT("La faim"), EEvoDeathCause::Starvation }, { TEXT("La maladie"), EEvoDeathCause::Disease }, { TEXT("Les chasseurs"), EEvoDeathCause::Predation }, { TEXT("La vieillesse"), EEvoDeathCause::OldAge } };
}

IMPLEMENT_COMPLEX_AUTOMATION_TEST(FEvoEndingTest, "Evolution.Gameplay.Fins", EvoTest::Quick)

void FEvoEndingTest::GetTests(TArray<FString>& OutNames, TArray<FString>& OutCommands) const
{
	for (int32 I = 0; I < UE_ARRAY_COUNT(Endings); ++I) { OutNames.Add(Endings[I].Name); OutCommands.Add(FString::FromInt(I)); }
}

bool FEvoEndingTest::RunTest(const FString& Index)
{
	const FEnding& Ending = Endings[FCString::Atoi(*Index)];
	const FEvoTestProfile Profile;
	FEvoTestGame Game;
	Game.StartFree(1000);
	UEvoSimulation& Sim = Game.Simulation();
	Sim.RunFor(300.f);
	TestFalse(TEXT("La planète se tait déjà"), EvoEndTell::IsSilent(Sim));
	const bool bCold = Ending.Cause == EEvoDeathCause::Count;
	if (bCold) { Sim.SetClimateDrift(-12.f, 60.f); }
	for (int32 Minute = 0; bCold && Minute < 40 && Sim.GetTotalPopulation() > 0; ++Minute) { Sim.RunFor(60.f); }
	for (int32 Guard = 0; !bCold && Guard < 4000 && Sim.GetTotalPopulation() > 0; ++Guard)
	{
		if (const FEvoCreature* One = Sim.GetCreatures().FindByPredicate([](const FEvoCreature& C) { return C.bAlive; })) { FEvoSimulationLab(Sim).Kill(One->Id, Ending.Cause); }
		Sim.RunFor(4.f * Sim.GetStepDuration());
	}
	if (!TestTrue(TEXT("Plus rien ne vit"), EvoEndTell::IsSilent(Sim))) { return false; }

	const uint32 World = Sim.ComputeStateChecksum();
	const FEvoFall Fall = EvoEndTell::Read(Sim);
	// The same story, counted again from the registry of lives.
	const FEvoLifeRegistry& Life = Sim.GetLifeRegistry();
	int32 Last = 0, Deaths = 0, Before = 0;
	for (int32 I = 0; I < Life.Num(); ++I)
	{
		if (Life.Died[I] >= Life.Died[Last]) { Last = I; }
		Deaths += Life.Died[I] > Fall.Start;
		Before += Life.Born[I] <= Fall.Start && Life.Died[I] > Fall.Start;
	}
	TestTrue(TEXT("La fin est lue"), Fall.IsValid() && Fall.Start < Fall.End);
	TestEqual(TEXT("Dernier vivant"), Fall.Animal, Life.Ids[Last]);
	TestEqual(TEXT("Morts depuis qu'ils étaient nombreux"), Fall.Deaths, Deaths);
	TestEqual(TEXT("Animaux ce jour-là"), Fall.High, Before);
	TestEqual(TEXT("Ce jour-là plus ceux nés depuis, contre les morts"), Fall.High + Fall.Births, Fall.Deaths);
	if (Fall.DeathsByCause.IsValidIndex(Fall.Worst)) { TestLessEqual(TEXT("Morts de la pire cause, contre toutes"), Fall.DeathsByCause[Fall.Worst], Fall.Deaths); }
	TestTrue(TEXT("Le dernier est nommé dans l'adieu"), EvoEndTell::Farewell(Sim, Fall).ToString().Contains(EvoNames::Of(Fall.Animal).ToString()));
	const TArray<FEvoFallStep> Steps = EvoEndTell::Steps(Sim, Fall);
	TestEqual(TEXT("Images pour le raconter"), Steps.Num(), 3);
	for (const FEvoFallStep& One : Steps) { TestFalse(FString::Printf(TEXT("Une image sans mots : « %s », « %s »"), *One.Title.ToString(), *One.Line.ToString()), One.Title.IsEmpty() || One.Line.IsEmpty()); }
	return TestEqual(TEXT("Le monde après cette lecture"), Sim.ComputeStateChecksum(), World);
}

#endif
