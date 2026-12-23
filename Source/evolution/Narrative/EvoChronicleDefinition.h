// Evolution — what the chronicle looks for (phase 6D): historic firsts, biological eras, titles. All in data.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Simulation/EvoSimulationTypes.h"
#include "EvoChronicleDefinition.generated.h"

/** Numbers of the living world a rule can wait for. */
UENUM(BlueprintType)
enum class EEvoWorldMeasure : uint8
{
	None,
	LivingSpecies		UMETA(DisplayName = "Living species"),
	Individuals			UMETA(DisplayName = "Living individuals"),
	HunterShare			UMETA(DisplayName = "Share of hunters"),
	CanopyShare			UMETA(DisplayName = "Share living in the trees"),
	WaterShare			UMETA(DisplayName = "Share living in the water"),
	AirShare			UMETA(DisplayName = "Share living in the air"),
	ForestShare			UMETA(DisplayName = "Share of the land under trees"),
	/** Species lost in the last five minutes. */
	RecentExtinctions	UMETA(DisplayName = "Recent extinctions"),
	/** Share of the highest population of the last five minutes that is gone. */
	PopulationFall		UMETA(DisplayName = "Fall of the population"),
	/** Arrivals on another land, all species together. */
	Crossings			UMETA(DisplayName = "Crossings between lands"),
	Generation			UMETA(DisplayName = "Highest generation"),
	/** Degrees the whole planet has lost (negative drift) or gained. */
	Cooling				UMETA(DisplayName = "Cooling of the planet"),
	Warming				UMETA(DisplayName = "Warming of the planet")
};

/** Met by an event, by a measure or by a trait carried by enough animals. Empty fields are not asked. */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoWorldRule
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rule") bool bEvent = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rule", meta = (EditCondition = "bEvent")) EEvoEventType Event = EEvoEventType::Speciation;
	/** Gene, module, food, layer, ability or power the event is about. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rule", meta = (EditCondition = "bEvent")) FName Subject;
	/** Level or value reached (negative: any). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rule", meta = (EditCondition = "bEvent")) float Value = -1.f;
	/** EEvoBiome value (negative: any). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rule", meta = (EditCondition = "bEvent")) int32 Biome = -1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rule") EEvoWorldMeasure Measure = EEvoWorldMeasure::None;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rule") float Minimum = 0.f;

	/** Gene or module carried at TraitMinimum by at least Carriers animals ("first upright form", "first hands"...). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rule") FName Trait;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rule") float TraitMinimum = 0.5f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rule", meta = (ClampMin = "1")) int32 Carriers = 1;

	/**
	 * Milestone of a body form kept by the life registry (RegainedLegs, Upright, PrehensileHands...): met once its first viable
	 * newborn was recorded. The proof is persistent, so the rule is met even when the event left the history (phase 7D-2).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rule") FName Milestone;
};

/** Written once in the history of a planet. */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoFirstDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "First") FName Id;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "First") FText Title;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "First") FText Sentence;
	/** Pictogram (UEvoUIStyle > Signs). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "First") FName Sign;
	/** What the player could try to see it: told while it has not come. Empty: nobody looks for it (a fever, an extinction). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "First") FText Hint;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "First") FEvoWorldRule Rule;
};

USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoEraDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Era") FName Id;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Era") FText Title;
	/** Why this era begins; {0} is the measure of its rule. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Era") FText Reason;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Era") FEvoWorldRule Rule;
	/** Only right after this era (None: after any). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Era") FName After;
	/** May come back later in the same game. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Era") bool bRepeats = false;
	/** The measure is a share (shown as a percentage). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Era") bool bShare = false;
};

/** Records of a species a title can reward. */
UENUM(BlueprintType)
enum class EEvoSpeciesMeasure : uint8
{
	PeakPopulation		UMETA(DisplayName = "Highest population"),
	Lifetime			UMETA(DisplayName = "Time lived"),
	Generations			UMETA(DisplayName = "Generations"),
	Daughters			UMETA(DisplayName = "Daughter species"),
	Crossings			UMETA(DisplayName = "Arrivals on other lands"),
	Migrations			UMETA(DisplayName = "Migrations"),
	Biomes				UMETA(DisplayName = "Biomes settled"),
	Cold				UMETA(DisplayName = "Cold endured (degrees below zero)"),
	Heat				UMETA(DisplayName = "Heat endured (degrees)"),
	Glides				UMETA(DisplayName = "Glides"),
	Foods				UMETA(DisplayName = "Foods adopted")
};

/** Held by the species with the best record of its kind, living or not (vision 10.4). */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoTitleDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Title") FName Id;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Title") FText Title;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Title") EEvoSpeciesMeasure Measure = EEvoSpeciesMeasure::PeakPopulation;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Title") float Minimum = 1.f;
	/** The record in words; {0} is its value. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Title") FText Record;
};

UCLASS(BlueprintType)
class EVOLUTION_API UEvoChronicleDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chronicle", meta = (TitleProperty = "Id")) TArray<FEvoFirstDefinition> Firsts;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chronicle", meta = (TitleProperty = "Id")) TArray<FEvoEraDefinition> Eras;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chronicle", meta = (TitleProperty = "Id")) TArray<FEvoTitleDefinition> Titles;

	/** Simulated seconds after a gesture at which its zone is looked at again; the last one closes the window. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gestures") TArray<float> Looks = { 60.f, 180.f, 420.f };
	/** Gestures of the same tool at the same place within this time are one gesture. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gestures") float MergeSeconds = 20.f;
	/** Changes worth telling: shares (grass, trees, moisture, fertility), degrees, and animals (both a count and a share). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gestures") float ShareThreshold = 0.06f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gestures") float DegreesThreshold = 1.5f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gestures") int32 AnimalThreshold = 3;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gestures") float AnimalShare = 0.3f;
	/** Gestures kept in the save (their events stay in the history). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gestures") int32 MaxInterventions = 40;
	/** An era lasts at least this long before another one can begin. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Eras") float MinEraSeconds = 240.f;

	const FEvoFirstDefinition* FindFirst(FName Id) const { return Firsts.FindByPredicate([Id](const FEvoFirstDefinition& F) { return F.Id == Id; }); }
	const FEvoEraDefinition* FindEra(FName Id) const { return Eras.FindByPredicate([Id](const FEvoEraDefinition& E) { return E.Id == Id; }); }

	/** Version of the defaults this asset holds: newer ones add their firsts on load (by Id, the owner's edits kept). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chronicle") int32 DefaultsVersion = 0;
	static constexpr int32 CurrentDefaultsVersion = 2;
	/** Adds the firsts of the newer defaults that are missing (version 1, phase 7D-2: legs regained, upright, hands), then their pictograms and hints (version 2). */
	void Upgrade();
	virtual void PostLoad() override;
};
