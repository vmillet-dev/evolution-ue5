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

	/** Simulated seconds the objective must stay active before it can be completed (two objectives never validate at once). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective", meta = (ClampMin = "0"))
	float MinActiveSeconds = 20.f;

	/** Secondary challenges: proposed by the evolution director only when this returns true (the ecosystem makes it relevant). */
	UFUNCTION(BlueprintNativeEvent, BlueprintPure, Category = "Evolution|Objectives")
	bool IsRelevant(const UEvoSimulationSubsystem* Simulation) const;

	/** Simulated time when the objective became active (set by whoever activates it). */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Objective")
	float StartTime = 0.f;

	/** Progress in [0, 1]; the objective is complete at 1. */
	UFUNCTION(BlueprintNativeEvent, BlueprintPure, Category = "Evolution|Objectives")
	float EvaluateProgress(const UEvoSimulationSubsystem* Simulation) const;

	/** e.g. "124 / 300". */
	UFUNCTION(BlueprintNativeEvent, BlueprintPure, Category = "Evolution|Objectives")
	FText GetProgressText(const UEvoSimulationSubsystem* Simulation) const;

	/** The one number shown beside the goal, e.g. "124" for "Reach 300 creatures". Empty: the goal is told by its share, then by its progress text. */
	UFUNCTION(BlueprintNativeEvent, BlueprintPure, Category = "Evolution|Objectives")
	FText GetProgressValue(const UEvoSimulationSubsystem* Simulation) const;

	/** What it asks in a few words with its numbers, for a poster: "40 animals alive at the end" (kinds of goals without words of their own: their description). */
	virtual FText GetBrief() const { return Description; }
	/** Its pictogram there (Tools/Art/Icons). */
	virtual FName GetSign() const { return TEXT("Star"); }

	/** How many there are of what it counts, out of how many. False: it has no such number. */
	virtual bool Measure(const UEvoSimulationSubsystem* Simulation, int32& OutHave, int32& OutNeed) const { return false; }
	/** What that number counts, after it: "animals were alive at the end." */
	virtual FText GetCounted(int32 Number) const { return FText::GetEmpty(); }
	/** What is said when that many are missing: "One was missing". */
	virtual FText GetMissing(int32 Number) const;

	/** Called when it becomes active (records the start time and what the objective compares with). */
	virtual void Activate(const UEvoSimulationSubsystem* Simulation);

protected:
	virtual float EvaluateProgress_Implementation(const UEvoSimulationSubsystem* Simulation) const { return 0.f; }
	virtual FText GetProgressText_Implementation(const UEvoSimulationSubsystem* Simulation) const;
	virtual FText GetProgressValue_Implementation(const UEvoSimulationSubsystem* Simulation) const { return FText::GetEmpty(); }
	virtual bool IsRelevant_Implementation(const UEvoSimulationSubsystem* Simulation) const { return true; }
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
	virtual FText GetProgressValue_Implementation(const UEvoSimulationSubsystem* Simulation) const override;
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

	/** Exposure instead of capability: the individuals must live where the temperature is reached. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective")
	bool bRequireExposure = false;

	/** Young born there after the objective started, grown up and still living there (0 = not required). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective", meta = (ClampMin = "0"))
	int32 RequiredNatives = 0;

	void Count(const UEvoSimulationSubsystem* Simulation, int32& OutIndividuals, int32& OutNatives) const;

protected:
	virtual float EvaluateProgress_Implementation(const UEvoSimulationSubsystem* Simulation) const override;
	virtual FText GetProgressText_Implementation(const UEvoSimulationSubsystem* Simulation) const override;
	virtual FText GetProgressValue_Implementation(const UEvoSimulationSubsystem* Simulation) const override;
};

/** Secondary: a species with N members living in a habitat layer (an arboreal species: the canopy). */
UCLASS(meta = (DisplayName = "Layer residents"))
class EVOLUTION_API UEvoObjective_LayerResidents : public UEvoObjective
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective")
	EEvoHabitatLayer Layer = EEvoHabitatLayer::Canopy;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective", meta = (ClampMin = "1"))
	int32 RequiredIndividuals = 15;

protected:
	int32 Best(const UEvoSimulationSubsystem* Simulation) const;
	virtual float EvaluateProgress_Implementation(const UEvoSimulationSubsystem* Simulation) const override;
	virtual FText GetProgressText_Implementation(const UEvoSimulationSubsystem* Simulation) const override;
	virtual bool IsRelevant_Implementation(const UEvoSimulationSubsystem* Simulation) const override;
};

/** Secondary: a lineage reaching N generations. */
UCLASS(meta = (DisplayName = "Lineage generations"))
class EVOLUTION_API UEvoObjective_Generations : public UEvoObjective
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective", meta = (ClampMin = "1"))
	int32 Generations = 100;

protected:
	virtual float EvaluateProgress_Implementation(const UEvoSimulationSubsystem* Simulation) const override;
	virtual FText GetProgressText_Implementation(const UEvoSimulationSubsystem* Simulation) const override;
};

/** Secondary: N hunting species alive together. */
UCLASS(meta = (DisplayName = "Coexisting predators"))
class EVOLUTION_API UEvoObjective_Predators : public UEvoObjective
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective", meta = (ClampMin = "1"))
	int32 RequiredSpecies = 2;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective", meta = (ClampMin = "1"))
	int32 MinPopulation = 4;

protected:
	int32 Count(const UEvoSimulationSubsystem* Simulation) const;
	virtual float EvaluateProgress_Implementation(const UEvoSimulationSubsystem* Simulation) const override;
	virtual FText GetProgressText_Implementation(const UEvoSimulationSubsystem* Simulation) const override;
	virtual bool IsRelevant_Implementation(const UEvoSimulationSubsystem* Simulation) const override;
};

