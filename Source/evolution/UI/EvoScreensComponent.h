// Evolution — the screens of a game: what stands over the planet, and the pause.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Templates/SubclassOf.h"
#include "EvoScreensComponent.generated.h"

class UEvoHUDWidget;
class UEvoPauseMenuWidget;
enum class EEvoPauseQuestion : uint8;
struct FEvoJournalEntry;

/**
 * The screens of a game: the interface over the planet, the pause, and the line that answers the player. Belongs to their controller. The pause stops the engine at
 * once; leaving it gives the world back as it was.
 */
UCLASS()
class EVOLUTION_API UEvoScreensComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	/** Of whoever plays on this planet. Null in the main menu: nobody does. */
	static UEvoScreensComponent* Get(const UObject* WorldContextObject);

	/** Puts the interface over the planet. The pause is made the first time it is needed. */
	void Open(TSubclassOf<UEvoHUDWidget> HUDClass, TSubclassOf<UEvoPauseMenuWidget> InPauseClass);
	UEvoHUDWidget* GetHUD() const { return HUD; }

	/** Something of the interface stands under the mouse, before the planet. */
	bool BlocksMouse() const;
	/** A page or the pause is open: the world is behind it. */
	bool CoversWorld() const;

	// ---------------------------------------------------------------- Pause

	bool IsPaused() const;
	/** Stops everything and opens the menu, or a question asked elsewhere (the book): see UEvoPauseMenuWidget. */
	void OpenPause(EEvoPauseQuestion Question);
	/** The pause, straight on "My planets", with that one chosen. */
	void OpenPlanets(uint32 Planet);
	/** The world goes on at the speed it had. */
	void ClosePause();
	void TogglePause();
	/** One step back in the pause; from its first page, the world goes on. */
	void GoBackInPause();
	/** The world behind the pause with its colours, or grey as a photograph. */
	void ShowColours(bool bShown);

	// ---------------------------------------------------------------- Answers

	/** One line on the screen for a few seconds: a refusal, what has just been done. */
	void Say(const FText& Text, float Seconds = 2.5f);
	/** Empty once its time has passed. */
	FText GetSaid() const;

private:
	/** A birth is a scene; the time stops for anything else that matters, if the player asked for it. */
	UFUNCTION() void HandleJournalEntry(const FEvoJournalEntry& Entry);

	UPROPERTY(Transient) TObjectPtr<UEvoHUDWidget> HUD;
	UPROPERTY(Transient) TObjectPtr<UEvoPauseMenuWidget> Pause;
	UPROPERTY(Transient) TSubclassOf<UEvoPauseMenuWidget> PauseClass;

	FText Said;
	double SaidUntil = 0.;
};
