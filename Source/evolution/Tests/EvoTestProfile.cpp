// Evolution — the player a test plays as.

#include "Tests/EvoTestProfile.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Core/EvoOptions.h"
#include "Core/EvoProfile.h"
#include "Engine/UserInterfaceSettings.h"
#include "EnhancedInputDeveloperSettings.h"
#include "Game/EvoGameInstance.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "Internationalization/Culture.h"
#include "Internationalization/Internationalization.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Guid.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Save/EvoAlbum.h"
#include "Save/EvoPlanetSubsystem.h"
#include "Save/EvoSaveSubsystem.h"

namespace
{
	// Only this file may be created by the engine between startup and the measurement.
	FString FreshSettingsFile;

	FString SettingsPath()
	{
		// GGameUserSettingsIni is a cache key. Resolve the file, including command-line overrides.
		return FPaths::ConvertRelativePathToFull(FConfigCacheIni::GetDestIniFilename(TEXT("GameUserSettings"), nullptr, *FPaths::GeneratedConfigDir()));
	}

	EConsoleVariableFlags PriorityOf(const IConsoleVariable& Variable)
	{
		return static_cast<EConsoleVariableFlags>(Variable.GetFlags() & ECVF_SetByMask);
	}

	/** Every test profile starts with it: nothing else is ever removed. */
	const TCHAR* const TestPrefix = TEXT("EvoTest_");

	/** Copies what the options write down: the properties of the engine and those of the game. */
	void CopyOptions(const UEvoOptions& From, UEvoOptions& To)
	{
		for (TFieldIterator<FProperty> It(UEvoOptions::StaticClass()); It; ++It)
		{
			if (It->HasAnyPropertyFlags(CPF_Config))
			{
				It->CopyCompleteValue_InContainer(&To, &From);
			}
		}
		To.ScalabilityQuality = From.ScalabilityQuality;
	}

	/** The variables the options set, and every one of the game. They live as long as the process: looked for once. */
	const TMap<FString, IConsoleVariable*>& ListVariables()
	{
		static const TMap<FString, IConsoleVariable*> Variables = []()
		{
			TMap<FString, IConsoleVariable*> Out;
			for (const TCHAR* Name : { TEXT("t.MaxFPS"), TEXT("r.VSync"), TEXT("r.ScreenPercentage"), TEXT("r.ScreenPercentage.Auto.PixelCountMultiplier") })
			{
				if (IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(Name))
				{
					Out.Add(Name, Variable);
				}
			}
			IConsoleManager::Get().ForEachConsoleObjectThatStartsWith(FConsoleObjectVisitor::CreateLambda([&Out](const TCHAR* Name, IConsoleObject* Object)
			{
				if (IConsoleVariable* Variable = Object->AsVariable())
				{
					Out.Add(Name, Variable);
				}
			}), TEXT("evo."));
			return Out;
		}();
		return Variables;
	}

	/** The options of the player, as the engine holds them. Null: not read yet. */
	FConfigFile* FindPlayerFile()
	{
		return GConfig ? GConfig->FindConfigFile(GGameUserSettingsIni) : nullptr;
	}
}

// ------------------------------------------------------------------------------------------------ The application around the game

FEvoApplicationState::FEvoApplicationState()
	: Options(NewObject<UEvoOptions>())
	, Quality(Scalability::GetQualityLevels())
	, InterfaceScale(GetDefault<UUserInterfaceSettings>()->ApplicationScale)
	, Language(FInternationalization::Get().GetCurrentLanguage()->GetName())
	, Locale(FInternationalization::Get().GetCurrentLocale()->GetName())
{
	CopyOptions(UEvoOptions::Get(), *Options);
	for (const TPair<FString, IConsoleVariable*>& One : ListVariables())
	{
		Variables.Add(One.Key, FVariable{ One.Value->GetString(), PriorityOf(*One.Value) });
	}
	Taken = Describe();
}