/** Secondary: one species settled in N biomes. */
UCLASS(meta = (DisplayName = "Biomes colonised"))
class EVOLUTION_API UEvoObjective_Biomes : public UEvoObjective
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective", meta = (ClampMin = "1"))
	int32 RequiredBiomes = 3;

protected:
	int32 Best(const UEvoSimulationSubsystem* Simulation) const;
	virtual float EvaluateProgress_Implementation(const UEvoSimulationSubsystem* Simulation) const override;
	virtual FText GetProgressText_Implementation(const UEvoSimulationSubsystem* Simulation) const override;
};

/** Secondary: a new species without any blessing since the challenge started. */
UCLASS(meta = (DisplayName = "Speciation without blessing"))
class EVOLUTION_API UEvoObjective_NaturalSpeciation : public UEvoObjective
{
	GENERATED_BODY()

public:
	virtual void Activate(const UEvoSimulationSubsystem* Simulation) override;

protected:
	friend class UEvoDirectorSubsystem;
	UPROPERTY(Transient) int32 SpeciesAtStart = 0;
	UPROPERTY(Transient) int32 BlessingsAtStart = 0;
	virtual float EvaluateProgress_Implementation(const UEvoSimulationSubsystem* Simulation) const override;
	virtual FText GetProgressText_Implementation(const UEvoSimulationSubsystem* Simulation) const override;
};

/** Secondary: N animals living inside a cold zone (glaciation) after it lasted a while. */
UCLASS(meta = (DisplayName = "Survive a glaciation"))
class EVOLUTION_API UEvoObjective_SurviveCold : public UEvoObjective
{
	GENERATED_BODY()

public:
	/** Zones at least this cold count (deg C added). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective")
	float ZoneTemperatureOffset = -8.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective", meta = (ClampMin = "1"))
	float MinZoneSeconds = 120.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective", meta = (ClampMin = "1"))
	int32 RequiredIndividuals = 10;

protected:
	int32 Survivors(const UEvoSimulationSubsystem* Simulation, bool& bLongEnough) const;
	virtual float EvaluateProgress_Implementation(const UEvoSimulationSubsystem* Simulation) const override;
	virtual FText GetProgressText_Implementation(const UEvoSimulationSubsystem* Simulation) const override;
	virtual bool IsRelevant_Implementation(const UEvoSimulationSubsystem* Simulation) const override;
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
	virtual FText GetProgressValue_Implementation(const UEvoSimulationSubsystem* Simulation) const override;
};

/** Challenges: N living species born on the planet (released ones do not count), each with enough members, on separate lands if asked. */
UCLASS(meta = (DisplayName = "Species born here"))
class EVOLUTION_API UEvoObjective_BornSpecies : public UEvoObjective
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective", meta = (ClampMin = "1"))
	int32 RequiredSpecies = 2;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective", meta = (ClampMin = "1"))
	int32 MinMembers = 12;

	virtual FText GetBrief() const override;
	virtual bool Measure(const UEvoSimulationSubsystem* Simulation, int32& OutHave, int32& OutNeed) const override;
	virtual FText GetCounted(int32 Number) const override;
	virtual FText GetMissing(int32 Number) const override;
	virtual FName GetSign() const override { return TEXT("Research"); }

	int32 Count(const UEvoSimulationSubsystem* Simulation) const;

protected:
	virtual float EvaluateProgress_Implementation(const UEvoSimulationSubsystem* Simulation) const override;
	virtual FText GetProgressText_Implementation(const UEvoSimulationSubsystem* Simulation) const override;
	virtual FText GetProgressValue_Implementation(const UEvoSimulationSubsystem* Simulation) const override;
};

/** Challenges: separate lands that each hold enough animals. */
UCLASS(meta = (DisplayName = "Lands inhabited"))
class EVOLUTION_API UEvoObjective_Lands : public UEvoObjective
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective", meta = (ClampMin = "1"))
	int32 RequiredLands = 3;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective", meta = (ClampMin = "1"))
	int32 MinAnimals = 10;

	virtual FText GetBrief() const override;
	virtual bool Measure(const UEvoSimulationSubsystem* Simulation, int32& OutHave, int32& OutNeed) const override;
	virtual FText GetCounted(int32 Number) const override;
	virtual FText GetMissing(int32 Number) const override;
	virtual FName GetSign() const override { return TEXT("Globe"); }

	int32 Count(const UEvoSimulationSubsystem* Simulation) const;

protected:
	virtual float EvaluateProgress_Implementation(const UEvoSimulationSubsystem* Simulation) const override;
	virtual FText GetProgressText_Implementation(const UEvoSimulationSubsystem* Simulation) const override;
	virtual FText GetProgressValue_Implementation(const UEvoSimulationSubsystem* Simulation) const override;
};

/** Challenges: at the given minute, the planet (or the lineage of the first species) still counts enough animals. */
UCLASS(meta = (DisplayName = "Endure"))
class EVOLUTION_API UEvoObjective_Endure : public UEvoObjective
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective", meta = (ClampMin = "1"))
	float Minutes = 30.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective", meta = (ClampMin = "1"))
	int32 MinAnimals = 60;

	/** Only the descendants of the first species count. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective")
	bool bFirstLineage = false;

	virtual FText GetBrief() const override;
	virtual FName GetSign() const override { return bFirstLineage ? TEXT("Heart") : TEXT("FamilyAnimals"); }
	virtual bool Measure(const UEvoSimulationSubsystem* Simulation, int32& OutHave, int32& OutNeed) const override;
	virtual FText GetCounted(int32 Number) const override;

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
