// Evolution — data asset describing one divine power.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Genetics/EvoGenome.h"
#include "EvoPowerDefinition.generated.h"

class AEvoPowerEffect;
class UTexture2D;
class USoundBase;

/** What a power does to the world (the simulation decides the outcome). */
UENUM(BlueprintType, meta = (ScriptName = "EvoPowerEffectType"))
enum class EEvoPowerEffect : uint8
{
	RaiseTerrain		UMETA(DisplayName = "Raise terrain"),
	LowerTerrain		UMETA(DisplayName = "Lower terrain / create water"),
	ChangeTemperature	UMETA(DisplayName = "Change temperature"),
	ChangeHumidity		UMETA(DisplayName = "Change humidity"),
	SeedPlants			UMETA(DisplayName = "Seed plants"),
	IntroduceSpecies	UMETA(DisplayName = "Introduce species"),
	Meteor				UMETA(DisplayName = "Meteor")
};

/**
 * Costs, radii and durations are data, not code: duplicate this asset to make a new power.
 */
UCLASS(BlueprintType)
class EVOLUTION_API UEvoPowerDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display")
	FText DisplayName;

	/** One sentence: what it changes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display", meta = (MultiLine = true))
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display")
	TObjectPtr<UTexture2D> Icon;

	/** Brush and effect colour. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display")
	FLinearColor Color = FLinearColor(0.4f, 0.8f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect")
	EEvoPowerEffect Effect = EEvoPowerEffect::RaiseTerrain;

	/**
	 * Effect strength per application: altitude units for terrain, degrees for temperature,
	 * humidity fraction, capacity fraction for plants, crater depth for meteors.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect")
	float Strength = 0.1f;

	/** Brush radius in cells. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect", meta = (ClampMin = "0", ClampMax = "12"))
	float RadiusCells = 2.f;

	/** Divine energy cost per application. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect", meta = (ClampMin = "0"))
	float Cost = 5.f;

	/** Keeps applying while the button is held. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect")
	bool bContinuous = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect", meta = (EditCondition = "bContinuous", ClampMin = "0.05"))
	float RepeatInterval = 0.2f;

	/** Dangerous powers ask for a second click and show the zone first. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect")
	bool bRequiresConfirmation = false;

	/** Terrain powers can be undone for free for a few seconds (Ctrl+Z). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect")
	bool bUndoable = false;

	/** IntroduceSpecies: group size. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Species", meta = (EditCondition = "Effect == EEvoPowerEffect::IntroduceSpecies", EditConditionHides))
	int32 SpawnCount = 12;

	/** IntroduceSpecies: founder genome. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Species", meta = (EditCondition = "Effect == EEvoPowerEffect::IntroduceSpecies", EditConditionHides))
	FEvoGenome SpawnGenome;

	/** Visual effect spawned where the power lands (Blueprint child of AEvoPowerEffect). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Feedback")
	TSubclassOf<AEvoPowerEffect> EffectClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Feedback")
	TObjectPtr<USoundBase> Sound;

	/** Real seconds before a meteor (or any delayed power) actually hits. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Feedback", meta = (ClampMin = "0"))
	float ImpactDelay = 0.f;
};
