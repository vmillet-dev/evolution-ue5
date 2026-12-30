// Evolution — checks of the starts, the models of planets (phase 6B3), the challenges and the records (phase 6F). Test worlds and test slots only.

#include "Debug/EvoFormerNames.h"
#include "Game/EvoGameInstance.h"
#include "Game/EvoPlayerController.h"
#include "Core/EvoSettings.h"
#include "Core/EvoTypes.h"
#include "Simulation/EvoLevelDefinition.h"
#include "Objectives/EvoObjective.h"
#include "Objectives/EvoObjectiveSubsystem.h"
#include "Simulation/EvoHexGrid.h"
#include "Powers/EvoPowerAction.h"
#include "Powers/EvoPowerDefinition.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Research/EvoResearchTree.h"
#include "Save/EvoPlanetSubsystem.h"
#include "Save/EvoSaveSubsystem.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "UI/EvoBookWidget.h"
#include "UI/EvoGameTell.h"
#include "UI/EvoHUDWidget.h"
#include "UI/EvoChallengesPageWidget.h"
#include "UI/EvoVerdictPageWidget.h"
#include "UI/EvoMainMenuWidget.h"
#include "UI/EvoNewWorldPageWidget.h"
#include "UI/EvoPagesWidget.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/UObjectIterator.h"

#if !UE_BUILD_SHIPPING
namespace EvoSetupTests
{
	struct FRig
	{
		UWorld* World = nullptr;
		UEvoSimulation* Sim = nullptr;
		UEvoPowerSubsystem* Powers = nullptr;
		UEvoObjectiveSubsystem* Goals = nullptr;
		UEvoSaveSubsystem* Saves = nullptr;
		AEvoPlayerController* Player = nullptr;
		UEvoLevelDefinition* Sandbox = nullptr;
		bool bOK = true;

		bool Find(UWorld* InWorld)
		{
			World = InWorld;
			Sim = UEvoSimulation::Get(World);
			Powers = UEvoPowerSubsystem::Get(World);
			Goals = UEvoObjectiveSubsystem::Get(World);
			Saves = World && World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<UEvoSaveSubsystem>() : nullptr;
			Player = World ? Cast<AEvoPlayerController>(World->GetFirstPlayerController()) : nullptr;
			Sandbox = UEvoProjectSettings::Get().DefaultLevel.LoadSynchronous();
			return Sim && Powers && Goals && Saves && Sandbox;
		}
		void Check(bool bCondition, const FString& What)
		{
			if (!bCondition) { bOK = false; UE_LOG(LogEvolution, Warning, TEXT("  setup: %s"), *What); }
		}
		void Start(UEvoLevelDefinition* Level, FEvoGameSetup Setup, const FEvoPlanetModel* Model = nullptr)
		{
			static int64 Ids = 1;
			Setup.GameId = Ids++;
			Sim->StartGame(Level, Setup, Model);
			Powers->InitializeForLevel(Level);
			Goals->StartLevel(Level);
			// A planet of its own, as the game mode does.
			if (UEvoPlanetSubsystem* Planets = UEvoPlanetSubsystem::Get(World)) { Planets->Begin(World, false); }
			UEvoSimulationSubsystem::Get(Sim)->SetTimeSpeed(EEvoTimeSpeed::Paused);
		}
		bool Use(const FString& Asset, int32 Cell, float Radius = 2.f, float Strength = 1.f)
		{
			FEvoBrush Brush;
			Brush.Radius = Radius;
			Brush.Strength = Strength;
			Powers->SetBrush(Brush);
			FText Error;
			for (int32 I = 0; I < Powers->GetAvailablePowers().Num(); ++I)
			{
				if (Powers->GetToolKey(I).EndsWith(Asset)) { return Powers->ExecutePower(Powers->GetAvailablePowers()[I], Cell, Error); }
			}
			return false;
		}
		int32 LandCells() const { int32 N = 0; for (const float A : Sim->GetAltitudes()) { N += A >= 0.f; } return N; }
		int32 Nearest(const FVector3f& Direction) const
		{
			int32 Best = 0;
			for (int32 I = 1; I < Sim->GetNumCells(); ++I) { if ((Sim->GetGrid().GetCellCenter(I) | Direction) > (Sim->GetGrid().GetCellCenter(Best) | Direction)) { Best = I; } }
			return Best;
		}
	};

