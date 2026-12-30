// Evolution — the pages of the menus: the planets kept, a new one, the challenges, the options and the keys.

#include "Tests/EvoScreen.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Core/EvoInputSettings.h"
#include "Core/EvoOptionChoices.h"
#include "Core/EvoOptions.h"
#include "Core/EvoSettings.h"
#include "Creatures/EvoCreatureRendererComponent.h"
#include "Engine/Engine.h"
#include "Engine/UserInterfaceSettings.h"
#include "UI/EvoJourneySubsystem.h"
#include "Game/EvoPlayerController.h"
#include "Planet/EvoSelectionComponent.h"
#include "Misc/FileHelper.h"
#include "Planet/EvoOrbitCameraPawn.h"
#include "Planet/EvoPlanet.h"
#include "Powers/EvoPowerDefinition.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Save/EvoPlanetSubsystem.h"
#include "Simulation/EvoLevelDefinition.h"
#include "Simulation/EvoSimulation.h"
#include "UI/EvoCollectionTell.h"
#include "UI/EvoCollectionViewWidget.h"
#include "UI/EvoGameTell.h"
#include "UI/EvoHUDWidget.h"
#include "UI/EvoMainMenuWidget.h"
#include "UI/EvoNewsSubsystem.h"
#include "UI/EvoNewWorldPageWidget.h"
#include "UI/EvoOptionsPageWidget.h"
#include "UI/EvoPlanetsPageWidget.h"
#include "UI/EvoUIStyle.h"
#include "UI/Kit/EvoRows.h"

BEGIN_DEFINE_SPEC(FEvoScreenMenuSpec, "Evolution.Interface.Menus", EvoScreen::Flags)
	TUniquePtr<FEvoScreen> Screen;

	static UEvoPlanetSubsystem& Planets() { return *UEvoPlanetSubsystem::Get(FEvoScreen::GetWorld()); }
	static UEvoPlanetsPageWidget& PlanetsPage() { return *CastChecked<UEvoPlanetsPageWidget>(FEvoScreen::Find(TEXT("WBP_PlanetsPage"))); }
	static UEvoNewWorldPageWidget& NewWorld() { return *CastChecked<UEvoNewWorldPageWidget>(FEvoScreen::Find(TEXT("WBP_NewWorld"))); }
	static UEvoOptionsPageWidget& OptionsPage() { return *CastChecked<UEvoOptionsPageWidget>(FEvoScreen::Find(TEXT("WBP_OptionsPage"))); }
	/** A planet with a moment at two minutes, another at five; then its list, from the pause. */
	bool OpenKeptPlanets()
	{
		FEvoScreen& S = *Screen;
		if (!S.OpenPlanet(64352, 2.f)) { return false; }
		S.InGame([]() { FEvoScreen::LookAt(FEvoScreen::GetSimulation()->GetCreatures()[0].Cell, 0.4f); });
		S.Wait(0.3);
		const bool bKept = S.InGame([]()
		{
			const bool bFirst = Planets().KeepNow(FEvoScreen::GetWorld(), EEvoMomentKind::Kept);
			FEvoScreen::GetSimulation()->RunFor(180.f);
			FEvoScreen::LookAt(FEvoScreen::GetSimulation()->GetCreatures()[0].Cell, 1.5f);
			return bFirst && Planets().KeepNow(FEvoScreen::GetWorld(), EEvoMomentKind::Kept);
		});
		if (!TestTrue(TEXT("Deux moments sont gardés"), bKept)) { return false; }
		S.Press(EKeys::Escape);
		return S.Click(TEXT("WBP_PauseMenu/PlanetsButton")) && S.ExpectShown(TEXT("WBP_PlanetsPage/GoButton"));
	}
	bool OpenNewWorld()
	{
		return Screen->OpenMenu() && Screen->Click(TEXT("WBP_MainMenu/FirstButton")) && Screen->Expect(TEXT("La planète est peinte"), []() { return FEvoScreen::IsShown(TEXT("WBP_NewWorld")) && NewWorld().IsSettled() && NewWorld().GetShown(); }, 30.);
	}
	bool OpenOptions(int32 Tab)
	{
		return Screen->OpenPlanet() && (Screen->Press(EKeys::Escape), Screen->Click(TEXT("WBP_PauseMenu/OptionsButton"))) && Screen->ExpectShown(TEXT("WBP_OptionsPage")) && Screen->Click(*FString::Printf(TEXT("WBP_OptionsPage/TabPart[%d]/Button"), Tab));
	}
	static FKey GetKey(FName Action) { return FEvoScreen::InGame([Action]() { return UEvoInputSettings::Get(FEvoScreen::GetWorld())->GetKey(Action); }); }
	/** Rank of the row of an action among those of the page. */
	static int32 FindKeyRow(FName Action)
	{
		return FEvoScreen::InGame([Action]()
		{
			for (int32 I = 0; I < 12; ++I) { const UEvoKeyRow* Row = Cast<UEvoKeyRow>(FEvoScreen::Find(FString::Printf(TEXT("WBP_OptionsPage/KeyPart[%d]"), I))); if (Row && Row->Action == Action) { return I; } }
			return int32(INDEX_NONE);
		});
	}
