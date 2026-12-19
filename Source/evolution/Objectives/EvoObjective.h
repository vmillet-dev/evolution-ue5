// Evolution — objective types (instanced inside level definitions, extensible in Blueprint).

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Core/EvoTypes.h"
#include "EvoObjective.generated.h"

class UEvoSimulationSubsystem;

/**
 * Base objective. Evaluation is stateless: everything needed is read from the simulation
 * (populations, histories), so the same asset can be shared and saved games stay simple.
 * Subclass in C++ or Blueprint and override EvaluateProgress / GetProgressText.
 */
UCLASS(Abstract, Blueprintable, BlueprintType, EditInlineNew, DefaultToInstanced, CollapseCategories)
class EVOLUTION_API UEvoObjective : public UObject
{
	GENERATED_BODY()

public:
	/** Short text shown top-left, e.g. "Reach 300 creatures". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective")
	FText Description;

	/** Divine energy granted on completion. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective", meta = (ClampMin = "0"))
	float EnergyReward = 30.f;

	/** Climate event while this objective is active: global temperature change (deg C per simulated minute). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Climate event")
	float ClimateDriftPerMinute = 0.f;

	/** The global change stops at this offset (absolute value, deg C). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Climate event", meta = (ClampMin = "0"))
	float MaxClimateDrift = 15.f;

	/** Progress in [0, 1]; the objective is complete at 1. */
	UFUNCTION(BlueprintNativeEvent, BlueprintPure, Category = "Evolution|Objectives")
	float EvaluateProgress(const UEvoSimulationSubsystem* Simulation) const;

	/** e.g. "124 / 300". */
	UFUNCTION(BlueprintNativeEvent, BlueprintPure, Category = "Evolution|Objectives")
	FText GetProgressText(const UEvoSimulationSubsystem* Simulation) const;

protected:
	virtual float EvaluateProgress_Implementation(const UEvoSimulationSubsystem* Simulation) const { return 0.f; }
	virtual FText GetProgressText_Implementation(const UEvoSimulationSubsystem* Simulation) const;
};

/** Reach N individuals in a single species. */
UCLASS(meta = (DisplayName = "Population"))
class EVOLUTION_API UEvoObjective_Population : public UEvoObjective
{
	GENERATED_BODY()

public:
	UEvoObjective_Population();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective", meta = (ClampMin = "1"))
	int32 TargetPopulation = 300;

protected:
	virtual float EvaluateProgress_Implementation(const UEvoSimulationSubsystem* Simulation) const override;
	virtual FText GetProgressText_Implementation(const UEvoSimulationSubsystem* Simulation) const override;
};

/** Capability: at least N individuals of one species can live at a given temperature. */
UCLASS(meta = (DisplayName = "Temperature tolerance"))
class EVOLUTION_API UEvoObjective_TemperatureTolerance : public UEvoObjective
{
	GENERATED_BODY()

public:
	UEvoObjective_TemperatureTolerance();

	/** Temperature to survive (deg C). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective")
	float TargetTemperature = -10.f;

	/** True: survive the cold (cold limit <= target). False: survive the heat. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective")
	bool bCold = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective", meta = (ClampMin = "1"))
	int32 RequiredIndividuals = 25;

protected:
	virtual float EvaluateProgress_Implementation(const UEvoSimulationSubsystem* Simulation) const override;
	virtual FText GetProgressText_Implementation(const UEvoSimulationSubsystem* Simulation) const override;
};

/** Diversity: N species above a minimal population. */
UCLASS(meta = (DisplayName = "Diversity"))
class EVOLUTION_API UEvoObjective_Diversity : public UEvoObjective
{
	GENERATED_BODY()

public:
	UEvoObjective_Diversity();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective", meta = (ClampMin = "1"))
	int32 RequiredSpecies = 3;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective", meta = (ClampMin = "1"))
	int32 MinPopulationPerSpecies = 20;

protected:
	virtual float EvaluateProgress_Implementation(const UEvoSimulationSubsystem* Simulation) const override;
	virtual FText GetProgressText_Implementation(const UEvoSimulationSubsystem* Simulation) const override;
};

/** Stability: total population stays within a band for a duration. */
UCLASS(meta = (DisplayName = "Stability"))
class EVOLUTION_API UEvoObjective_Stability : public UEvoObjective
{
	GENERATED_BODY()

public:
	UEvoObjective_Stability();

	/** Simulated seconds of stability required. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective", meta = (ClampMin = "10"))
	float DurationSeconds = 300.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective", meta = (ClampMin = "1"))
	int32 MinPopulation = 100;

	/** Allowed relative variation (0.25 = +/- 25%). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective", meta = (ClampMin = "0.01", ClampMax = "1"))
	float MaxVariation = 0.25f;

protected:
	virtual float EvaluateProgress_Implementation(const UEvoSimulationSubsystem* Simulation) const override;
};
