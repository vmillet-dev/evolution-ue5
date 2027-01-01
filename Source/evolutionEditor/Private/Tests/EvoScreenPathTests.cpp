// Evolution — from the menu to a planet and back, as a player does it: with the mouse, with the keys alone, with a gamepad.

#include "Tests/EvoScreen.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Camera/PlayerCameraManager.h"
#include "Game/EvoPlayerController.h"
#include "UI/EvoScreensComponent.h"
#include "Save/EvoPlanetSubsystem.h"
#include "Save/EvoStore.h"
#include "Simulation/EvoHexGrid.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "UI/EvoHUDWidget.h"
#include "UI/EvoNewsSubsystem.h"

BEGIN_DEFINE_SPEC(FEvoScreenPathSpec, "Evolution.Interface.Parcours", EvoScreen::Flags)
	TUniquePtr<FEvoScreen> Screen;

	static float GetTime() { return FEvoScreen::InGame([]() { return FEvoScreen::GetSimulation()->GetSimTime(); }); }
	/** Whoever comes back finds the planet at the minute it was left. */
	void ExpectSameTime(float Left)
	{
		const float Now = GetTime();
		TestTrue(FString::Printf(TEXT("Partie reprise à %.1f s, quittée à %.1f s"), Now, Left), Now >= Left - 1.f && Now < Left + 20.f);
	}
END_DEFINE_SPEC(FEvoScreenPathSpec)

