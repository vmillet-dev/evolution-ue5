// Evolution — the great moments: the birth of a species, the silence of a planet, the verdict of a challenge, a photograph.

#include "Tests/EvoScreen.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Core/EvoSettings.h"
#include "UI/EvoJourneySubsystem.h"
#include "Game/EvoPlayerController.h"
#include "Planet/EvoSelectionComponent.h"
#include "EngineUtils.h"
#include "HAL/FileManager.h"
#include "Narrative/EvoNames.h"
#include "Objectives/EvoObjective.h"
#include "Planet/EvoOrbitCameraPawn.h"
#include "Planet/EvoSkyEnvironment.h"
#include "Powers/EvoPowerAction.h"
#include "Powers/EvoPowerDefinition.h"
#include "Save/EvoAlbum.h"
#include "Save/EvoPlanetSubsystem.h"
#include "Simulation/EvoLevelDefinition.h"
#include "Simulation/EvoLifeTypes.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationLab.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "UI/EvoAnimalPageWidget.h"
#include "UI/EvoBirthPageWidget.h"
#include "UI/EvoHUDWidget.h"
#include "UI/EvoObserveWidget.h"
#include "UI/EvoPagesWidget.h"
#include "UI/EvoSilencePageWidget.h"
#include "UI/EvoVerdictPageWidget.h"

BEGIN_DEFINE_SPEC(FEvoScreenMomentSpec, "Evolution.Interface.Moments", EvoScreen::Flags)
	TUniquePtr<FEvoScreen> Screen;

	static void KillEverybody()
	{
		FEvoScreen::InGame([]()
		{
			UEvoSimulation& Sim = *FEvoScreen::GetSimulation();
			TArray<int32> All;
			for (const FEvoCreature& C : Sim.GetCreatures()) { All.Add(C.Id); }
			for (const int32 Id : All) { FEvoSimulationLab(Sim).Kill(Id); }
			Sim.RunFor(2.f);
		});
	}
	/** The sandbox, or a challenge, opened as the menu opens it. */
	bool OpenLevel(const TCHAR* Name)
	{
		if (!Screen->OpenMenu()) { return false; }
		const FString Wanted = Name;
		FEvoScreen::InGame([&Wanted]()
		{
			for (const TSoftObjectPtr<UEvoLevelDefinition>& One : UEvoProjectSettings::Get().Challenges)
			{
				UEvoLevelDefinition* Level = One.LoadSynchronous();
				if (Level->GetName() != Wanted) { continue; }
				FEvoGameSetup Setup;
				Setup.Seed = Level->Seed;
				FEvoScreen::GetJourneys()->StartGame(Level, Setup);
			}
		});
		return Screen->ExpectPlanet();
	}
END_DEFINE_SPEC(FEvoScreenMomentSpec)

