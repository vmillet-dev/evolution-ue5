// Evolution — what the game costs at two thousand animals: a step, a birth, a planet kept, and an image on the screen. The numbers go to
// Saved/Automation/Telemetry/Performances.csv, one line per measure, to be compared from one version to the next (Docs/PERFORMANCES.md). The engine writes
// that file as plain ASCII, separated by commas: no accent and no comma in the names that go there, those of the tests included.

#include "Tests/EvoTestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "ChartCreation.h"
#include "Core/EvoOptions.h"
#include "Engine/Engine.h"
#include "Game/EvoGameInstance.h"
#include "Planet/EvoSelectionComponent.h"
#include "UI/EvoJourneySubsystem.h"
#include "UI/EvoScreensComponent.h"
#include "Genetics/EvoGenomeConfig.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "Planet/EvoOrbitCameraPawn.h"
#include "Save/EvoPlanetSubsystem.h"
#include "Simulation/EvoHexGrid.h"
#include "Simulation/EvoLevelDefinition.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoSimulationDiagnostics.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Tests/AutomationCommon.h"

namespace
{
	/** Out of the usual selection: measures ask for a machine at rest. */
	constexpr EAutomationTestFlags MeasureFlags = EAutomationTestFlags::ClientContext | EAutomationTestFlags::PerfFilter;
	constexpr int32 MeasuredAnimals = 2000;
	/** The reference world: this seed, fifteen minutes on a fertile ground. */
	constexpr int32 MeasuredSeed = 8919;
	constexpr float MeasuredMinutes = 15.f;

	/** Grass that grows eight times faster, so that two thousand animals find enough to eat. */
	struct FFertileGround
	{
		FFertileGround() : Growth(IConsoleManager::Get().FindConsoleVariable(TEXT("evo.PlantGrowthScale"))), Before(Growth->GetFloat()) { Growth->Set(8.f, ECVF_SetByCode); }
		~FFertileGround() { Growth->Set(Before, ECVF_SetByCode); }
		IConsoleVariable* Growth;
		float Before;
	};

	/** Brings the planet back to that many animals, with founders of its first species spread over the green land. Gives how many were added. */
	int32 Fill(UEvoSimulation& Sim)
	{
		const int32 Missing = MeasuredAnimals - Sim.GetTotalPopulation(), Cells = Sim.GetNumCells();
		int32 Added = 0;
		for (int32 Cell = 0, Tries = 0; Added < Missing && Tries < 4 * Cells; ++Tries, Cell = (Cell + 97) % Cells)
		{
			if (Sim.GetAltitudes()[Cell] >= 0.f && Sim.GetBiomass()[Cell] >= 20.f) { Added += Sim.SpawnCreatures(0, Sim.GetAllSpecies()[0].FounderGenome, Cell, FMath::Min(4, Missing - Added), 1.f); }
		}
		return Added;
	}

	template <typename FNumber>
	double GetShare(TArray<FNumber> Values, double Share)
	{
		if (Values.IsEmpty()) { return 0.; }
		Values.Sort();
		return Values[FMath::Clamp(FMath::CeilToInt(Share * Values.Num()) - 1, 0, Values.Num() - 1)];
	}
	template <typename FNumber>
	double GetSum(const TArray<FNumber>& Values)
	{
		double Out = 0.;
		for (const FNumber One : Values) { Out += One; }
		return Out;
	}
}

// ------------------------------------------------------------------------------------------------ The simulation, without a screen

