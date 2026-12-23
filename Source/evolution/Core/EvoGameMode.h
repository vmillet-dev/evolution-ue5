// Evolution — game modes for the planet map and the main menu.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "EvoGameMode.generated.h"

class UEvoLevelDefinition;
class UEvoMainMenuWidget;

/**
 * Starts the level (new game or saved game) before actors begin play, so that the HUD finds a
 * running world. Handles the automatic save.
 */
UCLASS(Blueprintable)
class EVOLUTION_API AEvoGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AEvoGameMode();

	virtual void StartPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	/** Starts the current level again from scratch. */
	UFUNCTION(BlueprintCallable, Category = "Evolution|Game")
	void RestartLevel();

	/** Level to play when the menu did not choose one (null = project default level). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Evolution")
	TObjectPtr<UEvoLevelDefinition> LevelOverride;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Evolution")
	bool bAllowLoading = true;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Evolution")
	bool bAutoSave = true;

protected:
	virtual UEvoLevelDefinition* ChooseLevel() const;
	void StartLevel(UEvoLevelDefinition* Level, const struct FEvoGameSetup& Setup, const struct FEvoPlanetModel& Model);

	/** Blueprint hook once the world is ready. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Evolution|Game")
	void OnLevelStarted(UEvoLevelDefinition* Level, bool bLoadedFromSave);

private:
	float AutoSaveTimer = 0.f;
	/** The world asked for could not be put back: this one is only there until the menu returns. */
	bool bAbandoned = false;
};

/** Main menu: a living planet in the background, no objectives, no save. */
UCLASS(Blueprintable)
class EVOLUTION_API AEvoMenuGameMode : public AEvoGameMode
{
	GENERATED_BODY()

public:
	AEvoMenuGameMode();

protected:
	virtual UEvoLevelDefinition* ChooseLevel() const override;
};

/** Shows the main menu widget over the slowly rotating planet. */
UCLASS(Blueprintable)
class EVOLUTION_API AEvoMenuPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AEvoMenuPlayerController();

	virtual void BeginPlay() override;

protected:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UI")
	TSubclassOf<UEvoMainMenuWidget> MainMenuClass;

	/** Camera framing so the planet sits beside the menu (fraction of the planet radius). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UI")
	FVector2D MenuFramingOffset = FVector2D(-0.75f, 0.f);

	UPROPERTY(Transient)
	TObjectPtr<UEvoMainMenuWidget> MainMenu;
};
