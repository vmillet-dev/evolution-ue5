// Evolution — event journal: the structured events of the simulation told as short sentences.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Core/EvoTypes.h"
#include "Simulation/EvoSimulationTypes.h"
#include "EvoJournalSubsystem.generated.h"

class UEvoSimulationSubsystem;

USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoJournalEntry
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	FText Message;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	EEvoJournalCategory Category = EEvoJournalCategory::Info;

	/** Simulated time of the event (seconds). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float SimTime = 0.f;

	/** Where it happened (INDEX_NONE = nowhere in particular): the "go" button flies there. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 Cell = INDEX_NONE;

	/** Species concerned (INDEX_NONE = none). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 SpeciesId = INDEX_NONE;

	/** Major events show a banner and may pause the game. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	bool bMajor = false;

	/** Structured event told by this entry (UEvoSimulationSubsystem::GetEvent), INDEX_NONE for other messages. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 EventId = INDEX_NONE;

	/** A few words announcing it (empty in older saves: see UEvoJournalSubsystem::GetEntryTitle). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	FText Title;

	/** The same in a few words, for its card on the screen, when no event tells it. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	FText Brief;

	/** Pictogram of that card (UEvoUIStyle::Signs; none: that of its category). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	FName Sign;
};

/** Names of what an event speaks of, as the journal writes them. */
namespace EvoJournalWords
{
	FText SpeciesName(const UEvoSimulationSubsystem& Simulation, int32 SpeciesId);
	/** A gene, a module or a factor of the environment, by its Id. */
	FText TraitName(const UEvoSimulationSubsystem& Simulation, FName Id);
	FText FoodName(const UEvoSimulationSubsystem& Simulation, FName Id);
	FText PressureName(const UEvoSimulationSubsystem& Simulation, const FEvoEventCause& Cause);
	/** A body form with a milestone of its own (RegainedLegs, Upright, PrehensileHands). */
	FText FormName(FName Id);
}

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FEvoJournalEntryEvent, const FEvoJournalEntry&, Entry);

/**
 * Tells what happens on the planet. The simulation records structured events (cause, context,
 * consequence, species, importance); the journal turns each one into a sentence. Other systems
 * (objectives, powers outside the simulation) can still add plain messages.
 */
UCLASS()
class EVOLUTION_API UEvoJournalSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UEvoJournalSubsystem* Get(const UObject* WorldContextObject);

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	UFUNCTION(BlueprintCallable, Category = "Evolution|Journal")
	void AddEntry(const FText& Message, EEvoJournalCategory Category, int32 Cell = -1, int32 SpeciesId = -1, bool bMajor = false);

	/** Same with the words that announce it, when its category does not say it all (a challenge lost is not a lineage in danger). */
	UFUNCTION(BlueprintCallable, Category = "Evolution|Journal")
	void AddTitledEntry(const FText& Title, const FText& Message, EEvoJournalCategory Category, int32 Cell = -1, int32 SpeciesId = -1, bool bMajor = false);

	/** Same with every field written by the caller but its time. */
	void AddWritten(FEvoJournalEntry Entry);

	UFUNCTION(BlueprintPure, Category = "Evolution|Journal")
	const TArray<FEvoJournalEntry>& GetEntries() const { return Entries; }

	/** Restores entries from a save. */
	void SetEntries(const TArray<FEvoJournalEntry>& InEntries) { Entries = InEntries; }

	/** Clears narration state (new game). */
	void Reset();

	UPROPERTY(BlueprintAssignable, Category = "Evolution|Journal")
	FEvoJournalEntryEvent OnEntryAdded;

	/** Sentence telling an event: its Text if it has one, otherwise written from its fields. */
	UFUNCTION(BlueprintPure, Category = "Evolution|Journal")
	FText DescribeEvent(const FEvoEvent& Event) const;

	/** Same, for callers without a journal (dev commands). */
	static FText DescribeSimulationEvent(const UEvoSimulationSubsystem& Simulation, const FEvoEvent& Event);

	/** Title announcing an entry: its own, otherwise that of its category. */
	UFUNCTION(BlueprintPure, Category = "Evolution|Journal")
	static FText GetEntryTitle(const FEvoJournalEntry& Entry);

	/** Title announcing an event, from what happened (its category only gives the colour). Reads the world at that moment: the last
	 *  extinction does not say the same as another. */
	static FText GetEventTitle(const UEvoSimulationSubsystem& Simulation, const FEvoEvent& Event);

	/** Journal category (colour) of an event. */
	static EEvoJournalCategory GetEventJournalCategory(const UEvoSimulationSubsystem& Simulation, const FEvoEvent& Event);

	/** Formats a simulated time as "mm:ss" (or "h:mm:ss"). */
	UFUNCTION(BlueprintPure, Category = "Evolution|Journal")
	static FText FormatSimTime(float Seconds);

	/** Formats a duration as "40 s" or "3 min". */
	UFUNCTION(BlueprintPure, Category = "Evolution|Journal")
	static FText FormatDuration(float Seconds);

private:
	UFUNCTION()
	void HandleEventRecorded(const FEvoEvent& Event);

	/** Appends an entry (bounded list) and notifies. */
	void PushEntry(const FEvoJournalEntry& Entry);

	UPROPERTY(Transient)
	TArray<FEvoJournalEntry> Entries;

	bool bBound = false;
};