void FEvoApplicationState::Restore() const
{
	CopyOptions(*Options, UEvoOptions::Get());
	UEvoOptions::Get().Reapply();
	// The options are not alone in setting these: what was there wins over what they would give.
	Scalability::SetQualityLevels(Quality);
	GetMutableDefault<UUserInterfaceSettings>()->ApplicationScale = InterfaceScale;
	for (const TPair<FString, IConsoleVariable*>& One : ListVariables())
	{
		const FVariable* Before = Variables.Find(One.Key);
		if (!Before) { continue; }
		IConsoleVariable& Variable = *One.Value;
		// Remove overrides from the top down, so later game settings can still take effect.
		while (PriorityOf(Variable) > Before->Priority)
		{
			const EConsoleVariableFlags Current = PriorityOf(Variable);
			Variable.Unset(Current);
			if (!ensure(PriorityOf(Variable) < Current)) { break; }
		}
		if (PriorityOf(Variable) != Before->Priority || Variable.GetString() != Before->Value)
		{
			Variable.Set(*Before->Value, Before->Priority);
		}
	}
	FInternationalization& Languages = FInternationalization::Get();
	if (Languages.GetCurrentLanguage()->GetName() != Language)
	{
		Languages.SetCurrentLanguage(Language);
	}
	if (Languages.GetCurrentLocale()->GetName() != Locale)
	{
		Languages.SetCurrentLocale(Locale);
	}
}

TMap<FString, FString> FEvoApplicationState::Describe() const
{
	TMap<FString, FString> Out;
	const UEvoOptions& Now = UEvoOptions::Get();
	for (TFieldIterator<FProperty> It(UEvoOptions::StaticClass()); It; ++It)
	{
		if (It->HasAnyPropertyFlags(CPF_Config))
		{
			It->ExportText_InContainer(0, Out.Add(It->GetName()), &Now, nullptr, nullptr, PPF_None);
		}
	}
	const Scalability::FQualityLevels Levels = Scalability::GetQualityLevels();
	Out.Add(TEXT("Shadow quality"), LexToString(Levels.ShadowQuality));
	Out.Add(TEXT("Effects quality"), LexToString(Levels.EffectsQuality));
	Out.Add(TEXT("Post process quality"), LexToString(Levels.PostProcessQuality));
	Out.Add(TEXT("Interface scale"), LexToString(GetDefault<UUserInterfaceSettings>()->ApplicationScale));
	Out.Add(TEXT("Language"), FInternationalization::Get().GetCurrentLanguage()->GetName());
	Out.Add(TEXT("Locale"), FInternationalization::Get().GetCurrentLocale()->GetName());
	for (const TPair<FString, IConsoleVariable*>& One : ListVariables())
	{
		Out.Add(One.Key, One.Value->GetString());
		Out.Add(One.Key + TEXT(" (priority)"), LexToString(static_cast<uint32>(PriorityOf(*One.Value))));
	}
	return Out;
}

FString FEvoApplicationState::FindDifference() const
{
	const TMap<FString, FString> Now = Describe();
	for (const TPair<FString, FString>& One : Taken)
	{
		const FString* Found = Now.Find(One.Key);
		if (!Found || *Found != One.Value)
		{
			return FString::Printf(TEXT("%s : attendu %s, obtenu %s"), *One.Key, *One.Value, Found ? **Found : TEXT("rien"));
		}
	}
	return FString();
}

// ------------------------------------------------------------------------------------------------ The profile

FEvoTestProfile::FEvoTestProfile()
	: NameBefore(FEvoProfile::GetName())
{
	FEvoProfile::SetName(TestPrefix + FGuid::NewGuid().ToString(EGuidFormats::Digits).Left(12) + TEXT("_"));
	Forget();

	// The engine writes the file of the player without asking the options: when a window moves, when the game closes.
	if (FConfigFile* PlayerFile = FindPlayerFile())
	{
		bPlayerFileShutBefore = PlayerFile->NoSave;
		PlayerFile->NoSave = true;
	}
	FString& KeySlot = GetMutableDefault<UEnhancedInputDeveloperSettings>()->InputSettingsSaveSlotName;
	KeySlotBefore = KeySlot;
	KeySlot = FEvoProfile::GetName() + TEXT("Keys");
	// From now on, and not only once a game opens: a rule tested alone does not depend on the options of the player either.
	UEvoOptions::Get().Start();
}

FEvoTestProfile::~FEvoTestProfile()
{
	Forget();
	GetMutableDefault<UEnhancedInputDeveloperSettings>()->InputSettingsSaveSlotName = KeySlotBefore;
	FEvoProfile::SetName(NameBefore);
	StateBefore.Restore();
	if (FConfigFile* PlayerFile = FindPlayerFile())
	{
		PlayerFile->NoSave = bPlayerFileShutBefore;
	}
}

