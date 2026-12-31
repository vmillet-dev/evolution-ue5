// Evolution — the keys of the player: given, exchanged, kept, and those of the former versions, which are never lost on the way.

#include "Tests/EvoTestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Core/EvoInputSettings.h"
#include "Core/EvoOptions.h"
#include "Core/EvoProfile.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformFileManager.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "PlayerMappableKeySettings.h"
#include "UObject/Package.h"

BEGIN_DEFINE_SPEC(FEvoKeysSpec, "Evolution.Sauvegardes.Touches", EvoTest::Quick)
	TUniquePtr<FEvoTestProfile> Profile;
	TUniquePtr<FEvoTestGame> Game;
	UEvoInputSettings* Keys = nullptr;

	/** Another launch by the same player. */
	void Launch()
	{
		Keys = nullptr;
		Game.Reset();
		Game = MakeUnique<FEvoTestGame>();
		Keys = &Game->AddPlayer();
	}

	/** The options file of a version that kept the keys itself, for the next launch. */
	void WriteFormerOptions(const TCHAR* FormerKeys)
	{
		const FString Text = FString::Printf(TEXT("[/Script/evolution.EvoOptions]\nbEngineAdopted=True\nKept=(Turning=0.75,Keys=(%s))\n"), FormerKeys);
		TestTrue(TEXT("L'ancien fichier d'options est en place"), FFileHelper::SaveStringToFile(Text, *FEvoProfile::GetFolder(TEXT("Options.ini"))));
	}

	/** What a launch would read there now, whatever the memory holds. */
	static FString ReadOptionsFile()
	{
		FString Text;
		FFileHelper::LoadFileToString(Text, *FEvoProfile::GetFolder(TEXT("Options.ini")));
		return Text;
	}

	static FString GetKeysFile() { return FEvoProfile::GetFolder(TEXT("Keys.sav")); }

	/** A folder of the same name: the disk can write no file there. */
	static void BlockKeysFile(bool bBlocked)
	{
		IFileManager& Files = IFileManager::Get();
		if (bBlocked)
		{
			Files.Delete(*GetKeysFile());
			Files.MakeDirectory(*GetKeysFile());
		}
		else
		{
			Files.DeleteDirectory(*GetKeysFile());
		}
	}

	void ExpectKey(const TCHAR* Action, const FKey& Key)
	{
		TestEqual(FString::Printf(TEXT("Touche de %s"), Action), Keys->GetKey(Action).ToString(), Key.ToString());
	}

	void RegisterLaterAction()
	{
		// A context that appears later brings the action.
		UInputAction* Action = NewObject<UInputAction>(GetTransientPackage(), NAME_None, RF_Transient);
		UPlayerMappableKeySettings* Mappable = NewObject<UPlayerMappableKeySettings>(Action);
		Mappable->Name = TEXT("ActionOfTomorrow");
		const FObjectPropertyBase* Property = FindFProperty<FObjectPropertyBase>(UInputAction::StaticClass(), TEXT("PlayerMappableKeySettings"));
		Property->SetObjectPropertyValue_InContainer(Action, Mappable);
		UInputMappingContext* Context = NewObject<UInputMappingContext>(GetTransientPackage(), NAME_None, RF_Transient);
		Context->MapKey(Action, EKeys::U);
		TestTrue(TEXT("Le nouveau contexte est reconnu"), Keys->RegisterInputMappingContext(Context));
	}
END_DEFINE_SPEC(FEvoKeysSpec)

