// Evolution — checks of the book of the planet, and commands that prepare its captures.

#include "Debug/EvoPageTests.h"

#if !UE_BUILD_SHIPPING
#include "Core/EvoPlayerController.h"
#include "Core/EvoTypes.h"
#include "Research/EvoResearchTree.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "UI/EvoBookWidget.h"
#include "UI/EvoHUDWidget.h"
#include "UI/EvoResearchTell.h"
#include "UI/EvoResearchViewWidget.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "HAL/IConsoleManager.h"

namespace EvoBookTests
{
	/** Choices given, then spent on the ideas of the moment: a game some way along, for the captures. */
	static FAutoConsoleCommandWithWorldAndArgs ResearchCommand(TEXT("evo.Research"), TEXT("evo.Research <choices> [spent]: gives choices of research, spends some on the ideas that would serve the most"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			auto* Sim = UEvoSimulationSubsystem::Get(World);
			if (!Sim || !Sim->HasWorld() || !Sim->IsResearchActive()) { UE_LOG(LogEvolution, Error, TEXT("evo.Research: this game has no tree")); return; }
			const int32 Given = Args.IsEmpty() ? 1 : FCString::Atoi(*Args[0]), Spent = Args.IsValidIndex(1) ? FCString::Atoi(*Args[1]) : 0;
			Sim->DevGrantChoices(Given);
			FEvoReasonReader Reader;
			FString Told;
			for (int32 I = 0; I < Spent; ++I)
			{
				const TArray<int32> Ideas = EvoResearchTell::GetIdeas(*Sim, Reader, 1);
				if (Ideas.IsEmpty()) { break; }
				const FName Id = Sim->GetResearchTree()->Nodes[Ideas[0]].Id;
				Sim->ChooseNode(Id);
				Told += Id.ToString() + TEXT(" ");
			}
			UE_LOG(LogEvolution, Display, TEXT("evo.Research: %d choices left, chosen: %s"), Sim->GetResearch().Choices, *Told);
		}));

	static bool Run(const TArray<FString>& Args, UEvoHUDWidget& Hud, FString& Why) { return false; }
}

bool EvoPageTests::RunBook(const TArray<FString>& Args, UEvoHUDWidget& Hud, FString& Why) { return EvoBookTests::Run(Args, Hud, Why); }
#endif
