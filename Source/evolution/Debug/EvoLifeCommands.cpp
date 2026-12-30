// Evolution — reads the registry of life in the log: the forms of body and the changes of structure, with who showed them first.

#include "Core/EvoTypes.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Simulation/EvoLifeTypes.h"
#include "Simulation/EvoSimulation.h"

#if !UE_BUILD_SHIPPING
namespace EvoLifeCommands
{
	/** The milestones of body forms of this world, with their proofs (life registry), and what the free limbs did so far. */
	static void Milestones(const TArray<FString>& Args, UWorld* World)
	{
		const UEvoSimulation* Sim = UEvoSimulation::Get(World);
		if (!Sim) { return; }
		const FEvoLifeRegistry& Life = Sim->GetLifeRegistry();
		static const TCHAR* Stages[3] = { TEXT("appearance"), TEXT("first use"), TEXT("transmission") };
		for (const FEvoBodyMilestone& M : Life.Milestones)
		{
			FString Line;
			for (const int32 Ancestor : M.Ancestors) { Line += FString::Printf(TEXT(" #%d"), Ancestor); }
			const FEvoCreature* Alive = Sim->FindCreature(M.CreatureId);
			UE_LOG(LogEvolution, Display, TEXT("evo.Milestones: %s %s: #%d (%s) species %d, gen %d, parents #%d #%d, cell %d, step %lld (minute %.1f), measures %.3f %.3f, pair %d first carried by #%d, event %d (%s); mothers:%s"),
				*M.Id.ToString(), Stages[FMath::Clamp(static_cast<int32>(M.Stage), 0, 2)], M.CreatureId, Alive && Alive->bAlive ? TEXT("alive") : Life.Find(M.CreatureId) != INDEX_NONE ? TEXT("in the registry") : TEXT("genome kept"),
				M.SpeciesId, M.Generation, M.ParentId, M.OtherParentId, M.Cell, M.Step, M.Time / 60.f, M.First, M.Second, M.PairKey, M.OriginCarrier,
				M.EventId, Sim->FindEvent(M.EventId) ? TEXT("in the history") : TEXT("left the history"), *Line);
		}
		const FEvoCarryLedger& L = Sim->GetCarryLedger();
		UE_LOG(LogEvolution, Display, TEXT("evo.Milestones: %d records; since loading: %d grasps, %d drops, %d young taken, %d released, %d wrestles, food held now %.2f"),
			Life.Milestones.Num(), L.Grasps, L.Drops, L.YoungTaken, L.YoungReleased, L.Wrestles, Sim->GetHeldFood());
	}

	/** Where the changes of structure started, and the line a pair of a living animal came down. */
	static void BodyChanges(const TArray<FString>& Args, UWorld* World)
	{
		const auto* Sim = UEvoSimulation::Get(World);
		if (!Sim) { return; }
		const FEvoLifeRegistry& Life = Sim->GetLifeRegistry();
		for (const FEvoBodyChange& C : Life.BodyChanges)
		{
			UE_LOG(LogEvolution, Display, TEXT("  t=%.0fs %s of pair #%d (growth %.2f) in #%d, species %d, generation %d"), C.Time,
				*StaticEnum<EEvoBodyOperation>()->GetNameStringByValue(static_cast<int64>(C.Kind)), C.Key, C.Growth, C.CreatureId, C.SpeciesId, C.Generation);
		}
		if (Args.Num() > 0)
		{
			const int32 Id = FCString::Atoi(*Args[0]);
			if (const FEvoCreature* C = Sim->FindCreature(Id))
			{
				for (int32 P = 0; P < C->Genome.BodyGraph.NumPairs; ++P)
				{
					TArray<int32> Path;
					const FEvoAppendageGene& Pair = C->Genome.BodyGraph.Pairs[P];
					FString Line;
					if (Sim->TraceBodyPair(Id, Pair.Key, Path)) { for (const int32 Step : Path) { Line += FString::Printf(TEXT(" #%d"), Step); } }
					UE_LOG(LogEvolution, Display, TEXT("  #%d pair #%d (%s, growth %.2f, carrier %d):%s"), Id, Pair.Key,
						*StaticEnum<EEvoAppendageIdentity>()->GetNameStringByValue(static_cast<int64>(Pair.Identity)), Pair.Growth, Pair.OriginCarrier, Line.IsEmpty() ? TEXT(" line unknown") : *Line);
				}
			}
		}
		UE_LOG(LogEvolution, Display, TEXT("evo.BodyChanges: %d changes of structure remembered"), Life.BodyChanges.Num());
	}

	static FAutoConsoleCommandWithWorldAndArgs MilestonesCommand(TEXT("evo.Milestones"), TEXT("evo.Milestones: forms of body reached (legs regained, upright, hands), who showed them, handed them down and used them first"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Milestones));

	static FAutoConsoleCommandWithWorldAndArgs BodyChangesCommand(TEXT("evo.BodyChanges"), TEXT("evo.BodyChanges [animal]: buds, losses and returns of limbs since the beginning; with the number of an animal, the line each of its pairs came down"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&BodyChanges));
}
#endif
