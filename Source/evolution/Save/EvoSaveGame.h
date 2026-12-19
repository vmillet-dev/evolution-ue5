// Evolution — save game object (versioned).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Simulation/EvoSimulationTypes.h"
#include "Narrative/EvoJournalSubsystem.h"
#include "EvoSaveGame.generated.h"

/**
 * Cell layers, creatures and genomes, seed, level, divine energy, objective and journal.
 * FormatVersion lets future versions keep reading old saves.
 */
UCLASS()
class EVOLUTION_API UEvoSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	static constexpr int32 CurrentFormatVersion = 1;

	UPROPERTY()
	int32 FormatVersion = CurrentFormatVersion;

	UPROPERTY()
	FSoftObjectPath LevelAsset;

	UPROPERTY()
	FEvoSimulationSnapshot Simulation;

	UPROPERTY()
	float DivineEnergy = 0.f;

	UPROPERTY()
	int32 ObjectiveIndex = 0;

	UPROPERTY()
	TArray<FEvoJournalEntry> Journal;

	UPROPERTY()
	FDateTime SavedAt;
};
