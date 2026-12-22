// Evolution — game instance.

#include "Core/EvoGameInstance.h"
#include "Core/EvoSettings.h"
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
	bPendingLoad = false;
	OpenPlanetMap();
}

bool UEvoGameInstance::ContinueGame()
{
	const UEvoSaveSubsystem* SaveSubsystem = GetSubsystem<UEvoSaveSubsystem>();
	if (!SaveSubsystem || !SaveSubsystem->HasSave())
	{
		return false;
	}
	PendingLevel = nullptr;
	PendingSlot.Reset();
	bPendingLoad = true;
	OpenPlanetMap();
	return true;
}

bool UEvoGameInstance::ContinueFrom(const FString& SlotName)
{
	if (!UGameplayStatics::DoesSaveGameExist(SlotName, 0)) { return false; }
	PendingLevel = nullptr;
	PendingSlot = SlotName;
	bPendingLoad = true;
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

bool UEvoGameInstance::ConsumePendingLoad()
{
	const bool bResult = bPendingLoad;
	bPendingLoad = false;
	return bResult;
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
