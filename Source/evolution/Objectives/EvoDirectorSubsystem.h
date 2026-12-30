// Evolution — the evolution director (vision 15): watches the world and points out what is worth seeing.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "EvoDirectorSubsystem.generated.h"

class UEvoObjective;

USTRUCT()
struct FEvoDirectorState
{
	GENERATED_BODY()
	UPROPERTY() TMap<FName, float> LastSignal;
	UPROPERTY() TMap<int32, float> Started;
	UPROPERTY() TSet<int32> Completed;
	UPROPERTY() double NextAnalysis = 0.0;
	UPROPERTY() double LastEventfulTime = 0.0;
	UPROPERTY() int32 LastEventId = INDEX_NONE;
	UPROPERTY() int32 SpeciesAtStart = 0;
	UPROPERTY() int32 BlessingsAtStart = 0;
};

/** A secondary challenge proposed by the director, with its progress. */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoChallengeView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Evolution") FText Description;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") FText Progress;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") float Fraction = 0.f;
};

/**
 * The evolution director never decides that a species must evolve and never touches a gene (vision 15.1, 15.2). Every
 * DirectorInterval simulated seconds it reads the world and writes in the journal what deserves attention: a species
 * close to extinction, populations isolated on different lands, a habitat full of food that nobody uses, a long stable
 * period. It also proposes the level's secondary challenges once the ecosystem makes them relevant (vision 11.2), and
 * rewards them when they are met. It only reads the simulation (no random draw, no change of state).
 *
 * It lives on the clock of the planet: called with each refresh of the statistics, at the same step whatever the speed and the number of images. A game taken up
 * again, or played on another machine, is told the same things at the same moments.
 */
UCLASS()
class EVOLUTION_API UEvoDirectorSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UEvoDirectorSubsystem* Get(const UObject* WorldContextObject);

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** Challenges in progress (objective panel). */
	UFUNCTION(BlueprintPure, Category = "Evolution|Director")
	TArray<FEvoChallengeView> GetActiveChallenges() const;

	/** Number of signals written since the level started (tests). */
	int32 GetSignalCount() const { return Signals; }

	/** Runs the analysis now (tests, scripts). */
	void Analyse();
	const FEvoDirectorState& GetState() const { return State; }
	/** Begins with the planet that stands there, or goes on with what a save knew. */
	void Reset(const FEvoDirectorState* Saved = nullptr);

private:
	UFUNCTION() void HandlePlanetStarted() { Reset(); }
	UFUNCTION() void HandleStatistics();
	/** Sign, Title and Brief: its card on the screen; Message: the whole sentence, for the journal. No sign: a danger. */
	void Signal(FName Key, float Cooldown, FName Sign, const FText& Title, const FText& Brief, const FText& Message, int32 Cell, int32 SpeciesId);
	void UpdateChallenges();

	FEvoDirectorState State;
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoObjective>> Challenges;
	/** The planet the state belongs to (UEvoSimulation::GetWorldGeneration). */
	int32 ObservedWorld = INDEX_NONE;
	int32 Signals = 0;
};
