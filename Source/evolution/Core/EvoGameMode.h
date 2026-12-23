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

/** Main menu: behind it lives the planet the player left, or a young one the first time. It is only a picture: nothing of it is kept. */
UCLASS(Blueprintable)
class EVOLUTION_API AEvoMenuGameMode : public AEvoGameMode
{
	GENERATED_BODY()

public:
	AEvoMenuGameMode();

	virtual void StartPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** The planet stands there, dressed: it can be shown. */
	bool IsDressed() const { return bDressed; }
	/** The one behind the menu (0: the young planet of the settings). */
	uint32 GetShown() const { return Shown; }

	/** The page of a new planet borrows it: the planet on the screen becomes this one at once, still, without anybody. Milliseconds it took. */
	float ShowMade(UEvoLevelDefinition* Level, const FEvoGameSetup& Setup, const FEvoPlanetModel& Model);
	/** Gives it back: the planet left behind the menu, under the night until it is dressed. */
	void ShowLeft();
	bool IsMaking() const { return bMaking; }

	/** Real seconds a planet takes to dress before it is shown. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Evolution")
	float Dressing = 0.6f;

protected:
	virtual UEvoLevelDefinition* ChooseLevel() const override;

private:
	uint32 Asked = 0, Shown = 0;
	double Since = 0., Opened = 0.;
	/** What the planet behind the menu costs (log): milliseconds of the game thread to put it back. */
	float RestoreMs = 0.f;
	int32 Frames = 0;
	bool bDressed = false, bMaking = false;
	void AskLeft();
};

/** Shows the main menu widget over the slowly rotating planet. */
UCLASS(Blueprintable)
class EVOLUTION_API AEvoMenuPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AEvoMenuPlayerController();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	/** The whole planet beside the menu, turning slowly from that side. */
	void LookFrom(const FQuat& View);
	/** The planet comes to the middle of the screen, or goes back beside the menu. Leaving: exactly to the middle, still, as the game will show it. */
	void SetMaking(bool bMaking, bool bLeaving = false);

protected:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UI")
	TSubclassOf<UEvoMainMenuWidget> MainMenuClass;

	/** Camera framing so the planet sits beside the menu (fraction of the planet radius), and its height. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UI")
	FVector2D MenuFraming = FVector2D(-0.46f, 0.12f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UI")
	float MenuAltitude = 1.6f;

	/** Degrees per second. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UI")
	float MenuTurn = 1.8f;

	/** The same while a new planet is being made: in the middle, whole, a little above the row of small ones. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UI")
	FVector2D MakingFraming = FVector2D(0.f, -0.114f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UI")
	float MakingAltitude = 2.34f;

	UPROPERTY(Transient)
	TObjectPtr<UEvoMainMenuWidget> MainMenu;

private:
	bool bMaking = false, bLeaving = false;
};
