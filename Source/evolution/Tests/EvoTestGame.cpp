// Evolution — a whole game for one test.

#include "Tests/EvoTestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Game/EvoGameInstance.h"
#include "Core/EvoInputSettings.h"
#include "Core/EvoProfile.h"
#include "Core/EvoSettings.h"
#include "Simulation/EvoSpeciesArchetype.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/PlayerController.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "GameFramework/WorldSettings.h"
#include "Simulation/EvoLevelDefinition.h"
#include "Objectives/EvoObjectiveSubsystem.h"
#include "Powers/EvoPowerDefinition.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Save/EvoPlanetSubsystem.h"
#include "Save/EvoSaveSubsystem.h"
#include "Save/EvoStore.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationSubsystem.h"

UEvoLevelDefinition* EvoTest::FindLevel(const TCHAR* Name)
{
	const UEvoProjectSettings& Settings = UEvoProjectSettings::Get();
	TArray<UEvoLevelDefinition*> All = { Settings.DefaultLevel.LoadSynchronous(), Settings.MenuBackgroundLevel.LoadSynchronous() };
	for (const TSoftObjectPtr<UEvoLevelDefinition>& Challenge : Settings.Challenges) { All.Add(Challenge.LoadSynchronous()); }
	UEvoLevelDefinition** Found = All.FindByPredicate([Name](const UEvoLevelDefinition* Level) { return Level && Level->GetName() == Name; });
	return Found ? *Found : nullptr;
}

FEvoTestGame::FEvoTestGame()
{
	checkf(!FEvoProfile::IsPlayer(), TEXT("A test never plays on the profile of the player: open a FEvoTestProfile first"));
	Game = NewObject<UEvoGameInstance>(GEngine);
	Game->AddToRoot();
	Game->InitializeStandalone(MakeUniqueObjectName(nullptr, UPackage::StaticClass(), TEXT("/Temp/EvoTestWorld")));
	World = Game->GetWorld();
	World->InitializeActorsForPlay(FURL());
	World->BeginPlay();
	// Each moment kept is one a test asked for.
	Planets().bLandmarks = false;
	// No game mode here to say it: from now on an actor starts to live as soon as it is spawned.
	World->GetWorldSettings()->NotifyBeginPlay();
}

FEvoTestGame::~FEvoTestGame()
{
	EvoStore::Fault = nullptr;
	if (Player)
	{
		Game->RemoveLocalPlayer(Player);
	}
	World->BeginTearingDown();
	World->EndPlay(EEndPlayReason::Quit);
	GFrameCounter = FirstFrame;
	Game->Shutdown();
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	Game->RemoveFromRoot();
	CollectGarbage(GARBAGE_COLLECTION_KEEPFLAGS);
}

void FEvoTestGame::Start(UEvoLevelDefinition* Level, const FEvoGameSetup& Setup, const FEvoPlanetModel* Model)
{
	check(Level);
	FEvoGameSetup Chosen = Setup;
	if (Chosen.GameId == 0)
	{
		Chosen.GameId = FDateTime::UtcNow().GetTicks();
	}
	Simulation().StartGame(Level, Chosen, Model);
	Powers().InitializeForLevel(Level);
	Objectives().StartLevel(Level);
	Planets().Begin(World, false);
}

void FEvoTestGame::Start(const TCHAR* Level, int32 Seed)
{
	FEvoGameSetup Setup;
	Setup.Seed = Seed;
	Start(EvoTest::FindLevel(Level), Setup);
}

void FEvoTestGame::StartFree(int32 Seed)
{
	FEvoGameSetup Setup;
	Setup.Seed = Seed;
	Setup.bFreeEvolution = true;
	Start(EvoTest::FindLevel(EvoTest::Sandbox), Setup);
}

void FEvoTestGame::StartAlone(int32 Seed)
{
	FEvoGameSetup Setup;
	Setup.Seed = Seed;
	Setup.bFreeEvolution = true;
	Simulation().StartGame(EvoTest::FindLevel(EvoTest::Sandbox), Setup);
}

