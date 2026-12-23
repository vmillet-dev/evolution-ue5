// Evolution — game instance.

#include "Core/EvoGameInstance.h"
#include "Core/EvoSettings.h"
#include "Save/EvoPlanetSubsystem.h"
#include "Save/EvoSaveGame.h"
#include "Save/EvoSaveSubsystem.h"
#include "Objectives/EvoLevelDefinition.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Kismet/KismetInternationalizationLibrary.h"
#include "Internationalization/Internationalization.h"
#include "Internationalization/Culture.h"
#include "UI/EvoUIStyle.h"

void UEvoGameInstance::Init()
{
	Super::Init();
	UIStyle = &UEvoUIStyle::Get();
	if (FParse::Param(FCommandLine::Get(), TEXT("EvoLargeText"))) { bLargeText = true; }
}

void UEvoGameInstance::OpenPlanetMap()
{
	const FSoftObjectPath& MapPath = UEvoProjectSettings::Get().PlanetMap;
	if (MapPath.IsValid())
	{
		// Leaving from the pause menu: the pause of the engine does not follow into the next map.
		UGameplayStatics::SetGamePaused(this, false);
		UGameplayStatics::OpenLevel(this, FName(*MapPath.GetLongPackageName()));
	}
}

void UEvoGameInstance::StartNewGame(UEvoLevelDefinition* Level)
{
	StartGame(Level, FEvoGameSetup());
}

void UEvoGameInstance::StartGame(UEvoLevelDefinition* Level, const FEvoGameSetup& Setup, const FString& ModelSlot)
{
	PendingLevel = Level;
	PendingSetup = Setup;
	PendingModel = FEvoPlanetModel();
	if (!ModelSlot.IsEmpty()) { GetSubsystem<UEvoSaveSubsystem>()->LoadModel(ModelSlot, PendingModel, &PendingSetup.ModelName); }
	PendingSave = nullptr;
	OpenPlanetMap();
}

bool UEvoGameInstance::ContinueGame()
{
	UEvoPlanetSubsystem* Planets = GetSubsystem<UEvoPlanetSubsystem>();
	const FEvoPlanetEntry* Last = Planets ? Planets->GetLast() : nullptr;
	return Last && ContinueFrom(Last->Id, Last->GetNewest()->Number);
}

bool UEvoGameInstance::Prepare(uint32 Planet, int32 Moment)
{
	UEvoPlanetSubsystem* Planets = GetSubsystem<UEvoPlanetSubsystem>();
	EEvoReadResult Result = EEvoReadResult::Missing;
	PendingSave = Planets ? Planets->Open(Planet, Moment, Result) : nullptr;
	Refusal = UEvoPlanetSubsystem::Describe(Result);
	PendingPlanet = Planet;
	PendingMoment = Moment;
	return PendingSave != nullptr;
}

bool UEvoGameInstance::GoToPrepared()
{
	if (!PendingSave) { return false; }
	PendingLevel = nullptr;
	OpenPlanetMap();
	return true;
}

void UEvoGameInstance::ReturnToMainMenu()
{
	const FSoftObjectPath& MapPath = UEvoProjectSettings::Get().MainMenuMap;
	if (MapPath.IsValid())
	{
		UGameplayStatics::SetGamePaused(this, false);
		UGameplayStatics::OpenLevel(this, FName(*MapPath.GetLongPackageName()));
	}
}

void UEvoGameInstance::QuitGame()
{
	UKismetSystemLibrary::QuitGame(this, GetFirstLocalPlayerController(), EQuitPreference::Quit, false);
}

void UEvoGameInstance::SetLanguage(const FString& Culture)
{
	UKismetInternationalizationLibrary::SetCurrentCulture(Culture, true);
}

FString UEvoGameInstance::GetLanguage() const
{
	return FInternationalization::Get().GetCurrentCulture()->GetTwoLetterISOLanguageName();
}

void UEvoGameInstance::SetAutoPause(bool bEnabled)
{
	bAutoPauseOnMajorEvents = bEnabled;
	SaveConfig();
}

UEvoSaveGame* UEvoGameInstance::ConsumePendingSave(uint32& OutPlanet, int32& OutMoment)
{
	UEvoSaveGame* Result = PendingSave;
	PendingSave = nullptr;
	OutPlanet = PendingPlanet;
	OutMoment = PendingMoment;
	return Result;
}

UEvoLevelDefinition* UEvoGameInstance::ConsumePendingLevel(FEvoGameSetup& OutSetup, FEvoPlanetModel& OutModel)
{
	UEvoLevelDefinition* Result = PendingLevel;
	PendingLevel = nullptr;
	OutSetup = PendingSetup;
	OutModel = MoveTemp(PendingModel);
	PendingSetup = FEvoGameSetup();
	PendingModel = FEvoPlanetModel();
	return Result;
}