void FEvoScreenPathSpec::Define()
{
	BeforeEach(EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]() { Screen = MakeUnique<FEvoScreen>(*this); });

	It(TEXT("À la souris : une première planète, la pause, les options, le menu, puis la même planète à la même minute"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		FEvoScreen& S = *Screen;
		if (!S.OpenMenu()) { return; }
		TestFalse(TEXT("Il y a déjà une partie à reprendre"), S.InGame([]() { return FEvoScreen::IsShown(TEXT("WBP_MainMenu/ResumeButton")); }));
		if (!S.Click(TEXT("WBP_MainMenu/FirstButton")) || !S.Click(TEXT("WBP_NewWorld/StartButton")) || !S.ExpectPlanet()) { return; }
		S.InGame([]() { FEvoScreen::GetSimulation()->RunFor(90.f); });

		S.Press(EKeys::Escape);
		if (!S.Click(TEXT("WBP_PauseMenu/OptionsButton")) || !S.ExpectShown(TEXT("WBP_OptionsPage"))) { return; }
		S.Click(TEXT("WBP_OptionsPage/TabPart[1]/Button"));
		S.Press(EKeys::Escape);
		if (!S.ExpectShown(TEXT("WBP_PauseMenu/MainMenuButton"))) { return; }
		const float Left = GetTime();
		S.Click(TEXT("WBP_PauseMenu/MainMenuButton"));
		if (!S.ExpectShown(TEXT("WBP_MainMenu/ResumeButton"), 60.)) { return; }
		S.Click(TEXT("WBP_MainMenu/ResumeButton"));
		if (S.ExpectPlanet()) { ExpectSameTime(Left); }
	});

	It(TEXT("Une nouvelle planète montre son premier troupeau, née dans le menu ou ouverte directement"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		FEvoScreen& S = *Screen;
		auto SeesHerd = []()
		{
			// Seen from the centre of the planet, the middle of the herd is the middle of the view: one animal alone may stand fifteen degrees away from the others.
			const FVector3f Eye(FEvoScreen::GetPlayer()->PlayerCameraManager->GetCameraLocation().GetSafeNormal());
			FVector3f Middle = FVector3f::ZeroVector;
			for (const FEvoCreature& Creature : FEvoScreen::GetSimulation()->GetCreatures())
			{
				Middle += FEvoScreen::GetSimulation()->GetGrid().GetCellCenter(Creature.Cell);
			}
			return Eye.Dot(Middle.GetSafeNormal()) > FMath::Cos(FMath::DegreesToRadians(3.f));
		};
		if (!S.OpenMenu() || !S.Click(TEXT("WBP_MainMenu/FirstButton")) || !S.Click(TEXT("WBP_NewWorld/StartButton")) || !S.ExpectPlanet()) { return; }
		S.Expect(TEXT("Née dans le menu, elle se tourne vers ses animaux"), SeesHerd);
		S.Quit();
		if (S.OpenPlanet(1000)) { S.Expect(TEXT("Ouverte directement, elle les montre"), SeesHerd); }
	});

	It(TEXT("La fenêtre fermée d'un coup garde la planète telle qu'on la quitte, même juste après une sauvegarde"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		FEvoScreen& S = *Screen;
		if (!S.OpenPlanet()) { return; }
		// A moment keeps itself, then the planet lives five minutes in a few seconds, as it does at x100.
		S.InGame([]()
		{
			UEvoPlanetSubsystem& Planets = *UEvoPlanetSubsystem::Get(FEvoScreen::GetWorld());
			Planets.KeepNow(FEvoScreen::GetWorld(), EEvoMomentKind::Auto);
			FEvoScreen::GetSimulation()->RunFor(300.f);
		});
		const float Left = GetTime();
		const int32 Animals = FEvoScreen::InGame([]() { return FEvoScreen::GetSimulation()->GetTotalPopulation(); });
		S.Quit();
		if (!S.OpenMenu() || !S.Click(TEXT("WBP_MainMenu/ResumeButton")) || !S.ExpectPlanet()) { return; }
		ExpectSameTime(Left);
		TestTrue(TEXT("Animaux retrouvés"), FMath::Abs(FEvoScreen::InGame([]() { return FEvoScreen::GetSimulation()->GetTotalPopulation(); }) - Animals) <= 0.1f * Animals);
	});

	It(TEXT("La fenêtre fermée quand le disque refuse : la dernière copie revient au lancement suivant, et une carte dit ce qui manque"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		FEvoScreen& S = *Screen;
		// The game says in its log too that nobody could be told.
		AddExpectedError(TEXT("could not be kept as it was left"), EAutomationExpectedErrorFlags::Contains, 1);
		AddExpectedMessage(TEXT("records could not be written"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, -1);
		if (!S.OpenPlanet())
		{
			return;
		}
		S.InGame([]() { FEvoScreen::GetSimulation()->RunFor(90.f); });
		const float Kept = GetTime();
		if (!TestTrue(TEXT("La sauvegarde automatique réussit"), S.InGame([]() { return UEvoPlanetSubsystem::Get(FEvoScreen::GetWorld())->KeepNow(FEvoScreen::GetWorld(), EEvoMomentKind::Auto); })))
		{
			return;
		}
		S.InGame([]()
		{
			FEvoScreen::GetSimulation()->RunFor(300.f);
			EvoStore::Fault = [](EEvoDiskStep, const FString&, int64) { return EEvoDiskFault::Refuse; };
		});
		S.Quit();
		S.InGame([]() { EvoStore::Fault = nullptr; });
		if (!S.OpenMenu() || !S.Click(TEXT("WBP_MainMenu/ResumeButton")) || !S.ExpectPlanet())
		{
			return;
		}
		ExpectSameTime(Kept);
		S.Expect(TEXT("Une carte dit que la fin de la partie manque"), []() { return UEvoNewsSubsystem::Get(FEvoScreen::GetWorld())->GetTold(EEvoNewsSize::Medium) > 0 && FEvoScreen::Says(TEXT("WBP_HUD"), UEvoNewsSubsystem::WriteInterruption(FDateTime::UtcNow()).Title.ToString()); });
	});

	It(TEXT("Au clavier seul, sans jamais toucher la souris"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		FEvoScreen& S = *Screen;
		if (!S.OpenMenu() || !S.WalkTo(TEXT("WBP_MainMenu/FirstButton"), EKeys::Down)) { return; }
		S.Press(EKeys::Enter);
		if (!S.ExpectShown(TEXT("WBP_NewWorld/StartButton")) || !S.WalkTo(TEXT("WBP_NewWorld/StartButton"), EKeys::Tab, 30)) { return; }
		S.Press(EKeys::Enter);
		if (!S.ExpectPlanet()) { return; }
		S.InGame([]() { FEvoScreen::GetSimulation()->RunFor(90.f); });

		S.Press(EKeys::Escape);
		if (!S.ExpectShown(TEXT("WBP_PauseMenu/OptionsButton")) || !S.WalkTo(TEXT("WBP_PauseMenu/OptionsButton"), EKeys::Down)) { return; }
		S.Press(EKeys::Enter);
		if (!S.ExpectShown(TEXT("WBP_OptionsPage"))) { return; }
		S.Press(EKeys::Escape);
		if (!S.Expect(TEXT("Échap revient au bouton d'où l'on venait"), []() { return FEvoScreen::HasKeys(TEXT("WBP_PauseMenu/OptionsButton")); }) || !S.WalkTo(TEXT("WBP_PauseMenu/MainMenuButton"), EKeys::Down)) { return; }
		const float Left = GetTime();
		S.Press(EKeys::Enter);
		if (!S.ExpectShown(TEXT("WBP_MainMenu/ResumeButton"), 60.) || !S.WalkTo(TEXT("WBP_MainMenu/ResumeButton"), EKeys::Down)) { return; }
		S.Press(EKeys::Enter);
		if (S.ExpectPlanet()) { ExpectSameTime(Left); }
	});

	It(TEXT("À la manette : les menus et les pages se parcourent, B revient, Start met en pause"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		FEvoScreen& S = *Screen;
		if (!S.OpenPlanet()) { return; }
		S.PressPad(EKeys::Gamepad_Special_Right);
		if (!S.ExpectShown(TEXT("WBP_PauseMenu/PlanetsButton")) || !S.WalkTo(TEXT("WBP_PauseMenu/PlanetsButton"), EKeys::Gamepad_DPad_Down)) { return; }
		S.PressPad(EKeys::Gamepad_FaceButton_Bottom);
		if (!S.ExpectShown(TEXT("WBP_PlanetsPage"))) { return; }
		S.PressPad(EKeys::Gamepad_FaceButton_Right);
		S.ExpectHidden(TEXT("WBP_PlanetsPage"));
		S.PressPad(EKeys::Gamepad_FaceButton_Right);
		S.ExpectHidden(TEXT("WBP_PauseMenu"));
	});

	It(TEXT("Un clic à côté des menus ne perd pas le clavier"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		FEvoScreen& S = *Screen;
		if (!S.OpenMenu()) { return; }
		S.ClickAt({ 0.8, 0.5 });
		if (S.WalkTo(TEXT("WBP_MainMenu/OptionsButton"), EKeys::Down)) { S.Press(EKeys::Enter); }
		if (!S.ExpectShown(TEXT("WBP_OptionsPage"))) { return; }
		S.ClickAt({ 0.02, 0.98 });
		S.Press(EKeys::Escape);
		S.ExpectHidden(TEXT("WBP_OptionsPage"));
	});

	AfterEach(EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		FEvoScreen::InGame([]() { EvoStore::Fault = nullptr; });
		Screen.Reset();
	});
}

