// Evolution — event journal and emergent narration (milestones, adaptations, extinctions).

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Core/EvoTypes.h"
#include "Genetics/EvoGenome.h"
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
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FEvoJournalEntryEvent, const FEvoJournalEntry&, Entry);

/**
 * Turns simulation changes into short generated sentences. Listens to species events and watches
 * statistics for milestones (population thresholds, generations, adaptations).
 */
UCLASS()
class EVOLUTION_API UEvoJournalSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static UEvoJournalSubsystem* Get(const UObject* WorldContextObject);

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	UFUNCTION(BlueprintCallable, Category = "Evolution|Journal")
	void AddEntry(const FText& Message, EEvoJournalCategory Category, int32 Cell = -1, int32 SpeciesId = -1, bool bMajor = false);

	UFUNCTION(BlueprintPure, Category = "Evolution|Journal")
	const TArray<FEvoJournalEntry>& GetEntries() const { return Entries; }

	/** Restores entries from a save. */
	void SetEntries(const TArray<FEvoJournalEntry>& InEntries) { Entries = InEntries; }

	/** Clears narration state (new game). */
	void Reset();

	UPROPERTY(BlueprintAssignable, Category = "Evolution|Journal")
	FEvoJournalEntryEvent OnEntryAdded;

	/** Formats a simulated time as "mm:ss" (or "h:mm:ss"). */
	UFUNCTION(BlueprintPure, Category = "Evolution|Journal")
	static FText FormatSimTime(float Seconds);

private:
	UFUNCTION()
	void HandleSimulationStarted();

	UFUNCTION()
	void HandleSpeciesAppeared(int32 SpeciesId);

	UFUNCTION()
	void HandleSpeciesExtinct(int32 SpeciesId);

	void WatchSpecies(const UEvoSimulationSubsystem& Simulation);
	int32 FindSpeciesCell(const UEvoSimulationSubsystem& Simulation, int32 SpeciesId) const;

	UPROPERTY(Transient)
	TArray<FEvoJournalEntry> Entries;

	struct FSpeciesWatch
	{
		int32 NextPopulationMilestone = 0;
		int32 NextGenerationMilestone = 0;
		FEvoGeneVector ReferenceGenes;
		float ReferenceTime = 0.f;
		bool bDangerAnnounced = false;
	};
	TMap<int32, FSpeciesWatch> Watches;
	float WatchTimer = 0.f;
	bool bBound = false;
};
