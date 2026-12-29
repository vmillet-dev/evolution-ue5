// Evolution — what outlives a game: models of planets (phase 6B3) and records per seed (phase 6F), each in its own slot.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Simulation/EvoGameSetup.h"
#include "EvoRecords.generated.h"

/** A planet shaped by the player, kept to start other lives on it. */
UCLASS()
class EVOLUTION_API UEvoPlanetModelSave : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY() int32 FormatVersion = 1;
	UPROPERTY() FString Name;
	UPROPERTY() FDateTime SavedAt;
	UPROPERTY() int32 Seed = 0;
	/** To describe it without rebuilding it. */
	UPROPERTY() int32 LandCells = 0;
	UPROPERTY() int32 Lands = 0;
	UPROPERTY() FEvoPlanetModel Planet;
};

/** A model as listed in the menu. */
struct FEvoModelInfo
{
	FString Slot;
	FString Name;
	FDateTime SavedAt;
	int32 Seed = 0;
	/** Share of the planet above the sea, and how many lands it makes. */
	float LandShare = 0.f;
	int32 Lands = 0;
	FName World;
	/** Of a game started from it (FEvoGameSetup::GetPrint): its name and its records. */
	uint32 Print = 0;
};

/** One game, compared only with those played on the same level, world, model and seed. */
USTRUCT()
struct EVOLUTION_API FEvoGameRecord
{
	GENERATED_BODY()

	UPROPERTY() int64 GameId = 0;
	UPROPERTY() FName Level;
	UPROPERTY() FName World;
	UPROPERTY() uint32 ModelPrint = 0;
	UPROPERTY() int32 Seed = 0;
	UPROPERTY() bool bFreeEvolution = false;
	UPROPERTY() bool bWithLife = true;
	UPROPERTY() FDateTime Date;
	UPROPERTY() float Minutes = 0.f;
	UPROPERTY() EEvoGameOutcome Outcome = EEvoGameOutcome::Running;
	UPROPERTY() EEvoLossReason Reason = EEvoLossReason::None;
	/** Minutes when it was decided. */
	UPROPERTY() float EndMinutes = 0.f;
	UPROPERTY() int32 BestSpecies = 0;
	UPROPERTY() int32 BestIndividuals = 0;
	UPROPERTY() int32 KnownSpecies = 0;
	UPROPERTY() int32 LivingSpecies = 0;
	UPROPERTY() int32 LivingIndividuals = 0;
	UPROPERTY() int32 Milestones = 0;
	UPROPERTY() int32 Gestures = 0;
	UPROPERTY() int32 Firsts = 0;
	/** Nodes of the research tree in the order they were acquired. */
	UPROPERTY() TArray<FName> Choices;

	bool SameStart(const FEvoGameRecord& Other) const
	{
		return Level == Other.Level && World == Other.World && ModelPrint == Other.ModelPrint && Seed == Other.Seed && bFreeEvolution == Other.bFreeEvolution && bWithLife == Other.bWithLife;
	}
};

/** What the menu of the former versions said of a saved game (read only). */
USTRUCT()
struct EVOLUTION_API FEvoSaveSummary
{
	GENERATED_BODY()

	UPROPERTY() FString Slot;
	UPROPERTY() FSoftObjectPath Level;
	UPROPERTY() FDateTime SavedAt;
	UPROPERTY() float Minutes = 0.f;
	UPROPERTY() int32 Species = 0;
	UPROPERTY() int32 Individuals = 0;
};

/** The records, in a list written in two copies (UEvoSaveSubsystem). */
USTRUCT()
struct EVOLUTION_API FEvoRecordBook
{
	GENERATED_BODY()

	UPROPERTY() int32 Version = 1;
	UPROPERTY() TArray<FEvoGameRecord> Games;
};

/** Former file of the records: read once. */
UCLASS()
class EVOLUTION_API UEvoRecordsSave : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY() int32 FormatVersion = 1;
	UPROPERTY() TArray<FEvoGameRecord> Games;
	UPROPERTY() TArray<FEvoSaveSummary> Saves;
};
