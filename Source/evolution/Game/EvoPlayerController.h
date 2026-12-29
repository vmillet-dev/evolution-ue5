// Evolution — player controller: mouse picking, powers, time controls, HUD.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Core/EvoTypes.h"
#include "Simulation/EvoWorldEditTypes.h"
#include "EvoPlayerController.generated.h"

class UEvoInputConfig;
class UEvoPowerDefinition;
class UEvoHUDWidget;
class UEvoPauseMenuWidget;
enum class EEvoPauseQuestion : uint8;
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

	/** Takes a tool in hand (the same again, or -1: puts it down). One that the research has not opened yet stays where it is. */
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
	/** What the second click would do, while it is awaited. */
	const FText& GetWarning() const { return Warning; }

	/** Middle of the zone the tool in hand would touch: the one placed, the one to confirm, or the one under the mouse (the last one while the
	 *  mouse sets the tool). */
	int32 GetAimCell() const { return PlacedCell != INDEX_NONE ? PlacedCell : PendingConfirmCell != INDEX_NONE ? PendingConfirmCell : HoveredCell != INDEX_NONE ? HoveredCell : RestCell; }

	/** Zone of the laboratory put down and waiting for its conditions (INDEX_NONE: none). */
	int32 GetPlacedCell() const { return PlacedCell; }
	/** Starts the experiment on that zone. */
	void RunPlacedTool();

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

	/** The animal whose card is open beside it (INDEX_NONE: none). */
	UFUNCTION(BlueprintPure, Category = "Evolution|View")
	int32 GetSelectedCreature() const { return SelectedCreature; }

	UFUNCTION(BlueprintCallable, Category = "Evolution|View")
	void SelectCreature(int32 CreatureId);

	/** Flies close to an animal and opens its card. */
	void VisitCreature(int32 CreatureId);

	AEvoPlanet* GetPlanet() const;
	const UEvoInputConfig* GetInputConfig() const { return InputConfig; }

	UFUNCTION(BlueprintPure, Category = "Evolution|View")
	int32 GetHoveredCell() const { return HoveredCell; }

	/** The cell in the middle of the screen, whatever stands in front of it (INDEX_NONE without a planet). */
	UFUNCTION(BlueprintPure, Category = "Evolution|View")
	int32 GetFocusCell() const;

	UFUNCTION(BlueprintPure, Category = "Evolution|View")
	int32 GetInspectedSpecies() const { return InspectedSpecies; }

	UFUNCTION(BlueprintCallable, Category = "Evolution|View")
	void SetInspectedSpecies(int32 SpeciesId);

	// ---------------------------------------------------------------- Menus and messages

	/** Escape: the menu opens and freezes everything (engine pause). Space only stops the time of the planet (TogglePause). */
	UFUNCTION(BlueprintCallable, Category = "Evolution|UI")
	void TogglePauseMenu();
	/** Stops everything and opens the menu, or a question asked elsewhere (the book): see UEvoPauseMenuWidget. */
	void OpenPauseMenu(EEvoPauseQuestion Question);
	/** The world goes on at the speed it had. */
	void ClosePauseMenu();
	/** The pause, straight on "My planets", with that one chosen. */
	void OpenPlanets(uint32 Planet);
	/** The world behind the pause with its colours, or grey as a photograph. */
	void ShowColoursBehindPause(bool bShown);
	bool IsPauseMenuOpen() const;

	/** Back to the main menu. The game is saved first: false, and nothing is left, if it could not be. */
	bool LeaveToMainMenu();
	/** The same planet from its first day. The new game saves itself over the old one, so the world of now is kept apart first
	 *  (UEvoSaveSubsystem::BeforeChangeSlot): false, and nothing starts, if it could not be. */
	bool RestartPlanet();
	/** To another moment, of this planet or of another one: the world on the screen is kept first. Failed: why nothing has moved. */
	void GoTo(const struct FEvoWayBack& Way, TFunction<void(const FText&)> Failed);
	void UndoTerraform();
	void RedoTerraform();
	/** What the active tool would touch under the cursor (refreshed when the cell, the tool or its settings change). */
	const FEvoStakes& GetStakes() const { return Stakes; }
	/** Changes each time they are read again. */
	int32 GetStakesSerial() const { return StakesSerial; }
	AEvoOrbitCameraPawn* GetCameraPawn() const;
	bool HasStakes() const { return bHasStakes; }
	/** Applies a tool that concerns the whole planet (sea level), after its preview. bSaveFirst: keeps the living world in its own slot. */
	void ApplyGlobalTool(bool bSaveFirst);
	/** Tests: hovers a cell without the mouse (INDEX_NONE: back to the mouse). */
	void SetTestCell(int32 Cell) { TestCell = Cell; }
	void TestStroke(const TArray<int32>& Path);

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
	void HandleObserve(const FInputActionValue& Value);
	void HandleShutter();
	void HandleNextHerd(const FInputActionValue& Value);
	void HandleFollow(const FInputActionValue& Value);
	void HandleBook(const FInputActionValue& Value);
	/** The keys of the player, the pace of the simulation: read again when the options change. */
	void ApplyOptions();
	void TurnAtEdges(float DeltaTime);
	void HandlePowerSlot(int32 Slot);

	UFUNCTION()
	void HandleJournalEntry(const FEvoJournalEntry& Entry);

	/** Another world (new game, restart, load): nothing chosen in the previous one applies. */
	UFUNCTION()
	void HandleSimulationStarted();

	void UpdateHover();
	void UpdateBrush();
	void ApplySelectedPower();
	/** Cells between the last pass of the stroke and the hovered cell: a fast gesture leaves no gap. */
	void ContinueStroke();
	void RefreshStakes();
	/** Lights the map of the tool in hand, and gives back the player's when it is put down (a map chosen meanwhile stays). */
	void UpdateLens();
	bool IsCtrlDown() const;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UEvoInputConfig> InputConfig;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UI")
	TSubclassOf<UEvoHUDWidget> HUDWidgetClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UI")
	TSubclassOf<UEvoPauseMenuWidget> PauseMenuClass;

	/** The mapping of the project with the keys of the player. */
	UPROPERTY(Transient) TObjectPtr<class UInputMappingContext> OwnContext;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gameplay")
	float DoubleClickTime = 0.32f;

	/** Seconds to confirm a dangerous power with a second click. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gameplay")
	float ConfirmationTimeout = 4.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gameplay")
	FLinearColor ConfirmBrushColor = FLinearColor(1.f, 0.25f, 0.1f);

	/** How much the cells of the zone aimed at are tinted, and those about to change side of the shore: the world stays legible under them. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gameplay", meta = (ClampMin = "0", ClampMax = "1"))
	float FootprintOpacity = 0.5f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gameplay", meta = (ClampMin = "0", ClampMax = "1"))
	float MarkOpacity = 0.75f;

	/** Cells a gesture is about to drown, to bring out of the sea, to close or to open. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gameplay")
	FLinearColor SubmergedColor = FLinearColor(0.05f, 0.3f, 1.f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gameplay")
	FLinearColor EmergedColor = FLinearColor(1.f, 0.8f, 0.2f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gameplay")
	FLinearColor RidgeColor = FLinearColor(1.f, 0.35f, 0.75f);

private:
	UPROPERTY(Transient)
	TObjectPtr<UEvoHUDWidget> HUDWidget;

	UPROPERTY(Transient)
	TObjectPtr<UEvoPauseMenuWidget> PauseMenu;

	mutable TWeakObjectPtr<AEvoPlanet> CachedPlanet;

	int32 SelectedPowerIndex = INDEX_NONE;
	int32 HoveredCell = INDEX_NONE;
	int32 InspectedSpecies = 0;
	int32 SelectedCreature = INDEX_NONE;
	int32 PendingConfirmCell = INDEX_NONE;
	FEvoStakes Stakes;
	bool bHasStakes = false;
	uint32 StakesKey = 0;
	int32 StakesSerial = 0;
	/** Last cell aimed at, kept while the mouse is on the interface: the zone stays in sight while its settings change. */
	int32 RestCell = INDEX_NONE;
	float StakesAge = 0.f;
	int32 LastStrokeCell = INDEX_NONE;
	int32 TestCell = INDEX_NONE;
	float PendingConfirmTime = 0.f;
	FText Warning;
	int32 PlacedCell = INDEX_NONE;
	/** Map lit by the tool in hand, the one it replaced, and the settings it was read for (a lure shows the scent it lays). */
	FName ToolLens, MapBefore;
	int32 LensTool = INDEX_NONE;
	int32 LensSettings = INDEX_NONE;
	bool bApplyingPower = false;
	float RepeatTimer = 0.f;
	double LastClickTime = -10.0;
	int32 LastClickCell = INDEX_NONE;
	FText StatusMessage;
	float StatusRemaining = 0.f;
};