void FEvoScreenMomentSpec::Define()
{
	BeforeEach(EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]() { Screen = MakeUnique<FEvoScreen>(*this); });

	It(TEXT("La naissance d'une espèce : la scène montre l'un d'eux et nomme la mère, puis le joueur lui donne un nom"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		FEvoScreen& S = *Screen;
		if (!S.OpenPlanet(64352, 12.f, true)) { return; }
		// A species born here, the youngest that still lives.
		const int32 Born = S.InGame([]()
		{
			const UEvoSimulation& Sim = *FEvoScreen::GetSimulation();
			int32 Out = INDEX_NONE;
			for (const FEvoSpecies& One : Sim.GetAllSpecies()) { if (!One.bExtinct && One.ParentSpeciesId != INDEX_NONE && Sim.GetCreatures().ContainsByPredicate([&One](const FEvoCreature& C) { return C.bAlive && C.SpeciesId == One.Id; })) { Out = One.Id; } }
			if (Out != INDEX_NONE)
			{
				FEvoScreen::GetHUD()->ClosePages();
				FEvoScreen::GetHUD()->ShowBirth(Out, Sim.GetCreatures().FindByPredicate([Out](const FEvoCreature& C) { return C.bAlive && C.SpeciesId == Out; })->Cell);
			}
			return Out;
		});
		if (!TestNotEqual(TEXT("Rang d'une espèce née ici"), Born, int32(INDEX_NONE))) { return; }
		if (!S.ExpectShown(TEXT("WBP_BirthPage/MeetButton"), 20.)) { return; }
		S.Expect(TEXT("La caméra est sur l'un d'eux"), [Born]()
		{
			const FEvoCreature* She = FEvoScreen::GetSimulation()->FindCreature(FEvoScreen::GetHUD()->GetPages()->Make<UEvoBirthPageWidget>()->GetAnimal());
			return She && She->SpeciesId == Born && FEvoScreen::GetPlayer()->GetFollowedCreature() == She->Id;
		});
		TestTrue(TEXT("La mère est nommée"), S.InGame([Born]() { const UEvoSimulation& Sim = *FEvoScreen::GetSimulation(); return FEvoScreen::GetText(TEXT("WBP_BirthPage/SceneTitle")).Contains(Sim.FindSpecies(Sim.FindSpecies(Born)->ParentSpeciesId)->Name.ToString()); }));
		S.Click(TEXT("WBP_BirthPage/MeetButton"));
		if (!S.ExpectShown(TEXT("WBP_BirthPage/NameBox"), 20.) || !S.Expect(TEXT("Le nom écoute déjà le clavier"), []() { return FEvoScreen::HasKeys(TEXT("WBP_BirthPage/NameBox")); })) { return; }
		S.Type(TEXT("Zoubi"));
		S.Click(TEXT("WBP_BirthPage/AcceptButton"));
		S.ExpectHidden(TEXT("WBP_BirthPage"));
		S.Expect(TEXT("L'espèce porte le nom tapé"), [Born]() { return FEvoScreen::GetSimulation()->FindSpecies(Born)->Name.ToString().Contains(TEXT("Zoubi")); });
	});

	It(TEXT("Quand la planète se tait, la page nomme le dernier vivant et rend la vie d'avant"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		FEvoScreen& S = *Screen;
		if (!S.OpenPlanet(64352, 5.f)) { return; }
		TestTrue(TEXT("Un moment est gardé avant la fin"), S.InGame([]() { return UEvoPlanetSubsystem::Get(FEvoScreen::GetWorld())->KeepNow(FEvoScreen::GetWorld(), EEvoMomentKind::Kept); }));
		S.InGame([]() { FEvoScreen::GetSimulation()->RunFor(30.f); });
		KillEverybody();
		S.InGame([]() { FEvoScreen::GetHUD()->ShowSilence(); });
		if (!S.ExpectShown(TEXT("WBP_SilencePage/FarewellText"), 20.)) { return; }
		TestTrue(TEXT("Le dernier à mourir est nommé"), S.InGame([]()
		{
			const FEvoLifeRegistry& Life = FEvoScreen::GetSimulation()->GetLifeRegistry();
			int32 Last = 0;
			for (int32 I = 1; I < Life.Num(); ++I) { if (Life.Died[I] >= Life.Died[Last]) { Last = I; } }
			return FEvoScreen::GetText(TEXT("WBP_SilencePage/FarewellText")).Contains(EvoNames::Of(Life.Ids[Last]).ToString());
		}));
		S.Expect(TEXT("La première porte ramène au moment gardé"), []()
		{
			const TArray<UEvoSilencePageWidget::EDoor>& Doors = FEvoScreen::GetHUD()->GetPages()->Make<UEvoSilencePageWidget>()->GetDoors();
			return !Doors.IsEmpty() && Doors[0] == UEvoSilencePageWidget::EDoor::Back;
		});
		S.Click(TEXT("WBP_SilencePage/DoorPart[0]/Button"));
		if (S.ExpectPlanet()) { S.Expect(TEXT("La vie est revenue"), []() { return FEvoScreen::GetSimulation() && FEvoScreen::GetSimulation()->GetTotalPopulation() > 2; }, 30.); }
	});

	It(TEXT("Une planète qui se tait sans moment gardé propose de semer : l'outil est en main, prêt à servir"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		FEvoScreen& S = *Screen;
		if (!S.OpenPlanet(64352, 1.f)) { return; }
		KillEverybody();
		S.InGame([]() { FEvoScreen::GetHUD()->ShowSilence(); });
		if (!S.ExpectShown(TEXT("WBP_SilencePage/FarewellText"), 20.)) { return; }
		const int32 Sow = S.InGame([]() { return FEvoScreen::GetHUD()->GetPages()->Make<UEvoSilencePageWidget>()->GetDoors().IndexOfByKey(UEvoSilencePageWidget::EDoor::Sow); });
		if (!TestNotEqual(TEXT("Rang de la porte qui sème"), Sow, int32(INDEX_NONE))) { return; }
		S.Click(*FString::Printf(TEXT("WBP_SilencePage/DoorPart[%d]/Button"), Sow));
		S.Expect(TEXT("L'outil qui apporte la vie est en main, sans page devant"), []()
		{
			const UEvoPowerDefinition* Tool = FEvoScreen::GetPlayer()->GetSelectedPower();
			return !FEvoScreen::GetHUD()->IsPageOpen() && Tool && Tool->FindAction<UEvoAction_IntroduceSpecies>();
		});
	});

	It(TEXT("Un défi terminé ouvre son verdict : lequel, combien il en fallait, et le temps s'arrête"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		FEvoScreen& S = *Screen;
		if (!OpenLevel(TEXT("DA_Challenge_Refuge"))) { return; }
		// Nobody plays: it is lost before its time is over.
		S.InGame([]()
		{
			UEvoSimulation& Sim = *FEvoScreen::GetSimulation();
			for (int32 Minute = 0; Minute < FMath::CeilToInt(Sim.GetLevel()->Challenge.MinutesLimit) + 1 && Sim.GetSetup().Outcome == EEvoGameOutcome::Running; ++Minute) { Sim.RunFor(60.f); }
		});
		if (!S.ExpectShown(TEXT("WBP_VerdictPage/TitleText"), 20.)) { return; }
		TestTrue(TEXT("Le verdict nomme le défi"), S.InGame([]() { return FEvoScreen::GetText(TEXT("WBP_VerdictPage/KickerText")).Contains(FEvoScreen::GetSimulation()->GetLevel()->Title.ToString()); }));
		TestTrue(TEXT("Il donne le compte du dernier jour, et ce qui manquait"), S.InGame([]()
		{
			const FEvoVerdict& V = FEvoScreen::GetHUD()->GetPages()->Make<UEvoVerdictPageWidget>()->GetVerdict();
			return V.bValid && !V.bWon && V.Have < V.Need && V.Points.Num() >= 3 && !V.Story.IsEmpty();
		}));
		TestTrue(TEXT("Le temps est arrêté"), S.InGame([]() { return UEvoSimulationSubsystem::Get(FEvoScreen::GetWorld())->IsPaused(); }));
	});

	It(TEXT("Une photographie est gardée avec sa carte, se retrouve dans l'album, et part avec ses fichiers"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		FEvoScreen& S = *Screen;
		if (!S.OpenPlanet()) { return; }
		S.InGame([]() { FEvoScreen::LookAt(FEvoScreen::GetSimulation()->GetCreatures()[0].Cell, 0.2f); });
		S.Press(EKeys::P);
		S.Click(TEXT("WBP_Observe/ShootButton"));
		if (!S.Expect(TEXT("La photographie est sur le disque, avec sa carte postale"), []()
		{
			UEvoAlbumSubsystem& Album = *UEvoAlbumSubsystem::Get(FEvoScreen::GetWorld());
			if (Album.GetPhotos().Num() != 1) { return false; }
			Album.Settle();
			TArray<FString> Files;
			IFileManager::Get().FindFiles(Files, *(Album.GetFolder() / TEXT("*.*")), true, false);
			return Files.Num() == 2 && Album.GetPhotos()[0].Width > 600 && !Album.GetPhotos()[0].Title.IsEmpty();
		}, 30.)) { return; }
		S.Click(TEXT("WBP_Observe/AlbumButton"));
		if (!S.ExpectShown(TEXT("WBP_AlbumView"), 20.)) { return; }
		S.InGame([]() { FEvoScreen::GetHUD()->ShowPhotos(UEvoAlbumSubsystem::Get(FEvoScreen::GetWorld())->GetPhotos()[0].Number); });
		S.Click(TEXT("WBP_AlbumView/DeleteButton"));
		S.Click(TEXT("WBP_AlbumView/EraseButton"));
		S.Expect(TEXT("Elle a quitté l'album et le disque"), []()
		{
			UEvoAlbumSubsystem& Album = *UEvoAlbumSubsystem::Get(FEvoScreen::GetWorld());
			TArray<FString> Files;
			IFileManager::Get().FindFiles(Files, *(Album.GetFolder() / TEXT("*.*")), true, false);
			return Album.GetPhotos().IsEmpty() && Files.IsEmpty();
		});
	});

	It(TEXT("En observation, le cadre et l'heure de la lumière se choisissent, puis tout revient ; la fiche de l'animal garde ses photographies"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		FEvoScreen& S = *Screen;
		if (!S.OpenPlanet(1000, 4.f, true)) { return; }
		static auto Sky = []() -> const AEvoSkyEnvironment& { return **TActorIterator<AEvoSkyEnvironment>(FEvoScreen::GetWorld()); };
		static auto Album = []() -> UEvoAlbumSubsystem& { return *UEvoAlbumSubsystem::Get(FEvoScreen::GetWorld()); };
		const int32 Animal = S.InGame([]() { const int32 Id = FEvoScreen::GetSimulation()->GetCreatures()[0].Id; FEvoScreen::GetPlayer()->GetSelection().VisitCreature(Id); return Id; });
		S.ExpectShown(TEXT("WBP_AnimalCard"));
		const float Sun = S.InGame([]() { return Sky().GetSunAngle(); });
		const uint32 World = S.InGame([]() { return FEvoScreen::GetSimulation()->ComputeStateChecksum(); });
		S.Press(EKeys::P);
		if (!S.ExpectShown(TEXT("WBP_Observe/WideButton"))) { return; }
		S.ClickIn(TEXT("WBP_Observe/LightTrack"), FVector2D(0.5));
		S.Expect(TEXT("Il est midi là où regarde la caméra"), []() { return FMath::Abs(Sky().GetHourAt(FEvoScreen::GetPlayer()->GetSelection().GetCamera()->GetFocusDirection()) - 12.f) < 1.f; });
		struct FFrame { const TCHAR* Button; float Shape; };
		int32 Kept = 0;
		for (const FFrame& One : { FFrame{ TEXT("WBP_Observe/WideButton"), 16.f / 9.f }, FFrame{ TEXT("WBP_Observe/SquareButton"), 1.f } })
		{
			S.Click(One.Button);
			S.Click(TEXT("WBP_Observe/ShootButton"));
			++Kept;
			if (!S.Expect(TEXT("La photographie est gardée"), [Kept]() { return Album().GetPhotos().Num() == Kept; }, 30.)) { return; }
			TestNearlyEqual(FString::Printf(TEXT("Largeur sur hauteur avec %s"), One.Button), S.InGame([]() { return float(Album().GetPhotos()[0].Width) / Album().GetPhotos()[0].Height; }), One.Shape, 0.02f);
		}
		S.Press(EKeys::P);
		S.ExpectHidden(TEXT("WBP_Observe"));
		S.Expect(TEXT("Le soleil de la partie est revenu"), [Sun]() { return !Sky().IsHeld() && FMath::Abs(FMath::FindDeltaAngleDegrees(Sky().GetSunAngle(), Sun)) < 0.5f; });
		TestEqual(TEXT("Le monde après ces regards"), S.InGame([]() { return FEvoScreen::GetSimulation()->ComputeStateChecksum(); }), World);
		S.InGame([Animal]() { FEvoScreen::GetHUD()->ShowAnimal(Animal); });
		S.Expect(TEXT("Ses photographies sont sur sa fiche"), [Animal, Kept]()
		{
			const TArray<int32>& Shots = FEvoScreen::GetHUD()->GetPages()->Make<UEvoAnimalPageWidget>()->GetShots();
			return Shots.Num() == Kept && !Shots.ContainsByPredicate([Animal](int32 One) { return Album().Find(One)->Creature != Animal; });
		});
	});

	AfterEach(EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]() { Screen.Reset(); });
}

#endif
