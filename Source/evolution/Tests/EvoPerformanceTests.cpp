// Evolution — what the game costs at two thousand animals: a step, a birth, a planet kept, and an image on the screen. The numbers go to
// Saved/Automation/Telemetry/Performances.csv, one line per measure, to be compared from one version to the next (Docs/PERFORMANCES.md). The engine writes
// that file as plain ASCII, separated by commas: no accent and no comma in the names that go there, those of the tests included.

#include "Tests/EvoTestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Algo/MaxElement.h"
#include "AssetCompilingManager.h"
#include "AssetRegistry/AssetData.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "ChartCreation.h"
#include "Core/EvoOptions.h"
#include "Creatures/EvoCreatureRendererComponent.h"
#include "Engine/Engine.h"
#include "Game/EvoGameInstance.h"
#include "Genetics/EvoGenomeConfig.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "Misc/PackageName.h"
#include "Planet/EvoFloraSet.h"
#include "Planet/EvoOrbitCameraPawn.h"
#include "Planet/EvoPlanet.h"
#include "Planet/EvoSelectionComponent.h"
#include "Planet/EvoVegetationComponent.h"
#include "Save/EvoPlanetSubsystem.h"
#include "Simulation/EvoHexGrid.h"
#include "Simulation/EvoLevelDefinition.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoSimulationDiagnostics.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Tests/AutomationCommon.h"
#include "UI/EvoJourneySubsystem.h"
#include "UI/EvoScreensComponent.h"
#include "UObject/StrongObjectPtr.h"

namespace
{
	/** Out of the usual selection: measures ask for a machine at rest. */
	constexpr EAutomationTestFlags MeasureFlags = EAutomationTestFlags::ClientContext | EAutomationTestFlags::PerfFilter;
	constexpr int32 MeasuredAnimals = 2000;
	/** The reference world: this seed, fifteen minutes on a fertile ground. */
	constexpr int32 MeasuredSeed = 8919;
	constexpr float MeasuredMinutes = 15.f;

	/** Grass that grows eight times faster, so that two thousand animals find enough to eat. */
	void MakeGroundFertile()
	{
		// The surrounding application state restores both value and priority.
		IConsoleManager::Get().FindConsoleVariable(TEXT("evo.PlantGrowthScale"))->Set(8.f, ECVF_SetByCode);
	}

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
	MakeGroundFertile();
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
	MakeGroundFertile();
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

	/** Pace: metres per second the camera travels over the land, as a player who looks around. What it uncovers has to be drawn anew: shadows, carpet of grass. */
	struct FEvoView { const TCHAR* Name; float Altitude, Latitude, Longitude; EEvoTimeSpeed Speed; float Pace = 0.f; };
	const FEvoView MeasuredViews[] = {
		{ TEXT("Orbite x1"), 2.2f, 20.f, 40.f, EEvoTimeSpeed::Normal }, { TEXT("Mi-hauteur x1"), 0.6f, 20.f, 40.f, EEvoTimeSpeed::Normal }, { TEXT("Sol x1"), 0.06f, 10.f, -150.f, EEvoTimeSpeed::Normal },
		{ TEXT("Orbite x100"), 2.2f, 20.f, 40.f, EEvoTimeSpeed::VeryFast }, { TEXT("Mi-hauteur x100"), 0.6f, 20.f, 40.f, EEvoTimeSpeed::VeryFast }, { TEXT("Sol x100"), 0.06f, 10.f, -150.f, EEvoTimeSpeed::VeryFast } };

	/** Where a shot looks: the place of its view, the cell that holds the most animals, or the heart of the widest forest or plain. */
	enum class EEvoSubject : uint8 { Place, Herd, Wood, Meadow };

	/** A view, and what is changed in the drawing before it is measured. */
	struct FEvoShot
	{
		FString Name;
		FEvoView View;
		TFunction<void(const AEvoPlanet&)> Prepare;
		EEvoSubject Subject = EEvoSubject::Place;
		/** The planet is at its greenest (MakeGreen). */
		bool bGreen = false;
	};