END_DEFINE_SPEC(FEvoScreenMenuSpec)

void FEvoScreenMenuSpec::Define()
{
	BeforeEach(EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]() { Screen = MakeUnique<FEvoScreen>(*this); });

	It(TEXT("Le menu montre la dernière planète, vivante derrière lui, et rien de ce décor n'est jamais gardé"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		FEvoScreen& S = *Screen;
		if (!S.OpenPlanet(1000, 3.f) || !TestTrue(TEXT("La planète est gardée"), S.InGame([]() { return Planets().KeepNow(FEvoScreen::GetWorld(), EEvoMomentKind::Kept); }))) { return; }
		S.Quit();
		if (!S.OpenMenu() || !S.ExpectShown(TEXT("WBP_MainMenu/ResumePart"))) { return; }
		S.Expect(TEXT("Elle est derrière le menu, à la minute où elle a été laissée ou un peu après"), []() { const UEvoSimulation* Sim = FEvoScreen::GetSimulation(); return Sim && Sim->HasWorld() && Sim->GetSeed() == 1000 && Sim->GetSimTime() >= 179.f; });
		TestTrue(TEXT("Le bouton la nomme"), S.InGame([]() { return FEvoScreen::GetText(TEXT("WBP_MainMenu/ResumeLine")).Contains(Planets().GetName(*Planets().GetLast()).ToString()); }));
		TestFalse(TEXT("Le décor du menu peut être gardé"), S.InGame([]() { return Planets().CanKeep(FEvoScreen::GetWorld()) || Planets().KeepNow(FEvoScreen::GetWorld(), EEvoMomentKind::Kept); }));
	});

	Describe(TEXT("Mes planètes"), [this]()
	{
		It(TEXT("ramènent à un moment choisi sur la ligne du temps"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
		{
			FEvoScreen& S = *Screen;
			if (!OpenKeptPlanets()) { return; }
			// The line: the first day, two moments, the world of now. The first moment was seen from close.
			const TArray<int32> Marks = S.InGame([]() { return PlanetsPage().GetMarks(); });
			if (!TestEqual(TEXT("Repères de la ligne"), Marks.Num(), 4)) { return; }
			S.InGame([Marks]() { PlanetsPage().ChooseMoment(Marks[1]); });
			S.Click(TEXT("WBP_PlanetsPage/GoButton"));
			if (!S.Expect(TEXT("Le monde quitté est remplacé"), []() { return FEvoScreen::GetSimulation() && FEvoScreen::GetSimulation()->GetSimTime() < 200.f; }, 60.) || !S.ExpectPlanet()) { return; }
			const float Now = S.InGame([]() { return FEvoScreen::GetSimulation()->GetSimTime(); });
			TestTrue(FString::Printf(TEXT("La partie est à %.0f s, au moment gardé à la deuxième minute"), Now), Now > 119.f && Now < 150.f);
			TestNearlyEqual(TEXT("Hauteur de la caméra, là où elle a été laissée"), S.InGame([]() { return FEvoScreen::GetPlayer()->GetSelection().GetCamera()->GetPlace().TargetAltitude; }), 0.4f, 0.02f);
		});

		It(TEXT("se renomment au clavier, se copient, se suppriment et reviennent"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
		{
			FEvoScreen& S = *Screen;
			if (!OpenKeptPlanets()) { return; }
			const uint32 Id = S.InGame([]() { return PlanetsPage().GetChosen(); });
			S.Click(TEXT("WBP_PlanetTile/RenameButton"));
			S.ExpectShown(TEXT("WBP_PlanetTile/NameBox"));
			S.Type(TEXT("Zoubiland"));
			S.Press(EKeys::Enter);
			S.Expect(TEXT("La planète porte le nom tapé"), [Id]() { return Planets().GetName(*Planets().Find(Id)).ToString() == TEXT("Zoubiland"); });
			// The world of now has no file yet: a moment kept has one.
			S.InGame([]() { PlanetsPage().ChooseMoment(PlanetsPage().GetMarks()[1]); });
			S.Click(TEXT("WBP_PlanetsPage/CopyButton"));
			S.Expect(TEXT("La copie est une seconde planète"), []() { return Planets().GetPlanets().Num() == 2; });
			// The copy is not the one being played: it can go.
			const uint32 Copy = S.InGame([Id]() { for (const FEvoPlanetEntry* One : Planets().GetPlanets()) { if (One->Id != Id) { PlanetsPage().Choose(One->Id); return One->Id; } } return 0u; });
			S.Click(TEXT("WBP_PlanetsPage/DeleteButton"));
			if (!S.Click(TEXT("WBP_PlanetsPage/TakeButton"))) { return; }
			S.Expect(TEXT("Elle est dans la corbeille"), [Copy]() { return Planets().GetPlanets(true).Num() == 1 && Planets().GetPlanets(true)[0]->Id == Copy; });
			S.Click(TEXT("WBP_PlanetsPage/UndoButton"));
			S.Expect(TEXT("Annuler la rend"), []() { return Planets().GetPlanets(true).IsEmpty() && Planets().GetPlanets().Num() == 2; });
		});

		It(TEXT("laissent le joueur où il est quand un fichier est abîmé, et lui disent pourquoi"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
		{
			FEvoScreen& S = *Screen;
			if (!OpenKeptPlanets()) { return; }
			const float Before = S.InGame([]()
			{
				const int32 First = PlanetsPage().GetMarks()[1];
				PlanetsPage().ChooseMoment(First);
				Planets().Settle();
				TArray<uint8> Bytes;
				FFileHelper::LoadFileToArray(Bytes, *Planets().GetPath(PlanetsPage().GetChosen(), First));
				Bytes[Bytes.Num() - 500] ^= 0x5A;
				FFileHelper::SaveArrayToFile(Bytes, *Planets().GetPath(PlanetsPage().GetChosen(), First));
				return FEvoScreen::GetSimulation()->GetSimTime();
			});
			S.Click(TEXT("WBP_PlanetsPage/GoButton"));
			S.Expect(TEXT("La raison est écrite sur la page"), []() { return !FEvoScreen::GetText(TEXT("WBP_PlanetsPage/StatusText")).IsEmpty(); }, 30.);
			S.Expect(TEXT("Le voyage est abandonné"), []() { return !FEvoScreen::GetJourneys()->IsTravelling(); });
			TestEqual(TEXT("Heure du monde resté à l'écran (s)"), S.InGame([]() { return FEvoScreen::GetSimulation()->GetSimTime(); }), Before);
		});
	});

	It(TEXT("La collection réunit toutes les planètes : les vivants d'ici, ceux des autres, chacun sous le nom de la sienne"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		FEvoScreen& S = *Screen;
		if (!S.OpenPlanet(8919, 15.f)) { return; }
		if (!TestTrue(TEXT("La première planète est gardée"), S.InGame([]() { return Planets().KeepNow(FEvoScreen::GetWorld(), EEvoMomentKind::Kept); }))) { return; }
		S.Quit();
		if (!S.OpenPlanet(1000, 4.f)) { return; }
		S.InGame([]() { FEvoScreen::GetHUD()->ShowBook(EEvoBookPage::Collection); });
		if (!S.ExpectShown(TEXT("WBP_CollectionView/WherePart[0]")) || !S.Click(TEXT("WBP_CollectionView/WherePart[1]/Button"))) { return; }
		static auto View = []() -> UEvoCollectionViewWidget& { return *CastChecked<UEvoCollectionViewWidget>(FEvoScreen::Find(TEXT("WBP_CollectionView"))); };
		S.Expect(TEXT("Elle montre toutes les planètes"), []() { return View().ShowsAll() && !View().GetElsewhere().IsEmpty(); });
		const TArray<FString> Faults = S.InGame([]()
		{
			TArray<FString> Out;
			const UEvoSimulation& Sim = *FEvoScreen::GetSimulation();
			int32 Here = 0, Elsewhere = 0;
			for (const FEvoSpecies& One : Sim.GetAllSpecies()) { Here += EvoCollectionTell::Alive(FEvoScreen::GetWorld(), One) > 0; }
			for (const FEvoPlanetEntry* One : Planets().GetPlanets()) { if (One != Planets().GetCurrent()) { Elsewhere += FMath::Min(5, One->GetNewest()->Species); } }
			if (View().GetSpeciesHere().Num() != Here) { Out.Add(FString::Printf(TEXT("%d espèces d'ici sur %d"), View().GetSpeciesHere().Num(), Here)); }
			if (View().GetElsewhere().Num() != Elsewhere) { Out.Add(FString::Printf(TEXT("%d espèces des autres planètes sur %d"), View().GetElsewhere().Num(), Elsewhere)); }
			for (const auto& One : View().GetElsewhere()) { if (One.Place.IsEmpty()) { Out.Add(TEXT("Une espèce ne dit pas où elle vit")); } }
			return Out;
		});
		for (const FString& One : Faults) { AddError(One); }
	});

	Describe(TEXT("La nouvelle planète"), [this]()
	{
		It(TEXT("est celle qui commence, avec le relief montré, même après un curseur déplacé"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
		{
			FEvoScreen& S = *Screen;
			if (!OpenNewWorld()) { return; }
			const uint32 Before = S.InGame([]() { return NewWorld().GetSetup().GetPrint(); });
			S.ClickIn(TEXT("WBP_NewWorld/WaterTrack"), { 0.85, 0.5 });
			if (!S.Expect(TEXT("Le curseur de l'eau change la planète, qui se repeint"), [Before]() { return NewWorld().GetSetup().GetPrint() != Before && NewWorld().IsSettled(); }, 30.)) { return; }
			TestGreaterThan(TEXT("Position du curseur"), S.InGame([]() { return NewWorld().GetSliders().Water; }), 0.7f);
			const TArray<float> Relief = S.InGame([]() { return TArray<float>(NewWorld().GetShown()->GetAltitudes()); });
			S.Click(TEXT("WBP_NewWorld/StartButton"));
			if (!S.ExpectPlanet()) { return; }
			TestTrue(TEXT("La partie commence sur ce relief"), S.InGame([&Relief]() { return TArray<float>(FEvoScreen::GetSimulation()->GetAltitudes()) == Relief && FEvoScreen::GetSimulation()->GetTotalPopulation() > 0; }));
		});

		It(TEXT("se partage par un code, et un code faux ne change rien"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
		{
			FEvoScreen& S = *Screen;
			if (!OpenNewWorld()) { return; }
			S.Click(TEXT("WBP_NewWorld/ShareButton"));
			auto Enter = [&S](const TCHAR* Code)
			{
				S.ClickIn(TEXT("WBP_NewWorld/CodeBox"), { 0.5, 0.5 });
				S.Type(Code);
				S.Press(EKeys::Enter);
				S.Wait(0.3);
				return S.InGame([]() { return NewWorld().GetCode(); });
			};
			if (!S.ExpectShown(TEXT("WBP_NewWorld/CodeBox"))) { return; }
			TestEqual(TEXT("Planète après un code valable"), Enter(TEXT("Archipelago-4242")), FString(TEXT("Archipelago-4242")));
			TestEqual(TEXT("Planète après un code faux"), Enter(TEXT("Nowhere-12")), FString(TEXT("Archipelago-4242")));
		});
	});

	It(TEXT("Chaque affiche dit ce que son défi demande, et la relever le commence"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		FEvoScreen& S = *Screen;
		if (!S.OpenMenu()) { return; }
		S.Click(TEXT("WBP_MainMenu/ChallengesButton"));
		if (!S.ExpectShown(TEXT("WBP_ChallengeCard/GoButton"), 30.)) { return; }
		for (const FString& One : S.InGame([]()
		{
			TArray<FString> Out;
			for (const TSoftObjectPtr<UEvoLevelDefinition>& Soft : UEvoProjectSettings::Get().Challenges)
			{
				const UEvoLevelDefinition& Level = *Soft.LoadSynchronous();
				if (!FEvoScreen::Says(TEXT("WBP_ChallengesPage"), Level.Title.ToString())) { continue; }
				for (const FEvoFact& Fact : EvoGameTell::Facts(Level)) { if (!FEvoScreen::Says(TEXT("WBP_ChallengesPage"), Fact.Text.ToString())) { Out.Add(FString::Printf(TEXT("L'affiche de %s ne dit pas « %s »"), *Level.Title.ToString(), *Fact.Text.ToString())); } }
			}
			return Out;
		})) { AddError(One); }
		S.Click(TEXT("WBP_ChallengeCard/GoButton"));
		if (S.ExpectPlanet()) { TestTrue(TEXT("La partie ouverte est un défi"), S.InGame([]() { return FEvoScreen::GetSimulation()->GetLevel()->Challenge.bEnabled; })); }
	});

	Describe(TEXT("Les options"), [this]()
	{
		It(TEXT("allument la réponse cliquée, l'appliquent, et la redonnent quand la page se rouvre"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
		{
			FEvoScreen& S = *Screen;
			if (!OpenOptions(0)) { return; }
			// Every answer of every line, but those that would change the editor itself.
			const TArray<TPair<FName, int32>> All = S.InGame([]()
			{
				TArray<TPair<FName, int32>> Out;
				for (const UEvoOptionRow* Row : OptionsPage().GetOptions()) { if (Row->Option != TEXT("Language") && Row->Option != TEXT("Window")) { for (int32 I = Row->NumAnswers() - 1; I >= 0; --I) { Out.Add({ Row->Option, I }); } } }
				return Out;
			});
			TestGreaterThan(TEXT("Réponses essayées"), All.Num(), 20);
			for (const TPair<FName, int32>& One : All)
			{
				const int32 Now = S.InGame([&One]() { EvoOptionChoices::Answer(One.Key, One.Value); return EvoOptionChoices::GetAnswer(One.Key); });
				TestEqual(FString::Printf(TEXT("Réponse gardée pour %s"), *One.Key.ToString()), Now, One.Value);
			}
			// A few of them by hand, with what they do.
			S.Click(TEXT("WBP_OptionsPage/TabPart[3]/Button"));
			S.InGame([]() { UEvoOptions::Get().Change([](FEvoOptionValues& V) { V = FEvoOptionValues(); }); });
			const int32 Scale = S.InGame([]() { return OptionsPage().GetOptions().IndexOfByPredicate([](const UEvoOptionRow* Row) { return Row->Option == TEXT("Scale"); }); });
			TestNotEqual(TEXT("Rang de la taille de l'interface"), Scale, int32(INDEX_NONE));
			// A real click on the answer of a line, found by its name in the designer.
			const FString Line = S.InGame([Scale]() { return OptionsPage().GetOptions()[Scale]->GetName(); });
			S.Click(*FString::Printf(TEXT("WBP_OptionsPage/%s/AnswerBox[0]/Button"), *Line));
			S.Expect(TEXT("La réponse cliquée est en vigueur"), []() { return EvoOptionChoices::GetAnswer(TEXT("Scale")) == 0; });
			TestNearlyEqual(TEXT("Taille de l'interface"), S.InGame([]() { return GetDefault<UUserInterfaceSettings>()->ApplicationScale; }), 0.9f, 0.001f);
			S.Press(EKeys::Escape);
			S.ExpectHidden(TEXT("WBP_OptionsPage"));
			S.Click(TEXT("WBP_PauseMenu/OptionsButton"));
			S.ExpectShown(TEXT("WBP_OptionsPage"));
			TestEqual(TEXT("Réponse à la réouverture"), S.InGame([]() { return EvoOptionChoices::GetAnswer(TEXT("Scale")); }), 0);
		});

		It(TEXT("font ce qu'elles disent, et laissent la partie comme elle est"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
		{
			FEvoScreen& S = *Screen;
			if (!S.OpenPlanet(64352, 1.f)) { return; }
			const TArray<FString> Faults = S.InGame([]()
			{
				TArray<FString> Out;
				auto Need = [&Out](bool bGood, const TCHAR* What) { if (!bGood) { Out.Add(What); } };
				auto Answer = [&Out](const TCHAR* Option, int32 Index) { if (!EvoOptionChoices::Answer(Option, Index)) { Out.Add(FString::Printf(TEXT("%s refuse la réponse %d"), Option, Index)); } };
				UEvoSimulation& Sim = *FEvoScreen::GetSimulation();
				AEvoPlayerController& Player = *FEvoScreen::GetPlayer();
				const uint32 World = Sim.ComputeStateChecksum();

				// Fewer shadows on a small machine, never another light.
				for (int32 Q = 0; Q < 3; ++Q)
				{
					Answer(TEXT("Quality"), Q);
					const Scalability::FQualityLevels Now = Scalability::GetQualityLevels();
					Need(Now.ShadowQuality == Q + 1, TEXT("La qualité ne règle pas les ombres"));
					Need(Now.GlobalIlluminationQuality >= 2 && Now.PostProcessQuality >= 2 && Now.TextureQuality == 3, TEXT("La qualité change la lumière"));
				}
				Answer(TEXT("Rate"), 0);
				Need(FMath::IsNearlyEqual(GEngine->GetMaxFPS(), 60.f, 0.5f) && UEvoOptions::GetTargetFrames(144.f) == 60.f, TEXT("Soixante images demandées, et ni l'image ni la simulation ne suivent"));
				Answer(TEXT("Rate"), 3);
				Need(GEngine->GetMaxFPS() < 0.5f, TEXT("Sans limite d'images, il en reste une"));
				Answer(TEXT("Grass"), 0);
				const float Little = UEvoOptions::GetGrassShare();
				Answer(TEXT("Grass"), 2);
				Need(Little < 1.f && UEvoOptions::GetGrassShare() > 1.f, TEXT("L'herbe ne suit pas"));
				Answer(TEXT("Keep"), 1);
				Need(UEvoOptions::GetKeepSeconds(120.f) == 300.f, TEXT("La sauvegarde automatique ne suit pas"));
				Answer(TEXT("Keep"), 0);
				Need(UEvoOptions::GetKeepSeconds(17.f) == 17.f, TEXT("La durée du projet est perdue"));

				// Without a second click: the wonders, never the sea.
				UEvoPowerSubsystem& Powers = *UEvoPowerSubsystem::Get(&Player);
				for (const UEvoPowerDefinition* Tool : Powers.GetAvailablePowers())
				{
					if (!Tool->bRequiresConfirmation && !Tool->IsGlobalTool()) { continue; }
					Answer(TEXT("Confirm"), 0);
					Need(Powers.NeedsConfirmation(Tool, FEvoStakes()) == Tool->IsGlobalTool(), TEXT("Sans confirmation demandée, un prodige en demande une, ou la mer n'en demande plus"));
					Answer(TEXT("Confirm"), 1);
					Need(Powers.NeedsConfirmation(Tool, FEvoStakes()), TEXT("Le second clic ne revient pas"));
				}

				// All the news, those that matter, or the great ones. That the planet can no longer be kept is always said.
				UEvoNewsSubsystem& News = *UEvoNewsSubsystem::Get(&Player);
				auto IsTold = [&News](EEvoNewsSize Size) { FEvoNews One; One.Size = Size; One.Title = FText::AsCultureInvariant(TEXT("Essai")); const int32 Before = News.GetTold(Size); News.Tell(MoveTemp(One)); return News.GetTold(Size) > Before; };
				for (int32 Told = 0; Told < 3; ++Told)
				{
					Answer(TEXT("Told"), Told);
					Need(IsTold(EEvoNewsSize::Large) && IsTold(EEvoNewsSize::Medium) == (Told >= 1) && IsTold(EEvoNewsSize::Small) == (Told >= 2), TEXT("Les annonces ne sont pas celles demandées"));
					const int32 Before = News.GetTold(EEvoNewsSize::Medium);
					News.Tell(UEvoNewsSubsystem::WriteRefusal(FText::AsCultureInvariant(TEXT("Essai"))));
					Need(News.GetTold(EEvoNewsSize::Medium) == Before + 1, TEXT("Une planète qui ne se garde plus n'est pas annoncée"));
				}
				News.Clear();

				Answer(TEXT("Contrast"), 1);
				Need(UEvoUIStyle::Get().GlassOpacity > 0.95f && UEvoUIStyle::Get().Quiet != UEvoUIStyle::GetPlain().Quiet, TEXT("Le contraste est le même"));
				Answer(TEXT("Contrast"), 0);
				Need(&UEvoUIStyle::Get() == &UEvoUIStyle::GetPlain(), TEXT("Le contraste reste"));

				// Another scale of colours on the screen, the same hue in the genomes.
				const FEvoCreature& Animal = Sim.GetCreatures()[0];
				const float Hue = Animal.Genome.Hue;
				TArray<TArray<FVector3f>> Seen;
				for (int32 Palette = 0; Palette < 4; ++Palette)
				{
					Answer(TEXT("Palette"), Palette);
					TArray<FVector3f>& Colours = Seen.AddDefaulted_GetRef();
					FEvoGenome Painted = Animal.Genome;
					for (int32 H = 0; H < 10; ++H)
					{
						Painted.Hue = H / 10.f;
						const FLinearColor One = Player.GetSelection().GetPlanet()->GetCreatureRenderer()->GetBodyColour(Animal.Archetype, Painted);
						Colours.Add(FVector3f(One.R, One.G, One.B));
					}
					for (int32 Other = 0; Other < Palette; ++Other)
					{
						float Most = 0.f;
						for (int32 H = 0; H < 10; ++H) { Most = FMath::Max(Most, FVector3f::Dist(Seen[Other][H], Colours[H])); }
						Need(Most > 0.08f, TEXT("Deux palettes peignent pareil"));
					}
					// Five neighbours of the round of hues, as those eyes see them: how light, and the axis they keep (yellow to blue, or red to green).
					for (int32 A = 0; Palette > 0 && A < 5; ++A)
					{
						for (int32 B = A + 1; B < 5; ++B)
						{
							auto Light = [](const FLinearColor& L) { return FMath::Pow(L.GetLuminance(), 1.f / 2.2f); };
							auto Axis = [Palette](const FLinearColor& L) { const FColor C = L.ToFColor(true); return Palette == 3 ? (C.R - C.G) / 255.f : (0.5f * (C.R + C.G) - C.B) / 255.f; };
							FLinearColor First, Second;
							UEvoOptions::MapHue(A / 5.f, First);
							UEvoOptions::MapHue(B / 5.f, Second);
							Need(FMath::Abs(Light(First) - Light(Second)) + FMath::Abs(Axis(First) - Axis(Second)) > 0.18f, TEXT("Deux couleurs d'une palette adaptée se confondent"));
						}
					}
				}
				Answer(TEXT("Palette"), 0);
				Need(Animal.Genome.Hue == Hue, TEXT("Un génome a été repeint"));

				// Fewer moves: the camera is there at once.
				Answer(TEXT("Calm"), 1);
				AEvoOrbitCameraPawn& Camera = *Player.GetSelection().GetCamera();
				const FVector There = FVector(-Camera.GetFocusDirection().X, -Camera.GetFocusDirection().Y, 0.3).GetSafeNormal();
				Camera.FocusOnLocation(Player.GetSelection().GetPlanet()->GetPlanetCenter() + There * 6000., 0.5f);
				Camera.Tick(0.016f);
				Need((Camera.GetFocusDirection() | There) > 0.999, TEXT("Avec moins de mouvements, la caméra vole encore"));
				Need(Sim.ComputeStateChecksum() == World, TEXT("Une option a changé le monde"));
				return Out;
			});
			for (const FString& One : TSet<FString>(Faults)) { AddError(One); }
		});

		It(TEXT("changent une touche en l'appuyant, échangent celle qui est prise, refusent les chiffres, et reviennent au début"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
		{
			FEvoScreen& S = *Screen;
			if (!OpenOptions(1)) { return; }
			const int32 Follow = FindKeyRow(TEXT("Follow"));
			if (!TestNotEqual(TEXT("Rang de « suivre l'animal »"), Follow, int32(INDEX_NONE))) { return; }
			const FKey FollowKey = GetKey(TEXT("Follow")), BookKey = GetKey(TEXT("Book"));
			auto Press = [&](const FKey& Key)
			{
				S.Click(*FString::Printf(TEXT("WBP_OptionsPage/KeyPart[%d]/Button"), Follow));
				S.Expect(TEXT("La page écoute la prochaine touche"), []() { return OptionsPage().GetListening() == TEXT("Follow"); });
				S.Press(Key);
				S.Wait(0.2);
			};
			Press(EKeys::J);
			TestTrue(TEXT("J suit désormais l'animal"), GetKey(TEXT("Follow")) == EKeys::J);
			Press(BookKey);
			TestTrue(TEXT("La touche du livre est prise en échange de J"), GetKey(TEXT("Follow")) == BookKey && GetKey(TEXT("Book")) == EKeys::J);
			Press(EKeys::Three);
			TestTrue(TEXT("Un chiffre reste aux outils"), GetKey(TEXT("Follow")) == BookKey);
			S.InGame([]() { if (!OptionsPage().GetListening().IsNone()) { OptionsPage().GoBack(); } });
			S.Click(TEXT("WBP_OptionsPage/ResetButton"));
			S.Wait(0.2);
			TestTrue(TEXT("Comme au début"), GetKey(TEXT("Follow")) == FollowKey && GetKey(TEXT("Book")) == BookKey);
		});

		It(TEXT("écrivent la touche qui agit vraiment : la nouvelle fait l'action, l'ancienne plus rien"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
		{
			FEvoScreen& S = *Screen;
			if (!OpenOptions(1))
			{
				return;
			}
			const FKey Former = GetKey(TEXT("CycleHeatmap"));
			const FString Row = FString::Printf(TEXT("WBP_OptionsPage/KeyPart[%d]"), FindKeyRow(TEXT("CycleHeatmap")));
			S.Click(*(Row + TEXT("/Button")));
			S.Expect(TEXT("La page écoute la prochaine touche"), []() { return OptionsPage().GetListening() == TEXT("CycleHeatmap"); });
			S.Press(EKeys::K);
			S.Expect(TEXT("La page écrit la nouvelle touche"), [Row]() { return FEvoScreen::GetText(*(Row + TEXT("/KeyText"))) == UEvoInputSettings::Name(EKeys::K).ToString(); });
			S.Press(EKeys::Escape);
			S.ExpectHidden(TEXT("WBP_OptionsPage"));
			S.Press(EKeys::Escape);
			if (!S.ExpectHidden(TEXT("WBP_PauseMenu")))
			{
				return;
			}
			S.Press(Former);
			S.Wait(0.3);
			TestEqual(TEXT("Carte montrée par l'ancienne touche"), S.InGame([]() { return FEvoScreen::GetPlayer()->GetHeatmap(); }), 0);
			S.Press(EKeys::K);
			S.Expect(TEXT("La nouvelle touche montre une carte"), []() { return FEvoScreen::GetPlayer()->GetHeatmap() != 0; });
		});

		It(TEXT("se règlent aussi au curseur : à la souris, puis aux flèches"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
		{
			FEvoScreen& S = *Screen;
			if (!OpenOptions(1)) { return; }
			auto Get = []() { return FEvoScreen::InGame([]() { return UEvoOptions::Values().Turning; }); };
			S.ClickIn(TEXT("WBP_OptionsPage/TurningTrack"), { 0.9, 0.5 });
			S.Wait(0.2);
			const float Far = Get();
			TestGreaterThan(TEXT("Vitesse de rotation après un clic au bout"), Far, 0.75f);
			if (!S.WalkTo(TEXT("WBP_OptionsPage/TurningTrack"), EKeys::Tab, 24)) { return; }
			S.Press(EKeys::Left, 3);
			TestLessThan(TEXT("Vitesse après trois flèches à gauche"), Get(), Far);
		});
	});

	AfterEach(EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]() { Screen.Reset(); });
}

#endif
