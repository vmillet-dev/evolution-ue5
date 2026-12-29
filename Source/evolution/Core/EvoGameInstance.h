// Evolution — game instance: navigation between menu and planet, persistent options.

#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "Simulation/EvoGameSetup.h"
#include "Save/EvoPlanets.h"
#include "UI/EvoLoadingWidget.h"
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

	/** Same with the choices of the player. ModelSlot: shaped planet to start from (empty: none). False: that model cannot be read, nothing has moved (GetRefusal says why). */
	bool StartGame(UEvoLevelDefinition* Level, const FEvoGameSetup& Setup, const FString& ModelSlot = FString());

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

	/** The same behind a screen that tells something of the world to come. Keep: the world on the screen is kept as that kind of moment once the other one is read (Auto: it is not).
	 *  Failed: nothing has moved, and why. */
	void TravelTo(uint32 Planet, int32 Moment, EEvoMomentKind Keep, TFunction<void(const FText&)> Failed);
	/** That planet again from its first day: its moments stay, those of the new game follow. */
	void TravelToFirstDay(uint32 Planet, EEvoMomentKind Keep, TFunction<void(const FText&)> Failed);
	/** A planet that was never played, behind the same screen. Failed: its model cannot be read, nothing has moved. */
	void TravelToNew(UEvoLevelDefinition* Level, const FEvoGameSetup& Setup, const FString& ModelSlot, const FEvoJourney& Where, TFunction<void(const FText&)> Failed);
	bool IsTravelling() const;
	/** The screen of the journey (null: none). */
	UEvoLoadingWidget* GetJourneyScreen() const { return Screen; }

	/** For the screen of the journey: takes the world that was read, keeps the present one. False: why. */
	bool HoldRead(const FEvoJourney& Where, FText& OutWhy);
	void SetJourney(const FEvoJourney& Where) { Journey = Where; }
	/** For the controller of a planet: the other side of the screen, until this world is dressed. */
	void Arrive(APlayerController* Player);
	/** The planet a new game belongs to (0: one of its own). */
	uint32 ConsumePendingHome() { const uint32 Out = PendingHome; PendingHome = 0; return Out; }

	UFUNCTION(BlueprintCallable, Category = "Evolution|Game")
	void ReturnToMainMenu();
	/** The same, with the challenges open. */
	void ReturnToChallenges() { bPosters = true; ReturnToMainMenu(); }
	/** Asked once by the menu. */
	bool TakePosters() { const bool bOut = bPosters; bPosters = false; return bOut; }

	UFUNCTION(BlueprintCallable, Category = "Evolution|Game")
	void QuitGame();

	/** Switches between French and English (saved). */
	UFUNCTION(BlueprintCallable, Category = "Evolution|Options")
	void SetLanguage(const FString& Culture);

	UFUNCTION(BlueprintPure, Category = "Evolution|Options")
	FString GetLanguage() const;

	/** Consumed by the game mode when the planet map starts. */
	class UEvoSaveGame* ConsumePendingSave(uint32& OutPlanet, int32& OutMoment);
	UEvoLevelDefinition* ConsumePendingLevel(FEvoGameSetup& OutSetup, FEvoPlanetModel& OutModel);

private:
	void OpenPlanetMap();
	/** What the next map starts from, model included. False: Refusal says why. */
	bool PrepareNew(UEvoLevelDefinition* Level, const FEvoGameSetup& Setup, const FString& ModelSlot);
	void Travel(uint32 Planet, int32 Moment, EEvoMomentKind Keep, bool bToFirstDay, TFunction<void(const FText&)> Failed);
	/** Takes a world that was read and keeps the present one: the same steps whether a screen covers the journey or not. */
	bool Hold(class UEvoSaveGame* Read, EEvoReadResult Result, const FEvoJourney& Where, FText& OutWhy);

	/** Default assets of the project settings (style, lenses, rules, levels), held for the whole session. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UObject>> DefaultAssets;

	UPROPERTY(Transient)
	TObjectPtr<UEvoLevelDefinition> PendingLevel;

	UPROPERTY(Transient) FEvoGameSetup PendingSetup;
	UPROPERTY(Transient) FEvoPlanetModel PendingModel;
	/** A world already read, on its way to the planet map, and where it comes from. */
	UPROPERTY(Transient) TObjectPtr<class UEvoSaveGame> PendingSave;
	uint32 PendingPlanet = 0;
	int32 PendingMoment = 0;
	uint32 PendingHome = 0;
	UEvoLoadingWidget* MakeScreen(APlayerController* Player);
	FEvoJourney JourneyTo(uint32 Planet, int32 Moment) const;
	UPROPERTY(Transient) TObjectPtr<UEvoLoadingWidget> Screen;
	/** Set on this side, read on the other. */
	TOptional<FEvoJourney> Journey;
	EEvoMomentKind KeepAs = EEvoMomentKind::Auto;
	bool bFirstDay = false;
	FText Refusal;
	bool bPosters = false;
};