	/** Each world starts as announced, with or without life, and the same choices give the same planet. */
	static void Worlds(FRig& R)
	{
		R.Check(R.Sandbox->Starts.Num() >= 3, TEXT("the sandbox proposes fewer than three worlds"));
		for (const FEvoStartWorld& W : R.Sandbox->Starts)
		{
			FEvoGameSetup Setup;
			Setup.World = W.Id;
			Setup.Seed = 777;
			R.Start(R.Sandbox, Setup);
			const int32 Land = R.LandCells(), Living = R.Sim->GetTotalPopulation();
			float Highest = -1.f;
			for (const float A : R.Sim->GetAltitudes()) { Highest = FMath::Max(Highest, A); }
			R.Check((Land > 0) == W.bHasLand, FString::Printf(TEXT("%s: %d cells of land"), *W.Id.ToString(), Land));
			R.Check((Living > 0) == W.bHasLand, FString::Printf(TEXT("%s: %d animals"), *W.Id.ToString(), Living));
			R.Sim->RunFor(90.f);
			const uint32 Sum = R.Sim->ComputeStateChecksum();
			R.Start(R.Sandbox, Setup);
			R.Sim->RunFor(90.f);
			R.Check(R.Sim->ComputeStateChecksum() == Sum, FString::Printf(TEXT("%s does not replay"), *W.Id.ToString()));
			const FEvoPlanetGenParams& P = R.Sim->GetPlanetParams();
			R.Check(P.HumidityScale == W.Planet.HumidityScale, TEXT("the climate rules are not those of the world"));
			// Saved and loaded, the same world goes on with its own rules.
			R.Check(R.Saves->SaveWorldToSlot(R.World, TEXT("EvoEditTest")) && R.Saves->LoadWorldFromSlot(R.World, TEXT("EvoEditTest")), TEXT("save or load"));
			UEvoSimulationSubsystem::Get(R.Sim)->SetTimeSpeed(EEvoTimeSpeed::Paused);
			R.Check(R.Sim->ComputeStateChecksum() == Sum && R.Sim->GetSetup().World == W.Id && R.Sim->GetPlanetParams().HumidityScale == W.Planet.HumidityScale, FString::Printf(TEXT("%s changed after loading"), *W.Id.ToString()));
			Setup.bWithLife = false;
			R.Start(R.Sandbox, Setup);
			R.Sim->RunFor(30.f);
			R.Check(R.Sim->GetTotalPopulation() == 0 && R.Sim->GetAllSpecies().IsEmpty(), FString::Printf(TEXT("%s is not empty"), *W.Id.ToString()));
			UE_LOG(LogEvolution, Display, TEXT("  %s: %d cells of land in %d lands, highest %.2f, %d animals at the start"), *W.Id.ToString(), Land, R.Sim->GetLandCount(), Highest, Living);
			if (W.bHasLand)
			{
				// Life can be brought afterwards.
				int32 Best = 0;
				for (int32 I = 0; I < R.Sim->GetNumCells(); ++I) { if (R.Sim->IsCellLayerOpen(I, 0) && R.Sim->GetBiomass()[I] > R.Sim->GetBiomass()[Best]) { Best = I; } }
				R.Check(R.Use(TEXT("DA_Power_Life"), Best) && R.Sim->GetTotalPopulation() > 0, TEXT("no life can be released on an empty planet"));
			}
		}
	}

