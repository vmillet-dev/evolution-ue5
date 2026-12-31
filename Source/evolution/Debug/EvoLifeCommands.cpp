// Evolution — reads life in the log: species and what presses on them, an animal with all its figures, the history, the forms of body and who showed them first.

#include "Core/EvoTypes.h"
#include "Ecology/EvoFoodResource.h"
#include "Engine/World.h"
#include "Environment/EvoEnvironmentFactor.h"
#include "Planet/EvoSelectionComponent.h"
#include "Genetics/EvoGenomeConfig.h"
#include "HAL/IConsoleManager.h"
#include "Narrative/EvoJournalSubsystem.h"
#include "Simulation/EvoLifeTypes.h"
#include "Simulation/EvoSimulation.h"

#if !UE_BUILD_SHIPPING
namespace EvoLifeCommands
{
	template <typename FEnum>
	static FString NameOf(FEnum Value) { return StaticEnum<FEnum>()->GetNameStringByValue(static_cast<int64>(Value)); }

	/** The species asked for by its number, otherwise all those that live. */
	static TArray<const FEvoSpecies*> Choose(const TArray<FString>& Args, const UEvoSimulation& Sim)
	{
		const int32 Asked = Args.IsEmpty() ? INDEX_NONE : FCString::Atoi(*Args[0]);
		TArray<const FEvoSpecies*> Out;
		for (const FEvoSpecies& S : Sim.GetAllSpecies()) { if (Asked != INDEX_NONE ? S.Id == Asked : !S.bExtinct) { Out.Add(&S); } }
		return Out;
	}

	static void Species(const TArray<FString>& Args, UWorld* World)
	{
		const UEvoSimulation* Sim = UEvoSimulation::Get(World);
		if (!Sim || !Sim->HasWorld()) { return; }
		const UEvoGenomeConfig& Genes = *Sim->GetGenomeConfig();
		UE_LOG(LogEvolution, Display, TEXT("evo.Species: minute %.1f, %d animals, %d living species of %d born here"), Sim->GetSimTime() / 60.f, Sim->GetTotalPopulation(), Sim->GetLivingSpeciesCount(), Sim->GetAllSpecies().Num());
		for (const FEvoSpecies* S : Choose(Args, *Sim))
		{
			FString Means, Deaths;
			for (int32 G = 0; G < Genes.NumGenes(); ++G) { Means += FString::Printf(TEXT(" %s=%.2f"), *Genes.Genes[G].Id.ToString(), S->GeneMean.Values[G]); }
			for (int32 Cause = 0; Cause < S->DeathsByCause.Num(); ++Cause) { if (S->DeathsByCause[Cause] > 0) { Deaths += FString::Printf(TEXT(" %s=%d"), *Sim->GetDeathCauseName(Cause).ToString(), S->DeathsByCause[Cause]); } }
			UE_LOG(LogEvolution, Display, TEXT("#%d %s (%s%s): %d animals, %d in the trees, at most %d; generation %d, born of #%d at minute %.1f"), S->Id, *S->Name.ToString(), *NameOf(S->Diet), S->bExtinct ? TEXT(", extinct") : TEXT(""), S->Population, S->CanopyPopulation,
				S->PeakPopulation, S->MaxGeneration, S->ParentSpeciesId, S->FoundedTime / 60.f);
			UE_LOG(LogEvolution, Display, TEXT("  on average: %.1f pairs of legs, %.1f young, at ease from %.0f to %.0f degrees;%s"), S->MeanLegPairs, S->MeanLitterSize, S->MeanColdLimit, S->MeanHeatLimit, *Means);
			UE_LOG(LogEvolution, Display, TEXT("  deaths:%s"), Deaths.IsEmpty() ? TEXT(" none") : *Deaths);
		}
	}

