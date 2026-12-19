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
 *   evo.Heatmap <0..4>                           planet display mode
 *   evo.Follow                                   follow a creature
 *   evo.Skip <seconds>                           fast-forward the simulation instantly
 *   evo.Stats                                    log species statistics
 *   evo.Bench <seeds> <minutes>                  headless test bench (extinction / stagnation check)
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
	static void RunBench(UWorld* World, int32 Seeds, float Minutes);

private:
	TArray<FString> ScriptLines;
	int32 ScriptLine = 0;
	float ScriptWait = 0.f;
	bool bScriptLoaded = false;
};
