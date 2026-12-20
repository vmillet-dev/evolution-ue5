// Evolution — player controller: mouse picking, powers, time controls, HUD.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Core/EvoTypes.h"
#include "EvoPlayerController.generated.h"

class UEvoInputConfig;
class UEvoPowerDefinition;
class UEvoHUDWidget;
class UEvoPauseMenuWidget;
class AEvoPlanet;
class AEvoOrbitCameraPawn;
struct FInputActionValue;
struct FEvoJournalEntry;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FEvoSelectedPowerChanged, int32, PowerIndex);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FEvoInspectedSpeciesChanged, int32, SpeciesId);

/**
 * Translates player input into orders for the Powers module, and owns the HUD. Never touches
 * creatures directly: the player changes the world, not the creatures.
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

	// ---------------------------------------------------------------- Powers

	/** Selects the power in slot Index (toggles off if already selected, -1 = observe mode). */
	UFUNCTION(BlueprintCallable, Category = "Evolution|Powers")
	void SelectPower(int32 Index);

	UFUNCTION(BlueprintCallable, Category = "Evolution|Powers")
	void ClearPower() { SelectPower(INDEX_NONE); }

	UFUNCTION(BlueprintPure, Category = "Evolution|Powers")
	int32 GetSelectedPowerIndex() const { return SelectedPowerIndex; }

	UFUNCTION(BlueprintPure, Category = "Evolution|Powers")
	UEvoPowerDefinition* GetSelectedPower() const;

	UFUNCTION(BlueprintPure, Category = "Evolution|Powers")
	bool IsAwaitingConfirmation() const { return PendingConfirmCell != INDEX_NONE; }

	// ---------------------------------------------------------------- View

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
	AEvoPlanet* GetPlanet() const;

	UFUNCTION(BlueprintPure, Category = "Evolution|View")
	int32 GetHoveredCell() const { return HoveredCell; }

	UFUNCTION(BlueprintPure, Category = "Evolution|View")
	int32 GetInspectedSpecies() const { return InspectedSpecies; }

	UFUNCTION(BlueprintCallable, Category = "Evolution|View")
	void SetInspectedSpecies(int32 SpeciesId);

	// ---------------------------------------------------------------- Menus and messages

	UFUNCTION(BlueprintCallable, Category = "Evolution|UI")
	void TogglePauseMenu();
	bool IsPauseMenuOpen() const;
	void UndoTerraform();

	UFUNCTION(BlueprintCallable, Category = "Evolution|UI")
	void ShowStatus(const FText& Message, float Duration = 2.5f);

	/** Short feedback line (errors, confirmation prompt, undo). */
	UFUNCTION(BlueprintPure, Category = "Evolution|UI")
	FText GetStatusMessage() const { return StatusMessage; }

	UFUNCTION(BlueprintPure, Category = "Evolution|UI")
	UEvoHUDWidget* GetHUDWidget() const { return HUDWidget; }

	UPROPERTY(BlueprintAssignable, Category = "Evolution|Events")
	FEvoSelectedPowerChanged OnSelectedPowerChanged;

	UPROPERTY(BlueprintAssignable, Category = "Evolution|Events")
	FEvoInspectedSpeciesChanged OnInspectedSpeciesChanged;

protected:
	void HandleUsePowerStarted(const FInputActionValue& Value);
	void HandleUsePowerCompleted(const FInputActionValue& Value);
	void HandleCancel(const FInputActionValue& Value);
	void HandleTogglePause(const FInputActionValue& Value);
	void HandleSpeedUp(const FInputActionValue& Value);
	void HandleSpeedDown(const FInputActionValue& Value);
	void HandleUndo(const FInputActionValue& Value);
	void HandleCycleHeatmap(const FInputActionValue& Value);
	void HandlePowerSlot(int32 Slot);

	UFUNCTION()
	void HandleJournalEntry(const FEvoJournalEntry& Entry);

	void UpdateHover();
	void UpdateBrush();
	void ApplySelectedPower();
	bool IsCtrlDown() const;
	AEvoOrbitCameraPawn* GetCameraPawn() const;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UEvoInputConfig> InputConfig;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UI")
	TSubclassOf<UEvoHUDWidget> HUDWidgetClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UI")
	TSubclassOf<UEvoPauseMenuWidget> PauseMenuClass;

	/** Pause automatically on major events (new objective, extinction, endangered species). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gameplay")
	bool bAutoPauseOnMajorEvents = true;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gameplay")
	float DoubleClickTime = 0.32f;

	/** Seconds to confirm a dangerous power with a second click. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gameplay")
	float ConfirmationTimeout = 4.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gameplay")
	FLinearColor ObserveBrushColor = FLinearColor(0.35f, 0.85f, 0.75f, 0.3f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gameplay")
	FLinearColor ConfirmBrushColor = FLinearColor(1.f, 0.25f, 0.1f);

private:
	UPROPERTY(Transient)
	TObjectPtr<UEvoHUDWidget> HUDWidget;

	UPROPERTY(Transient)
	TObjectPtr<UEvoPauseMenuWidget> PauseMenu;

	mutable TWeakObjectPtr<AEvoPlanet> CachedPlanet;

	int32 SelectedPowerIndex = INDEX_NONE;
	int32 HoveredCell = INDEX_NONE;
	int32 InspectedSpecies = 0;
	int32 PendingConfirmCell = INDEX_NONE;
	float PendingConfirmTime = 0.f;
	bool bApplyingPower = false;
	float RepeatTimer = 0.f;
	double LastClickTime = -10.0;
	int32 LastClickCell = INDEX_NONE;
	FText StatusMessage;
	float StatusRemaining = 0.f;
	bool bPausedByMenu = false;
};
