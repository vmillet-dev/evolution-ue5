// Evolution — whoever runs a test finds their game, their options and their editor as they left them.

#include "Tests/EvoTestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Core/EvoOptions.h"
#include "Core/EvoProfile.h"
#include "Engine/Engine.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "Internationalization/Internationalization.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

BEGIN_DEFINE_SPEC(FEvoProfileSpec, "Evolution.Rapide.Profil", EvoTest::Quick)
	/** Another player around the one that is tested: what it chooses here stands for what the person who runs the test had chosen. */
	TUniquePtr<FEvoTestProfile> Owner;

	static IConsoleVariable& GetGrowth() { return *IConsoleManager::Get().FindConsoleVariable(TEXT("evo.PlantGrowthScale")); }

	/** Options nobody has on the first day. */
	static void ChooseOwnOptions(FEvoOptionValues& Values)
	{
		Values.Grass = EEvoGrass::Dense;
		Values.Turning = 0.83f;
		Values.bEdges = true;
		Values.bStopTime = false;
		Values.KeepMinutes = 5;
		Values.Told = EEvoTold::Notable;
		Values.bLargeText = true;
		Values.InterfaceScale = 110;
		Values.Palette = EEvoPalette::Deutan;
		Values.bContrast = true;
	}

	/** A folder of this test, with what a player would have there. */
	static FString MakeSpace(const TCHAR* Name, bool bWithPlanet)
	{
		const FString Space = FPaths::ConvertRelativePathToFull(FEvoProfile::GetFolder(Name));
		IFileManager::Get().MakeDirectory(*(Space / TEXT("Saved/SaveGames/Planets")), true);
		if (bWithPlanet)
		{
			FFileHelper::SaveStringToFile(TEXT("planet"), *(Space / TEXT("Saved/SaveGames/Planets/index_a.evo")));
		}
		return Space;
	}

	static TMap<FString, FString> MakePlaces(const FString& Space)
	{
		return { { TEXT("Planètes et records"), Space / TEXT("Saved/SaveGames/Planets") }, { TEXT("Options"), Space / TEXT("Saved/Config") } };
	}
END_DEFINE_SPEC(FEvoProfileSpec)

