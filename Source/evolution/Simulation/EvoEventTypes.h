// Evolution — an event of the planet: what happened, where, to whom, and what brought it about.

#pragma once

#include "CoreMinimal.h"
#include "Core/EvoTypes.h"
#include "Simulation/EvoSelectionTypes.h"
#include "EvoEventTypes.generated.h"

/** Family of an event (vision 10.1). */
UENUM(BlueprintType)
enum class EEvoEventCategory : uint8
{
	/** Mutations, new species. */
	Biological		UMETA(DisplayName = "Biological"),
	/** Population booms and collapses, pressures, food shortages. */
	Ecological		UMETA(DisplayName = "Ecological"),
	/** Colonisations, migrations. */
	Geographic		UMETA(DisplayName = "Geographic"),
	/** Extinctions, diseases, disasters, climate changes. */
	Catastrophic	UMETA(DisplayName = "Catastrophic"),
	/** Moments that happen once in a game. */
	Historic		UMETA(DisplayName = "Historic")
};

UENUM(BlueprintType)
enum class EEvoEventImportance : uint8
{
	/** Kept in the history and the journal. */
	Minor		UMETA(DisplayName = "Minor"),
	/** Worth the player's attention. */
	Notable		UMETA(DisplayName = "Notable"),
	/** Shows a banner and may pause the game. */
	Major		UMETA(DisplayName = "Major")
};

/** What happened. Each type fills the cause, context and consequence fields that make sense for it. */
UENUM(BlueprintType)
enum class EEvoEventType : uint8
{
	/** Founders placed by the level or a power (Consequence.Count = individuals). */
	SpeciesIntroduced	UMETA(DisplayName = "Species introduced"),
	/** A new species split from its parent (Trait = gene that differs most, Before = parent group, After = daughter group). */
	Speciation			UMETA(DisplayName = "Speciation"),
	/** First individual of a species with a new module level (Trait = module, Before / After = levels). */
	NewTrait			UMETA(DisplayName = "New trait"),
	/** The mean of a gene moved past the adaptation threshold (Trait = gene, Before / After = means). */
	Adaptation			UMETA(DisplayName = "Adaptation"),
	/** Generation After was born. */
	GenerationMilestone	UMETA(DisplayName = "Generation milestone"),
	/** Population reached After for the first time. */
	PopulationMilestone	UMETA(DisplayName = "Population milestone"),
	/** Population multiplied within one selection report window (Before / After). */
	PopulationBoom		UMETA(DisplayName = "Population boom"),
	/** Population fell from a recent high (Before / After, Duration). */
	PopulationCrash		UMETA(DisplayName = "Population crash"),
	/** Another pressure became the main threat of a species (Before / After = its severity). */
	PressureShift		UMETA(DisplayName = "Pressure shift"),
	/** A species settled in a biome it had never occupied (Context.Biome, Count = individuals there). */
	Colonization		UMETA(DisplayName = "Colonization"),
	/** Last individual died (Before = peak population, Count = living daughter species, Duration = lifetime). */
	Extinction			UMETA(DisplayName = "Extinction"),
	/** A power killed creatures or asked for a journal entry (Count = victims). */
	DivinePower			UMETA(DisplayName = "Divine power"),
	/** The global climate drift moved by one step (Before / After = drift in degrees). */
	ClimateShift		UMETA(DisplayName = "Climate shift"),
	/** Recorded from outside (Blueprint, mods), described by its Text. */
	Custom				UMETA(DisplayName = "Custom"),
	/** First successful use by a species, with the innovation Id in Consequence.Trait. */
	Innovation			UMETA(DisplayName = "Innovation"),
	Migration,
	Outbreak,
	/** A species first drew a real share of its energy from a food (Trait = food Id or Hunting, After = share). */
	NewFood				UMETA(DisplayName = "New food"),
	/** A milestone of the research was held long enough (Cause.Source = milestone, Count = choices earned). */
	ResearchMilestone	UMETA(DisplayName = "Research milestone"),
	/** A node of the tree was acquired (Cause.Source = node, After = capacity of the planet). */
	ResearchNode		UMETA(DisplayName = "Research node"),
	/** A trait opened by research appeared (Count = 1) or spread (Count = living carriers, After = their share). */
	TraitSpread			UMETA(DisplayName = "Trait spread"),
	/** A gesture of the player on the world (Cause.SourceName = tool, Count = cells). */
	Intervention		UMETA(DisplayName = "Intervention"),
	/** A historic first (Cause.Source = its Id). */
	HistoricFirst		UMETA(DisplayName = "Historic first"),
	/** A biological era begins (Cause.Source = its Id). */
	Era					UMETA(DisplayName = "Era"),
	/**
	 * A body form first seen, used or handed down: Trait = its Id (RegainedLegs, Upright, PrehensileHands),
	 * Count = stage (0 appearance in a viable newborn, 1 first use, 2 first transmission), Before / After = its two measures.
	 * The proof stays in the life registry (FEvoBodyMilestone) after the event leaves the history.
	 */
	BodyMilestone		UMETA(DisplayName = "Body milestone")
};