	/** Two islands and a pass on an empty ocean, kept as a model: the same relief comes back, with other lives on it. */
	static void Model(FRig& R)
	{
		FEvoGameSetup Setup;
		Setup.World = TEXT("Ocean");
		Setup.Seed = 31;
		R.Start(R.Sandbox, Setup);
		const int32 West = R.Nearest(FVector3f(1.f, -0.42f, 0.1f).GetSafeNormal()), East = R.Nearest(FVector3f(1.f, 0.42f, 0.1f).GetSafeNormal());
		for (int32 Pass = 0; Pass < 24 && (R.Sim->GetAltitudes()[West] < 0.15f || R.Sim->GetAltitudes()[East] < 0.15f); ++Pass) { R.Use(TEXT("DA_Power_Raise"), West, 4.f, 1.f); R.Use(TEXT("DA_Power_Raise"), East, 4.f, 1.f); }
		R.Check(R.Sim->GetAltitudes()[West] > 0.02f && R.Sim->GetAltitudes()[East] > 0.02f && R.Sim->GetLandId(West) != R.Sim->GetLandId(East), TEXT("no two separate islands"));
		// The pass between them, then the herds: one on each island once it is cut.
		TArray<int32> Path = { West };
		for (int32 Guard = 0; Path.Last() != East && Guard < 80; ++Guard)
		{
			int32 Next = Path.Last();
			for (const int32 N : R.Sim->GetGrid().GetNeighbors(Path.Last())) { if ((R.Sim->GetGrid().GetCellCenter(N) | R.Sim->GetGrid().GetCellCenter(East)) > (R.Sim->GetGrid().GetCellCenter(Next) | R.Sim->GetGrid().GetCellCenter(East))) { Next = N; } }
			Path.Add(Next);
		}
		R.Powers->BeginStroke();
		for (int32 Pass = 0; Pass < 30; ++Pass) { for (const int32 Cell : Path) { if (R.Sim->GetAltitudes()[Cell] < 0.03f) { R.Use(TEXT("DA_Power_Raise"), Cell, 1.f, 1.f); } } }
		R.Powers->EndStroke();
		R.Check(R.Sim->GetLandId(West) == R.Sim->GetLandId(East), TEXT("the pass does not join the islands"));
		FText Error;
		R.Check(R.Powers->UndoLastTerraform() && R.Sim->GetLandId(West) != R.Sim->GetLandId(East), TEXT("undo does not cut the pass"));
		R.Check(R.Powers->RedoTerraform() && R.Sim->GetLandId(West) == R.Sim->GetLandId(East), TEXT("redo does not give the pass back"));
		R.Check(R.Powers->UndoLastTerraform(), TEXT("second undo"));
		// Twin colonies, one on each island, compared before and after a reload. The pass is cut: nobody can walk across.
		FEvoPopulationComparison Pair, After;
		R.Sim->RunFor(240.f);
		R.Check(R.Use(TEXT("DA_Power_Life"), West) && !R.Sim->GetAllSpecies().IsEmpty(), TEXT("no life on the new island"));
		const bool bRelease = R.Sim->CanReleasePair(0, West, East, 10);
		if (bRelease) { R.Sim->ReleasePair(0, West, East, 10); }
		R.Check(bRelease && R.Sim->ComparePopulations(0, Pair) && Pair.A.Count == 10 && Pair.B.Count == 10, TEXT("the twin colonies are not compared"));
		R.Sim->RunFor(20.f);
		R.Check(R.Sim->ComparePopulations(0, Pair), TEXT("the colonies are lost"));
		const int32 Crossings = R.Sim->GetAllSpecies()[0].Ecology.Crossings;
		R.Check(R.Saves->SaveWorldToSlot(R.World, TEXT("EvoEditTest")) && R.Saves->LoadWorldFromSlot(R.World, TEXT("EvoEditTest")), TEXT("save or load"));
		UEvoSimulationSubsystem::Get(R.Sim)->SetTimeSpeed(EEvoTimeSpeed::Paused);
		R.Check(R.Sim->ComparePopulations(0, After) && After.A.Count == Pair.A.Count && After.B.Count == Pair.B.Count && R.Sim->GetLandId(West) != R.Sim->GetLandId(East), TEXT("the comparison changed after loading"));
		UE_LOG(LogEvolution, Display, TEXT("  twins: %d on the west island, %d on the east one, %d crossings"), After.A.Count, After.B.Count, Crossings);
		const TArray<float> Relief = R.Sim->GetAltitudes();
		FString Slot;
		R.Check(R.Saves->SaveModel(R.World, TEXT("Two islands"), &Slot), TEXT("the model was not kept"));
		const TArray<FEvoModelInfo> Models = R.Saves->ListModels();
		R.Check(Models.Num() == 1 && Models[0].Name == TEXT("Two islands") && Models[0].Lands == R.Sim->GetLandCount(), TEXT("the model is not listed"));
		FEvoPlanetModel Shape;
		R.Check(R.Saves->LoadModel(Slot, Shape), TEXT("the model cannot be read"));
		uint32 Sums[2] = {};
		for (int32 Life = 0; Life < 2; ++Life)
		{
			FEvoGameSetup Again;
			Again.Seed = 100 + Life;
			Again.ModelName = TEXT("Two islands");
			R.Start(R.Sandbox, Again, &Shape);
			R.Check(R.Sim->GetAltitudes() == Relief, TEXT("the relief of the model changed"));
			UE_LOG(LogEvolution, Display, TEXT("  model: %d animals, %d species, %d gestures, %.1f s, walkable west %d"), R.Sim->GetTotalPopulation(), R.Sim->GetAllSpecies().Num(), R.Sim->GetChronicle().Interventions.Num(), R.Sim->GetSimTime(), R.Sim->IsCellLayerOpen(West, 0) ? 1 : 0);
			R.Check(R.Sim->GetTotalPopulation() > 0 && R.Sim->GetSimTime() == 0.f && R.Sim->GetChronicle().Interventions.IsEmpty() && R.Sim->GetAllSpecies().Num() == 1, TEXT("the model brought its past with it"));
			R.Sim->RunFor(60.f);
			Sums[Life] = R.Sim->ComputeStateChecksum();
			// Starting this planet again needs the model only through the game itself.
			const FEvoGameSetup Own = R.Sim->GetSetup();
			const FEvoPlanetModel Kept = R.Sim->GetStartModel();
			R.Start(R.Sandbox, Own, &Kept);
			R.Sim->RunFor(60.f);
			R.Check(R.Sim->ComputeStateChecksum() == Sums[Life], TEXT("the model does not replay"));
		}
		R.Check(Sums[0] != Sums[1], TEXT("two seeds give the same life"));
		R.Saves->DeleteModel(Slot);
		R.Check(R.Saves->ListModels().IsEmpty(), TEXT("the model was not deleted"));
	}

