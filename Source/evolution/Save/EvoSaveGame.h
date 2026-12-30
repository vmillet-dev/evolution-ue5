// Evolution — save game object (versioned).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Simulation/EvoSimulationSnapshot.h"
#include "Simulation/EvoWorldEditTypes.h"
#include "Narrative/EvoJournalSubsystem.h"
#include "Objectives/EvoDirectorSubsystem.h"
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

	/** Fields equal to their default are not written: keep this default at 1 (saves that never wrote it) and set the field when saving. */
	UPROPERTY()
	int32 FormatVersion = 1;

	UPROPERTY()
	FSoftObjectPath LevelAsset;

	UPROPERTY()
	FEvoSimulationSnapshot Simulation;

	UPROPERTY()
	float DivineEnergy = 0.f;

	/** Terrain strokes that can still be undone or redone (levels with free editing). */
	UPROPERTY() TArray<FEvoTerrainStroke> UndoStack;
	UPROPERTY() TArray<FEvoTerrainStroke> RedoStack;
	/** Powers paid whose effect was on its way (since version 20 of the simulation). */
	UPROPERTY() TArray<FEvoPendingImpact> PendingImpacts;

	UPROPERTY()
	int32 ObjectiveIndex = 0;

	UPROPERTY() float ObjectiveStartTime = -1.f;
	UPROPERTY() FEvoDirectorState Director;

	UPROPERTY()
	TArray<FEvoJournalEntry> Journal;

	UPROPERTY()
	FDateTime SavedAt;
};