void FEvoProfileSpec::Define()
{
	BeforeEach([this]()
	{
		Owner = MakeUnique<FEvoTestProfile>();
	});

	Describe(TEXT("Un essai"), [this]()
	{
		It(TEXT("rend les options, les images, la qualité, les variables et la langue comme il les a trouvées"), [this]()
		{
			UEvoOptions& Options = UEvoOptions::Get();
			Options.SetQuality(EEvoQuality::Light);
			Options.SetFrames(90);
			Options.Change(&ChooseOwnOptions);
			GetGrowth().Set(3.f, ECVF_SetByCode);
			const FEvoApplicationState Before;
			{
				const FEvoTestProfile Profile;
				TestEqual(TEXT("Images par seconde du profil d'essai, sans limite"), Options.GetFrames(), 0);
				{
					FEvoTestGame Game;
					TestEqual(TEXT("Taille de l'interface du premier jour"), UEvoOptions::Values().InterfaceScale, 100);
					TestTrue(TEXT("Qualité du premier jour"), Options.GetQuality() == EEvoQuality::Beautiful);
					Options.SetFrames(60);
					Options.Change([](FEvoOptionValues& Values) { Values.bStopTime = true; Values.Palette = EEvoPalette::Tritan; });
					GetGrowth().Set(8.f, ECVF_SetByConsole);
					FInternationalization::Get().SetCurrentCulture(TEXT("de"));
				}
			}
			TestEqual(TEXT("Ce qui n'est pas comme avant"), Before.FindDifference(), FString());
			TestNearlyEqual(TEXT("Images par seconde du moteur"), GEngine->GetMaxFPS(), 90.f, 0.5f);
			TestNearlyEqual(TEXT("Croissance des plantes"), GetGrowth().GetFloat(), 3.f);
			GetGrowth().Set(4.f, ECVF_SetByCode);
			TestNearlyEqual(TEXT("La priorité initiale suffit encore"), GetGrowth().GetFloat(), 4.f);
		});

		It(TEXT("retire une priorité de console même si la valeur n'a pas changé"), [this]()
		{
			IConsoleVariable* Scale = IConsoleManager::Get().FindConsoleVariable(TEXT("evo.MetabolismScale"));
			if (!TestNotNull(TEXT("Métabolisme"), Scale)) { return; }
			const uint32 Priority = Scale->GetFlags() & ECVF_SetByMask;
			const float Initial = Scale->GetFloat();
			{
				const FEvoTestProfile Profile;
				Scale->Set(Initial, ECVF_SetByConsole);
			}
			TestEqual(TEXT("Priorité restaurée"), uint32(Scale->GetFlags() & ECVF_SetByMask), Priority);
			TestNearlyEqual(TEXT("Métabolisme inchangé"), Scale->GetFloat(), Initial);
		});

		It(TEXT("s'arrêtant en échec au milieu d'une partie rend la même chose"), [this]()
		{
			UEvoOptions::Get().Change(&ChooseOwnOptions);
			const FEvoApplicationState Before;
			auto GiveUpEarly = []()
			{
				const FEvoTestProfile Profile;
				FEvoTestGame Game;
				Game.Start();
				UEvoOptions::Get().Change([](FEvoOptionValues& Values) { Values.bLargeText = false; });
				return;
			};
			GiveUpEarly();
			TestEqual(TEXT("Ce qui n'est pas comme avant"), Before.FindDifference(), FString());
		});

		It(TEXT("ferme le fichier d'options du joueur : le moteur lui-même n'y écrit rien"), [this]()
		{
			const FConfigFile* PlayerFile = GConfig->FindConfigFile(GGameUserSettingsIni);
			if (!TestNotNull(TEXT("Le fichier d'options du joueur"), PlayerFile))
			{
				return;
			}
			TestTrue(TEXT("Fermé à l'écriture pendant l'essai"), PlayerFile->NoSave);
			{
				FEvoTestGame Game;
				TestTrue(TEXT("Toujours fermé une fois la partie ouverte"), GConfig->FindConfigFile(GGameUserSettingsIni)->NoSave);
			}
			Owner.Reset();
			TestFalse(TEXT("Rouvert une fois l'essai fini"), GConfig->FindConfigFile(GGameUserSettingsIni)->NoSave);
		});
	});

	It(TEXT("Un profil d'essai garde ses options d'un lancement à l'autre, et le suivant repart du premier jour"), [this]()
	{
		{
			FEvoTestGame First;
			UEvoOptions::Get().SetFrames(120);
			UEvoOptions::Get().Change(&ChooseOwnOptions);
		}
		// Whatever the memory holds in between, the file decides.
		UEvoOptions::Get().Change([](FEvoOptionValues&) {});
		{
			FEvoTestGame Second;
			FEvoOptionValues Expected;
			ChooseOwnOptions(Expected);
			const FEvoOptionValues& Actual = UEvoOptions::Values();
			TestTrue(TEXT("Les options choisies au premier lancement"), FEvoOptionValues::StaticStruct()->CompareScriptStruct(&Expected, &Actual, PPF_None));
			TestEqual(TEXT("Images par seconde choisies"), UEvoOptions::Get().GetFrames(), 120);
		}
		const FEvoTestProfile Other;
		FEvoTestGame Third;
		const FEvoOptionValues FirstDay;
		TestTrue(TEXT("Un autre profil commence au premier jour"), FEvoOptionValues::StaticStruct()->CompareScriptStruct(&FirstDay, &UEvoOptions::Values(), PPF_None));
	});

	It(TEXT("Quand le format des réglages du moteur change, les options d'Evolution restent celles du joueur"), [this]()
	{
		const FString File = FEvoProfile::GetFolder(TEXT("Options.ini"));
		FFileHelper::SaveStringToFile(TEXT("[/Script/evolution.EvoOptions]\nbEngineAdopted=True\nVersion=1\nFrameRateLimit=90.000000\nKept=(Turning=0.83,KeepMinutes=5,bLargeText=True)\n"), *File);
		FEvoTestGame Game;
		TestNearlyEqual(TEXT("Vitesse de rotation"), UEvoOptions::Values().Turning, 0.83f);
		TestEqual(TEXT("Minutes entre deux sauvegardes"), UEvoOptions::Values().KeepMinutes, 5);
		TestTrue(TEXT("Grand texte"), UEvoOptions::Values().bLargeText);
		TestEqual(TEXT("Limite d'images de l'ancien format, oubliée comme le veut le moteur"), UEvoOptions::Get().GetFrames(), 0);
	});

	Describe(TEXT("Une mesure dans une partie déjà ouverte"), [this]()
	{
		It(TEXT("est refusée quand le jeu n'a pas d'espace à lui"), [this]()
		{
			TestFalse(TEXT("Sans -UserDir"), EvoTest::FindExposedData(FString(), MakePlaces(MakeSpace(TEXT("Vide"), false))).IsEmpty());
			TestFalse(TEXT("Dans le dossier du projet"), EvoTest::FindExposedData(FPaths::ProjectDir(), MakePlaces(FPaths::ProjectDir())).IsEmpty());
		});

		It(TEXT("est refusée quand un seul de ses fichiers irait ailleurs"), [this]()
		{
			const FString Space = MakeSpace(TEXT("Vide"), false);
			TMap<FString, FString> Places = MakePlaces(Space);
			Places.Add(TEXT("Photos"), FPaths::ProjectDir() / TEXT("Saved/Photos"));
			TestTrue(TEXT("Le message nomme les photos"), EvoTest::FindExposedData(Space, Places).Contains(TEXT("Photos")));
		});

		It(TEXT("est refusée quand quelqu'un a déjà une planète dans cet espace"), [this]()
		{
			const FString Space = MakeSpace(TEXT("Habite"), true);
			TestTrue(TEXT("Le message nomme le fichier"), EvoTest::FindExposedData(Space, MakePlaces(Space)).Contains(TEXT("index_a.evo")));
		});

		It(TEXT("refuse un profil qui ne contient que les réglages du joueur"), [this]()
		{
			const FString Space = MakeSpace(TEXT("Configure"), false);
			const FString File = Space / TEXT("Saved/Config/Windows/GameUserSettings.ini");
			TestTrue(TEXT("Réglages en place"), FFileHelper::SaveStringToFile(TEXT("[/Script/evolution.EvoOptions]\nKept=(Turning=0.83)\n"), *File));
			TestTrue(TEXT("Le refus nomme le fichier"), EvoTest::FindExposedData(Space, MakePlaces(Space)).Contains(TEXT("GameUserSettings.ini")));
		});

		It(TEXT("applique ses réglages sans écraser les options sur disque"), [this]()
		{
			UEvoOptions& Options = UEvoOptions::Get();
			Options.SetFrames(90);
			Options.ApplyForMeasurement();
			TestFalse(TEXT("Le temps avance"), Options.GetKept().bStopTime);
			TestEqual(TEXT("Sans limite"), Options.GetFrames(), 0);
			Options.Start();
			TestTrue(TEXT("Le fichier conserve la pause"), Options.GetKept().bStopTime);
			TestEqual(TEXT("Limite enregistrée"), Options.GetFrames(), 90);
		});

		It(TEXT("commence dans un dossier vide"), [this]()
		{
			const FString Space = MakeSpace(TEXT("Vide"), false);
			TestEqual(TEXT("Rien n'est exposé"), EvoTest::FindExposedData(Space, MakePlaces(Space)), FString());
		});
	});

	AfterEach([this]()
	{
		Owner.Reset();
	});
}

#endif