	int32 FindSubject(const UEvoSimulation& Sim, EEvoSubject Subject)
	{
		TArray<float> Weights;
		TArray<int32> Around;
		TArray<float> Shares;
		const uint8 Biome = static_cast<uint8>(Subject == EEvoSubject::Wood ? EEvoBiome::Forest : EEvoBiome::Plain);
		for (int32 Cell = 0; Cell < Sim.GetNumCells(); ++Cell)
		{
			float& Weight = Weights.Add_GetRef(Subject == EEvoSubject::Herd ? Sim.GetCreatureCounts()[Cell] : 0.f);
			if (Subject == EEvoSubject::Herd || Sim.GetBiomes()[Cell] != Biome)
			{
				continue;
			}
			// As much of its kind around it as there can be, and little water.
			Sim.GetGrid().GatherCellsInRadius(Cell, 3.5f, Around, Shares);
			for (const int32 Near : Around)
			{
				Weight += Sim.GetBiomes()[Near] == Biome ? 1.f : Sim.GetAltitudes()[Near] < 0.f ? -0.6f : 0.f;
			}
		}
		return int32(Algo::MaxElement(Weights) - Weights.GetData());
	}

	/**
	 * All the grass the land can bear, every wood at its thickest and a wide forest around the heart of one, as the hand of a player could make them. Two thousand
	 * animals leave neither grass nor thick woods: on their planet, plants would seem to cost nothing.
	 */
	void MakeGreen(UEvoSimulation& Sim, int32 Heart)
	{
		TArray<int32> Land, Woods;
		TArray<float> Weights;
		Sim.GetGrid().GatherCellsInRadius(Heart, 8.f, Woods, Weights);
		for (int32 Cell = 0; Cell < Sim.GetNumCells(); ++Cell)
		{
			Land.Add(Cell);
			if (Sim.GetTreeCover()[Cell] > 0.2f)
			{
				Woods.Add(Cell);
			}
		}
		Sim.AddBiomass(Land, {}, 1.f);
		Sim.GrowTrees(Woods, {}, 1.f, 1.f);
	}

	/**
	 * One planet of two thousand animals, each shot in turn. Asked at each frame until it says it is over. It plays as the player of a space that belongs to
	 * nobody (EvoTest::FindExposedData): the game is already open, a test profile would come too late.
	 */
	struct FEvoShooting
	{
		static constexpr float WarmUp = 3.f, Length = 4.f;

		FAutomationTestBase& Test;
		UEvoGameInstance& Game;
		const TArray<FEvoShot> Shots;
		/** What is measured is the game as it is played, held to its goal; or a trial, told and compared only. */
		const bool bGoal;
		const FEvoApplicationState StateBefore;
		const bool bLandmarksBefore = Game.GetSubsystem<UEvoPlanetSubsystem>()->bLandmarks;
		TSharedRef<FEvoFrames> Frames = MakeShared<FEvoFrames>();
		const double Opened = FPlatformTime::Seconds();
		bool bReady = false, bCounting = false;
		int32 Shot = 0, Steps = 0;
		/** The forest and the plain of the shots: the same ones to the end. */
		TMap<EEvoSubject, int32> Lands;
		float Clock = 0.f, NextFill = 0.f;
		/** Where the camera is, and the axis it travels around. */
		FVector Looked = FVector::UpVector, Axis = FVector::ZeroVector;
		double Simulated = 0., Worked = 0.;
		/** Frames of the list spent adding animals: not those of a game. */
		TSet<int32> Skipped;
		/** Animals alive at each of the other frames: a view with fewer of them would look faster. */
		TArray<int32> Living;

		FEvoShooting(FAutomationTestBase& InTest, UEvoGameInstance& InGame, TArray<FEvoShot> InShots, bool bInGoal) : Test(InTest), Game(InGame), Shots(MoveTemp(InShots)), bGoal(bInGoal)
		{
			// The options of the first day, whoever played before in this process, and as many images as the machine can draw.
			MakeGroundFertile();
			UEvoOptions::Get().ApplyForMeasurement();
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
			Game.GetSubsystem<UEvoPlanetSubsystem>()->bLandmarks = bLandmarksBefore;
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
				Point(*Camera, *Eyes->GetPlanet(), Time, *Sim);
				return false;
			}
			// A frame that prepared the world is no part of the warm-up.
			const float Delta = FMath::Min(float(FApp::GetDeltaTime()), 0.1f);
			Clock += Delta;
			if (const FEvoView& View = Shots[Shot].View; View.Pace > 0.f)
			{
				// Around the place, and back after a turn of eight seconds: the same way for every shot.
				const float Way = FMath::Cos(2.f * UE_PI * Clock / 8.f);
				Looked = Looked.RotateAngleAxisRad(Way * Delta * 100.f * View.Pace / Eyes->GetPlanet()->PlanetRadius, Axis);
				Camera->JumpTo(Looked, View.Altitude);
			}
			const float Every = Shots[Shot].View.Speed == EEvoTimeSpeed::VeryFast ? 0.1f : 1.f;
			const bool bFilled = Clock >= NextFill && Fill(*Sim) > 0;
			if (Clock >= NextFill) { NextFill = Clock + Every; }
			if (!bCounting && Clock >= WarmUp)
			{
				// A look seen for the first time asks for its shaders and its models: they are ready before anything is counted.
				if (FAssetCompilingManager::Get().GetNumRemainingAssets() > 0)
				{
					FAssetCompilingManager::Get().FinishAllCompilation();
					Clock = NextFill = 0.f;
					return false;
				}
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
			if (++Shot == Shots.Num()) { return true; }
			Point(*Camera, *Eyes->GetPlanet(), Time, *Sim);
			return false;
		}

