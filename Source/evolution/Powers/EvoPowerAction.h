// Evolution — building blocks of divine powers: each power runs a list of actions on a zone.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Core/EvoTypes.h"
#include "Genetics/EvoGenome.h"
#include "EvoPowerAction.generated.h"

class UEvoSimulationSubsystem;
class UEvoPowerSubsystem;
class UEvoPowerDefinition;
class UEvoSpeciesArchetype;

/** Everything an action needs to know about where and how the power lands. */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoPowerContext
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Power")
	TObjectPtr<UEvoSimulationSubsystem> Simulation;

	UPROPERTY(BlueprintReadOnly, Category = "Power")
	TObjectPtr<UEvoPowerSubsystem> Powers;

	UPROPERTY(BlueprintReadOnly, Category = "Power")
	TObjectPtr<const UEvoPowerDefinition> Power;

	UPROPERTY(BlueprintReadOnly, Category = "Power")
	int32 CenterCell = INDEX_NONE;

	/** Cells of the brush and their falloff weight (1 at the centre). */
	UPROPERTY(BlueprintReadOnly, Category = "Power")
	TArray<int32> Cells;

	UPROPERTY(BlueprintReadOnly, Category = "Power")
	TArray<float> Weights;
};

/**
 * One effect of a power (raise the ground, cool, kill a fraction of the creatures...).
 * Powers are DataAssets listing actions: combine existing ones to make a new power, or subclass
 * in Blueprint and override Apply (the simulation exposes its commands to Blueprint).
 */
UCLASS(Abstract, EditInlineNew, DefaultToInstanced, Blueprintable, CollapseCategories)
class EVOLUTION_API UEvoPowerAction : public UObject
{
	GENERATED_BODY()

public:
	/** Reshapes the brush falloff (2 = concentrated in the centre, 0 = flat). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Zone", meta = (ClampMin = "0", ClampMax = "8"))
	float WeightExponent = 1.f;

	/** Cells whose falloff weight is below this are left alone (0.6 = only the core of the brush). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Zone", meta = (ClampMin = "0", ClampMax = "1"))
	float MinWeight = 0.f;

	/** False refuses the power with OutReason (checked before any action runs or energy is spent). */
	UFUNCTION(BlueprintNativeEvent, Category = "Evolution|Powers")
	bool CanApply(const FEvoPowerContext& Context, FText& OutReason) const;

	UFUNCTION(BlueprintNativeEvent, Category = "Evolution|Powers")
	void Apply(const FEvoPowerContext& Context) const;

	/** The brush after WeightExponent and MinWeight. */
	UFUNCTION(BlueprintPure, Category = "Evolution|Powers")
	void GetZone(const FEvoPowerContext& Context, TArray<int32>& OutCells, TArray<float>& OutWeights) const;
};

/** Raises (positive) or lowers (negative, creates seas and lakes) the ground. Undoable. */
UCLASS(meta = (DisplayName = "Modify altitude"))
class EVOLUTION_API UEvoAction_ModifyAltitude : public UEvoPowerAction
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action")
	float Delta = 0.1f;

	virtual void Apply_Implementation(const FEvoPowerContext& Context) const override;
};

/** Shifts the target temperature (or adds a transient heat that fades). */
UCLASS(meta = (DisplayName = "Modify temperature"))
class EVOLUTION_API UEvoAction_ModifyTemperature : public UEvoPowerAction
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action")
	float DeltaCelsius = 2.5f;

	/** Fades away by itself (fires, eruptions) instead of a lasting change. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action")
	bool bTransient = false;

	virtual void Apply_Implementation(const FEvoPowerContext& Context) const override;
};

/** Rain (positive) or drought (negative). */
UCLASS(meta = (DisplayName = "Modify humidity"))
class EVOLUTION_API UEvoAction_ModifyHumidity : public UEvoPowerAction
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action")
	float Delta = 0.18f;

	virtual void Apply_Implementation(const FEvoPowerContext& Context) const override;
};

