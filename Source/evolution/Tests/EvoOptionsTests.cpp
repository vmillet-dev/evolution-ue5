// Evolution — the options without their page: every answer does what it says, and one that does not exist changes nothing.

#include "Tests/EvoTestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Core/EvoOptionChoices.h"
#include "Core/EvoOptions.h"
#include "Core/EvoProfile.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"

BEGIN_DEFINE_SPEC(FEvoOptionsSpec, "Evolution.Rapide.Options", EvoTest::Quick)
	TUniquePtr<FEvoTestProfile> Profile;

	static FString GetFile() { return FEvoProfile::GetFolder(TEXT("Options.ini")); }

	/** All that an answer may change: every setting, the language, the file, and how many times something has changed. */
	static FString Describe()
	{
		FString Out, File;
		for (TFieldIterator<FProperty> It(UEvoOptions::StaticClass()); It; ++It)
		{
			It->ExportText_InContainer(0, Out, &UEvoOptions::Get(), &UEvoOptions::Get(), nullptr, PPF_None);
			Out += LINE_TERMINATOR;
		}
		FFileHelper::LoadFileToString(File, *GetFile());
		return FString::Printf(TEXT("%s\n%s\n%d\n%s"), *Out, *UEvoOptions::GetLanguage(), UEvoOptions::Get().GetSerial(), *File);
	}
END_DEFINE_SPEC(FEvoOptionsSpec)