BEGIN_DEFINE_SPEC(FEvoScreenPauseSpec, "Evolution.Interface.Pause", EvoScreen::Flags)
	TUniquePtr<FEvoScreen> Screen;

	/** What a key could move behind the menu, in one line. */
	static FString ReadGame()
	{
		return FEvoScreen::InGame([]()
		{
			if (!FEvoScreen::GetHUD() || !FEvoScreen::GetSimulation()) { return FString(TEXT("aucune partie à l'écran")); }
			const AEvoPlayerController& Player = *FEvoScreen::GetPlayer();
			const UEvoSimulation& Sim = *FEvoScreen::GetSimulation();
			return FString::Printf(TEXT("pas %lld, vitesse %d, outil %d, carte %d, animal %d, suivi %d, tiroir %d, vue %s %s"), Sim.GetStepCount(), int32(UEvoSimulationSubsystem::Get(&Sim)->GetTimeSpeed()), Player.GetSelectedPowerIndex(),
				Player.GetHeatmap(), Player.GetSelectedCreature(), Player.GetFollowedCreature(), int32(Player.GetHUDWidget()->GetShelf()), *Player.PlayerCameraManager->GetCameraLocation().ToCompactString(), *Player.PlayerCameraManager->GetCameraRotation().ToCompactString());
		});
	}
END_DEFINE_SPEC(FEvoScreenPauseSpec)