void FEvoKeysSpec::Define()
{
	BeforeEach([this]()
	{
		Profile = MakeUnique<FEvoTestProfile>();
	});

	Describe(TEXT("Une touche"), [this]()
	{
		It(TEXT("changée est retrouvée au lancement suivant, avec celle prise en échange"), [this]()
		{
			Launch();
			const FKey FollowKey = Keys->GetKey(TEXT("Follow"));
			const FKey BookKey = Keys->GetKey(TEXT("Book"));
			TestTrue(TEXT("Une touche libre est gardée"), Keys->Change(TEXT("Observe"), EKeys::J).Answer == EEvoKeyAnswer::Kept);
			TestTrue(TEXT("Une touche prise est échangée"), Keys->Change(TEXT("Follow"), BookKey).Answer == EEvoKeyAnswer::Kept);
			Launch();
			ExpectKey(TEXT("Observe"), EKeys::J);
			ExpectKey(TEXT("Follow"), BookKey);
			ExpectKey(TEXT("Book"), FollowKey);
		});

		It(TEXT("refusée ne change rien et dit pourquoi"), [this]()
		{
			Launch();
			const FKey FollowKey = Keys->GetKey(TEXT("Follow"));
			const FEvoKeyChange Digit = Keys->Change(TEXT("Follow"), EKeys::Three);
			TestTrue(TEXT("Un chiffre reste aux outils"), Digit.Answer == EEvoKeyAnswer::NotFree && !Digit.Said.IsEmpty());
			ExpectKey(TEXT("Follow"), FollowKey);
			TestTrue(TEXT("Une action inconnue"), Keys->Change(TEXT("NoSuchThing"), EKeys::J).Answer == EEvoKeyAnswer::NoSuchAction);
		});

		It(TEXT("que le disque n'écrit pas sert jusqu'à la fermeture, et le joueur le sait"), [this]()
		{
			AddExpectedError(TEXT("the disk did not write"), EAutomationExpectedErrorFlags::Contains, 0);
			Launch();
			const FKey ObserveKey = Keys->GetKey(TEXT("Observe"));
			BlockKeysFile(true);
			const FEvoKeyChange Change = Keys->Change(TEXT("Observe"), EKeys::J);
			TestTrue(TEXT("Le refus du disque remonte"), Change.Answer == EEvoKeyAnswer::NotWritten && !Change.Said.IsEmpty());
			ExpectKey(TEXT("Observe"), EKeys::J);
			BlockKeysFile(false);
			Launch();
			ExpectKey(TEXT("Observe"), ObserveKey);
		});
	});

	Describe(TEXT("Les touches d'une ancienne version"), [this]()
	{
		It(TEXT("sont reprises une seule fois, échanges compris, et l'ancien fichier ne les garde plus"), [this]()
		{
			// Three actions had changed places: each exchange moves a key another old choice is about to move too.
			Launch();
			const FKey Follow = Keys->GetKey(TEXT("Follow"));
			const FKey Book = Keys->GetKey(TEXT("Book"));
			const FKey Observe = Keys->GetKey(TEXT("Observe"));
			WriteFormerOptions(*FString::Printf(TEXT("(Action=\"Follow\",Key=%s),(Action=\"Book\",Key=%s),(Action=\"Observe\",Key=%s),(Action=\"NextHerd\",Key=G)"), *Book.ToString(), *Observe.ToString(), *Follow.ToString()));
			for (int32 Time = 1; Time <= 2; ++Time)
			{
				Launch();
				ExpectKey(TEXT("Follow"), Book);
				ExpectKey(TEXT("Book"), Observe);
				ExpectKey(TEXT("Observe"), Follow);
				ExpectKey(TEXT("NextHerd"), EKeys::G);
				TestFalse(FString::Printf(TEXT("Lancement %d, anciennes touches encore dans les options"), Time), ReadOptionsFile().Contains(TEXT("NextHerd")));
				TestTrue(FString::Printf(TEXT("Lancement %d, les autres options restent"), Time), ReadOptionsFile().Contains(TEXT("Turning=0.75")));
				TestEqual(TEXT("Touches en attente"), Keys->GetFormerKeys().Num(), 0);
			}
		});

		It(TEXT("attendent leur action quand elle n'existe pas encore, même plusieurs lancements plus tard"), [this]()
		{
			WriteFormerOptions(TEXT("(Action=\"NextHerd\",Key=G),(Action=\"ActionOfTomorrow\",Key=J)"));
			for (int32 Time = 1; Time <= 2; ++Time)
			{
				Launch();
				ExpectKey(TEXT("NextHerd"), EKeys::G);
				TestTrue(FString::Printf(TEXT("Lancement %d, la touche sans action attend"), Time), Keys->GetFormerKeys().Num() == 1 && Keys->GetFormerKeys()[0].Action == TEXT("ActionOfTomorrow"));
			}

			RegisterLaterAction();
			ExpectKey(TEXT("ActionOfTomorrow"), EKeys::J);
			TestEqual(TEXT("Touches en attente"), Keys->GetFormerKeys().Num(), 0);
		});

		It(TEXT("ne reprennent pas la touche choisie pour une autre action pendant l'attente"), [this]()
		{
			WriteFormerOptions(TEXT("(Action=\"ActionOfTomorrow\",Key=J)"));
			Launch();
			Keys->Change(TEXT("Observe"), EKeys::J);
			Launch();
			ExpectKey(TEXT("Observe"), EKeys::J);
			RegisterLaterAction();
			ExpectKey(TEXT("Observe"), EKeys::J);
			ExpectKey(TEXT("ActionOfTomorrow"), EKeys::U);
			TestEqual(TEXT("La demande reste en attente"), Keys->GetFormerKeys().Num(), 1);
			Launch();
			ExpectKey(TEXT("Observe"), EKeys::J);
		});

		It(TEXT("qui ne peuvent plus être données restent notées, sans déranger les autres"), [this]()
		{
			Launch();
			const FKey FollowKey = Keys->GetKey(TEXT("Follow"));
			WriteFormerOptions(TEXT("(Action=\"Follow\",Key=Three),(Action=\"NextHerd\",Key=G)"));
			for (int32 Time = 1; Time <= 2; ++Time)
			{
				Launch();
				ExpectKey(TEXT("Follow"), FollowKey);
				ExpectKey(TEXT("NextHerd"), EKeys::G);
				TestTrue(TEXT("La touche refusée reste notée"), Keys->GetFormerKeys().Num() == 1 && Keys->GetFormerKeys()[0].Key == EKeys::Three);
			}
		});

		It(TEXT("survivent à un disque qui refuse : l'ancien fichier les garde, et le lancement suivant les reprend"), [this]()
		{
			AddExpectedError(TEXT("the disk did not write"), EAutomationExpectedErrorFlags::Contains, 0);
			WriteFormerOptions(TEXT("(Action=\"NextHerd\",Key=G)"));
			BlockKeysFile(true);
			Launch();
			ExpectKey(TEXT("NextHerd"), EKeys::G);
			TestTrue(TEXT("L'ancien fichier garde la touche"), ReadOptionsFile().Contains(TEXT("NextHerd")));
			BlockKeysFile(false);
			for (int32 Time = 1; Time <= 2; ++Time)
			{
				Launch();
				ExpectKey(TEXT("NextHerd"), EKeys::G);
				TestFalse(FString::Printf(TEXT("Lancement %d après la panne, l'ancien fichier garde encore la touche"), Time), ReadOptionsFile().Contains(TEXT("NextHerd")));
			}
		});

		It(TEXT("ne remplacent jamais une touche choisie depuis"), [this]()
		{
			Launch();
			Keys->Change(TEXT("NextHerd"), EKeys::Y);
			// The former file could not be cleaned: it still says the old key.
			WriteFormerOptions(TEXT("(Action=\"NextHerd\",Key=G)"));
			Launch();
			ExpectKey(TEXT("NextHerd"), EKeys::Y);
			TestFalse(TEXT("L'ancienne touche a quitté les options"), ReadOptionsFile().Contains(TEXT("NextHerd")));
		});
	});

	AfterEach([this]()
	{
		Keys = nullptr;
		Game.Reset();
		Profile.Reset();
	});
}

#endif