	private:
		int32 GetSubject(const UEvoSimulation& Sim, EEvoSubject Subject)
		{
			if (Subject == EEvoSubject::Herd)
			{
				return FindSubject(Sim, Subject);
			}
			const int32* Known = Lands.Find(Subject);
			return Known ? *Known : Lands.Add(Subject, FindSubject(Sim, Subject));
		}
		void Point(AEvoOrbitCameraPawn& Camera, const AEvoPlanet& Planet, UEvoSimulationSubsystem& Time, UEvoSimulation& Sim)
		{
			const FEvoView& One = Shots[Shot].View;
			if (Shots[Shot].Prepare)
			{
				Shots[Shot].Prepare(Planet);
			}
			if (Shots[Shot].bGreen)
			{
				// Both are chosen before the planet turns green.
				GetSubject(Sim, EEvoSubject::Meadow);
				MakeGreen(Sim, GetSubject(Sim, EEvoSubject::Wood));
			}
			Fill(Sim);
			const float Lat = FMath::DegreesToRadians(One.Latitude), Lon = FMath::DegreesToRadians(One.Longitude);
			FVector Place(FMath::Cos(Lat) * FMath::Cos(Lon), FMath::Cos(Lat) * FMath::Sin(Lon), FMath::Sin(Lat));
			if (Shots[Shot].Subject != EEvoSubject::Place) { Place = FVector(Sim.GetGrid().GetCellCenter(GetSubject(Sim, Shots[Shot].Subject))); }
			Camera.JumpTo(Place, One.Altitude);
			Looked = Place;
			Axis = FVector::CrossProduct(Place, FVector::UpVector).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
			Time.SetTimeSpeed(One.Speed);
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
			const FString& Name = Shots[Shot].Name;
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
			if (bGoal) { Test.TestLessThan(Name + TEXT(" : image moyenne (ms)"), Mean, 1000. / 144.); }
		}
	};

	/** Opens the planet of the measures in the game that runs, and takes these shots one after the other. Nothing starts where something of a player could be lost. */
	bool Shoot(FAutomationTestBase& Test, TArray<FEvoShot> Shots, bool bGoal)
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		UEvoGameInstance* Game = World ? World->GetGameInstance<UEvoGameInstance>() : nullptr;
		if (!Test.TestNotNull(TEXT("La partie ouverte"), Game)) { return false; }
		// Before anything is played, changed or written.
		const FString Exposed = EvoTest::FindExposedData(*Game);
		if (!Exposed.IsEmpty())
		{
			Test.AddError(FString::Printf(TEXT("La mesure ne commence pas : %s"), *Exposed));
			return false;
		}
		Test.SetTelemetryStorage(TEXT("Performances"));
		const TSharedRef<FEvoShooting> Shooting = MakeShared<FEvoShooting>(Test, *Game, MoveTemp(Shots), bGoal);
		Test.AddCommand(new FFunctionLatentCommand([Shooting]() { return Shooting->Advance(); }));
		return true;
	}
}