	/** What the simulation measured of the pressures on a species during its last window: the reading behind the pages. */
	static void Selection(const TArray<FString>& Args, UWorld* World)
	{
		const UEvoSimulation* Sim = UEvoSimulation::Get(World);
		if (!Sim) { return; }
		for (const FEvoSpecies* S : Choose(Args, *Sim))
		{
			const FEvoSelectionReport& R = S->SelectionReport;
			if (R.WindowSeconds <= 0.f) { UE_LOG(LogEvolution, Display, TEXT("evo.Selection #%d %s: no report yet"), S->Id, *S->Name.ToString()); continue; }
			FString Diet;
			for (int32 F = 0; F < R.FoodSources.Num(); ++F) { if (R.FoodSources[F] > 0.f) { Diet += FString::Printf(TEXT(" %s=%.2f"), *Sim->GetFood(F)->Id.ToString(), R.FoodSources[F]); } }
			UE_LOG(LogEvolution, Display, TEXT("evo.Selection #%d %s, from %.0f to %.0f s: %.0f animals, %d births, %d deaths, %+.0f %% a minute, a life of %.0f s"), S->Id, *S->Name.ToString(), R.StartTime, R.StartTime + R.WindowSeconds, R.MeanPopulation, R.Births, R.Deaths,
				100.f * R.GrowthPerMinute, R.MeanLifespan);
			UE_LOG(LogEvolution, Display, TEXT("  energy of one animal each second: eaten%s, hunted %.2f; spent at rest %.2f, moving %.2f, against the environment %.2f, for the young %.2f"), *Diet, R.MeatEnergy, R.BasalBurn, R.MoveBurn, R.EnvironmentBurn, R.ReproductionCost);
			TArray<const FEvoSelectionPressure*> Order;
			for (const FEvoSelectionPressure& P : R.Pressures) { Order.Add(&P); }
			Order.StableSort([](const FEvoSelectionPressure& A, const FEvoSelectionPressure& B) { return A.Severity > B.Severity; });
			for (const FEvoSelectionPressure* P : Order)
			{
				UE_LOG(LogEvolution, Display, TEXT("  %-14s severity %.2f, %s; %d deaths, risk over a life %.2f, energy %+.0f %%, births prevented %.0f %%"), *P->DisplayName.ToString(), P->Severity, *NameOf(P->Impact), P->Deaths, P->LifetimeRisk, 100.f * P->EnergyCost, 100.f * P->BlockedBirthShare);
			}
		}
	}

	/** Where an animal went last and why: a line for the place, one for each side of the scale. */
	static void TellDecision(const UEvoSimulation& Sim, const FEvoDecision& Choice)
	{
		if (Choice.Intention == EEvoIntention::Explore)
		{
			UE_LOG(LogEvolution, Display, TEXT("  exploration %.1f s ago, cell %d to %d (%s)"), Sim.GetSimTime() - Choice.Time,
				Choice.Here.Cell, Choice.Place.Cell, Choice.Place.FirstStep == INDEX_NONE ? TEXT("blocked") : TEXT("open"));
			return;
		}
		auto Tell = [](const TCHAR* Which, const FEvoPlace& Place, const FEvoWorth& Worth)
		{
			UE_LOG(LogEvolution, Display, TEXT("    %s, cell %d (%s, %d away): %.2f = food %.2f, company %.2f, hardship %.2f, distance %.2f, fear %.2f, prey %.2f, crowd %.2f, other layer %.2f, luck %.2f"), Which, Place.Cell, *NameOf(static_cast<EEvoHabitatLayer>(Place.Layer)), Place.Ring,
				Worth.Total, Worth.Food, Worth.Company, Worth.Hardship, Worth.Distance, Worth.Fear, Worth.Prey, Worth.Crowd, Worth.LayerChange, Worth.Luck);
		};
		UE_LOG(LogEvolution, Display, TEXT("  last choice, %.1f s ago, among %d places:"), Sim.GetSimTime() - static_cast<float>(Choice.Time), Choice.Compared);
		Tell(TEXT("where it went"), Choice.Place, Choice.Worth);
		if (Choice.Leaves())
		{
			Tell(TEXT("where it was"), Choice.Here, Choice.HereWorth);
		}
	}

