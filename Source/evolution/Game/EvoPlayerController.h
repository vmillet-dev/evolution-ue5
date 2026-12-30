// Evolution — player controller: what the player means by their mouse, keys and pad.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "EvoPlayerController.generated.h"

class UEvoHUDWidget;
class UEvoInputConfig;
class UEvoPauseMenuWidget;
class UEvoPowerDefinition;
class UEvoScreensComponent;
class UEvoSelectionComponent;
class UEvoToolComponent;
struct FInputActionValue;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FEvoSelectedPowerChanged, int32, PowerIndex);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FEvoInspectedSpeciesChanged, int32, SpeciesId);

/**
 * Turns the gestures of the player into what they mean, and decides who answers first: a screen, the tool in hand, an animal, the ground. How it is done belongs to its
 * three components: UEvoSelectionComponent (what they look at, the camera), UEvoToolComponent (what they hold), UEvoScreensComponent (what is in front of the planet).
 * Never touches an animal: the player changes the world, not those who live there.
 */
UCLASS(Blueprintable)
class EVOLUTION_API AEvoPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AEvoPlayerController();

	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;
	virtual void PlayerTick(float DeltaTime) override;

	UEvoSelectionComponent& GetSelection() const { return *Selection; }
	UEvoToolComponent& GetTools() const { return *Tools; }
	UEvoScreensComponent& GetScreens() const { return *Screens; }

	// ---------------------------------------------------------------- For Blueprints
	// The same as the components above, one call away. C++ asks them.

	/** Takes a tool in hand (the same again, or -1: puts it down). One that the research has not opened yet stays where it is. */
	UFUNCTION(BlueprintCallable, Category = "Evolution|Powers")
	void SelectPower(int32 Index);

	UFUNCTION(BlueprintCallable, Category = "Evolution|Powers")
	void ClearPower();

	UFUNCTION(BlueprintPure, Category = "Evolution|Powers")
	int32 GetSelectedPowerIndex() const;

	UFUNCTION(BlueprintPure, Category = "Evolution|Powers")
	UEvoPowerDefinition* GetSelectedPower() const;

	UFUNCTION(BlueprintPure, Category = "Evolution|Powers")
	bool IsAwaitingConfirmation() const;

	UFUNCTION(BlueprintCallable, Category = "Evolution|View")
	void SetHeatmap(int32 LayerIndex);

	UFUNCTION(BlueprintCallable, Category = "Evolution|View")
	void CycleHeatmap();

	UFUNCTION(BlueprintPure, Category = "Evolution|View")
	int32 GetHeatmap() const;

	/** Flies the camera to a cell (journal "go" button). */
	UFUNCTION(BlueprintCallable, Category = "Evolution|View")
	void FocusCell(int32 Cell);

	UFUNCTION(BlueprintCallable, Category = "Evolution|View")
	void FollowCreature(int32 CreatureId);

	UFUNCTION(BlueprintCallable, Category = "Evolution|View")
	void StopFollowing();

	UFUNCTION(BlueprintPure, Category = "Evolution|View")
	int32 GetFollowedCreature() const;

	/** The animal whose card is open beside it (INDEX_NONE: none). */
	UFUNCTION(BlueprintPure, Category = "Evolution|View")
	int32 GetSelectedCreature() const;

	UFUNCTION(BlueprintCallable, Category = "Evolution|View")
	void SelectCreature(int32 CreatureId);

	UFUNCTION(BlueprintPure, Category = "Evolution|View")
	int32 GetHoveredCell() const;

	/** The cell in the middle of the screen, whatever stands in front of it (INDEX_NONE without a planet). */
	UFUNCTION(BlueprintPure, Category = "Evolution|View")
	int32 GetFocusCell() const;

	UFUNCTION(BlueprintPure, Category = "Evolution|View")
	int32 GetInspectedSpecies() const;

	UFUNCTION(BlueprintCallable, Category = "Evolution|View")
	void SetInspectedSpecies(int32 SpeciesId);

	/** Escape: the menu opens and freezes everything (engine pause). Space only stops the time of the planet. */
	UFUNCTION(BlueprintCallable, Category = "Evolution|UI")
	void TogglePauseMenu();

	UFUNCTION(BlueprintCallable, Category = "Evolution|UI")
	void ShowStatus(const FText& Message, float Duration = 2.5f);

	/** Short feedback line (errors, confirmation prompt, undo). */
	UFUNCTION(BlueprintPure, Category = "Evolution|UI")
	FText GetStatusMessage() const;

	UFUNCTION(BlueprintPure, Category = "Evolution|UI")
	UEvoHUDWidget* GetHUDWidget() const;

	UPROPERTY(BlueprintAssignable, Category = "Evolution|Events")
	FEvoSelectedPowerChanged OnSelectedPowerChanged;

	UPROPERTY(BlueprintAssignable, Category = "Evolution|Events")
	FEvoInspectedSpeciesChanged OnInspectedSpeciesChanged;

protected:
	// ---------------------------------------------------------------- The mouse
	void HandlePress(const FInputActionValue& Value);
	void HandleRelease(const FInputActionValue& Value);

	// ---------------------------------------------------------------- Keys and pad
	void HandleCancel(const FInputActionValue& Value);
	void HandleTogglePause(const FInputActionValue& Value);
	void HandleSpeedUp(const FInputActionValue& Value);
	void HandleSpeedDown(const FInputActionValue& Value);
	void HandleUndo(const FInputActionValue& Value);
	void HandleWalk(const FInputActionValue& Value);
	void HandleCycleHeatmap(const FInputActionValue& Value);
	void HandleObserve(const FInputActionValue& Value);
	void HandleNextHerd(const FInputActionValue& Value);
	void HandleFollow(const FInputActionValue& Value);
	void HandleBook(const FInputActionValue& Value);
	void HandlePowerSlot(const FInputActionValue& Value, int32 Slot);
	void HandleShutter();

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UEvoInputConfig> InputConfig;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UI")
	TSubclassOf<UEvoHUDWidget> HUDWidgetClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UI")
	TSubclassOf<UEvoPauseMenuWidget> PauseMenuClass;

	/** Seconds between the two clicks of a double click. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gameplay")
	float DoubleClickTime = 0.32f;

private:
	/** Another world (new game, restart, load): nothing chosen in the previous one applies. */
	UFUNCTION() void HandleSimulationStarted();
	/** The frames the player asks for: the clock of the planet shares its time out from them. */
	void ApplyOptions();

	void ReadMouse();
	/** Two clicks in a row on the same place, or on its neighbour. */
	bool IsDoubleClick(int32 Cell);
	/** A click on the ground, or on the sky beside the planet: closes the card of an animal, then what is open above the line. */
	void LetGo();
	bool IsEitherDown(const FKey& Left, const FKey& Right) const { return IsInputKeyDown(Left) || IsInputKeyDown(Right); }

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UEvoSelectionComponent> Selection;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UEvoToolComponent> Tools;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UEvoScreensComponent> Screens;

	double LastClickTime = -10.0;
	int32 LastClickCell = INDEX_NONE;
};