	/** A challenge announces its rules, ends where they say, and leaves nothing behind in the sandbox. */
	static void Rules(FRig& R)
	{
		R.Check(UEvoProjectSettings::Get().Challenges.Num() >= 3, TEXT("fewer than three challenges"));
		{
			// Starting again after a victory: the new planet is not won before it begins.
			UEvoLevelDefinition* Level = UEvoProjectSettings::Get().Challenges[0].LoadSynchronous();
			FEvoGameSetup Again;
			Again.Seed = 12;
			UEvoLevelDefinition* Easy = DuplicateObject<UEvoLevelDefinition>(Level, GetTransientPackage());
			auto* Goal = NewObject<UEvoObjective_Endure>(Easy);
			Goal->Minutes = 0.5f;
			Goal->MinAnimals = 1;
			Easy->Objectives = { Goal };
			R.Start(Easy, Again);
			R.Sim->RunFor(40.f);
			R.Check(R.Sim->GetSetup().Outcome == EEvoGameOutcome::Won && R.Sim->GetSetup().EndTime < 35.f, TEXT("an easy goal is not won"));
			R.Start(Easy, Again);
			R.Check(R.Sim->GetSetup().Outcome == EEvoGameOutcome::Running, TEXT("won before it begins"));
			R.Sim->RunFor(40.f);
			R.Check(R.Sim->GetSetup().Outcome == EEvoGameOutcome::Won, TEXT("the second game is not judged"));
			// Lost before its time, then loaded again when the goal would be met: it stays lost, and nothing is given.
			Easy->Challenge.MinutesLimit = 0.2f;
			R.Start(Easy, Again);
			R.Sim->RunFor(60.f);
			R.Check(R.Sim->GetSetup().Outcome == EEvoGameOutcome::Lost, TEXT("a challenge without time is not lost"));
			const float Energy = R.Powers->GetEnergy();
			R.Goals->StartLevel(Easy, 0, 0.f);
			R.Check(R.Goals->GetCurrentObjectiveIndex() == 0 && !R.Goals->IsLevelComplete() && R.Powers->GetEnergy() == Energy, TEXT("a lost challenge reaches its goal once loaded again"));
		}
		for (const auto& Soft : UEvoProjectSettings::Get().Challenges)
		{
			UEvoLevelDefinition* Level = Soft.LoadSynchronous();
			R.Check(Level && Level->Challenge.bEnabled && !Level->Objectives.IsEmpty(), FString::Printf(TEXT("%s is not a challenge"), *Soft.ToString()));
			if (!Level) { continue; }
			const FString Text = EvoGameTell::Rules(*Level).ToString();
			R.Check(Text.Contains(FString::FromInt(FMath::RoundToInt(Level->Challenge.MinutesLimit))) && Text.Contains(FString::FromInt(Level->Challenge.MaxResearchChoices)), TEXT("the limits are not announced"));
			UE_LOG(LogEvolution, Display, TEXT("  %s: %s"), *Level->Title.ToString(), *Text.Replace(TEXT("\n"), TEXT(" | ")));
			FEvoGameSetup Setup;
			Setup.Seed = Level->Seed;
			R.Start(Level, Setup);
			R.Check(!R.Powers->HasFreeEditing() && R.Sim->GetResearch().MaxChoices == Level->Challenge.MaxResearchChoices, TEXT("the rules are not applied"));
			// Nobody plays: it ends within the time allowed, and judging it twice changes nothing.
			R.Sim->RunFor(60.f * Level->Challenge.MinutesLimit + 20.f);
			const FEvoGameSetup End = R.Sim->GetSetup();
			R.Check(End.Outcome != EEvoGameOutcome::Running && End.EndTime <= 60.f * Level->Challenge.MinutesLimit + 5.f, TEXT("the challenge never ends"));
			// The page of the verdict opens by itself: which challenge, and out of how many.
			const UEvoVerdictPageWidget* Verdict = R.Player && R.Player->GetHUDWidget() ? R.Player->GetHUDWidget()->GetPages()->Make<UEvoVerdictPageWidget>() : nullptr;
			const FString Report = Verdict && Verdict->IsOpen() ? Verdict->Read().Replace(TEXT("\n"), TEXT(" | ")) : FString();
			R.Check(Report.Contains(Level->Title.ToString()) && Report.Contains(FString::FromInt(Verdict->GetVerdict().Need)), TEXT("the report does not open"));
			UE_LOG(LogEvolution, Display, TEXT("    without a player: %s (%d) at %.1f min, %d alive | %s"), End.Outcome == EEvoGameOutcome::Won ? TEXT("won") : TEXT("lost"), int32(End.Reason), End.EndTime / 60.f, R.Sim->GetTotalPopulation(), *Report.Replace(TEXT("\n"), TEXT(" | ")).Left(420));
			R.Check(R.Saves->SaveWorldToSlot(R.World, TEXT("EvoEditTest")) && R.Saves->LoadWorldFromSlot(R.World, TEXT("EvoEditTest")), TEXT("save or load"));
			R.Check(R.Sim->GetSetup().Outcome == End.Outcome && R.Sim->GetSetup().EndTime == End.EndTime, TEXT("the outcome is lost by the save"));
		}
		FEvoGameSetup Setup;
		Setup.Seed = 1000;
		R.Start(R.Sandbox, Setup);
		R.Check(R.Powers->HasFreeEditing() && R.Sim->GetResearch().MaxChoices == 0 && !R.Goals->IsChallenge() && R.Powers->GetAvailablePowers().Num() == R.Sandbox->Powers.Num() + R.Sandbox->Palette.Num()
			&& R.Sim->GetSetup().Outcome == EEvoGameOutcome::Running, TEXT("the sandbox inherited something from the challenge"));
		// A game and a challenge never stand in each other's place.
		UEvoPlanetSubsystem* Planets = UEvoPlanetSubsystem::Get(R.World);
		R.Check(Planets->KeepNow(R.World, EEvoMomentKind::Kept), TEXT("the sandbox is not kept"));
		const uint32 Own = Planets->GetCurrent() ? Planets->GetCurrent()->Id : 0;
		R.Start(UEvoProjectSettings::Get().Challenges[0].LoadSynchronous(), Setup);
		R.Check(Planets->KeepNow(R.World, EEvoMomentKind::Kept) && Planets->GetCurrent() && Planets->GetCurrent()->Id != Own && Planets->Find(Own) && Planets->Find(Own)->Moments.Num() == 1, TEXT("a challenge took the place of the sandbox"));
	}