	static void Animal(const TArray<FString>& Args, UWorld* World)
	{
		UEvoSimulation* Sim = UEvoSimulation::Get(World);
		const UEvoSelectionComponent* Selection = UEvoSelectionComponent::Get(World);
		const FEvoCreature* C = Sim ? Sim->FindCreature(!Args.IsEmpty() ? FCString::Atoi(*Args[0]) : Selection ? Selection->GetSelectedCreature() : INDEX_NONE) : nullptr;
		if (!C) { UE_LOG(LogEvolution, Display, TEXT("evo.Animal: open the card of an animal, or give its number")); return; }
		const UEvoGenomeConfig& Genes = *Sim->GetGenomeConfig();
		const FEvoPhenotype& P = C->Phenotype;
		FString Inherited, Traits, Comfort, Pairs, Foods;
		for (int32 G = 0; G < Genes.NumGenes(); ++G) { Inherited += FString::Printf(TEXT(" %s=%.2f"), *Genes.Genes[G].Id.ToString(), C->Genome.Genes[G]); }
		for (int32 M = 0; M < Genes.NumModules(); ++M) { Inherited += FString::Printf(TEXT(" %s=%d"), *Genes.Modules[M].Id.ToString(), C->Genome.GetModule(M)); }
		for (int32 T = 0; T < Genes.NumTraits(); ++T) { Traits += FString::Printf(TEXT(" %s=%.2f"), *Genes.Traits[T].Id.ToString(), P.Traits[T]); }
		for (int32 F = 0; F < Sim->GetNumFactors(); ++F) { Comfort += FString::Printf(TEXT(" %s from %.1f to %.1f"), *Sim->GetFactor(F)->Id.ToString(), FMath::Max(P.Tolerance[F].Low, -999.f), FMath::Min(P.Tolerance[F].High, 999.f)); }
		for (int32 I = 0; I < P.Developed.NumPairs; ++I)
		{
			const FEvoDevelopedPair& Pair = P.Developed.Pairs[I];
			Pairs += FString::Printf(TEXT(" [#%d %s, %s at its end, growth %.2f, bears %.2f, pushes %.2f, grasps %.2f, digs %.2f]"), Pair.Key, *NameOf(Pair.Role), *NameOf(Pair.Tip), Pair.Growth, Pair.Bearing, Pair.Traction, Pair.Grasp, Pair.Dig);
		}
		for (int32 F = 0; F < Sim->GetNumFoods(); ++F)
		{
			FEvoFoodAccess Access;
			const bool bReached = Sim->EvaluateFoodAccess(P, C->Archetype, F, C->Cell, C->Layer, Access);
			if (bReached || Access.Refusal != EEvoFoodRefusal::Layer) { Foods += FString::Printf(TEXT(" %s (%s, worth %.2f)"), *Sim->GetFood(F)->Id.ToString(), bReached ? *NameOf(Access.Kind) : *NameOf(Access.Refusal), Access.Value); }
		}
		UE_LOG(LogEvolution, Display, TEXT("evo.Animal #%d: species #%d, generation %d, parents #%d and #%d, in cell %d"), C->Id, C->SpeciesId, C->Generation, C->ParentId, C->OtherParentId, C->Cell);
		UE_LOG(LogEvolution, Display, TEXT("  genome:%s"), *Inherited);
		UE_LOG(LogEvolution, Display, TEXT("  traits:%s"), *Traits);
		UE_LOG(LogEvolution, Display, TEXT("  body: %s, mass %.2f, %.0f of energy, spends %.2f a second, %.2f cells a second, sees %d cells away, lives %.0f s, adult at %.0f s, %d young; at ease with%s"), *NameOf(P.Body.Form), P.BodyMass, P.MaxEnergy, P.BaseBurn, P.Speed, P.VisionRings,
			P.Lifespan, P.MaturityAge, P.LitterSize, *Comfort);
		UE_LOG(LogEvolution, Display, TEXT("  limbs:%s"), Pairs.IsEmpty() ? TEXT(" none") : *Pairs);
		UE_LOG(LogEvolution, Display, TEXT("  foods from here:%s"), *Foods);
		const FEvoDecision* Choice = Sim->GetWatchedCreature() == C->Id ? Sim->GetWatchedDecision() : nullptr;
		if (Choice)
		{
			TellDecision(*Sim, *Choice);
		}
		else
		{
			UE_LOG(LogEvolution, Display, TEXT("  its next choices are kept with their reasons: ask again in a moment"));
		}
		Sim->WatchDecisions(C->Id);
		// How this very body would do on every cell it could enter, in the layer it does best in.
		struct FSum { int32 Cells = 0, Viable = 0; double Balance = 0.; };
		TMap<EEvoBiome, FSum> Biomes;
		for (int32 Cell = 0; Cell < Sim->GetNumCells(); ++Cell)
		{
			const FEvoHabitatPerformance There = Sim->EvaluateBestLayer(*C, Cell);
			if (!Sim->CanOccupy(*C, Cell, static_cast<uint8>(There.Layer)))
			{
				continue;
			}
			FSum& Sum = Biomes.FindOrAdd(There.Biome);
			++Sum.Cells;
			Sum.Viable += There.bViable;
			Sum.Balance += There.EnergyBalance;
		}
		for (const TPair<EEvoBiome, FSum>& Item : Biomes) { UE_LOG(LogEvolution, Display, TEXT("  in %-10s it could live on %3.0f %% of %d cells, energy %+.2f a second"), *NameOf(Item.Key), 100. * Item.Value.Viable / Item.Value.Cells, Item.Value.Cells, Item.Value.Balance / Item.Value.Cells); }
	}

