// Evolution — starts a planet from the console, makes its time go by, and tells which one it is.

#include "Core/EvoSettings.h"
#include "Core/EvoTypes.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Simulation/EvoLevelDefinition.h"
#include "Simulation/EvoSimulation.h"
#include "UI/EvoJourneySubsystem.h"

#if !UE_BUILD_SHIPPING
namespace EvoGameCommands
{
	static void NewGame(const TArray<FString>& Args, UWorld* World)
	{
		UEvoJourneySubsystem* Journeys = UEvoJourneySubsystem::Get(World);
		if (!Journeys || Args.IsEmpty())
		{
			return;
		}
		FEvoGameSetup Setup;
		Setup.Seed = FCString::Atoi(*Args[0]);
		Setup.bFreeEvolution = Args.Contains(TEXT("free"));
		Journeys->StartGame(UEvoProjectSettings::Get().DefaultLevel.LoadSynchronous(), Setup);
	}

	static void Skip(const TArray<FString>& Args, UWorld* World)
	{
		if (UEvoSimulation* Sim = UEvoSimulation::Get(World); Sim && Sim->IsRunning()) { Sim->RunFor(60.f * (Args.IsEmpty() ? 1.f : FCString::Atof(*Args[0]))); }
	}

	static void State(UWorld* World)
	{
		const UEvoSimulation* Sim = UEvoSimulation::Get(World);
		if (!Sim || !Sim->HasWorld() || !Sim->GetLevel()) { return; }
		const FEvoGameSetup& Setup = Sim->GetSetup();
		int32 Land = 0;
		for (const float Altitude : Sim->GetAltitudes()) { Land += Altitude >= 0.f; }
		UE_LOG(LogEvolution, Display, TEXT("evo.State: %s, world %s, seed %d, game %lld%s%s%s"), *Sim->GetLevel()->GetName(), *Setup.World.ToString(), Setup.Seed, Setup.GameId, Sim->IsResearchActive() ? TEXT(", research tree") : TEXT(", free evolution"),
			Setup.bWithLife ? TEXT("") : TEXT(", started without life"), Setup.ModelName.IsEmpty() ? TEXT("") : *FString::Printf(TEXT(", relief of '%s'"), *Setup.ModelName));
		UE_LOG(LogEvolution, Display, TEXT("  step %lld (minute %.1f), %d animals, %d living species, %d cells of land out of %d"), Sim->GetStepCount(), Sim->GetSimTime() / 60.f, Sim->GetTotalPopulation(), Sim->GetLivingSpeciesCount(), Land, Sim->GetNumCells());
		UE_LOG(LogEvolution, Display, TEXT("  checksum %08x, of its fields alone %08x"), Sim->ComputeStateChecksum(), Sim->ComputeFieldChecksum());
	}

	static FAutoConsoleCommandWithWorldAndArgs NewGameCommand(TEXT("evo.NewGame"), TEXT("evo.NewGame <seed> [free]: leaves for a new planet of the sandbox, as the menu does. free: every gene possible from the first day, without the research tree"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NewGame));
	static FAutoConsoleCommandWithWorldAndArgs SkipCommand(TEXT("evo.Skip"), TEXT("evo.Skip [minutes]: plays these simulated minutes at once (1 by default). The game waits meanwhile"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Skip));
	static FAutoConsoleCommandWithWorld StateCommand(TEXT("evo.State"), TEXT("evo.State: which planet this is and how it was started, its step, its animals, and the checksum of its state. Same seed and same gestures at the same steps: same checksum"),
		FConsoleCommandWithWorldDelegate::CreateStatic(&State));
}
#endif
