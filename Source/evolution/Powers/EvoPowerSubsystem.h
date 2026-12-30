// Evolution — divine energy, power execution and free terraform undo.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Powers/EvoPowerAction.h"
#include "Simulation/EvoChronicleTypes.h"
#include "EvoPowerSubsystem.generated.h"

class UEvoLevelDefinition;
class UEvoPowerDefinition;
class AEvoPlanet;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FEvoPowerUsedEvent, UEvoPowerDefinition*, Power, int32, Cell);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FEvoToolUnlockedEvent, UEvoPowerDefinition*, Tool);

/** What a game keeps of the gestures of the player: where it goes in a save is the business of UEvoSaveSubsystem. */
struct FEvoPowerState
{
	float Energy = 0.f;
	TArray<FEvoTerrainStroke> Undo;
	TArray<FEvoTerrainStroke> Redo;
	/** Paid already, and on their way. */
	TArray<FEvoPendingImpact> Impacts;
};

/**
 * The Powers module: receives the player's orders (from the UI / player controller), pays them
 * with divine energy, and asks the simulation to apply them. Spawns the visual feedback.
 */
UCLASS()
class EVOLUTION_API UEvoPowerSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static UEvoPowerSubsystem* Get(const UObject* WorldContextObject);

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	void InitializeForLevel(UEvoLevelDefinition* InLevel, float EnergyOverride = -1.f);

	UFUNCTION(BlueprintPure, Category = "Evolution|Powers")
	const TArray<UEvoPowerDefinition*>& GetAvailablePowers() const { return AvailablePowers; }

	/** Path of the asset behind a tool (adjustable tools are copies): favourites, research, saves. */
	FString GetToolKey(int32 Index) const { return ToolKeys.IsValidIndex(Index) ? ToolKeys[Index] : FString(); }
	/** The tool of this world with that key (path of its asset). Null: the level does not have it. */
	UEvoPowerDefinition* FindTool(const FString& Key) const;

	UFUNCTION(BlueprintPure, Category = "Evolution|Powers")
	bool UsesDivineEnergy() const;

	UFUNCTION(BlueprintPure, Category = "Evolution|Powers")
	float GetEnergy() const;

	UFUNCTION(BlueprintPure, Category = "Evolution|Powers")
	float GetMaxEnergy() const;

	UFUNCTION(BlueprintPure, Category = "Evolution|Powers")
	bool CanAfford(const UEvoPowerDefinition* Power) const;

	/** Editing tools are free where the level allows it: divine energy pays for exceptional interventions. */
	UFUNCTION(BlueprintPure, Category = "Evolution|Powers")
	float GetCost(const UEvoPowerDefinition* Power) const;

	UFUNCTION(BlueprintPure, Category = "Evolution|Edition")
	bool HasFreeEditing() const;

	/** Tool of the palette that a research node has not opened yet. */
	bool IsToolLocked(const UEvoPowerDefinition* Power, FText* OutNode = nullptr) const;

	// ---------------------------------------------------------------- Shared brush (editing tools)

	/** The brush a tool paints with: the player's once adjusted, otherwise the tool's own radius. */
	UFUNCTION(BlueprintPure, Category = "Evolution|Edition")
	FEvoBrush GetBrush(const UEvoPowerDefinition* Power) const;

	/** The same with the strength and the edge the player last set, even when this tool does not use them. */
	FEvoBrush GetSharedBrush(const UEvoPowerDefinition* Power) const { return SharedBrush.IsSet() ? SharedBrush.GetValue() : GetBrush(Power); }

	/** Kept from one tool to the next until the world changes or ResetBrush. */
	UFUNCTION(BlueprintCallable, Category = "Evolution|Edition")
	void SetBrush(const FEvoBrush& NewBrush);

	UFUNCTION(BlueprintCallable, Category = "Evolution|Edition")
	void ResetBrush() { SharedBrush.Reset(); ++SettingsVersion; }

	/** Altitude picked on the planet, to extend a plateau (unset: the first cell of each stroke). */
	UFUNCTION(BlueprintCallable, Category = "Evolution|Edition")
	void PickAltitude(int32 Cell);

	UFUNCTION(BlueprintCallable, Category = "Evolution|Edition")
	void ClearPickedAltitude() { PickedAltitude.Reset(); ++SettingsVersion; }

	bool HasPickedAltitude() const { return PickedAltitude.IsSet(); }
	float GetPickedAltitude() const { return PickedAltitude.Get(0.f); }

	/** Sea level being prepared (altitude units): nothing moves before the tool is applied. */
	float GetSeaTarget() const { return SeaTarget; }
	void SetSeaTarget(float Target);

	/** What one pass of a tool would touch around a cell. Changes nothing. */
	FEvoStakes DescribeStakes(const UEvoPowerDefinition* Power, int32 Cell);
	/** What moves between the sea and the land, one short sentence each. */
	static TArray<FText> DescribeShores(const FEvoStakes& Stakes);
	/** "3 of 8 Solaebus: too cold": the animals of one species in the footprint. */
	FText DescribeGroup(const FEvoStakesGroup& Group, const FEvoStakes& Stakes) const;
	/** Catastrophes, sea level and large submersions show the zone and wait for a second click. */
	bool NeedsConfirmation(const UEvoPowerDefinition* Power, const FEvoStakes& Stakes) const;

	/** Changes whenever a setting of a tool changes (cached previews). */
	int32 GetSettingsVersion() const { return SettingsVersion; }
	void TouchSettings() { ++SettingsVersion; }

	UFUNCTION(BlueprintCallable, Category = "Evolution|Powers")
	void AddEnergy(float Amount);

	/** Pending first click, cancelled when leaving the paired release tool. */
	int32 FirstSite = INDEX_NONE;
	int32 ReleaseSpecies = INDEX_NONE;

	/** Pays and applies a power at a cell. Returns false (with a reason) if it could not be used. */
	UFUNCTION(BlueprintCallable, Category = "Evolution|Powers")
	bool ExecutePower(UEvoPowerDefinition* Power, int32 Cell, FText& OutFailReason);

	/** Continuous terraform strokes are merged into a single undo step. */
	UFUNCTION(BlueprintCallable, Category = "Evolution|Powers")
	void BeginStroke();

	UFUNCTION(BlueprintCallable, Category = "Evolution|Powers")
	void EndStroke();

	UFUNCTION(BlueprintPure, Category = "Evolution|Powers")
	bool CanUndo() const;

	/** Seconds left to undo the last terraform for free. */
	UFUNCTION(BlueprintPure, Category = "Evolution|Powers")
	float GetUndoTimeRemaining() const;

	/** Gives back the relief of the last stroke. Life and time go on: plants and animals do not come back with it. */
	UFUNCTION(BlueprintCallable, Category = "Evolution|Powers")
	bool UndoLastTerraform();

	UFUNCTION(BlueprintCallable, Category = "Evolution|Powers")
	bool RedoTerraform();

	UFUNCTION(BlueprintPure, Category = "Evolution|Powers")
	bool CanRedo() const { return !RedoStack.IsEmpty(); }

	int32 GetUndoCount() const { return UndoStack.Num(); }
	/** What a save keeps of the powers: energy up to this step, gestures that can be undone or redone, impacts on their way. */
	FEvoPowerState Capture();
	/** After InitializeForLevel. */
	void Restore(FEvoPowerState&& Kept);
	const TArray<FEvoPendingImpact>& GetPendingImpacts() const { return PendingImpacts; }

	/** Actions: remember altitudes before a terraform so the stroke can be undone. */
	void RecordTerraformUndo(TConstArrayView<int32> Cells, TConstArrayView<float> PreviousAltitudes);
	void RecordSeaLevel(float Before, float After);

	/** Actions: count the creatures killed by the power being applied (journal messages). */
	void ReportVictims(int32 Count) { CurrentVictims += Count; }

	UFUNCTION(BlueprintPure, Category = "Evolution|Powers")
	int32 GetCurrentVictims() const { return CurrentVictims; }

	UPROPERTY(BlueprintAssignable, Category = "Evolution|Powers")
	FEvoPowerUsedEvent OnPowerUsed;

	/** Real seconds during which a terraform can be undone in levels without free editing. */
	static constexpr float UndoWindow = 10.f;