/** Grows plants (fraction of the maximum biomass). */
UCLASS(meta = (DisplayName = "Add plants"))
class EVOLUTION_API UEvoAction_AddPlants : public UEvoPowerAction
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action")
	float CapacityFraction = 0.3f;

	/** Negative values burn the plants (fraction removed). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action", meta = (ClampMin = "0", ClampMax = "1"))
	float BurnFraction = 0.f;

	virtual void Apply_Implementation(const FEvoPowerContext& Context) const override;
};

/** Enriches (ashes, compost) or impoverishes the soil. */
UCLASS(meta = (DisplayName = "Modify fertility"))
class EVOLUTION_API UEvoAction_ModifyFertility : public UEvoPowerAction
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action")
	float Delta = 0.3f;

	virtual void Apply_Implementation(const FEvoPowerContext& Context) const override;
};

/** Pushes any environment factor that accepts offsets (custom factors), found by Id. */
UCLASS(meta = (DisplayName = "Modify environment factor"))
class EVOLUTION_API UEvoAction_ModifyFactor : public UEvoPowerAction
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action")
	FName FactorId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action")
	float Delta = 1.f;

	virtual void Apply_Implementation(const FEvoPowerContext& Context) const override;
};

/** Cosmic rays: births in the zone mutate more for a while (1 = twice the variation). */
UCLASS(meta = (DisplayName = "Boost mutations"))
class EVOLUTION_API UEvoAction_MutationBoost : public UEvoPowerAction
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action", meta = (ClampMin = "0"))
	float Boost = 2.f;

	virtual void Apply_Implementation(const FEvoPowerContext& Context) const override;
};

/** Disease: deadlier in crowded cells and in genetically uniform species. */
UCLASS(meta = (DisplayName = "Epidemic"))
class EVOLUTION_API UEvoAction_Epidemic : public UEvoPowerAction
{
	GENERATED_BODY()

public:
	/** Death chance at the centre of a crowded cell for a uniform species. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action", meta = (ClampMin = "0", ClampMax = "1"))
	float Severity = 0.6f;

	virtual void Apply_Implementation(const FEvoPowerContext& Context) const override;
};

/** Kills a fraction of the creatures in the zone. */
UCLASS(meta = (DisplayName = "Cull creatures"))
class EVOLUTION_API UEvoAction_Cull : public UEvoPowerAction
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action", meta = (ClampMin = "0", ClampMax = "1"))
	float Fraction = 0.9f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action")
	EEvoDeathCause Cause = EEvoDeathCause::Catastrophe;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action")
	bool bOnlyPredators = false;

	virtual void Apply_Implementation(const FEvoPowerContext& Context) const override;
};

/** Manna: feeds the creatures of the zone. */
UCLASS(meta = (DisplayName = "Feed creatures"))
class EVOLUTION_API UEvoAction_Feed : public UEvoPowerAction
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action", meta = (ClampMin = "0", ClampMax = "1"))
	float EnergyFraction = 0.5f;

	virtual void Apply_Implementation(const FEvoPowerContext& Context) const override;
};