/** What brought an event about. */
UENUM(BlueprintType)
enum class EEvoEventCauseKind : uint8
{
	/** Nothing measured explains it (records, genetic drift, chance). */
	None			UMETA(DisplayName = "None"),
	/** The level's starting conditions (Source = level). */
	Level			UMETA(DisplayName = "Level"),
	/** A divine power (Source = power asset). */
	DivinePower		UMETA(DisplayName = "Divine power"),
	/** A mutation in one individual. */
	Mutation		UMETA(DisplayName = "Mutation"),
	/** Two groups of a species drifted apart genetically (Value = distance between them). */
	Divergence		UMETA(DisplayName = "Divergence"),
	/** A selection pressure measured by the species' report (Pressure, FactorIndex; Value: see the event type). */
	Pressure		UMETA(DisplayName = "Pressure"),
	/** The global climate drift (Value = degrees per minute). */
	Climate			UMETA(DisplayName = "Climate"),
	/** Individuals spreading beyond their range (Value = population). */
	Dispersal		UMETA(DisplayName = "Dispersal"),
	/** A structure used in a suitable habitat (Source = module, Value = level). */
	Morphology		UMETA(DisplayName = "Morphology"),
	/** The research tree (Source = milestone or node). */
	Research		UMETA(DisplayName = "Research"),
	/** What the world observes of itself (firsts, eras). */
	Chronicle		UMETA(DisplayName = "Chronicle")
};

/** Part a species plays in an event. */
UENUM(BlueprintType)
enum class EEvoEventRole : uint8
{
	/** The species the event is about. */
	Subject		UMETA(DisplayName = "Subject"),
	/** Species the subject split from. */
	Parent		UMETA(DisplayName = "Parent"),
	/** Species responsible (the predator of a collapse...). */
	Cause		UMETA(DisplayName = "Cause"),
	/** Other species touched (victims of a disaster...). */
	Affected	UMETA(DisplayName = "Affected")
};

USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoEventSpecies
{
	GENERATED_BODY()

	FEvoEventSpecies() = default;
	FEvoEventSpecies(int32 InSpeciesId, EEvoEventRole InRole, int32 InCount) : SpeciesId(InSpeciesId), Role(InRole), Count(InCount) {}

	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	int32 SpeciesId = INDEX_NONE;

	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	EEvoEventRole Role = EEvoEventRole::Subject;

	/** Individuals of that species concerned (victims, members of a new species, prey killed...), 0 if not counted. */
	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	int32 Count = 0;
};

USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoEventCause
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	EEvoEventCauseKind Kind = EEvoEventCauseKind::None;

	/** Kind Pressure: which pressure of the selection report. */
	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	EEvoSelectionPressure Pressure = EEvoSelectionPressure::Environment;

	/** Environment pressures: index of the factor in the simulation config. */
	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	int32 FactorIndex = INDEX_NONE;

	/** Asset or Id behind it (power, level, module...). */
	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	FName Source;

	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	FText SourceName;

	/** Strength of the cause in its own unit (severity, deaths, genetic distance, degrees per minute...). */
	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	float Value = 0.f;

	/** Earlier event this one follows from (INDEX_NONE: none known). Chains of them are the cascades of vision 10.2. */
	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	int32 EventId = INDEX_NONE;
};