void FEvoOptionsSpec::Define()
{
	BeforeEach([this]()
	{
		Profile = MakeUnique<FEvoTestProfile>();
	});

	It(TEXT("Chaque réponse d'une option est celle que l'on relit ensuite, dans la même partie et au lancement suivant"), [this]()
	{
		for (const FEvoOptionChoice& Choice : EvoOptionChoices::GetAll())
		{
			TestTrue(FString::Printf(TEXT("%s a au moins deux réponses"), Choice.Name), Choice.CountAnswers() >= 2);
			for (int32 Index = 0; Index < Choice.CountAnswers(); ++Index)
			{
				TestTrue(FString::Printf(TEXT("%s accepte la réponse %d"), Choice.Name, Index), EvoOptionChoices::Answer(Choice.Name, Index));
				TestEqual(FString::Printf(TEXT("%s, réponse en vigueur"), Choice.Name), EvoOptionChoices::GetAnswer(Choice.Name), Index);
			}
			UEvoOptions::Get().Start();
			TestEqual(FString::Printf(TEXT("%s, réponse au lancement suivant"), Choice.Name), EvoOptionChoices::GetAnswer(Choice.Name), Choice.CountAnswers() - 1);
		}
	});

	It(TEXT("Une réponse qui n'existe pas est refusée, et ne change aucun réglage, ni le fichier"), [this]()
	{
		UEvoOptions::Get().Change([](FEvoOptionValues& Values) { Values.KeepMinutes = 5; Values.Palette = EEvoPalette::Deutan; });
		const FString Before = Describe();
		TestTrue(TEXT("L'état comparé contient les options et leur fichier"), Before.Contains(TEXT("KeepMinutes=5")) && Before.Contains(TEXT("[/Script/evolution.EvoOptions]")));
		for (const FEvoOptionChoice& Choice : EvoOptionChoices::GetAll())
		{
			for (const int32 Wrong : { -1, Choice.CountAnswers(), Choice.CountAnswers() + 1, 1000, MIN_int32, MAX_int32 })
			{
				TestFalse(FString::Printf(TEXT("%s accepte la réponse %d"), Choice.Name, Wrong), EvoOptionChoices::Answer(Choice.Name, Wrong));
			}
		}
		TestFalse(TEXT("Une option inconnue accepte une réponse"), EvoOptionChoices::Answer(TEXT("Nothing"), 0));
		TestEqual(TEXT("Réponse d'une option inconnue"), EvoOptionChoices::GetAnswer(TEXT("Nothing")), int32(INDEX_NONE));
		TestEqual(TEXT("Réglages, langue, fichier et nombre de changements"), Describe(), Before);
	});

	It(TEXT("Le jeu propose les langues où il est traduit, chacune sous son nom, et parle anglais sur une machine qui en a une autre"), [this]()
	{
		const FEvoOptionChoice* Choice = EvoOptionChoices::Find(TEXT("Language"));
		if (!TestNotNull(TEXT("L'option de la langue"), Choice) || !TestTrue(TEXT("Le jeu donne lui-même ses langues"), Choice->ListWords != nullptr))
		{
			return;
		}
		TArray<FString> Names;
		for (const FText& Word : Choice->ListWords())
		{
			Names.Add(Word.ToString());
		}
		// What the machine is set to, and what the game speaks there. Faroese: a language it will not have for a long time.
		for (const TPair<const TCHAR*, const TCHAR*>& One : { TPair<const TCHAR*, const TCHAR*>{ TEXT("fr"), TEXT("Français") }, { TEXT("fr-CA"), TEXT("Français") },
			{ TEXT("en"), TEXT("English") }, { TEXT("en-GB"), TEXT("English") }, { TEXT("fo"), TEXT("English") } })
		{
			UEvoOptions::SetLanguage(One.Key);
			TestTrue(FString::Printf(TEXT("La machine est réglée sur %s"), One.Key), FString(One.Key).StartsWith(UEvoOptions::GetLanguage()));
			const int32 Index = EvoOptionChoices::GetAnswer(TEXT("Language"));
			TestTrue(FString::Printf(TEXT("Une machine réglée sur %s lit %s"), One.Key, One.Value), Names.IsValidIndex(Index) && Names[Index].Equals(One.Value, ESearchCase::CaseSensitive));
		}
	});

	It(TEXT("Remettre des options comme au premier jour ne touche ni aux autres, ni à la langue"), [this]()
	{
		// A machine in a language the game does not have: it speaks English there, and nobody has chosen it.
		UEvoOptions::SetLanguage(TEXT("de"));
		for (const TCHAR* Option : { TEXT("Scale"), TEXT("Contrast"), TEXT("Rate"), TEXT("Grass") })
		{
			EvoOptionChoices::Answer(Option, 0);
		}
		EvoOptionChoices::Answer(TEXT("Contrast"), 1);
		EvoOptionChoices::Reset({ TEXT("Scale"), TEXT("Contrast"), TEXT("Language"), TEXT("Nothing") });
		TestEqual(TEXT("Taille de l'interface"), UEvoOptions::Values().InterfaceScale, FEvoOptionValues().InterfaceScale);
		TestEqual(TEXT("Contraste"), UEvoOptions::Values().bContrast, FEvoOptionValues().bContrast);
		TestEqual(TEXT("Images par seconde, non demandées"), UEvoOptions::Get().GetFrames(), 60);
		TestTrue(TEXT("Herbe, non demandée"), UEvoOptions::Values().Grass == EEvoGrass::Little);
		TestEqual(TEXT("Langue de la machine"), UEvoOptions::GetLanguage(), FString(TEXT("de")));
	});

	It(TEXT("Une teinte garde sa couleur sur le cercle et refuse une valeur non finie"), [this]()
	{
		for (EEvoPalette Palette : { EEvoPalette::Protan, EEvoPalette::Deutan, EEvoPalette::Tritan })
		{
			UEvoOptions::Get().Change([Palette](FEvoOptionValues& Values) { Values.Palette = Palette; });
			FLinearColor Before, After;
			TestTrue(TEXT("Teinte avant zéro"), UEvoOptions::MapHue(-0.25f, Before));
			TestTrue(TEXT("Même teinte positive"), UEvoOptions::MapHue(0.75f, After));
			TestTrue(TEXT("Même couleur"), Before.Equals(After));
			TestFalse(TEXT("Pas de couleur pour une teinte indéfinie"), UEvoOptions::MapHue(NAN, After));
		}
	});

	It(TEXT("Un fichier abîmé ou changé à la main ne donne jamais une valeur hors de ses bornes"), [this]()
	{
		// Every value written, none at its first one.
		UEvoOptions::Get().Change([](FEvoOptionValues& Values) { Values.KeepMinutes = 5; Values.InterfaceScale = 90; Values.Turning = Values.Zooming = 0.25f; Values.Palette = EEvoPalette::Tritan; });
		FString File;
		FFileHelper::LoadFileToString(File, *GetFile());
		int32 Changed = 0;
		for (const TPair<const TCHAR*, const TCHAR*>& One : { TPair<const TCHAR*, const TCHAR*>{ TEXT("KeepMinutes=5"), TEXT("KeepMinutes=-40") }, { TEXT("InterfaceScale=90"), TEXT("InterfaceScale=100000") },
			{ TEXT("Turning=0.250000"), TEXT("Turning=1000000.0") }, { TEXT("Zooming=0.250000"), TEXT("Zooming=-3.0") }, { TEXT("Palette=Tritan"), TEXT("Palette=EEvoPalette_MAX") } })
		{
			Changed += File.ReplaceInline(One.Key, One.Value);
		}
		TestEqual(TEXT("Valeurs abîmées dans le fichier"), Changed, 5);
		FFileHelper::SaveStringToFile(File, *GetFile());
		UEvoOptions::Get().Start();
		const FEvoOptionValues& Values = UEvoOptions::Values();
		TestTrue(TEXT("Minutes entre deux moments"), Values.KeepMinutes >= 1 && Values.KeepMinutes <= 60);
		TestTrue(TEXT("Taille de l'interface"), Values.InterfaceScale >= 80 && Values.InterfaceScale <= 120);
		TestTrue(TEXT("Vitesses"), Values.Turning == 1.f && Values.Zooming == 0.f);
		TestTrue(TEXT("Palette"), Values.Palette == EEvoPalette::Natural);
		FLinearColor Colour;
		TestFalse(TEXT("Pas de correction avec la palette naturelle"), UEvoOptions::MapHue(0.5f, Colour));
		UEvoOptions::Get().Change([](FEvoOptionValues& Kept)
		{
			Kept.Palette = static_cast<EEvoPalette>(4);
			Kept.Grass = static_cast<EEvoGrass>(3);
			Kept.Told = static_cast<EEvoTold>(3);
		});
		TestTrue(TEXT("Les sentinelles ne sont pas des choix"), Values.Palette == EEvoPalette::Natural && Values.Grass == EEvoGrass::Normal && Values.Told == EEvoTold::All);

		// The same for whoever writes a value without going through an answer.
		UEvoOptions::Get().Change([](FEvoOptionValues& Kept) { Kept.Palette = static_cast<EEvoPalette>(9); Kept.Grass = static_cast<EEvoGrass>(200); Kept.KeepMinutes = 0; Kept.Turning = NAN; });
		TestTrue(TEXT("Une valeur sans nom redevient celle du premier jour"), Values.Palette == EEvoPalette::Natural && Values.Grass == EEvoGrass::Normal && Values.KeepMinutes == 1 && Values.Turning == 0.5f);
	});

	AfterEach([this]()
	{
		Profile.Reset();
	});
}

#endif
