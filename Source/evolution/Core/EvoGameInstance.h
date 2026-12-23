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

	/** The planet played last, at its last moment. */
	UFUNCTION(BlueprintCallable, Category = "Evolution|Game")
	bool ContinueGame();

	/** That moment of that planet. It is read and checked before the present world is left: false, nothing has moved (GetRefusal says why). */
	bool ContinueFrom(uint32 Planet, int32 Moment) { return Prepare(Planet, Moment) && GoToPrepared(); }
	/** The same in two steps: read and held in memory; then gone to. */
	bool Prepare(uint32 Planet, int32 Moment);
	bool GoToPrepared();
	void DropPrepared() { PendingSave = nullptr; }
	const FText& GetRefusal() const { return Refusal; }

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
	class UEvoSaveGame* ConsumePendingSave(uint32& OutPlanet, int32& OutMoment);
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

	UPROPERTY(Transient) FEvoGameSetup PendingSetup;
	UPROPERTY(Transient) FEvoPlanetModel PendingModel;
	/** A world already read, on its way to the planet map, and where it comes from. */
	UPROPERTY(Transient) TObjectPtr<class UEvoSaveGame> PendingSave;
	uint32 PendingPlanet = 0;
	int32 PendingMoment = 0;
	FText Refusal;
};