/** State of the world and of the subject species when the event happened. */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoEventContext
{
	GENERATED_BODY()

	/** Where it happened (INDEX_NONE: the whole planet). */
	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	int32 Cell = INDEX_NONE;

	/** Biome of that cell (EEvoBiome value, INDEX_NONE without a cell). */
	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	int32 Biome = INDEX_NONE;

	/** Population of the subject species just before the event (0 without subject). */
	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	int32 Population = 0;

	/** Highest generation of the subject species. */
	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	int32 Generation = 0;

	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	int32 TotalPopulation = 0;

	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	int32 LivingSpecies = 0;

	/** Global temperature drift (deg C). */
	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	float TemperatureDrift = 0.f;

	/** Main pressure of the subject species' last selection report, if it had a harmful one. */
	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	bool bHasMainPressure = false;

	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	EEvoSelectionPressure MainPressure = EEvoSelectionPressure::Environment;

	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	int32 MainPressureFactor = INDEX_NONE;

	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	float MainPressureSeverity = 0.f;
};

/** What changed. */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoEventConsequence
{
	GENERATED_BODY()

	/** Gene, module or factor Id concerned. */
	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	FName Trait;

	/** Value before and after (population, gene mean, module level, degrees...): see the event type. */
	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	float Before = 0.f;

	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	float After = 0.f;

	/** Individuals concerned (victims, members of a new species, colonists...). */
	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	int32 Count = 0;

	/** Seconds over which the change happened (0: at once). */
	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	float Duration = 0.f;

	/** Adaptations: how the change compares with chance (EEvoChangeReading; 0 = unknown, older saves). */
	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	uint8 Reading = 0;
};

/** How a change of a gene mean compares with what chance alone produces in a population of that size. */
UENUM(BlueprintType)
enum class EEvoChangeReading : uint8
{
	Unknown,
	/** Within the usual spread of the population. */
	Variation,
	/** Beyond the usual spread, but chance (drift) may explain it: no measured pressure, or a small population. */
	Drift,
	/** Well beyond chance and in line with a pressure the systems measured. */
	Advantage
};

/**
 * Something that happened on the planet, recorded by the systems that caused it (vision 10.1): a cause,
 * a context, a consequence, the species involved and an importance. The journal turns events into
 * sentences; the history keeps them (bounded by UEvoSimulationConfig::MaxEvents, saved).
 */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoEvent
{
	GENERATED_BODY()

	/** Unique, increasing with time. */
	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	int32 Id = INDEX_NONE;

	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	EEvoEventType Type = EEvoEventType::Custom;

	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	EEvoEventCategory Category = EEvoEventCategory::Biological;

	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	EEvoEventImportance Importance = EEvoEventImportance::Minor;

	/** Simulated seconds. */
	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	float Time = 0.f;

	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	TArray<FEvoEventSpecies> Species;

	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	FEvoEventCause Cause;

	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	FEvoEventContext Context;

	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	FEvoEventConsequence Consequence;

	/** Optional sentence (powers, Blueprint events); without it the journal writes one from the fields. */
	UPROPERTY(BlueprintReadWrite, Category = "Evolution")
	FText Text;

	/** First species playing Role (INDEX_NONE if none). */
	int32 GetSpecies(EEvoEventRole Role) const
	{
		const FEvoEventSpecies* Found = Species.FindByPredicate([Role](const FEvoEventSpecies& S) { return S.Role == Role; });
		return Found ? Found->SpeciesId : INDEX_NONE;
	}

	bool Involves(int32 SpeciesId) const
	{
		return Species.ContainsByPredicate([SpeciesId](const FEvoEventSpecies& S) { return S.SpeciesId == SpeciesId; });
	}
};
