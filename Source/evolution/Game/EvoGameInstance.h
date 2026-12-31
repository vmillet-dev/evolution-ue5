// Evolution — game instance: what lasts from the first screen to the last.

#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "EvoGameInstance.generated.h"

class UEvoLevelDefinition;

/**
 * Holds the default assets and starts the options of the player. Its functions are what a Blueprint of the project may ask; going from one world to another belongs
 * to UEvoJourneySubsystem.
 */
UCLASS(Config = Game, Blueprintable)
class EVOLUTION_API UEvoGameInstance : public UGameInstance
{
	GENERATED_BODY()

public:
	virtual void Init() override;

	/** Opens the planet map and starts Level (null = project default level). */
	UFUNCTION(BlueprintCallable, Category = "Evolution|Game")
	void StartNewGame(UEvoLevelDefinition* Level = nullptr);

	/** The planet played last, at its last moment. */
	UFUNCTION(BlueprintCallable, Category = "Evolution|Game")
	bool ContinueGame();

	UFUNCTION(BlueprintCallable, Category = "Evolution|Game")
	void ReturnToMainMenu();

	UFUNCTION(BlueprintCallable, Category = "Evolution|Game")
	void QuitGame();

	/** One of the languages the game is translated into: "fr", "en" (saved). */
	UFUNCTION(BlueprintCallable, Category = "Evolution|Options")
	void SetLanguage(const FString& Culture);

	UFUNCTION(BlueprintPure, Category = "Evolution|Options")
	FString GetLanguage() const;

private:
	/** Default assets of the project settings (style, lenses, rules, levels), held for the whole session. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UObject>> DefaultAssets;
};