	/** Records compare only games that started the same, best first, and never go backwards. */
	static void Records(FRig& R)
	{
		UEvoLevelDefinition* Level = UEvoProjectSettings::Get().Challenges[1].LoadSynchronous();
		FEvoGameSetup Setup;
		Setup.Seed = 5;
		R.Start(Level, Setup);
		R.Sim->RunFor(120.f);
		R.Saves->RecordGame(R.World);
		const FEvoGameRecord First = UEvoSaveSubsystem::Describe(*R.Sim);
		R.Sim->SetOutcome(EEvoGameOutcome::Won, EEvoLossReason::None);
		// The planet goes on living: the record keeps the numbers of the day it was decided, and a save keeps them too.
		const int32 Day = R.Sim->GetTotalPopulation(), Kinds = R.Sim->GetLivingSpeciesCount(1);
		R.Sim->RunFor(240.f);
		R.Check(R.Saves->SaveWorldToSlot(R.World, TEXT("EvoEditTest")) && R.Saves->LoadWorldFromSlot(R.World, TEXT("EvoEditTest")), TEXT("save or load"));
		UEvoSimulationSubsystem::Get(R.Sim)->SetTimeSpeed(EEvoTimeSpeed::Paused);
		const FEvoGameRecord Then = UEvoSaveSubsystem::Describe(*R.Sim);
		R.Check(Then.LivingIndividuals == Day && Then.LivingSpecies == Kinds, FString::Printf(TEXT("the last day had %d animals, the record says %d (%d now)"), Day, Then.LivingIndividuals, R.Sim->GetTotalPopulation()));
		R.Check(R.Sim->GetTotalPopulation() != Day, TEXT("nothing moved in four minutes: this check proves nothing"));
		R.Saves->RecordGame(R.World);
		R.Check(R.Saves->GetRecords(First).Num() == 1 && R.Saves->GetRecords(First)[0].Outcome == EEvoGameOutcome::Won, TEXT("the same game is recorded twice"));
		R.Start(Level, Setup);
		R.Sim->RunFor(60.f);
		R.Saves->RecordGame(R.World);
		TArray<FEvoGameRecord> Found = R.Saves->GetRecords(First);
		R.Check(Found.Num() == 2 && Found[0].Outcome == EEvoGameOutcome::Won, TEXT("the best game does not come first"));
		const FString Page = R.Player && R.Player->GetHUDWidget() ? (R.Player->GetHUDWidget()->ShowBook(EEvoBookPage::Planet, 0), R.Player->GetHUDWidget()->GetPages()->Make<UEvoBookWidget>()->GetDetailText()) : FString();
		const TArray<FEvoGameLine> Lines = EvoGameTell::Games(*R.Sim, *R.Saves, 5);
		R.Check(Lines.Num() == 2 && Lines[0].bNow && Lines[1].Record.Outcome == EEvoGameOutcome::Won && Page.Contains(Lines[1].Line.ToString()), TEXT("the page does not compare with the best game"));
		Setup.Seed = 6;
		R.Start(Level, Setup);
		R.Saves->RecordGame(R.World);
		R.Check(R.Saves->GetRecords(UEvoSaveSubsystem::Describe(*R.Sim)).Num() == 1 && R.Saves->GetRecords(First).Num() == 2, TEXT("two seeds are compared"));
		for (int32 I = 0; I < 12; ++I) { R.Start(Level, Setup); R.Saves->RecordGame(R.World); }
		R.Check(R.Saves->GetRecords(UEvoSaveSubsystem::Describe(*R.Sim)).Num() == 8, TEXT("the list of a planet is not bounded"));
	}

