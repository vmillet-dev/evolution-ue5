// Evolution — divine energy, power execution and free terraform undo.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Powers/EvoPowerAction.h"
#include "EvoPowerSubsystem.generated.h"

class UEvoLevelDefinition;
class UEvoPowerDefinition;
class AEvoPlanet;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FEvoPowerUsedEvent, UEvoPowerDefinition*, Power, int32, Cell);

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

	UFUNCTION(BlueprintPure, Category = "Evolution|Powers")
	bool UsesDivineEnergy() const;

	UFUNCTION(BlueprintPure, Category = "Evolution|Powers")
	float GetEnergy() const { return Energy; }

	UFUNCTION(BlueprintPure, Category = "Evolution|Powers")
	float GetMaxEnergy() const;

	UFUNCTION(BlueprintPure, Category = "Evolution|Powers")
	bool CanAfford(const UEvoPowerDefinition* Power) const;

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

	UFUNCTION(BlueprintCallable, Category = "Evolution|Powers")
	bool UndoLastTerraform();

	/** Actions: remember altitudes before a terraform so the stroke can be undone. */
	void RecordTerraformUndo(TConstArrayView<int32> Cells, TConstArrayView<float> PreviousAltitudes);

	/** Actions: count the creatures killed by the power being applied (journal messages). */
	void ReportVictims(int32 Count) { CurrentVictims += Count; }

	UFUNCTION(BlueprintPure, Category = "Evolution|Powers")
	int32 GetCurrentVictims() const { return CurrentVictims; }

	UPROPERTY(BlueprintAssignable, Category = "Evolution|Powers")
	FEvoPowerUsedEvent OnPowerUsed;

	/** Real seconds during which a terraform can be undone. */
	static constexpr float UndoWindow = 10.f;

private:
	void SpawnEffect(const UEvoPowerDefinition* Power, int32 Cell) const;
	void ApplyActions(const UEvoPowerDefinition* Power, int32 Cell);
	bool BuildContext(const UEvoPowerDefinition* Power, int32 Cell, FEvoPowerContext& OutContext);
	AEvoPlanet* FindPlanet() const;

	struct FTerraformUndo
	{
		TMap<int32, float> PreviousAltitudes;
		float RefundableCost = 0.f;
		double Time = 0.0;
		bool bValid = false;
	};

	struct FPendingImpact
	{
		TWeakObjectPtr<const UEvoPowerDefinition> Power;
		int32 Cell = INDEX_NONE;
		float Remaining = 0.f;
	};

	UPROPERTY(Transient)
	TObjectPtr<UEvoLevelDefinition> Level;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UEvoPowerDefinition>> AvailablePowersStorage;

	TArray<UEvoPowerDefinition*> AvailablePowers;

	float Energy = 0.f;
	float BiodiversityTimer = 0.f;
	bool bInStroke = false;
	int32 CurrentVictims = 0;
	FTerraformUndo Undo;
	TArray<FPendingImpact> PendingImpacts;
	mutable TWeakObjectPtr<AEvoPlanet> CachedPlanet;
};