void FEvoTestGame::Frame(float Seconds)
{
	World->Tick(LEVELTICK_All, Seconds);
	Planets().Tick(Seconds);
	// An actor or a component ticks once per frame of the engine: the next call is another one (as FTestWorldWrapper does).
	++GFrameCounter;
}

UEvoInputSettings& FEvoTestGame::AddPlayer()
{
	check(!Player);
	Player = NewObject<ULocalPlayer>(GEngine);
	Game->AddLocalPlayer(Player, IPlatformInputDeviceMapper::Get().GetPrimaryPlatformUser());
	APlayerController* Controller = World->SpawnActor<APlayerController>();
	Controller->SetPlayer(Player);
	UEvoInputSettings* Keys = Player->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>()->GetUserSettings<UEvoInputSettings>();
	check(Keys);
	return *Keys;
}

void FEvoTestGame::AddHunters(int32 Count)
{
	UEvoSimulation& Sim = Simulation();
	int32 Hunter = 0;
	while (Hunter < Sim.GetNumArchetypes() && Sim.GetArchetype(Hunter)->Diet != EEvoDiet::Carnivore) { ++Hunter; }
	const int32 Cell = GetCrowdedCell();
	if (Hunter == Sim.GetNumArchetypes() || Cell == INDEX_NONE) { return; }
	const FEvoGenome Founder = Sim.MakeFounderGenome(Hunter);
	Sim.SpawnCreatures(Sim.CreateSpecies(FText::GetEmpty(), Founder, Hunter), Founder, Cell, Count, 2.f);
}

void FEvoTestGame::PlayMinutes(int32 Minutes, int32 HunterMinute)
{
	bool bReleased = false;
	for (int32 Minute = 0; Minute < Minutes; ++Minute)
	{
		if (HunterMinute > 0 && Minute >= HunterMinute && !bReleased && Simulation().GetTotalPopulation() >= 60)
		{
			AddHunters();
			bReleased = true;
		}
		Simulation().RunFor(60.f);
	}
}

UEvoSimulation& FEvoTestGame::Simulation() const { return *UEvoSimulation::Get(World); }
UEvoSimulationSubsystem& FEvoTestGame::Clock() const { return *UEvoSimulationSubsystem::Get(World); }
UEvoPowerSubsystem& FEvoTestGame::Powers() const { return *World->GetSubsystem<UEvoPowerSubsystem>(); }
UEvoObjectiveSubsystem& FEvoTestGame::Objectives() const { return *World->GetSubsystem<UEvoObjectiveSubsystem>(); }
UEvoSaveSubsystem& FEvoTestGame::Saves() const { return *Game->GetSubsystem<UEvoSaveSubsystem>(); }
UEvoPlanetSubsystem& FEvoTestGame::Planets() const { return *Game->GetSubsystem<UEvoPlanetSubsystem>(); }

bool FEvoTestGame::Use(const TCHAR* Tool, int32 Cell, float Radius, float Strength)
{
	FEvoBrush Brush;
	Brush.Radius = Radius;
	Brush.Strength = Strength;
	Powers().SetBrush(Brush);
	FText Why;
	UEvoPowerDefinition* Found = FindTool(Tool);
	return Found && Powers().ExecutePower(Found, Cell, Why);
}

UEvoPowerDefinition* FEvoTestGame::FindTool(const TCHAR* Name) const
{
	const TArray<UEvoPowerDefinition*>& Tools = Powers().GetAvailablePowers();
	for (int32 Index = 0; Index < Tools.Num(); ++Index) { if (Powers().GetToolKey(Index).EndsWith(FString::Printf(TEXT(".%s"), Name))) { return Tools[Index]; } }
	return nullptr;
}

int32 FEvoTestGame::GetCrowdedCell() const
{
	TMap<int32, int32> Count;
	for (const FEvoCreature& C : Simulation().GetCreatures()) { if (C.bAlive) { ++Count.FindOrAdd(C.Cell); } }
	int32 Best = INDEX_NONE;
	for (const TPair<int32, int32>& One : Count) { if (Best == INDEX_NONE || One.Value > Count[Best] || (One.Value == Count[Best] && One.Key < Best)) { Best = One.Key; } }
	return Best;
}

#endif
