// Evolution — development tools: console commands, scripted test runs, headless test bench.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "EvoDevSubsystem.generated.h"

/**
 * Console commands (type them in the ~ console, not available in Shipping):
 *   evo.Camera <altitude> [latitude longitude]   place the camera
 *   evo.Speed <0|1|10|100>                       time speed
 *   evo.Power <slot> <latitude> <longitude> [n]  use a power n times at a place ("herd" for latitude / longitude:
 *                                                the most crowded cell)
 *   evo.Heatmap <index>                          planet display mode (0 = biomes, see the heatmap list)
 *   evo.ViewHerd <altitude> [index|canopy]       light and look at a creature (canopy: one living in the trees)
 *   evo.Follow                                   follow a creature
 *   evo.Skip <seconds>                           fast-forward the simulation instantly
 *   evo.Stats                                    log species statistics
 *   evo.Lineage [speciesId]                      log lineage records (ancestry, key moments, forms, identities)
 *   evo.Save [slot] / evo.Load [slot]            save / load the world (default slot EvoDev, not the player's)
 *   evo.SaveRemapped [slot]                      save with shuffled gene / module layouts (save remapping test)
 *   evo.Checksum                                 log the hash of the simulation state
 *   evo.Creature [index]                         log a creature's genotype, phenotype and performance by biome
 *   evo.TestTraits                               self-test of phenotype traits (PASSED / FAILED)
 *   evo.Selection [speciesId]                    log selection reports (pressures, impact, severity)
 *   evo.Events [count] [speciesId]               log the last structured events (all fields) and check the history
 *   evo.Config <property> [value]                read / set a number of the simulation config (this session only)
 *   evo.Bench <seeds> <minutes> [predatorMinute] [checkDeterminism] [seedStart] [powerSlot] [powerMinute]
 *                                                headless test bench: survival, species, genetic diversity,
 *                                                cost per step, replay checksum; CSV in Saved/Bench
 *   evo.Predators [count]                        introduce a carnivore species next to the biggest herd
 *   evo.Shot <name>                              screenshot to Saved/Screenshots/Evolution
 *   evo.TestCamera [seconds]                     run the game rendered while the camera tours the planet, then
 *                                                compare with a headless replay of the same steps (PASSED / FAILED)
 *   evo.Quit                                     exit
 *
 * -EvoScript=<file> runs a text file of commands at startup ("wait <seconds>" pauses).
 * -EvoPlay=<file> does the same in the game of a player, in a folder apart (Tools/PlayCopy.ps1).
 */
UCLASS()
class EVOLUTION_API UEvoDevSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;
	/** The rest of the script goes on in the next map (evo.CarryScript): tests of the menus. */
	static inline bool bCarryScript = false;
	static inline TArray<FString> CarriedLines;
	virtual void Tick(float DeltaTime) override;
	/** A script goes on while the pause menu freezes the game: it is what checks it. */
	virtual bool IsTickableWhenPaused() const override { return true; }
	virtual TStatId GetStatId() const override;

	static void LogStatistics(UWorld* World);
	/** Lineage records of one species (or all with INDEX_NONE) and identity checks on the living individuals. */
	static void LogLineage(UWorld* World, int32 OnlySpeciesId = INDEX_NONE);
	/** Genotype, phenotype and performance (here and per biome) of one creature. */
	static void LogCreature(UWorld* World, int32 Index);
	/** Self-test of phenotype traits (module terms, gating, unknown inputs) on a temporary config copy. */
	static void TestTraits(UWorld* World);
	/** Selection reports of the living species (or of one species, extinct included). */
	static void LogSelection(UWorld* World, int32 OnlySpeciesId = INDEX_NONE);
	/** Last Count structured events (of one species, or all), every field, then a summary and consistency checks. */
	static void LogEvents(UWorld* World, int32 Count, int32 OnlySpeciesId = INDEX_NONE);
	/** SeedStart: first seed (1000 = the reference seeds). PowerSlot > 0: the player uses that power on the most crowded cell at PowerMinute. */
	static void RunBench(UWorld* World, int32 Seeds, float Minutes, int32 PredatorMinute = 0, bool bCheckDeterminism = false, int32 SeedStart = 1000, int32 PowerSlot = 0, int32 PowerMinute = 10);
	static void IntroducePredators(UWorld* World, int32 Count);

	/** Starts the camera independence test (see evo.TestCamera). */
	void StartCameraTest(float Seconds, bool bPhoto = false);

private:
	void TickCameraTest(float DeltaTime);

	bool bCameraTest = false;
	bool bCameraPhoto = false;
	uint32 CameraTestReference = 0;
	int64 CameraTestTarget = 0;
	float CameraTestTimer = 0.f;
	int32 CameraTestMoves = 0;

	TArray<FString> ScriptLines;
	int32 ScriptLine = 0;
	float ScriptWait = 0.f;
	bool bScriptLoaded = false;
};
