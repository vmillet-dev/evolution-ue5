// Evolution — a whole game for one test: its game instance, its world and its services, on a profile that is never the player's.

#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Tests/EvoTestProfile.h"

class UEvoGameInstance;
class UEvoLevelDefinition;
class UEvoObjectiveSubsystem;
class UEvoPlanetSubsystem;
class UEvoPowerDefinition;
class UEvoPowerSubsystem;
class UEvoSaveSubsystem;
class UEvoSimulation;
struct FEvoGameSetup;
struct FEvoPlanetModel;

namespace EvoTest
{
	/** Found in the editor and by the command line, never in a delivered game. */
	constexpr EAutomationTestFlags Quick = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter;
	/** The same for what takes minutes: experiments and measures, out of the usual selection. */
	constexpr EAutomationTestFlags Long = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::StressFilter;

	/** Seed of the reference games. */
	constexpr int32 Seed = 64352;

	/** The levels of the game, by the name of their asset ("DA_Challenge_Glaciation"). Null: no such level in the project settings. */
	UEvoLevelDefinition* FindLevel(const TCHAR* Name);
	inline const TCHAR* Sandbox = TEXT("DA_Level_Prototype");
	inline const TCHAR* Glaciation = TEXT("DA_Challenge_Glaciation");
}

/**
 * What the game mode puts together when a planet opens, without a map, a screen nor a player. Needs a FEvoTestProfile around it. Two games one after the
 * other in the same profile are two launches of the game by the same player.
 */
class FEvoTestGame
{
public:
	FEvoTestGame();
	/** Closes the game: everything that was being written is on the disk afterwards. */
	~FEvoTestGame();
	UE_NONCOPYABLE(FEvoTestGame);

	/** Opens a new planet, as the game mode does. Two games that must be the same in every value are given the same GameId: it comes from the clock otherwise. */
	void Start(UEvoLevelDefinition* Level, const FEvoGameSetup& Setup, const FEvoPlanetModel* Model = nullptr);
	void Start(const TCHAR* Level = EvoTest::Sandbox, int32 Seed = EvoTest::Seed);
	/** The sandbox with every gene possible from the first day, without the research tree. */
	void StartFree(int32 Seed = EvoTest::Seed);
	/** The same, life alone: no objective cools the planet and nobody plays (the games written down in Tools/Fixtures/Witness). */
	void StartAlone(int32 Seed);
	/** One frame of the engine: the world and its services advance by that many real seconds. */
	void Frame(float Seconds = 1.f / 60.f);
	void Frames(int32 Count, float Seconds = 1.f / 60.f) { while (Count-- > 0) { Frame(Seconds); } }

	/** Somebody sits in front of the game: Enhanced Input reads their keys and gives them those of IMC_Planet, as it does when a map opens. */
	class UEvoInputSettings& AddPlayer();

	/** Releases hunters where most animals stand. */
	void AddHunters(int32 Count = 8);
	/** The game of the reference benches: whole minutes, hunters from that minute on once there are sixty animals (0: never). */
	void PlayMinutes(int32 Minutes, int32 HunterMinute = 0);

	UWorld* GetWorld() const { return World; }
	UEvoGameInstance& Instance() const { return *Game; }
	UEvoSimulation& Simulation() const;
	/** What makes its time go by: speed and pause. */
	class UEvoSimulationSubsystem& Clock() const;
	UEvoPowerSubsystem& Powers() const;
	UEvoObjectiveSubsystem& Objectives() const;
	UEvoSaveSubsystem& Saves() const;
	UEvoPlanetSubsystem& Planets() const;
	/** A gesture of the player with that tool, paid like any other. False: refused. */
	bool Use(const TCHAR* Tool, int32 Cell, float Radius = 2.f, float Strength = 1.f);
	/** The tool of the level whose asset has that name. */
	UEvoPowerDefinition* FindTool(const TCHAR* Name) const;
	/** The land cell where most animals stand. */
	int32 GetCrowdedCell() const;

private:
	UEvoGameInstance* Game = nullptr;
	UWorld* World = nullptr;
	class ULocalPlayer* Player = nullptr;
	/** Frame of the engine this game began in, given back to it at the end. */
	const uint64 FirstFrame = GFrameCounter;
};

#endif