void FEvoTestProfile::Forget()
{
	const FString& Name = FEvoProfile::GetName();
	if (!ensure(Name.StartsWith(TestPrefix) && Name.Len() > FCString::Strlen(TestPrefix)))
	{
		return;
	}
	IFileManager& Files = IFileManager::Get();
	const FString Saves = FPaths::ProjectSavedDir() / TEXT("SaveGames");
	TArray<FString> Found;
	Files.FindFiles(Found, *(Saves / Name + TEXT("*")), true, true);
	for (const FString& One : Found)
	{
		const FString Path = Saves / One;
		if (Files.DirectoryExists(*Path))
		{
			Files.DeleteDirectory(*Path, false, true);
		}
		else
		{
			Files.Delete(*Path, false, true);
		}
	}
}

// ------------------------------------------------------------------------------------------------ A process of its own

void EvoTest::RememberSettingsAtStartup()
{
	const FString File = SettingsPath();
	if (!IFileManager::Get().FileExists(*File))
	{
		FreshSettingsFile = File;
	}
}

FString EvoTest::FindExposedData(const UEvoGameInstance& Game)
{
	const FString Saved = FPaths::ProjectSavedDir();
	const TMap<FString, FString> Places = {
		{ TEXT("Planètes et records"), Game.GetSubsystem<UEvoPlanetSubsystem>()->GetRoot() },
		{ TEXT("Sauvegardes"), Game.GetSubsystem<UEvoSaveSubsystem>()->GetFolder() },
		{ TEXT("Photos"), Game.GetSubsystem<UEvoAlbumSubsystem>()->GetFolder() },
		{ TEXT("Modèles et touches"), Saved / TEXT("SaveGames") },
		{ TEXT("Options"), FPaths::GeneratedConfigDir() },
		{ TEXT("GameUserSettings.ini"), SettingsPath() } };
	FString Given;
	FParse::Value(FCommandLine::Get(), TEXT("UserDir="), Given);
	const FString Exposed = FindExposedData(Given.IsEmpty() ? FString() : FPaths::ProjectUserDir(), Places);
	if (Exposed.IsEmpty() && FreshSettingsFile.IsEmpty())
	{
		return FString::Printf(TEXT("Réglages préexistants dans %s : donner un dossier vide à -UserDir"), *SettingsPath());
	}
	return Exposed;
}

FString EvoTest::FindExposedData(const FString& UserSpace, const TMap<FString, FString>& Places)
{
	if (UserSpace.IsEmpty())
	{
		return TEXT("le jeu n'a pas d'espace à lui : le lancer avec -UserDir=<dossier vide>");
	}
	const FString Space = FPaths::ConvertRelativePathToFull(UserSpace);
	// Where a player keeps their games: beside the project in the editor, among their settings for a delivered game.
	const FString Homes[] = { FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()), FPaths::Combine(FPlatformProcess::UserSettingsDir(), FApp::GetProjectName()) };
	for (const FString& Home : Homes)
	{
		if (FPaths::IsSamePath(Space, Home))
		{
			return FString::Printf(TEXT("%s est l'espace du joueur : donner un dossier vide à -UserDir"), *Space);
		}
	}
	for (const TPair<FString, FString>& Place : Places)
	{
		const FString Path = FPaths::ConvertRelativePathToFull(Place.Value);
		if (!FPaths::IsUnderDirectory(Path, Space))
		{
			return FString::Printf(TEXT("%s : %s est en dehors de %s"), *Place.Key, *Path, *Space);
		}
	}
	TArray<FString> Settings;
	IFileManager::Get().FindFilesRecursive(Settings, *(Space / TEXT("Saved/Config")), TEXT("GameUserSettings.ini"), true, false);
	for (const FString& File : Settings)
	{
		if (FreshSettingsFile.IsEmpty() || !FPaths::IsSamePath(File, FreshSettingsFile))
		{
			return FString::Printf(TEXT("Réglages préexistants dans %s : donner un dossier vide à -UserDir"), *File);
		}
	}
	for (const TCHAR* Folder : { TEXT("SaveGames"), TEXT("Photos") })
	{
		TArray<FString> Files;
		IFileManager::Get().FindFilesRecursive(Files, *(Space / TEXT("Saved") / Folder), TEXT("*"), true, false);
		if (!Files.IsEmpty())
		{
			return FString::Printf(TEXT("%s contient déjà %d fichiers de quelqu'un, dont %s : donner un dossier vide à -UserDir"), *Space, Files.Num(), *Files[0]);
		}
	}
	return FString();
}

#endif