private:
	void SpawnEffect(const UEvoPowerDefinition* Power, int32 Cell, float Delay) const;
	void ApplyActions(const UEvoPowerDefinition* Power, int32 Cell);
	bool BuildContext(const UEvoPowerDefinition* Power, int32 Cell, FEvoPowerContext& OutContext);
	AEvoPlanet* FindPlanet() const;

	/** Adds a stroke ready to receive cells (a held stroke is a single undo step). */
	FEvoTerrainStroke& OpenStroke(const UEvoPowerDefinition* Power);
	bool ApplyStroke(const FEvoTerrainStroke& Stroke, bool bForward);

	UPROPERTY(Transient)
	TObjectPtr<UEvoLevelDefinition> Level;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UEvoPowerDefinition>> AvailablePowersStorage;

	TArray<UEvoPowerDefinition*> AvailablePowers;
	TArray<FString> ToolKeys;

	/** What that much time brings in: the regrowth, and the reward of the established species for the time they lived. */
	float ComputeIncome(double Seconds, double SpeciesSeconds) const;
	/** The balance of now becomes the one the next is worked out from. */
	void SettleEnergy();

	/** Balance after the last movement: read it with GetEnergy. */
	float Energy = 0.f;
	/** When that was: time of the planet, and time lived by its established species. */
	double SettledTime = 0.0;
	double SettledSpeciesSeconds = 0.0;
	/** Gesture being told to the chronicle: a held stroke, or a single use. */
	void OpenGesture(const FText& Label, int32 Cell, TConstArrayView<int32> Cells);
	void CloseGesture(int32 EventId = INDEX_NONE);
	FEvoIntervention Gesture;
	TSet<int32> GestureCells;
	bool bGestureOpen = false;
	bool bInStroke = false;
	/** The stroke in progress already has its entry in the undo stack. */
	bool bStrokeOpen = false;
	float StrokeReference = 0.f;
	bool bStrokeReference = false;
	int32 CurrentVictims = 0;
	TArray<FEvoTerrainStroke> UndoStack, RedoStack;
	TOptional<FEvoBrush> SharedBrush;
	TOptional<float> PickedAltitude;
	float SeaTarget = 0.f;
	int32 SettingsVersion = 0;
	TArray<FEvoPendingImpact> PendingImpacts;
	mutable TWeakObjectPtr<AEvoPlanet> CachedPlanet;
};
