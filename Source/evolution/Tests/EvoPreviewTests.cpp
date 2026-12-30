// Evolution — the planet painted before the game is the planet of the game: same world, same map, point by point.

#include "Tests/EvoTestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Algo/Find.h"
#include "Engine/World.h"
#include "HAL/PlatformProcess.h"
#include "Planet/EvoGlobePainter.h"
#include "Planet/EvoPlanet.h"
#include "Planet/EvoPlanetPreview.h"
#include "Planet/EvoPlanetSliders.h"
#include "Simulation/EvoLevelDefinition.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "UObject/StrongObjectPtr.h"

/** Without a graphics card nothing is painted: the engine leaves this test out. */
IMPLEMENT_COMPLEX_AUTOMATION_TEST(FEvoPreviewTest, "Evolution.Gameplay.Apercu", EvoTest::Quick | EAutomationTestFlags::NonNullRHI)

namespace
{
	struct FPreviewShape { const TCHAR* Name; FEvoPlanetSliders Sliders; int32 Seed; };
	const FPreviewShape PreviewShapes[] = { { TEXT("Seche et haute"), { 0.2f, 0.75f, 1.f }, 64352 }, { TEXT("Ocean gele"), { 0.92f, 0.f, 0.5f }, 8919 }, { TEXT("Plate"), { 0.5f, 0.5f, 0.f }, 1000 } };
	const TCHAR* PreviewUntouched = TEXT("Intacte");
	const TCHAR* PreviewFromModel = TEXT("Modele");
}

void FEvoPreviewTest::GetTests(TArray<FString>& OutNames, TArray<FString>& OutCommands) const
{
	TArray<FString> All = { PreviewUntouched, PreviewFromModel };
	for (const FPreviewShape& One : PreviewShapes) { All.Add(One.Name); }
	for (const FEvoStartWorld& One : EvoTest::FindLevel(EvoTest::Sandbox)->Starts) { All.Add(One.Id.ToString()); }
	OutNames.Append(All);
	OutCommands.Append(All);
}

bool FEvoPreviewTest::RunTest(const FString& Case)
{
	const FEvoTestProfile Profile;
	FEvoTestGame Game;
	UEvoSimulation& Sim = Game.Simulation();
	UEvoLevelDefinition* Sandbox = EvoTest::FindLevel(EvoTest::Sandbox);

	FEvoGameSetup Setup;
	Setup.Seed = 777;
	FEvoPlanetModel Model;
	if (const FPreviewShape* Shape = Algo::FindByPredicate(PreviewShapes, [&Case](const FPreviewShape& One) { return Case == One.Name; }))
	{
		Setup.Seed = Shape->Seed;
		Setup.bOwnPlanet = Shape->Sliders.Apply(Sandbox->Planet, Setup.Planet);
	}
	else if (Case == PreviewFromModel)
	{
		// A relief worked by hand first: its model is what the menu shows too.
		Game.Start(EvoTest::Sandbox, 4242);
		for (int32 Cell = 0; Cell < Sim.GetNumCells(); Cell += 7) { Sim.ChangeAltitude({ Cell }, { 1.f }, 0.35f); }
		Sim.CapturePlanet(Model);
	}
	else if (Case != PreviewUntouched) { Setup.World = FName(*Case); }
	const FEvoPlanetModel* From = Case == PreviewFromModel ? &Model : nullptr;

	UClass* PlanetClass = LoadClass<AEvoPlanet>(nullptr, TEXT("/Game/Blueprints/BP_Planet.BP_Planet_C"));
	AEvoPlanet* Planet = PlanetClass ? Game.GetWorld()->SpawnActor<AEvoPlanet>(PlanetClass) : nullptr;
	if (!TestNotNull(TEXT("La planète du jeu"), Planet)) { return false; }

	// What the page shows, then the game itself without its animals.
	const TStrongObjectPtr<UEvoPlanetPreview> Preview(NewObject<UEvoPlanetPreview>());
	Preview->Ask(Sandbox, Setup, From);
	Setup.bWithLife = false;
	Game.Start(Sandbox, Setup, From);
	Game.Clock().SetTimeSpeed(EEvoTimeSpeed::Paused);
	for (int32 Tries = 0; Tries < 2000 && (Tries < 12 || !Preview->IsSettled()); ++Tries)
	{
		Preview->Update(Planet);
		Game.Frame();
		FPlatformProcess::Sleep(0.002f);
	}
	const UEvoSimulation* Shown = Preview->GetShown();
	if (!TestTrue(TEXT("L'aperçu est peint"), Shown && Preview->IsSettled())) { return false; }
	TestEqual(TEXT("Monde de l'aperçu"), Shown->ComputeStateChecksum(), Sim.ComputeStateChecksum());
	TestEqual(TEXT("Champs de l'aperçu"), Shown->ComputeFieldChecksum(), Sim.ComputeFieldChecksum());

	TArray<FColor> Before, Now;
	FEvoGlobePainter First(1024), Second(1024);
	First.StartFrom(*Shown, *Planet, Preview->Woods);
	Second.Start(*Planet, Preview->Woods);
	while (First.IsBusy() || Second.IsBusy())
	{
		First.Collect(Before);
		Second.Collect(Now);
		FPlatformProcess::Sleep(0.001f);
	}
	if (!TestTrue(TEXT("Les deux cartes ont la même taille"), Before.Num() == 1024 * 512 && Now.Num() == Before.Num())) { return false; }
	int32 Different = 0, Worst = 0;
	for (int32 I = 0; I < Before.Num(); ++I)
	{
		const int32 Gap = FMath::Max(FMath::Max(FMath::Abs(Before[I].R - Now[I].R), FMath::Abs(Before[I].G - Now[I].G)), FMath::Max(FMath::Abs(Before[I].B - Now[I].B), FMath::Abs(Before[I].A - Now[I].A)));
		Different += Gap > 0;
		Worst = FMath::Max(Worst, Gap);
	}
	TestLessEqual(FString::Printf(TEXT("Plus grand écart de couleur ou de hauteur, sur 255 (%d points diffèrent)"), Different), Worst, 1);
	return true;
}

#endif