void FEvoScreenPauseSpec::Define()
{
	BeforeEach(EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]() { Screen = MakeUnique<FEvoScreen>(*this); });

	It(TEXT("Rien ne bouge derrière le menu, quels que soient les touches et les clics, et le jeu répond de nouveau ensuite"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		FEvoScreen& S = *Screen;
		if (!S.OpenPlanet()) { return; }
		S.InGame([]() { UEvoSimulationSubsystem::Get(FEvoScreen::GetWorld())->SetTimeSpeed(EEvoTimeSpeed::Fast); });
		S.Wait(0.5);
		S.Press(EKeys::Escape);
		if (!S.ExpectShown(TEXT("WBP_PauseMenu/ResumeButton"))) { return; }
		S.Wait(0.3);
		const FString Before = ReadGame();
		for (const FKey& Key : { EKeys::H, EKeys::F, EKeys::N, EKeys::One, EKeys::Two, EKeys::Z, EKeys::Add, EKeys::P }) { S.Press(Key); }
		S.ClickAt({ 0.75, 0.5 });
		S.Wheel(3.f);
		S.Wait(0.3);
		TestEqual(TEXT("La partie derrière le menu"), ReadGame(), Before);
		S.Press(EKeys::Escape);
		S.ExpectHidden(TEXT("WBP_PauseMenu"));
		const int64 Step = S.InGame([]() { return FEvoScreen::GetSimulation()->GetStepCount(); });
		S.Expect(TEXT("Le temps repart à la même vitesse"), [Step]() { return FEvoScreen::GetSimulation()->GetStepCount() > Step && UEvoSimulationSubsystem::Get(FEvoScreen::GetWorld())->GetTimeSpeed() == EEvoTimeSpeed::Fast; });
		S.Press(EKeys::H);
		S.Expect(TEXT("H montre une carte"), []() { return FEvoScreen::GetPlayer()->GetHeatmap() != 0; });
	});

	It(TEXT("Recommencer demande d'abord, garde la planète d'avant, puis repart du premier jour"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		FEvoScreen& S = *Screen;
		if (!S.OpenPlanet(64352, 2.f)) { return; }
		S.Press(EKeys::Escape);
		S.Click(TEXT("WBP_PauseMenu/RestartButton"));
		if (!S.ExpectShown(TEXT("WBP_PauseMenu/QuestionPart"))) { return; }
		S.Click(TEXT("WBP_PauseMenu/StayButton"));
		if (!S.ExpectShown(TEXT("WBP_PauseMenu/RestartButton"))) { return; }
		TestTrue(TEXT("Répondre non ne recommence rien"), S.InGame([]() { return FEvoScreen::GetSimulation()->GetSimTime() > 100.f; }));
		S.Click(TEXT("WBP_PauseMenu/RestartButton"));
		S.Click(TEXT("WBP_PauseMenu/ConfirmButton"));
		if (!S.Expect(TEXT("La planète repart du premier jour"), []() { return FEvoScreen::GetSimulation() && FEvoScreen::GetSimulation()->GetSimTime() < 60.f && !FEvoScreen::GetPlayer()->GetScreens().IsPaused(); }, 30.))
		{
			return;
		}
		TestTrue(TEXT("Le jeu n'est pas resté en pause, et le monde d'avant est gardé"), S.InGame([]()
		{
			const FEvoPlanetEntry* Planet = UEvoPlanetSubsystem::Get(FEvoScreen::GetWorld())->GetCurrent();
			return !FEvoScreen::GetWorld()->IsPaused() && Planet && Planet->Moments.Num() == 1;
		}));
	});

	It(TEXT("Un disque qui refuse retient le joueur, lui dit pourquoi, et ne touche pas à la partie"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		FEvoScreen& S = *Screen;
		if (!S.OpenPlanet(64352, 2.f)) { return; }
		AddExpectedMessage(TEXT("records could not be written"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, -1);
		S.InGame([]() { EvoStore::Fault = [](EEvoDiskStep, const FString&, int64) { return EEvoDiskFault::Refuse; }; });
		S.Press(EKeys::Escape);
		S.Click(TEXT("WBP_PauseMenu/SaveButton"));
		S.Expect(TEXT("Le refus est écrit dans le menu"), []() { return !FEvoScreen::GetText(TEXT("WBP_PauseMenu/StatusText")).IsEmpty(); });
		const FString Before = ReadGame();
		S.Click(TEXT("WBP_PauseMenu/MainMenuButton"));
		S.ExpectShown(TEXT("WBP_PauseMenu/QuestionPart"));
		TestEqual(TEXT("La partie n'a pas bougé"), ReadGame(), Before);
		S.Click(TEXT("WBP_PauseMenu/StayButton"));
		S.InGame([]() { EvoStore::Fault = nullptr; });
		S.Click(TEXT("WBP_PauseMenu/MainMenuButton"));
		S.ExpectShown(TEXT("WBP_MainMenu/ResumeButton"), 60.);
	});

	It(TEXT("Le temps arrêté se voit : l'heure le dit et un trait borde l'écran, puis tout s'efface"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		FEvoScreen& S = *Screen;
		if (!S.OpenPlanet()) { return; }
		S.ExpectShown(TEXT("WBP_HUD/StopFrame"));
		const FString Stopped = S.InGame([]() { return FEvoScreen::GetText(TEXT("WBP_TimePanel/SeasonText")); });
		S.Press(EKeys::SpaceBar);
		S.ExpectHidden(TEXT("WBP_HUD/StopFrame"));
		S.Expect(TEXT("La saison remplace l'annonce"), [Stopped]() { const FString Now = FEvoScreen::GetText(TEXT("WBP_TimePanel/SeasonText")); return !Now.IsEmpty() && Now != Stopped; });
	});

	AfterEach(EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		FEvoScreen::InGame([]() { EvoStore::Fault = nullptr; });
		Screen.Reset();
	});
}

#endif