	static void Events(const TArray<FString>& Args, UWorld* World)
	{
		const UEvoSimulation* Sim = UEvoSimulation::Get(World);
		if (!Sim) { return; }
		const TArray<FEvoEvent>& All = Sim->GetEvents();
		const int32 Most = Args.IsEmpty() ? 20 : FCString::Atoi(*Args[0]), Species = Args.IsValidIndex(1) ? FCString::Atoi(*Args[1]) : INDEX_NONE;
		TArray<const FEvoEvent*> Shown;
		for (int32 I = All.Num() - 1; I >= 0 && Shown.Num() < Most; --I) { if (Species == INDEX_NONE || All[I].Involves(Species)) { Shown.Insert(&All[I], 0); } }
		for (const FEvoEvent* E : Shown)
		{
			FString Who;
			for (const FEvoEventSpecies& S : E->Species) { Who += FString::Printf(TEXT(" %s #%d (%d)"), *NameOf(S.Role), S.SpeciesId, S.Count); }
			UE_LOG(LogEvolution, Display, TEXT("#%d at %.0f s, %s, %s: %s"), E->Id, E->Time, *NameOf(E->Type), *NameOf(E->Importance), *UEvoJournalSubsystem::DescribeSimulationEvent(*Sim, *E).ToString());
			UE_LOG(LogEvolution, Display, TEXT("    because of %s %s%s %.3g, after #%d; cell %d;%s; %s from %.3g to %.3g, count %d"), *NameOf(E->Cause.Kind), E->Cause.Kind == EEvoEventCauseKind::Pressure ? *NameOf(E->Cause.Pressure) : TEXT(""), *E->Cause.Source.ToString(), E->Cause.Value,
				E->Cause.EventId, E->Context.Cell, *Who, *E->Consequence.Trait.ToString(), E->Consequence.Before, E->Consequence.After, E->Consequence.Count);
		}
		UE_LOG(LogEvolution, Display, TEXT("evo.Events: %d of the %d events the planet remembers"), Shown.Num(), All.Num());
	}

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

	static FAutoConsoleCommandWithWorldAndArgs SpeciesCommand(TEXT("evo.Species"), TEXT("evo.Species [number]: the living species, or one of them: animals, means of the genes, causes of death"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Species));
	static FAutoConsoleCommandWithWorldAndArgs SelectionCommand(TEXT("evo.Selection"), TEXT("evo.Selection [species]: what an animal eats and spends each second, and every pressure measured on its species, the heaviest first"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Selection));
	static FAutoConsoleCommandWithWorldAndArgs AnimalCommand(TEXT("evo.Animal"), TEXT("evo.Animal [number]: genome, traits, body, limbs and foods of the animal whose card is open, how it would do in each biome, and from the second time on where it last chose to go and why"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Animal));
	static FAutoConsoleCommandWithWorldAndArgs EventsCommand(TEXT("evo.Events"), TEXT("evo.Events [how many] [species]: the last events of the history with all their fields (20 by default), those of one species if asked"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Events));
	static FAutoConsoleCommandWithWorldAndArgs MilestonesCommand(TEXT("evo.Milestones"), TEXT("evo.Milestones: forms of body reached (legs regained, upright, hands), who showed them, handed them down and used them first"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Milestones));

	static FAutoConsoleCommandWithWorldAndArgs BodyChangesCommand(TEXT("evo.BodyChanges"), TEXT("evo.BodyChanges [animal]: buds, losses and returns of limbs since the beginning; with the number of an animal, the line each of its pairs came down"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&BodyChanges));
}
#endif