/** A step at two thousand animals, system by system. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvoStepCostTest, "Evolution.Performances.Pas", EAutomationTestFlags::EditorContext | MeasureFlags)

bool FEvoStepCostTest::RunTest(const FString&)
{
	SetTelemetryStorage(TEXT("Performances"));
	const FEvoTestProfile Profile;
	FEvoTestGame Game;
	UEvoSimulation& Sim = Game.Simulation();
	const FFertileGround Ground;
	Game.StartAlone(MeasuredSeed);
	Sim.RunFor(60.f * MeasuredMinutes);
	FEvoStepProfile Costs;
	for (int32 Second = 0; Second < 65; ++Second)
	{
		Fill(Sim);
		// The first seconds only warm the machine up.
		if (Second == 5) { Sim.SetStepProfile(&Costs); }
		Sim.RunFor(1.f);
	}
	Sim.SetStepProfile(nullptr);
	static const TCHAR* Names[] = { TEXT("Climat"), TEXT("Plantes"), TEXT("Nourritures"), TEXT("Arbres"), TEXT("Animaux"), TEXT("Experiences"), TEXT("Statistiques"), TEXT("Especes"), TEXT("Bilans"), TEXT("Champs"), TEXT("Pas entier") };
	static_assert(UE_ARRAY_COUNT(Names) == static_cast<int32>(EEvoStepSystem::Count));
	const int32 Steps = Costs.Population.Num();
	TestNearlyEqual(TEXT("Animaux en moyenne"), GetSum(Costs.Population) / FMath::Max(Steps, 1), double(MeasuredAnimals), 40.);
	for (int32 S = 0; S < UE_ARRAY_COUNT(Names); ++S)
	{
		// Slow systems do not run at each step: their cost is spread over all of them.
		AddTelemetryData({ { TEXT("Moyenne (ms par pas)"), GetSum(Costs.Samples[S]) / FMath::Max(Steps, 1) }, { TEXT("95 % sous (ms)"), GetShare(Costs.Samples[S], 0.95) }, { TEXT("Pire (ms)"), GetShare(Costs.Samples[S], 1.) } }, Names[S]);
	}
	const double Mean = GetSum(Costs.Samples[static_cast<int32>(EEvoStepSystem::Total)]) / FMath::Max(Steps, 1);
	AddInfo(FString::Printf(TEXT("%.3f ms par pas en moyenne"), Mean));
	// Reference: 0.70 ms on a Ryzen 7 9800X3D. Twice that is a regression, or a slower machine.
	return TestLessThan(TEXT("Pas entier (ms), contre le double de la référence"), Mean, 1.4);
}

/** The body of a newborn, worked out from its genome: paid once for each birth. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvoBirthCostTest, "Evolution.Performances.Naissance", EAutomationTestFlags::EditorContext | MeasureFlags)

bool FEvoBirthCostTest::RunTest(const FString&)
{
	SetTelemetryStorage(TEXT("Performances"));
	const FEvoTestProfile Profile;
	FEvoTestGame Game;
	Game.StartAlone(MeasuredSeed);
	const UEvoSimulation& Sim = Game.Simulation();
	const UEvoGenomeConfig& Genes = *Sim.GetGenomeConfig();
	FRandomStream Draw(7);
	TArray<FEvoGenome> Genomes;
	for (int32 I = 0; I < 256; ++I)
	{
		FEvoGenome& One = Genomes.Add_GetRef(Genes.MakeDefaultGenome());
		for (int32 Gene = 0; Gene < Genes.NumGenes(); ++Gene) { One.Set(Gene, Draw.FRand()); }
		for (int32 Module = 0; Module < Genes.NumModules(); ++Module) { One.SetModule(Module, Draw.RandRange(Genes.Modules[Module].MinLevel, Genes.Modules[Module].MaxLevel)); }
	}
	constexpr int32 Births = 20000;
	double Burn = 0.;
	const double Start = FPlatformTime::Seconds();
	for (int32 I = 0; I < Births; ++I) { Burn += Sim.ComputePhenotype(Genomes[I % Genomes.Num()], 0).BaseBurn; }
	const double Each = (FPlatformTime::Seconds() - Start) * 1.e6 / Births;
	TestGreaterThan(TEXT("Énergie dépensée par ces corps"), Burn, 0.);
	AddTelemetryData(TEXT("Microsecondes"), Each, TEXT("Du genome au corps"));
	AddInfo(FString::Printf(TEXT("%.2f µs par naissance"), Each));
	return TestLessThan(TEXT("Temps par naissance (µs)"), Each, 20.);
}

/** A full planet: opened, held in memory, kept while the game goes on. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvoPlanetCostTest, "Evolution.Performances.Planete", EAutomationTestFlags::EditorContext | MeasureFlags)

bool FEvoPlanetCostTest::RunTest(const FString&)
{
	SetTelemetryStorage(TEXT("Performances"));
	const FEvoTestProfile Profile;
	FEvoTestGame Game;
	UEvoSimulation& Sim = Game.Simulation();
	UEvoPlanetSubsystem& Planets = Game.Planets();
	const FFertileGround Ground;
	const auto Since = [](double Start) { return 1000. * (FPlatformTime::Seconds() - Start); };
	double Start = FPlatformTime::Seconds();
	Game.Start(EvoTest::Sandbox, MeasuredSeed);
	const double Opened = Since(Start);
	Sim.RunFor(60.f * MeasuredMinutes);
	Fill(Sim);
	TArray<double> Holds, Writes;
	for (int32 I = 0; I < 5; ++I)
	{
		// The game stops for the copy only: the file is written on another thread.
		Start = FPlatformTime::Seconds();
		TestTrue(TEXT("Le moment est gardé"), Planets.Keep(Game.GetWorld(), EEvoMomentKind::Kept));
		Holds.Add(Since(Start));
		Planets.Settle();
		Writes.Add(Since(Start));
		Sim.RunFor(1.f);
	}
	const FEvoPlanetEntry& Planet = *Planets.GetCurrent();
	const double File = IFileManager::Get().FileSize(*Planets.GetPath(Planet.Id, Planet.GetNewest()->Number)) / 1048576., Living = double(sizeof(FEvoCreature)) * Sim.GetCreatures().Max() / 1048576., Hold = GetShare(Holds, 0.5), Longest = GetShare(Holds, 1.);
	AddTelemetryData({ { TEXT("Ouvrir (ms)"), Opened }, { TEXT("Garder : le jeu retenu (ms)"), Hold }, { TEXT("Garder : le jeu retenu au pire (ms)"), Longest }, { TEXT("Garder : jusqu'au disque (ms)"), GetShare(Writes, 0.5) }, { TEXT("Fichier (Mo)"), File }, { TEXT("Un animal (octets)"), double(sizeof(FEvoCreature)) }, { TEXT("Les vivants (Mo)"), Living } }, TEXT("Planete pleine"));
	AddInfo(FString::Printf(TEXT("Ouverte en %.0f ms ; un moment retient le jeu %.1f ms (au pire %.1f), est sur le disque en %.0f ms et pèse %.1f Mo ; un animal fait %d octets"), Opened, Hold, Longest, GetShare(Writes, 0.5), File, int32(sizeof(FEvoCreature))));
	TestLessThan(TEXT("Ouvrir une planète, sans son décor (ms)"), Opened, 1000.);
	// The worst one, which is the first of a session: the player sees it.
	TestLessThan(TEXT("Temps pendant lequel garder un moment retient le jeu, au pire (ms)"), Longest, 50.);
	// All the animals pass through the caches of the processor at each step.
	TestLessEqual(TEXT("Un animal en mémoire (octets)"), int32(sizeof(FEvoCreature)), 1600);
	return TestTrue(TEXT("Le fichier d'un moment n'est ni vide ni plus gros que 16 Mo"), File > 0. && File < 16.);
}

// ------------------------------------------------------------------------------------------------ The images, in the game itself

namespace
{
	/** Every frame as the engine times it. */
	class FEvoFrames final : public IPerformanceDataConsumer
	{
	public:
		virtual void StartCharting() override { All.Reset(); }
		virtual void ProcessFrame(const FFrameData& Frame) override { All.Add(Frame); }
		virtual void StopCharting() override {}
		TArray<FFrameData> All;
	};

	struct FEvoView { const TCHAR* Name; float Altitude, Latitude, Longitude; EEvoTimeSpeed Speed; };
	const FEvoView MeasuredViews[] = {
		{ TEXT("Orbite x1"), 2.2f, 20.f, 40.f, EEvoTimeSpeed::Normal }, { TEXT("Mi-hauteur x1"), 0.6f, 20.f, 40.f, EEvoTimeSpeed::Normal }, { TEXT("Sol x1"), 0.06f, 10.f, -150.f, EEvoTimeSpeed::Normal },
		{ TEXT("Orbite x100"), 2.2f, 20.f, 40.f, EEvoTimeSpeed::VeryFast }, { TEXT("Mi-hauteur x100"), 0.6f, 20.f, 40.f, EEvoTimeSpeed::VeryFast }, { TEXT("Sol x100"), 0.06f, 10.f, -150.f, EEvoTimeSpeed::VeryFast } };

	/**
	 * One planet of two thousand animals, looked at from each view in turn. Asked at each frame until it says it is over. It plays as the player of a space
	 * that belongs to nobody (EvoTest::FindExposedData): the game is already open, a test profile would come too late.
	 */
	struct FEvoShooting
	{
		static constexpr float WarmUp = 3.f, Length = 4.f;

		FAutomationTestBase& Test;
		UEvoGameInstance& Game;
		const FEvoApplicationState StateBefore;
		FFertileGround Ground;
		TSharedRef<FEvoFrames> Frames = MakeShared<FEvoFrames>();
		const double Opened = FPlatformTime::Seconds();
		bool bReady = false, bCounting = false;
		int32 View = 0, Steps = 0;
		float Clock = 0.f, NextFill = 0.f;
		double Simulated = 0., Worked = 0.;
		/** Frames of the list spent adding animals: not those of a game. */
		TSet<int32> Skipped;
		/** Animals alive at each of the other frames: a view with fewer of them would look faster. */
		TArray<int32> Living;

		FEvoShooting(FAutomationTestBase& InTest, UEvoGameInstance& InGame) : Test(InTest), Game(InGame)
		{
			// The options of the first day, whoever played before in this process, and as many images as the machine can draw.
			UEvoOptions& Options = UEvoOptions::Get();
			Options.SetToDefaults();
			Options.SetFrames(0);
			Options.Change([](FEvoOptionValues& Values) { Values.bStopTime = false; });
			// No landmark is written in the middle of a measure.
			Game.GetSubsystem<UEvoPlanetSubsystem>()->bLandmarks = false;

			FEvoGameSetup Setup;
			Setup.Seed = MeasuredSeed;
			Setup.bFreeEvolution = true;
			Game.GetSubsystem<UEvoJourneySubsystem>()->StartGame(EvoTest::FindLevel(EvoTest::Sandbox), Setup);
		}
		~FEvoShooting()
		{
			GEngine->RemovePerformanceDataConsumer(Frames);
			Game.GetSubsystem<UEvoPlanetSubsystem>()->bLandmarks = true;
			StateBefore.Restore();
			Game.ReturnToMainMenu();
		}

		bool Advance()
		{
			UWorld* World = Game.GetWorld();
			const UEvoSelectionComponent* Eyes = UEvoSelectionComponent::Get(World);
			const UEvoScreensComponent* Screens = UEvoScreensComponent::Get(World);
			AEvoOrbitCameraPawn* Camera = Eyes ? Eyes->GetCamera() : nullptr;
			UEvoSimulation* Sim = UEvoSimulation::Get(World);
			const bool bThere = Camera && Screens && Screens->GetHUD() && Sim && Sim->IsRunning() && !Game.GetSubsystem<UEvoJourneySubsystem>()->IsTravelling();
			if (!bThere)
			{
				if (FPlatformTime::Seconds() - Opened < 60.) { return false; }
				Test.AddError(TEXT("La planète ne s'ouvre pas en une minute"));
				return true;
			}
			UEvoSimulationSubsystem& Time = *UEvoSimulationSubsystem::Get(Sim);
			if (!bReady)
			{
				bReady = true;
				Time.SetTimeSpeed(EEvoTimeSpeed::Paused);
				Sim->RunFor(60.f * MeasuredMinutes);
				Point(*Camera, Time, *Sim);
				return false;
			}
			// A frame that prepared the world is no part of the warm-up.
			Clock += FMath::Min(float(FApp::GetDeltaTime()), 0.1f);
			const float Every = MeasuredViews[View].Speed == EEvoTimeSpeed::VeryFast ? 0.1f : 1.f;
			const bool bFilled = Clock >= NextFill && Fill(*Sim) > 0;
			if (Clock >= NextFill) { NextFill = Clock + Every; }
			if (!bCounting && Clock >= WarmUp)
			{
				bCounting = true;
				Skipped.Reset();
				Living.Reset();
				Steps = 0;
				Simulated = Worked = 0.;
				GEngine->AddPerformanceDataConsumer(Frames);
				return false;
			}
			if (!bCounting) { return false; }
			// This frame is handed out at its end.
			if (bFilled)
			{
				Skipped.Add(Frames->All.Num());
			}
			else
			{
				Steps += Time.GetLastTickSteps();
				Worked += Time.GetLastTickMs();
				Living.Add(Sim->GetTotalPopulation());
			}
			if (Clock < WarmUp + Length) { return false; }
			Tell(*Sim);
			GEngine->RemovePerformanceDataConsumer(Frames);
			if (++View == UE_ARRAY_COUNT(MeasuredViews)) { return true; }
			Point(*Camera, Time, *Sim);
			return false;
		}

	private:
		void Point(AEvoOrbitCameraPawn& Camera, UEvoSimulationSubsystem& Time, UEvoSimulation& Sim)
		{
			const FEvoView& One = MeasuredViews[View];
			const float Lat = FMath::DegreesToRadians(One.Latitude), Lon = FMath::DegreesToRadians(One.Longitude);
			Camera.JumpTo(FVector(FMath::Cos(Lat) * FMath::Cos(Lon), FMath::Cos(Lat) * FMath::Sin(Lon), FMath::Sin(Lat)), One.Altitude);
			Time.SetTimeSpeed(One.Speed);
			Fill(Sim);
			Clock = NextFill = 0.f;
			bCounting = false;
		}
		void Tell(const UEvoSimulation& Sim)
		{
			TArray<double> Whole, Main, Drawing, Card;
			for (int32 I = 0; I < Frames->All.Num(); ++I)
			{
				if (Skipped.Contains(I)) { continue; }
				const IPerformanceDataConsumer::FFrameData& One = Frames->All[I];
				Whole.Add(1000. * One.TrueDeltaSeconds);
				Main.Add(1000. * One.GameThreadTimeSeconds);
				Drawing.Add(1000. * One.RenderThreadTimeSeconds);
				Card.Add(1000. * One.GPUTimeSeconds);
			}
			const FString Name = MeasuredViews[View].Name;
			if (!Test.TestGreaterThan(Name + TEXT(" : images comptées"), Whole.Num(), 60)) { return; }
			// A measure made with another number of animals is no measure: it is refused, and not written down with the others.
			const double Animals = GetSum(Living) / Living.Num(), Fewest = GetShare(Living, 0.);
			if (!Test.TestNearlyEqual(Name + TEXT(" : animaux en moyenne"), Animals, double(MeasuredAnimals), 0.02 * MeasuredAnimals)
				|| !Test.TestGreaterEqual(Name + TEXT(" : animaux au moins"), Fewest, 0.95 * MeasuredAnimals))
			{
				return;
			}
			const double Seconds = GetSum(Whole) / 1000., Mean = 1000. * Seconds / Whole.Num(), Reached = Steps * Sim.GetStepDuration() / Seconds;
			Test.AddTelemetryData({ { TEXT("Image moyenne (ms)"), Mean }, { TEXT("95 % sous (ms)"), GetShare(Whole, 0.95) }, { TEXT("99 % sous (ms)"), GetShare(Whole, 0.99) }, { TEXT("Pire (ms)"), GetShare(Whole, 1.) }, { TEXT("Fil du jeu (ms)"), GetShare(Main, 0.5) },
				{ TEXT("Fil du rendu (ms)"), GetShare(Drawing, 0.5) }, { TEXT("Carte graphique (ms)"), GetShare(Card, 0.5) }, { TEXT("Un pas (ms)"), Steps ? Worked / Steps : 0. }, { TEXT("Vitesse atteinte"), Reached }, { TEXT("Animaux en moyenne"), Animals }, { TEXT("Animaux au moins"), Fewest } }, Name);
			Test.AddInfo(FString::Printf(TEXT("%s : %.0f images par seconde (%.2f ms), 95 %% sous %.2f ms, 99 %% sous %.2f ms, temps x%.0f, un pas %.2f ms, %.0f animaux en moyenne, %.0f au moins"), *Name, 1000. / Mean, Mean, GetShare(Whole, 0.95), GetShare(Whole, 0.99), Reached,
				Steps ? Worked / Steps : 0., Animals, Fewest));
			// The goal of the game, on the machine of reference: 144 images a second on average.
			Test.TestLessThan(Name + TEXT(" : image moyenne (ms)"), Mean, 1000. / 144.);
		}
	};
}

/** Needs the game and its window, on a space of its own: "-game -UserDir=<empty folder>" on the command line (Docs/TESTS.md#ligne). Anywhere else it refuses to start. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvoFrameTest, "Evolution.Performances.Images", MeasureFlags | EAutomationTestFlags::NonNullRHI)

bool FEvoFrameTest::RunTest(const FString&)
{
	UWorld* World = AutomationCommon::GetAnyGameWorld();
	UEvoGameInstance* Game = World ? World->GetGameInstance<UEvoGameInstance>() : nullptr;
	if (!TestNotNull(TEXT("La partie ouverte"), Game)) { return false; }
	// Before anything is played, changed or written.
	const FString Exposed = EvoTest::FindExposedData(*Game);
	if (!Exposed.IsEmpty())
	{
		AddError(FString::Printf(TEXT("La mesure ne commence pas : %s"), *Exposed));
		return false;
	}
	SetTelemetryStorage(TEXT("Performances"));
	const TSharedRef<FEvoShooting> Shooting = MakeShared<FEvoShooting>(*this, *Game);
	AddCommand(new FFunctionLatentCommand([Shooting]() { return Shooting->Advance(); }));
	return true;
}

#endif