/** Needs the game and its window, on a space of its own: "-game -UserDir=<empty folder>" on the command line (Docs/TESTS.md#ligne). Anywhere else it refuses to start. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvoFrameTest, "Evolution.Performances.Images", MeasureFlags | EAutomationTestFlags::NonNullRHI)

bool FEvoFrameTest::RunTest(const FString&)
{
	TArray<FEvoShot> Shots;
	for (const FEvoView& View : MeasuredViews) { Shots.Add({ View.Name, View, nullptr }); }
	return Shoot(*this, MoveTemp(Shots), true);
}

/** The plants of the 3D overhaul beside those of the game, on the same planet at its greenest (Docs/Art/UNIVERS.md, section 8): every flora set of /Game/Foliage, one
 *  after the other. Those of the game come first and last: the gap between the two is the noise of the measure. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvoFoliageCostTest, "Evolution.Performances.Arbres", MeasureFlags | EAutomationTestFlags::NonNullRHI)

bool FEvoFoliageCostTest::RunTest(const FString&)
{
	TArray<FAssetData> Sets;
	IAssetRegistry::GetChecked().GetAssetsByPath(TEXT("/Game/Foliage"), Sets);
	Sets.RemoveAll([](const FAssetData& One) { return One.AssetClassPath != UEvoFloraSet::StaticClass()->GetClassPathName(); });
	if (!TestGreaterThan(TEXT("Flores à comparer dans /Game/Foliage"), Sets.Num(), 0)) { return false; }
	Sets.Sort([](const FAssetData& A, const FAssetData& B) { return A.AssetName.LexicalLess(B.AssetName); });
	// The planet, a forest from mid altitude then among its crowns, a meadow from as high as its carpet of grass is sown, then close to the ground; and a camera
	// that travels over both.
	struct FPlace { FEvoView View; EEvoSubject Subject; };
	const FPlace Places[] = {
		{ { TEXT("Planete x1"), 2.2f, 0.f, 0.f, EEvoTimeSpeed::Normal }, EEvoSubject::Wood }, { { TEXT("Foret a mi-hauteur x1"), 0.6f, 0.f, 0.f, EEvoTimeSpeed::Normal }, EEvoSubject::Wood },
		{ { TEXT("Foret de pres x1"), 0.1f, 0.f, 0.f, EEvoTimeSpeed::Normal }, EEvoSubject::Wood }, { { TEXT("Prairie a mi-hauteur x1"), 0.3f, 0.f, 0.f, EEvoTimeSpeed::Normal }, EEvoSubject::Meadow },
		{ { TEXT("Prairie de pres x1"), 0.06f, 0.f, 0.f, EEvoTimeSpeed::Normal }, EEvoSubject::Meadow },
		{ { TEXT("Foret en mouvement x1"), 0.2f, 0.f, 0.f, EEvoTimeSpeed::Normal, 12.f }, EEvoSubject::Wood }, { { TEXT("Prairie en mouvement x1"), 0.1f, 0.f, 0.f, EEvoTimeSpeed::Normal, 6.f }, EEvoSubject::Meadow } };
	struct FFlora { FString Name; TStrongObjectPtr<UEvoFloraSet> Set; };
	TArray<FFlora> Floras = { { TEXT("Jeu"), {} } };
	for (const FAssetData& One : Sets)
	{
		const FFlora& Flora = Floras.Add_GetRef({ One.AssetName.ToString().RightChop(FString(TEXT("DA_Flora")).Len()), TStrongObjectPtr<UEvoFloraSet>(Cast<UEvoFloraSet>(One.GetAsset())) });
		if (!TestNotNull(FString::Printf(TEXT("La flore %s"), *Flora.Name), Flora.Set.Get())) { return false; }
	}
	// View by view, all of them in each, there and back: two that are compared are only seconds apart, before the herds have gone elsewhere, and none always comes
	// first. How far apart the two passages of the same one are tells the noise.
	TArray<FEvoShot> Shots;
	for (const FPlace& Place : Places)
	{
		for (int32 I = 0; I < 2 * Floras.Num(); ++I)
		{
			const bool bBack = I >= Floras.Num();
			const FFlora& Flora = Floras[bBack ? 2 * Floras.Num() - 1 - I : I];
			Shots.Add({ FString::Printf(TEXT("%s%s - %s"), *Flora.Name, bBack ? TEXT(" encore") : TEXT(""), Place.View.Name), Place.View, [Set = Flora.Set](const AEvoPlanet& Planet)
			{
				UEvoVegetationComponent& Plants = *Planet.GetVegetation();
				Plants.SetFlora(Set ? Set.Get() : CastChecked<UEvoVegetationComponent>(Plants.GetArchetype())->Flora.Get());
			}, Place.Subject, true });
		}
	}
	return Shoot(*this, MoveTemp(Shots), false);
}

/** The animals of the 3D overhaul beside those of the game, among its trees (Docs/Art/UNIVERS.md, sections 4 and 8): what is left for them once the rest of the world is
 *  drawn, those of today, and one whole skin each. Measured as the plants above. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvoAnimalCostTest, "Evolution.Performances.Animaux", MeasureFlags | EAutomationTestFlags::NonNullRHI)

bool FEvoAnimalCostTest::RunTest(const FString&)
{
	struct FPlace { FEvoView View; EEvoSubject Subject; };
	const FPlace Places[] = { { { TEXT("Planete x1"), 2.2f, 0.f, 0.f, EEvoTimeSpeed::Normal }, EEvoSubject::Wood }, { { TEXT("Troupeau a mi-hauteur x1"), 0.6f, 0.f, 0.f, EEvoTimeSpeed::Normal }, EEvoSubject::Herd },
		{ { TEXT("Troupeau de pres x1"), 0.06f, 0.f, 0.f, EEvoTimeSpeed::Normal }, EEvoSubject::Herd } };
	struct FMode { const TCHAR* Name; bool bDrawn, bWhole; };
	const FMode Modes[] = { { TEXT("Aucun animal"), false, false }, { TEXT("Jeu"), true, false }, { TEXT("Peau entiere"), true, true } };
	const TStrongObjectPtr<UEvoFloraSet> Trees(LoadObject<UEvoFloraSet>(nullptr, TEXT("/Game/Foliage/DA_FloraLeafy.DA_FloraLeafy")));
	if (!TestNotNull(TEXT("Les arbres de l'essai"), Trees.Get())) { return false; }
	// Without its pieces, the whole skin would be the animals of the game under another name.
	if (!TestTrue(TEXT("Les pièces d'animaux sont là (.\\Tools\\Models.ps1 les fait)"), FPackageName::DoesPackageExist(TEXT("/Game/Meshes/Animals/SK_Trunk_Plain")))) { return false; }
	constexpr int32 Num = UE_ARRAY_COUNT(Modes);
	TArray<FEvoShot> Shots;
	for (const FPlace& Place : Places)
	{
		for (int32 I = 0; I < 2 * Num; ++I)
		{
			const FMode& Mode = Modes[I < Num ? I : 2 * Num - 1 - I];
			Shots.Add({ FString::Printf(TEXT("%s%s - %s"), Mode.Name, I < Num ? TEXT("") : TEXT(" encore"), Place.View.Name), Place.View, [Mode, Trees](const AEvoPlanet& Planet)
			{
				Planet.GetVegetation()->SetFlora(Trees.Get());
				IConsoleManager::Get().FindConsoleVariable(TEXT("evo.WholeSkin"))->Set(int32(Mode.bWhole), ECVF_SetByCode);
				UEvoCreatureRendererComponent& Animals = *Planet.GetCreatureRenderer();
				if (Animals.IsRegistered() != Mode.bDrawn) { Mode.bDrawn ? Animals.RegisterComponent() : Animals.UnregisterComponent(); }
			}, Place.Subject, true });
		}
	}
	return Shoot(*this, MoveTemp(Shots), false);
}

/** What the motion of the bodies costs, in the same world: with everything, without the motion of the pieces given to the anti-aliasing, without the
 *  springs either, then with everything again. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvoMotionCostTest, "Evolution.Performances.Mouvement", MeasureFlags | EAutomationTestFlags::NonNullRHI)

bool FEvoMotionCostTest::RunTest(const FString&)
{
	struct FMode { const TCHAR* Name; bool bPieces, bSprings; };
	const FMode Modes[] = { { TEXT("Tout"), true, true }, { TEXT("Sans le mouvement des pieces"), false, true }, { TEXT("Ni les ressorts"), false, false }, { TEXT("Tout encore"), true, true } };
	// The planet, then a herd from above and among its animals.
	const FEvoView Views[] = { MeasuredViews[0], { TEXT("Troupeau de haut x1"), 0.3f, 0.f, 0.f, EEvoTimeSpeed::Normal }, { TEXT("Troupeau de pres x1"), 0.06f, 0.f, 0.f, EEvoTimeSpeed::Normal } };
	TArray<FEvoShot> Shots;
	for (int32 View = 0; View < UE_ARRAY_COUNT(Views); ++View)
	{
		for (const FMode& Mode : Modes)
		{
			Shots.Add({ FString::Printf(TEXT("%s - %s"), Mode.Name, Views[View].Name), Views[View], [Mode](const AEvoPlanet&)
			{
				IConsoleManager::Get().FindConsoleVariable(TEXT("evo.PieceMotion"))->Set(int32(Mode.bPieces), ECVF_SetByCode);
				IConsoleManager::Get().FindConsoleVariable(TEXT("evo.EasedPoses"))->Set(int32(Mode.bSprings), ECVF_SetByCode);
			}, View > 0 ? EEvoSubject::Herd : EEvoSubject::Place });
		}
	}
	return Shoot(*this, MoveTemp(Shots), false);
}

#endif