/** Places a group of a brand new species. */
UCLASS(meta = (DisplayName = "Introduce species"))
class EVOLUTION_API UEvoAction_IntroduceSpecies : public UEvoPowerAction
{
	GENERATED_BODY()

public:
	/** Kind of animal (None = first archetype of the simulation config). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action")
	TObjectPtr<UEvoSpeciesArchetype> Archetype;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action", meta = (ClampMin = "1"))
	int32 Count = 12;

	/** Use the archetype's founder genes (otherwise FounderGenome). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action")
	bool bUseArchetypeFounder = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action", meta = (EditCondition = "!bUseArchetypeFounder"))
	FEvoGenome FounderGenome;

	virtual bool CanApply_Implementation(const FEvoPowerContext& Context, FText& OutReason) const override;
	virtual void Apply_Implementation(const FEvoPowerContext& Context) const override;
};

/**
 * Ecological laboratory (vision 7.2): the zone of the power gets temporary conditions (temperature, humidity, food,
 * hunting, darkness) for Duration seconds, then returns to normal. Animals come and go: it is not a cage.
 * Sanctuary (no hunting), darkness and glaciation are zones too.
 */
UCLASS(meta = (DisplayName = "Experiment zone"))
class EVOLUTION_API UEvoAction_ExperimentZone : public UEvoPowerAction
{
	GENERATED_BODY()

public:
	/** Shown on the map, in the hover panel and in the journal. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action")
	FText Label;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action")
	FLinearColor Color = FLinearColor(0.6f, 0.85f, 1.f);

	/** Simulated seconds the conditions last. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action", meta = (ClampMin = "5"))
	float Duration = 180.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action")
	float TemperatureOffset = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action")
	float HumidityOffset = 0.f;

	/** Regrowth of plants and produced foods (1 = unchanged). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action", meta = (ClampMin = "0"))
	float FoodGrowth = 1.f;

	/** Success of hunts on prey inside (0 = sanctuary, 1 = unchanged). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action", meta = (ClampMin = "0"))
	float HuntingFactor = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action", meta = (ClampMin = "0"))
	float Competition = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action")
	bool bAdjustable = false;

	/** Night inside, whatever the sun (night vision becomes an asset). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action")
	bool bDarkness = false;

	virtual void Apply_Implementation(const FEvoPowerContext& Context) const override;
};

/**
 * Blessing (vision 7.3): favours, for a while, the members of the most numerous lineage of the zone whose gene lies
 * on one side of the species mean (they reproduce at a lower energy). Selection on existing variation, never a mutation.
 */
UCLASS(meta = (DisplayName = "Blessing (temporary selection)"))
class EVOLUTION_API UEvoAction_Blessing : public UEvoPowerAction
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action")
	FName Gene;

	/** +1 favours high values of the gene, -1 low ones. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action")
	float Direction = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action", meta = (ClampMin = "0", ClampMax = "1"))
	float Strength = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action", meta = (ClampMin = "5"))
	float Duration = 240.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action")
	FText Label;

	virtual bool CanApply_Implementation(const FEvoPowerContext& Context, FText& OutReason) const override;
	virtual void Apply_Implementation(const FEvoPowerContext& Context) const override;
};

/** A paired release uses two clicks but pays only once, when both sites have been validated. */
UCLASS(meta = (DisplayName = "Paired release"))
class EVOLUTION_API UEvoAction_PairedRelease : public UEvoPowerAction
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category = "Action", meta = (ClampMin = "1"))
	int32 GroupSize = 10;

	virtual bool CanApply_Implementation(const FEvoPowerContext& Context, FText& OutReason) const override;
	virtual void Apply_Implementation(const FEvoPowerContext& Context) const override;
};

/** Dense forest: raises the tree cover of the zone (the climate keeps it, or lets it decline where trees cannot live). */
UCLASS(meta = (DisplayName = "Grow trees"))
class EVOLUTION_API UEvoAction_GrowTrees : public UEvoPowerAction
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action", meta = (ClampMin = "0", ClampMax = "1"))
	float Amount = 0.6f;

	virtual bool CanApply_Implementation(const FEvoPowerContext& Context, FText& OutReason) const override;
	virtual void Apply_Implementation(const FEvoPowerContext& Context) const override;
};

/** Meteor impact: crater with a rim, fire, transient heat, fertile ashes, victims. */
UCLASS(meta = (DisplayName = "Impact"))
class EVOLUTION_API UEvoAction_Impact : public UEvoPowerAction
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action")
	float CraterDepth = 0.45f;

	virtual void Apply_Implementation(const FEvoPowerContext& Context) const override;
};

/**
 * Writes a line in the journal ({0} = number of victims of the power so far, if any). The line becomes
 * the text of the power's event in the history (with its victims per species and its place).
 */
UCLASS(meta = (DisplayName = "Journal entry"))
class EVOLUTION_API UEvoAction_JournalEntry : public UEvoPowerAction
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action", meta = (MultiLine = true))
	FText Message;

	/** Only used when the action runs outside a power (events of powers are always in the Power category). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action")
	EEvoJournalCategory Category = EEvoJournalCategory::Power;

	/** Major: banner and automatic pause. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action")
	bool bMajor = false;

	virtual void Apply_Implementation(const FEvoPowerContext& Context) const override;
};
