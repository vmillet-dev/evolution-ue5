// Evolution — development tools: console commands, scripted test runs, headless test bench.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "EvoDevSubsystem.generated.h"

/**
 * Console commands (type them in the ~ console, not available in Shipping):
 *   evo.Camera <altitude> [latitude longitude]   place the camera
 *   evo.Speed <0|1|10|100>                       time speed
 *   evo.Power <slot> <latitude> <longitude> [n]  use a power n times at a place
 *   evo.Heatmap <index>                          planet display mode (0 = biomes, see the heatmap list)
 *   evo.Follow                                   follow a creature
 *   evo.Skip <seconds>                           fast-forward the simulation instantly
 *   evo.Stats                                    log species statistics
 *   evo.Lineage [speciesId]                      log lineage records (ancestry, key moments, forms, identities)
 *   evo.Save [slot] / evo.Load [slot]            save / load the world (default slot EvoDev, not the player's)
 *   evo.SaveRemapped [slot]                      save with shuffled gene / module layouts (save remapping test)
 *   evo.Checksum                                 log the hash of the simulation state
 *   evo.Bench <seeds> <minutes> [predatorMinute] [checkDeterminism]
 *                                                headless test bench: survival, species, genetic diversity,
 *                                                cost per step, replay checksum; CSV in Saved/Bench
 *   evo.Predators [count]                        introduce a carnivore species next to the biggest herd
 *   evo.Shot <name>                              screenshot to Saved/Screenshots/Evolution
 *   evo.Quit                                     exit
 *
 * -EvoScript=<file> runs a text file of commands at startup ("wait <seconds>" pauses).
 */
UCLASS()
class EVOLUTION_API UEvoDevSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	static void LogStatistics(UWorld* World);
	/** Lineage records of one species (or all with INDEX_NONE) and identity checks on the living individuals. */
	static void LogLineage(UWorld* World, int32 OnlySpeciesId = INDEX_NONE);
	static void RunBench(UWorld* World, int32 Seeds, float Minutes, int32 PredatorMinute = 0, bool bCheckDeterminism = false);
	static void IntroducePredators(UWorld* World, int32 Count);

private:
	TArray<FString> ScriptLines;
	int32 ScriptLine = 0;
	float ScriptWait = 0.f;
	bool bScriptLoaded = false;
};
