// Evolution — game instance.

#include "Game/EvoGameInstance.h"
#include "Core/EvoOptions.h"
#include "Core/EvoSettings.h"
#include "Simulation/EvoGameSetup.h"
#include "UI/EvoJourneySubsystem.h"
#include "UI/EvoUIStyle.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Styling/StarshipCoreStyle.h"

void UEvoGameInstance::Init()
{
	Super::Init();
	for (UObject* Asset : UEvoProjectSettings::Get().LoadDefaults())
	{
		DefaultAssets.Add(Asset);
	}
	UEvoOptions::Get().Start();
	// The ring belongs to the whole application: the editor keeps its own.
	if (!GIsEditor)
	{
		FStarshipCoreStyle::SetFocusBrush(new FSlateBrush(UEvoUIStyle::Get().MakeFocusRing()));
	}
}

void UEvoGameInstance::StartNewGame(UEvoLevelDefinition* Level)
{
	GetSubsystem<UEvoJourneySubsystem>()->StartGame(Level, FEvoGameSetup());
}

bool UEvoGameInstance::ContinueGame()
{
	return GetSubsystem<UEvoJourneySubsystem>()->ContinueGame();
}

void UEvoGameInstance::ReturnToMainMenu()
{
	GetSubsystem<UEvoJourneySubsystem>()->ReturnToMenu();
}

void UEvoGameInstance::QuitGame()
{
	UKismetSystemLibrary::QuitGame(this, GetFirstLocalPlayerController(), EQuitPreference::Quit, false);
}

void UEvoGameInstance::SetLanguage(const FString& Culture)
{
	UEvoOptions::SetLanguage(Culture);
}

FString UEvoGameInstance::GetLanguage() const
{
	return UEvoOptions::GetLanguage();
}
