// Evolution — game instance: navigation between menu and planet, persistent options.

#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "Simulation/EvoGameSetup.h"
#include "EvoGameInstance.generated.h"

class UEvoLevelDefinition;

/**
 * Carries the player's choice from the main menu to the planet map (new game or continue),
 * and stores user options in Saved/Config.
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

	/** Same with the choices of the player. ModelSlot: shaped planet to start from (empty: none). */
	void StartGame(UEvoLevelDefinition* Level, const FEvoGameSetup& Setup, const FString& ModelSlot = FString());

	/** Opens the planet map and loads the saved game. */
	UFUNCTION(BlueprintCallable, Category = "Evolution|Game")
	bool ContinueGame();

	/** Same with another slot (the world kept before a transformation of the planet). */
	bool ContinueFrom(const FString& SlotName);
	const FString& GetPendingSlot() const { return PendingSlot; }

	UFUNCTION(BlueprintCallable, Category = "Evolution|Game")
	void ReturnToMainMenu();

	UFUNCTION(BlueprintCallable, Category = "Evolution|Game")
	void QuitGame();

	/** Switches between French and English (saved). */
	UFUNCTION(BlueprintCallable, Category = "Evolution|Options")
	void SetLanguage(const FString& Culture);

	UFUNCTION(BlueprintPure, Category = "Evolution|Options")
	FString GetLanguage() const;

	UFUNCTION(BlueprintCallable, Category = "Evolution|Options")
	void SetAutoPause(bool bEnabled);

	/** Consumed by the game mode when the planet map starts. */
	bool ConsumePendingLoad();
	UEvoLevelDefinition* ConsumePendingLevel(FEvoGameSetup& OutSetup, FEvoPlanetModel& OutModel);

	UPROPERTY(Config, BlueprintReadOnly, Category = "Evolution|Options")
	bool bAutoPauseOnMajorEvents = true;

	UPROPERTY(Config, BlueprintReadOnly, Category = "Evolution|Options")
	bool bLargeText = false;

private:
	void OpenPlanetMap();

	/** Loaded once: every widget reads it. */
	UPROPERTY(Transient)
	TObjectPtr<const class UEvoUIStyle> UIStyle;

	UPROPERTY(Transient)
	TObjectPtr<UEvoLevelDefinition> PendingLevel;

	bool bPendingLoad = false;
	UPROPERTY(Transient) FEvoGameSetup PendingSetup;
	UPROPERTY(Transient) FEvoPlanetModel PendingModel;
	/** Slot to load (empty: the player's save). */
	FString PendingSlot;
};