	static FAutoConsoleCommandWithWorldAndArgs TestCommand(TEXT("evo.TestSetup"), TEXT("evo.TestSetup worlds|model|rules|records (test worlds and slots only)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			FRig R;
			const FString Step = Args.IsEmpty() ? TEXT("worlds") : Args[0];
			if (R.Find(World))
			{
				// Never the player's models nor records.
				const FString Models = R.Saves->ModelPrefix, Records_ = R.Saves->RecordsName;
				R.Saves->ModelPrefix = TEXT("EvoTestModel");
				R.Saves->RecordsName = TEXT("EvoTestRecords");
				for (const FEvoModelInfo& Old : R.Saves->ListModels()) { R.Saves->DeleteModel(Old.Slot); }
				R.Saves->ForgetRecords();
				if (Step == TEXT("worlds")) { Worlds(R); }
				else if (Step == TEXT("model")) { Model(R); }
				else if (Step == TEXT("rules")) { Rules(R); }
				else if (Step == TEXT("records")) { Records(R); }
				else { R.bOK = false; }
				R.Saves->ForgetRecords();
				R.Saves->ModelPrefix = Models;
				R.Saves->RecordsName = Records_;
			}
			else { R.bOK = false; }
			UE_LOG(LogEvolution, Display, TEXT("evo.TestSetup %s: %s"), *Step, R.bOK ? TEXT("PASSED") : TEXT("FAILED"));
		}));

	/** One step at a time: a game stops on the very step that decides it. */
	static void RunUntilDecided(FRig& R, float Seconds)
	{
		const float Step = R.Sim->GetStepDuration();
		for (int32 Left = FMath::RoundToInt(Seconds / Step); Left > 0 && R.Sim->GetSetup().Outcome == EEvoGameOutcome::Running; --Left) { R.Sim->RunFor(Step); }
	}

	/** That many minutes of a challenge: with bCare, a simple player who reads the maps, sows, waters, carries herds and chooses nodes within the energy allowed. Gives the number of gestures. */
	static int32 PlayThrough(FRig& R, UEvoLevelDefinition& Level, bool bCare, int32 Minutes)
	{
		int32 Gestures = 0;
		for (int32 Minute = 0; Minute < Minutes && R.Sim->GetSetup().Outcome == EEvoGameOutcome::Running; ++Minute)
		{
			R.Powers->RestoreEnergy(0.f);
			if (bCare)
			{
				const TArray<uint16>& Counts = R.Sim->GetCreatureCounts();
				int32 Herd = 0;
				for (int32 Cell = 0; Cell < Counts.Num(); ++Cell) { if (Counts[Cell] > Counts[Herd]) { Herd = Cell; } }
				const auto* Lands = Cast<UEvoObjective_Lands>(R.Goals->GetCurrentObjective());
				if (Lands && Minute > 2)
				{
					// Carries life to the greenest land that has none.
					TMap<int32, int32> Animals;
					for (const FEvoCreature& C : R.Sim->GetCreatures()) { ++Animals.FindOrAdd(R.Sim->GetLandId(C.Cell)); }
					int32 Best = INDEX_NONE;
					for (int32 Cell = 0; Cell < Counts.Num(); ++Cell)
					{
						if (R.Sim->IsCellLayerOpen(Cell, 0) && R.Sim->GetLandSize(Cell) > 25 && Animals.FindRef(R.Sim->GetLandId(Cell)) < 4 && (Best == INDEX_NONE || R.Sim->GetBiomass()[Cell] > R.Sim->GetBiomass()[Best])) { Best = Cell; }
					}
					Gestures += Best != INDEX_NONE && R.Use(TEXT("DA_Power_Life"), Best);
				}
				if (Level.Challenge.bLineageMustSurvive && Minute % 4 == 0) { Gestures += R.Use(TEXT("DA_Power_Sanctuary"), Herd, 3.f); }
				Gestures += R.Use(TEXT("DA_Power_Rain"), Herd, 3.f);
				Gestures += R.Use(TEXT("DA_Power_Seed"), Herd, 3.f);
				while (R.Sim->GetResearch().Choices > 0)
				{
					const FEvoResearchNode* Pick = nullptr;
					for (const FEvoResearchNode& Node : Level.ResearchTree->Nodes) { if (R.Sim->CanChooseNode(Node.Id)) { Pick = &Node; break; } }
					if (!Pick || !R.Sim->ChooseNode(Pick->Id)) { break; }
				}
			}
			RunUntilDecided(R, 60.f);
		}
		return Gestures;
	}

	/**
	 * Is a challenge neither won by itself nor lost whatever one does? Plays it on several seeds without a player, then with a
	 * simple one who reads the maps, sows, waters, carries herds and chooses nodes within the energy allowed.
	 */
	static void Bench(const TArray<FString>& Args, UWorld* World)
	{
		FRig R;
		if (!R.Find(World) || Args.IsEmpty()) { return; }
		UEvoLevelDefinition* Level = nullptr;
		for (const auto& Soft : UEvoProjectSettings::Get().Challenges) { if (Soft.ToString().Contains(Args[0])) { Level = Soft.LoadSynchronous(); } }
		if (!Level) { return; }
		const FString Records_ = R.Saves->RecordsName;
		R.Saves->RecordsName = TEXT("EvoTestRecords");
		const int32 Seeds = Args.IsValidIndex(1) ? FCString::Atoi(*Args[1]) : 5;
		for (int32 Care = 0; Care < 2; ++Care)
		{
			int32 Won = 0;
			FString Detail;
			for (int32 Index = 0; Index < Seeds; ++Index)
			{
				FEvoGameSetup Setup;
				Setup.Seed = Index == 0 ? Level->Seed : 1000 + Index * 7919;
				R.Start(Level, Setup);
				const int32 Gestures = PlayThrough(R, *Level, Care != 0, FMath::CeilToInt(Level->Challenge.MinutesLimit));
				R.Sim->RunFor(5.f);
				const FEvoGameSetup& End = R.Sim->GetSetup();
				Won += End.Outcome == EEvoGameOutcome::Won;
				Detail += FString::Printf(TEXT("%d %s%s %.0f min %d alive %d species, %d nodes, %d gestures | "), Setup.Seed, End.Outcome == EEvoGameOutcome::Won ? TEXT("WON") : TEXT("lost"), End.Reason == EEvoLossReason::Lineage ? TEXT(" lineage") : End.Reason == EEvoLossReason::Extinction ? TEXT(" extinct") : TEXT(""),
					End.EndTime / 60.f, R.Sim->GetTotalPopulation(), R.Sim->GetLivingSpeciesCount(1), R.Sim->GetResearch().Nodes.Num(), Gestures);
			}
			UE_LOG(LogEvolution, Display, TEXT("Challenge %s, %s: %d / %d won | %s"), *Level->GetName(), Care ? TEXT("simple player") : TEXT("nobody"), Won, Seeds, *Detail);
		}
		R.Saves->ForgetRecords();
		R.Saves->RecordsName = Records_;
	}
	static FAutoConsoleCommandWithWorldAndArgs BenchCommand(TEXT("evo.BenchChallenge"), TEXT("evo.BenchChallenge Archipelago|Glaciation|Refuge [seeds]: won without a player, then with a simple one"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Bench));

	/** As the button of the page of the planet (a scripted run keeps its models in slots of its own). */
	static FAutoConsoleCommandWithWorldAndArgs ModelCommand(TEXT("evo.KeepModel"), TEXT("evo.KeepModel [name]: the relief of this planet, without its life, among the planets to start from (scripted runs only)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UEvoSaveSubsystem* Saves = World && World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<UEvoSaveSubsystem>() : nullptr;
			FString Slot;
			const bool bKept = Saves && UEvoProjectSettings::IsScriptedRun() && Saves->SaveModel(World, Args.IsEmpty() ? FString(TEXT("Selthoire, minute 1")) : FString::Join(Args, TEXT(" ")), &Slot);
			UE_LOG(LogEvolution, Display, TEXT("evo.KeepModel: %s %s"), bKept ? TEXT("kept") : TEXT("FAILED"), *Slot);
		}));

	/** Do the first animals live on each starting world? Several seeds, nobody plays. */
	static FAutoConsoleCommandWithWorldAndArgs WorldsCommand(TEXT("evo.BenchWorlds"), TEXT("evo.BenchWorlds [seeds] [minutes] [world]: each starting world of the sandbox with its first animals, without a player: games still alive, animals, species"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			FRig R;
			if (!R.Find(World)) { return; }
			const int32 Seeds = Args.IsEmpty() ? 5 : FCString::Atoi(*Args[0]);
			const float Minutes = Args.IsValidIndex(1) ? FCString::Atof(*Args[1]) : 15.f;
			const FString Records_ = R.Saves->RecordsName;
			R.Saves->RecordsName = TEXT("EvoTestRecords");
			for (const FEvoStartWorld& W : R.Sandbox->Starts)
			{
				if (!W.bHasLand || (Args.IsValidIndex(2) && !W.Id.ToString().Contains(Args[2]))) { continue; }
				int32 Alive = 0, Species = 0;
				FString Detail;
				for (int32 I = 0; I < Seeds; ++I)
				{
					FEvoGameSetup Setup;
					Setup.World = W.Id;
					Setup.Seed = I == 0 ? R.Sandbox->Seed : 1000 + I;
					R.Start(R.Sandbox, Setup);
					R.Sim->RunFor(60.f * Minutes);
					const int32 Living = R.Sim->GetTotalPopulation();
					Alive += Living >= 10;
					Species += R.Sim->GetLivingSpeciesCount(1);
					Detail += FString::Printf(TEXT("%d "), Living);
				}
				UE_LOG(LogEvolution, Display, TEXT("evo.BenchWorlds %s: %d of %d alive after %.0f min, %.1f species | animals %s"), *W.Id.ToString(), Alive, Seeds, Minutes, float(Species) / Seeds, *Detail);
			}
			R.Saves->ForgetRecords();
			R.Saves->RecordsName = Records_;
		}));

	/** Main menu: opens the page of a new planet, or that of the challenges, chooses one, and starts it if asked. */
	static FAutoConsoleCommandWithWorldAndArgs MenuCommand(TEXT("evo.NewGameMenu"), TEXT("evo.NewGameMenu <world Id | model slot | challenge> [start]"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			for (TObjectIterator<UEvoMainMenuWidget> It; It; ++It)
			{
				if (It->GetWorld() != World || It->IsTemplate() || !It->GetCachedWidget().IsValid()) { continue; }
				const FString Key = Args.IsEmpty() ? FString() : Args[0];
				UEvoNewWorldPageWidget* Worlds = It->GetNewWorldPage();
				UEvoChallengesPageWidget* Challenges = It->GetChallengesPage();
				bool bChallenge = false;
				for (const auto& One : UEvoProjectSettings::Get().Challenges) { bChallenge |= !Key.IsEmpty() && One.GetAssetName().Contains(Key); }
				UEvoPageWidget *Page = bChallenge ? static_cast<UEvoPageWidget*>(Challenges) : Worlds, *Other = bChallenge ? static_cast<UEvoPageWidget*>(Worlds) : Challenges;
				if (Other->IsOpen()) { Other->Close(); }
				if (!Page->IsOpen()) { Page->Open(); }
				const bool bFound = Key.IsEmpty() || (bChallenge ? Challenges->Choose(Key) : Worlds->Choose(Key));
				UE_LOG(LogEvolution, Display, TEXT("evo.NewGameMenu %s: %s"), *Key, bFound ? TEXT("shown") : TEXT("NOT FOUND"));
				if (!bFound || !Args.IsValidIndex(1)) { return; }
				UButton* Go = nullptr;
				if (!bChallenge) { Go = Cast<UButton>(EvoFormer::Find(*Worlds, TEXT("StartButton"))); }
				for (int32 I = 0; bChallenge && I < Challenges->GetCards().Num(); ++I)
				{
					const UEvoChallengeCardWidget* Card = Challenges->GetCards()[I];
					if (Card && Card->IsVisible() && Card->GetLevel() && Card->GetLevel()->GetName().Contains(Key)) { Go = Cast<UButton>(EvoFormer::Find(*Card, TEXT("GoButton"))); }
				}
				if (Go) { Go->OnClicked.Broadcast(); }
				return;
			}
		}));

	/** Plays a challenge without a player for a while, on a disposable game (captures of its panel and of its report). */
	static FAutoConsoleCommandWithWorldAndArgs PlayCommand(TEXT("evo.Challenge"), TEXT("evo.Challenge Archipelago|Glaciation|Refuge [seconds] [seed] [care]: care plays it with the simple player of evo.BenchChallenge"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			FRig R;
			if (!R.Find(World) || Args.IsEmpty()) { return; }
			for (const auto& Soft : UEvoProjectSettings::Get().Challenges)
			{
				if (!Soft.ToString().Contains(Args[0])) { continue; }
				const FString Records_ = R.Saves->RecordsName;
				R.Saves->RecordsName = TEXT("EvoTestRecords");
				UEvoLevelDefinition* Level = Soft.LoadSynchronous();
				FEvoGameSetup Setup;
				Setup.Seed = Args.IsValidIndex(2) ? FCString::Atoi(*Args[2]) : Level->Seed;
				const float Seconds = Args.IsValidIndex(1) ? FCString::Atof(*Args[1]) : 60.f;
				R.Start(Level, Setup);
				if (Args.Contains(TEXT("care"))) { PlayThrough(R, *Level, true, FMath::CeilToInt(Seconds / 60.f)); RunUntilDecided(R, 5.f); }
				// Until it is decided, not a step further: the game stops there too.
				else { RunUntilDecided(R, Seconds); }
				R.Saves->RecordsName = Records_;
			}
		}));

	static FAutoConsoleCommandWithWorldAndArgs StartCommand(TEXT("evo.StartGame"), TEXT("evo.StartGame <seed> [free]: a game of the sandbox as the menu starts it, with its number and its research (evo.NewGame only draws the world again)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			FRig R;
			if (!R.Find(World) || Args.IsEmpty()) { return; }
			FEvoGameSetup Setup;
			Setup.Seed = FCString::Atoi(*Args[0]);
			Setup.bFreeEvolution = Args.IsValidIndex(1) && Args[1] == TEXT("free");
			R.Start(R.Sandbox, Setup);
		}));

	static FAutoConsoleCommandWithWorld MenuMapCommand(TEXT("evo.ToMenu"), TEXT("evo.ToMenu: back to the main menu, like the pause menu"),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World) { if (auto* Game = World ? World->GetGameInstance<UEvoGameInstance>() : nullptr) { Game->ReturnToMainMenu(); } }));

	/** What the current game was started with. */
	static FAutoConsoleCommandWithWorldAndArgs SetupCommand(TEXT("evo.Setup"), TEXT("evo.Setup: level, world, seed, life, rules of the current game"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			FRig R;
			if (!R.Find(World) || !R.Sim->GetLevel()) { return; }
			const FEvoGameSetup& S = R.Sim->GetSetup();
			UE_LOG(LogEvolution, Display, TEXT("evo.Setup: %s world %s seed %d life %d free %d model '%s' game %lld | %d cells of land, %d animals, free editing %d, research %d (max %d choices), %.0f s"), *R.Sim->GetLevel()->GetName(), *S.World.ToString(), S.Seed, S.bWithLife ? 1 : 0,
				S.bFreeEvolution ? 1 : 0, *S.ModelName, S.GameId, R.LandCells(), R.Sim->GetTotalPopulation(), R.Powers->HasFreeEditing() ? 1 : 0, R.Sim->IsResearchActive() ? 1 : 0, R.Sim->GetResearch().MaxChoices, R.Sim->GetSimTime());
		}));
}
#endif
