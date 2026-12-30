// Evolution — from one world to another.

#pragma once

#include "CoreMinimal.h"
#include "Save/EvoPlanets.h"
#include "Simulation/EvoGameSetup.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "UI/EvoLoadingWidget.h"
#include "EvoJourneySubsystem.generated.h"

class UEvoLevelDefinition;
class UEvoPlanetSubsystem;
class UEvoSaveGame;
struct FEvoWayBack;

/**
 * Takes the player from one world to another: reads the one to come, keeps the present one, covers the screen meanwhile, opens the map, and hands the world over to its
 * game mode. Nothing is left before the other world has been read: refused, the player is still where they were, and is told why.
 */
UCLASS()
class EVOLUTION_API UEvoJourneySubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static UEvoJourneySubsystem* Get(const UObject* WorldContextObject);

	// ---------------------------------------------------------------- At once

	/** A new game. ModelSlot: shaped planet to start from (empty: none). False: that model cannot be read, nothing has moved (GetRefusal says why). */
	bool StartGame(UEvoLevelDefinition* Level, const FEvoGameSetup& Setup, const FString& ModelSlot = FString());
	/** The planet played last, at its last moment. False: there is none, or it cannot be read. */
	bool ContinueGame();
	const FText& GetRefusal() const { return Refusal; }

	/** The main menu. Nothing is kept: whoever leaves a game asks LeaveForMenu. */
	void ReturnToMenu();
	/** The same, with the challenges open. */
	void ReturnToChallenges();
	/** Asked once by the menu: were the challenges asked for? */
	bool TakeChallenges();

	// ---------------------------------------------------------------- From the game being played, kept first

	/** False: the game could not be kept, and nothing is left. */
	bool LeaveForMenu();
	/** The same planet from its first day. The new game saves itself over the old one, so the world of now is kept apart first. False: it could not be, and nothing starts. */
	bool Restart();
	/** To another moment, of this planet or of another one. Failed: why nothing has moved. */
	void GoTo(const FEvoWayBack& Way, TFunction<void(const FText&)> Failed);

	// ---------------------------------------------------------------- Behind a screen that tells something of the world to come

	/** That moment of that planet. Keep: the world on the screen is kept as that kind of moment once the other one is read (Auto: it is not). */
	void TravelTo(uint32 Planet, int32 Moment, EEvoMomentKind Keep, TFunction<void(const FText&)> Failed);
	/** That planet again from its first day: its moments stay, those of the new game follow. */
	void TravelToFirstDay(uint32 Planet, EEvoMomentKind Keep, TFunction<void(const FText&)> Failed);
	/** A planet that was never played. Failed: its model cannot be read. */
	void TravelToNew(UEvoLevelDefinition* Level, const FEvoGameSetup& Setup, const FString& ModelSlot, const FEvoJourney& Where, TFunction<void(const FText&)> Failed);
	bool IsTravelling() const;
	/** The screen of the journey hides the world: nothing of it answers any more. */
	bool IsCovering() const;

	/** For that screen: takes the world that was read, keeps the present one. False: why. */
	bool HoldRead(const FEvoJourney& Where, FText& OutWhy);
	/** For that screen: leaves, and will say the same on the other side. */
	void Go(const FEvoJourney& Where);
	/** For the player who has just arrived: the other side of the screen, until this world is dressed. */
	void Arrive(APlayerController* Player);

	// ---------------------------------------------------------------- For the game mode of the world to come

	UEvoSaveGame* TakeSave(uint32& OutPlanet, int32& OutMoment);
	UEvoLevelDefinition* TakeLevel(FEvoGameSetup& OutSetup, FEvoPlanetModel& OutModel);
	/** The planet a new game belongs to (0: one of its own). */
	uint32 TakeHome();

private:
	/** What is on its way to the next map: a moment of a planet, or a new game. */
	struct FBaggage
	{
		uint32 Planet = 0;
		int32 Moment = 0;
		uint32 Home = 0;
	};

	UEvoPlanetSubsystem* GetPlanets() const;
	static void ClosePause(const UWorld* World);
	void OpenMap(const FSoftObjectPath& Map);
	void OpenPlanetMap();
	/** What the next map starts from, model included. False: Refusal says why. */
	bool PrepareNew(UEvoLevelDefinition* Level, const FEvoGameSetup& Setup, const FString& ModelSlot);
	void Travel(uint32 Planet, int32 Moment, EEvoMomentKind Keep, bool bToFirstDay, TFunction<void(const FText&)> Failed);
	/** Takes a world that was read and keeps the present one: the same steps whether a screen covers the journey or not. */
	bool Hold(UEvoSaveGame* Read, EEvoReadResult Result, const FEvoJourney& Where, FText& OutWhy);
	UEvoLoadingWidget* MakeScreen(APlayerController* Player);
	FEvoJourney Describe(uint32 Planet, int32 Moment) const;

	/** A world already read, on its way to the planet map, and where it comes from. */
	UPROPERTY(Transient) TObjectPtr<UEvoSaveGame> PendingSave;
	UPROPERTY(Transient) TObjectPtr<UEvoLevelDefinition> PendingLevel;
	UPROPERTY(Transient) FEvoGameSetup PendingSetup;
	UPROPERTY(Transient) FEvoPlanetModel PendingModel;
	FBaggage Pending;

	UPROPERTY(Transient) TObjectPtr<UEvoLoadingWidget> Screen;
	/** Set on this side, read on the other. */
	TOptional<FEvoJourney> Journey;
	EEvoMomentKind KeepAs = EEvoMomentKind::Auto;
	bool bFirstDay = false;
	FText Refusal;
	bool bChallenges = false;
};
