// Evolution — deterministic heredity and barrier experiments.
#include "Debug/EvoDevSubsystem.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationSnapshot.h"
#include "Simulation/EvoSimulationLab.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Ecology/EvoFoodResource.h"
#include "Environment/EvoEnvironmentFactor.h"
#include "Genetics/EvoInnovationDefinition.h"
#include "Simulation/EvoHexGrid.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"

#if !UE_BUILD_SHIPPING
namespace EvoExperiments
{
	/**
	 * Every gene and every structure must have a benefit and a cost (vision: no species is best everywhere).
	 * Each one is pushed from low to high on a default animal of each archetype; the body numbers, digestion,
	 * comfort ranges and habitat access that improve are benefits, those that worsen are costs.
	 */
	static void Tradeoffs(const TArray<FString>& Args, UWorld* World)
	{
		auto* Sim = UEvoSimulation::Get(World);
		const UEvoGenomeConfig* Config = Sim ? Sim->GetGenomeConfig() : nullptr;
		if (!Sim || !Config || !Sim->GetConfig()) { return; }
		// Behaviour genes act through decisions, not body numbers: their trade-off is in the decision rules.
		const TMap<FName, FString> Behaviours = {
			{ TEXT("Sociability"), TEXT("+ pack hunts, sentinels / - shares the food of its group, catches fever in crowds") },
			{ TEXT("Caution"), TEXT("+ avoids predators / - explores less, leaves food behind") },
			{ TEXT("Aggression"), TEXT("+ hunts earlier / - more failed attacks, more wounds") } };
		struct FProbe { FString Name; float Low = 0.f; float High = 0.f; bool bHigherIsBetter = true; };
		auto Probe = [&](const FEvoGenome& G, int32 Archetype)
		{
			FEvoCreature C;
			C.Genome = G;
			C.Archetype = static_cast<uint8>(Archetype);
			C.Phenotype = Sim->ComputePhenotype(G, Archetype);
			C.Abilities = Sim->AbilitiesOf(C);
			const FEvoPhenotype& P = C.Phenotype;
			TArray<FProbe> Out;
			auto Add = [&Out](const FString& Name, float Value, bool bHigherIsBetter) { FProbe& Pr = Out.AddDefaulted_GetRef(); Pr.Name = Name; Pr.Low = Value; Pr.bHigherIsBetter = bHigherIsBetter; };
			Add(TEXT("speed"), P.Speed, true); Add(TEXT("energy reserve"), P.MaxEnergy, true); Add(TEXT("basal burn"), P.BaseBurn, false);
			Add(TEXT("move burn"), P.MoveBurn, false); Add(TEXT("eat rate"), P.EatRate, true); Add(TEXT("vision"), static_cast<float>(P.VisionRings), true);
			Add(TEXT("perception"), P.Perception, true); Add(TEXT("lifespan"), P.Lifespan, true); Add(TEXT("maturity age"), P.MaturityAge, false);
			Add(TEXT("birth interval"), P.ReproCooldown, false); Add(TEXT("litter"), static_cast<float>(P.LitterSize), true); Add(TEXT("defence"), P.Defense, true);
			Add(TEXT("climbing"), P.Climbing, true); Add(TEXT("resistance"), P.Resistance, true); Add(TEXT("fins"), P.Fins, true);
			if (const UEvoInnovationDefinition* Glide = Sim->GetConfig()->Gliding.Get())
			{
				Add(TEXT("gliding"), P.GetTrait(Config->FindTrait(Glide->RequiredTrait), 0.f), true);
			}
			// Travel speed in the habitats that have their own rules.
			FEvoCreature Travel = C;
			Travel.State = EEvoCreatureState::Gliding;
			Add(TEXT("glide speed"), Sim->GetCreatureMoveRate(Travel), true);
			Travel.State = EEvoCreatureState::Walking;
			Travel.Layer = Travel.TargetLayer = static_cast<uint8>(EEvoHabitatLayer::Air);
			Add(TEXT("flight speed"), Sim->GetCreatureMoveRate(Travel), true);
			Travel.Layer = Travel.TargetLayer = static_cast<uint8>(EEvoHabitatLayer::Water);
			Add(TEXT("swim speed"), Sim->GetCreatureMoveRate(Travel), true);
			Travel.Layer = Travel.TargetLayer = static_cast<uint8>(EEvoHabitatLayer::Burrow);
			Add(TEXT("speed in burrows"), Sim->GetCreatureMoveRate(Travel), true);
			Travel.Layer = Travel.TargetLayer = static_cast<uint8>(EEvoHabitatLayer::Canopy);
			Add(TEXT("speed in branches"), Sim->GetCreatureMoveRate(Travel), true);
			// Regulation of the body's heat (phase 7E-2): activity half a cold span below the comfort range, upkeep in its middle.
			const int32 Heat = Sim->FindFactor(TEXT("Temperature"));
			if (Heat != INDEX_NONE)
			{
				const FEvoToleranceWindow& Range = P.Tolerance[Heat];
				const float Mild = Range.High < 1.0e6f ? 0.5f * (Range.Low + Range.High) : Range.Low + 5.f;
				const FEvoThermalResponse Cold = Sim->EvaluateThermalAt(P, Range.Low - 0.5f * Sim->GetConfig()->Thermal.ColdSpan);
				Add(TEXT("activity in the cold"), Cold.Activity, true);
				Add(TEXT("cold stress"), Cold.ColdStress, false);
				Add(TEXT("heat stress"), Cold.HeatStress, false);
				Add(TEXT("heat regulation upkeep"), Sim->EvaluateThermalAt(P, Mild).Upkeep, false);
			}
			// Body plan: low bodies hide in the grass, tall ones are seen from afar (hunting success, see Hunt).
			Add(TEXT("hidden in the grass"), FMath::Clamp(1.f - P.Body.Stature, 0.f, 0.85f), true);
			Add(TEXT("seen from afar"), FMath::Clamp(P.Body.Stature - 1.f, 0.f, 1.5f), false);
			for (int32 F = 0; F < Sim->GetNumFoods(); ++F)
			{
				Add(Sim->GetFood(F)->Id.ToString(), Sim->GetFoodValue(P, Archetype, F), true);
			}
			for (int32 F = 0; F < Sim->GetNumFactors(); ++F)
			{
				const FEvoToleranceWindow& W = P.Tolerance[F];
				if (W.Low > -1.0e6f) { Add(Sim->GetFactor(F)->Id.ToString() + TEXT(" low limit"), W.Low, false); }
				if (W.High < 1.0e6f) { Add(Sim->GetFactor(F)->Id.ToString() + TEXT(" high limit"), W.High, true); }
			}
			for (int32 A = 0; A <= static_cast<int32>(EEvoAdaptation::Shell); ++A)
			{
				Add(StaticEnum<EEvoAdaptation>()->GetNameStringByValue(A), UEvoSimulation::HasAbility(C, static_cast<EEvoAdaptation>(A)) ? 1.f : 0.f, true);
			}
			return Out;
		};
		int32 Failures = 0, Checked = 0;
		auto Compare = [&](const FString& Label, const FEvoGenome& Low, const FEvoGenome& High, const FString* Behaviour)
		{
			TArray<FString> Benefits, Costs;
			for (int32 Archetype = 0; Archetype < Sim->GetNumArchetypes(); ++Archetype)
			{
				const TArray<FProbe> A = Probe(Low, Archetype), B = Probe(High, Archetype);
				for (int32 K = 0; K < A.Num() && K < B.Num(); ++K)
				{
					const float Delta = B[K].Low - A[K].Low;
					if (FMath::Abs(Delta) <= FMath::Max(1e-4f, 0.005f * FMath::Abs(A[K].Low))) { continue; }
					TArray<FString>& List = (Delta > 0.f) == A[K].bHigherIsBetter ? Benefits : Costs;
					List.AddUnique(A[K].Name);
				}
			}
			const bool bPassed = Behaviour || (Benefits.Num() > 0 && Costs.Num() > 0);
			Failures += !bPassed;
			++Checked;
			UE_LOG(LogEvolution, Display, TEXT("  %s %s: + %s / - %s%s"), bPassed ? TEXT("PASS") : TEXT("FAIL"), *Label,
				Benefits.IsEmpty() ? TEXT("nothing") : *FString::Join(Benefits, TEXT(", ")), Costs.IsEmpty() ? TEXT("nothing") : *FString::Join(Costs, TEXT(", ")),
				Behaviour ? *FString::Printf(TEXT("  [behaviour: %s]"), **Behaviour) : TEXT(""));
		};
		const FEvoGenome Base = Config->MakeDefaultGenome();
		for (int32 G = 0; G < Config->NumGenes(); ++G)
		{
			FEvoGenome Low = Base, High = Base;
			Low.Genes[G] = 0.15f;
			High.Genes[G] = 0.85f;
			Compare(FString::Printf(TEXT("gene %s"), *Config->Genes[G].Id.ToString()), Low, High, Behaviours.Find(Config->Genes[G].Id));
		}
		for (int32 M = 0; M < Config->NumModules(); ++M)
		{
			const FEvoModuleDefinition& Def = Config->Modules[M];
			for (int32 Level = Def.MinLevel; Level < Def.MaxLevel; ++Level)
			{
				FEvoGenome Low = Base, High = Base;
				Low.SetModule(M, Level);
				High.SetModule(M, Level + 1);
				// Structures that open a habitat need a body able to use it: quick, light and climbing.
				for (const TPair<FName, float>& Able : { TPair<FName, float>(FName(TEXT("Speed")), 0.6f), TPair<FName, float>(FName(TEXT("Climbing")), 0.6f), TPair<FName, float>(FName(TEXT("Size")), 0.2f) })
				{
					const int32 Gene = Config->FindGene(Able.Key);
					if (Gene != INDEX_NONE) { Low.Genes[Gene] = High.Genes[Gene] = Able.Value; }
				}
				Compare(FString::Printf(TEXT("module %s %d -> %d"), *Def.Id.ToString(), Level, Level + 1), Low, High, nullptr);
			}
		}
		UE_LOG(LogEvolution, Display, TEXT("evo.TestTradeoffs: %s (%d / %d with a benefit and a cost)"), Failures == 0 ? TEXT("PASSED") : TEXT("FAILED"), Checked - Failures, Checked);
	}

	static void Heredity(const TArray<FString>& Args, UWorld* World)
	{
		auto* Sim = UEvoSimulation::Get(World);
		if (!Sim || !Sim->GetGenomeConfig()) { return; }
		const UEvoGenomeConfig& Config = *Sim->GetGenomeConfig();
		const int32 Pigment = Config.FindGene(TEXT("Pigment"));
		const int32 Shell = Config.FindModule(TEXT("Shell"));
		if (Pigment == INDEX_NONE || Shell == INDEX_NONE) { UE_LOG(LogEvolution, Error, TEXT("Missing genome data")); return; }
		FRandomStream Random(72);
		FEvoGenome A = Config.MakeDefaultGenome(), B = A;
		A.Genes[Pigment] = 0.f;
		B.Genes[Pigment] = 1.f;
		B.SetModule(Shell, 2);
		int32 Mixed = 0, Returned = 0;
		for (int32 I = 0; I < 128; ++I)
		{
			const FEvoGenome Child = Config.Recombine(A, B, Random);
			if (Child.Get(Pigment) == 0.f && Child.GetModule(Shell) == 2) { ++Mixed; }
			if (Child.Get(Pigment) == 0.f && Config.Recombine(Child, A, Random).Get(Pigment) == 1.f) { ++Returned; }
		}
		B.Genes[Pigment] = 0.f;
		const auto Plain = Sim->ComputePhenotype(A, 0);
		const auto Plated = Sim->ComputePhenotype(B, 0);
		const bool bPass = Mixed > 0 && Returned > 0 && Plated.Speed < Plain.Speed
			&& Plated.BaseBurn > Plain.BaseBurn && Plated.Defense > Plain.Defense;
		UE_LOG(LogEvolution, Display, TEXT("Heredity: %s mixed=%d latent returns=%d"), bPass ? TEXT("PASSED") : TEXT("FAILED"), Mixed, Returned);
	}

	/** Splits the herd between two valleys behind a ridge (bSea false) or on two small islands (bSea true),
	 *  waits for a speciation, then reopens the pass (a land bridge between the islands) and checks parentage. */
	static void Barrier(const TArray<FString>& Args, UWorld* World, bool bSea)
	{
		const TCHAR* Name = bSea ? TEXT("Island") : TEXT("Mountain");
		const EEvoSplitKind Expected = bSea ? EEvoSplitKind::Island : EEvoSplitKind::Geographic;
		auto* Sim = UEvoSimulation::Get(World);
		if (!Sim || !Sim->GetLevel()) { return; }
		const int32 Seed = Args.Num() ? FCString::Atoi(*Args[0]) : 1000;
		Sim->StartNewGame(Sim->GetLevel(), Seed);
		FEvoSimulationSnapshot Setup;
		Sim->CaptureSnapshot(Setup);
		if (Setup.Creatures.Num() < 2) { return; }

		// An ocean is no longer a guaranteed barrier. This control explicitly tests terrestrial
		// isolation. The separate ecology experiment keeps all habitats available.
		auto& Habitats = Sim->GetConfig()->Habitats;
		TGuardValue<TArray<FEvoHabitat>> RestoreHabitats(Habitats, TArray<FEvoHabitat>(Habitats));
		// Fliers cross a ridge and swimmers a strait: both controls keep animals on the ground.
		for (FEvoHabitat& H : Habitats)
		{
			if (H.Requires == EEvoAdaptation::Flight || (bSea && H.Requires == EEvoAdaptation::Swimming)) { H.MaxMass = 0.f; }
		}
		// Divide the existing herd between two grassy valleys. No genetic edits or threshold changes.
		// With bSea, the sea replaces the ridge: each valley becomes an island smaller than IslandSize.
		TArray<int32> Valley[2], Divide;
		const FEvoHexGrid& Grid = Sim->GetGrid();
		for (int32 I = 0; I < Grid.Num(); ++I)
		{
			const FVector3f P = Grid.GetCellCenter(I);
			if (P.X < 0.76f) { continue; }
			if (P.X < 0.84f || FMath::Abs(P.Y) < 0.05f)
			{
				Setup.Altitude[I] = bSea ? -0.3f : 0.95f;
				if (P.X >= 0.84f) { Divide.Add(I); }
				continue;
			}
			// Rain offsets decay. Small permanent lakes sustain both food webs.
			if (I % 6 == 0)
			{
				Setup.Altitude[I] = -0.15f;
				continue;
			}
			Valley[P.Y > 0].Add(I);
			Setup.Altitude[I] = 0.18f;
			Setup.Fertility[I] = 1.f;
			Setup.Temperature[I] = 20.f;
			Setup.TemperatureOffset[I] = -5.f;
			Setup.Humidity[I] = 0.65f;
			Setup.HumidityOffset[I] = 0.35f;
			Setup.Biomass[I] = Sim->GetConfig()->MaxBiomass;
		}
		if (Valley[0].IsEmpty() || Valley[1].IsEmpty()) { return; }
		for (int32 I = 0; I < Setup.Creatures.Num(); ++I)
		{
			const auto& Side = Valley[I % 2];
			Setup.Creatures[I].Cell = Side[(I / 2) % Side.Num()];
		}
		Sim->RestoreSnapshot(Sim->GetLevel(), Setup);
		UEvoSimulationSubsystem::Get(Sim)->SetTimeSpeed(EEvoTimeSpeed::Paused);
		for (int32 Minute = 0; Minute < 60 && Sim->GetAllSpecies().Num() == 1; ++Minute)
		{
			Sim->RunFor(60.f);
			int32 Counts[2] = {};
			for (const auto& C : Sim->GetCreatures()) { ++Counts[Sim->GetGrid().GetCellCenter(C.Cell).Y > 0]; }
			UE_LOG(LogEvolution, Display, TEXT("Valleys t=%d min: %d / %d"), Minute + 1, Counts[0], Counts[1]);
			if (!Counts[0] || !Counts[1]) { break; }
		}
		const FEvoSpecies* Daughter = Sim->FindSpecies(1);
		if (!Daughter || Daughter->SplitKind != Expected)
		{
			const FEvoSpeciationDiagnostics& D = Sim->GetSpeciationDiagnostics();
			UE_LOG(LogEvolution, Display, TEXT("%s %d: FAILED (no %s split, got %s; checks %d: close %d, no criterion %d, bridges parent %d ground %d canopy %d, no kind %d)"), Name, Seed,
				*StaticEnum<EEvoSplitKind>()->GetNameStringByValue(static_cast<int64>(Expected)),
				Daughter ? *StaticEnum<EEvoSplitKind>()->GetNameStringByValue(static_cast<int64>(Daughter->SplitKind)) : TEXT("none"),
				D.Checks, D.Close, D.NoCriterion, D.ParentBridge, D.GroundBridge, D.CanopyBridge, D.NoKind);
			return;
		}
		const float Distance = Daughter->SplitDistance, Shape = Daughter->SplitMorphology;
		const float When = Daughter->FoundedTime;
		// Reopen the pass. Track every new parent pair through renewed contact.
		TArray<float> Heights;
		Heights.Init(0.18f, Divide.Num());
		Sim->SetAltitudes(Divide, Heights);
		Sim->AddBiomass(Divide, {}, 1.f);
		TMap<int32, int32> Family;
		for (const auto& C : Sim->GetCreatures()) { Family.Add(C.Id, C.SpeciesId); }
		int32 Sexual = 0, Cross = 0, Contacts = 0, Solo = 0;
		const int32 Steps = FMath::CeilToInt(180.f / Sim->GetStepDuration());
		for (int32 Step = 0; Step < Steps; ++Step)
		{
			Sim->RunFor(Sim->GetStepDuration());
			TMap<int32, int32> Present;
			for (const auto& C : Sim->GetCreatures())
			{
				const int32 Place = EvoLayerCount * C.Cell + C.Layer;
				const int32* Other = Present.Find(Place);
				Contacts += Other && *Other != C.SpeciesId;
				Present.Add(Place, C.SpeciesId);
				if (Family.Contains(C.Id)) { continue; }
				Family.Add(C.Id, C.SpeciesId);
				if (C.OtherParentId == INDEX_NONE) { ++Solo; continue; }
				++Sexual;
				Cross += Family.FindRef(C.ParentId) != Family.FindRef(C.OtherParentId);
			}
		}
		const bool bPassed = Shape >= Sim->GetConfig()->MorphologyGap && Contacts && Sexual && !Cross && Sim->GetLivingSpeciesCount() >= 2;
		UE_LOG(LogEvolution, Display, TEXT("%s %d: %s split=%.1fs genetic=%.3f shape=%.3f contacts=%d sexual=%d solo=%d cross=%d"),
			Name, Seed, bPassed ? TEXT("PASSED") : TEXT("FAILED"), When, Distance, Shape, Contacts, Sexual, Solo, Cross);
	}

	// End-to-end evidence from untouched founders. Accumulate across seeds, never edit a genome.
	static void Ecology(const TArray<FString>& Args, UWorld* World)
	{
		auto* Sim = UEvoSimulation::Get(World);
		if (!Sim || !Sim->GetLevel()) { return; }
		int32 Layers = 0, Abilities = 0, Routes = 0, Outbreaks = 0, Deposits = 0, Cases = 0;
		int32 Transmitted = 0, Recoveries = 0, Carriers = 0, Herds = 0, Packs = 0, Watches = 0;
		double Competition = 0, Scraps = 0, Drain = 0;
		const auto Edge = &FEvoPhenotype::RelativeAdvantage;
		bool bValid = Edge(0.5f, 0.5f) == 0.f && Edge(0.75f, 0.5f) > Edge(0.75f, 0.65f)
			&& Edge(1.f, 0.5f) - Edge(0.75f, 0.5f) < Edge(0.75f, 0.5f) - Edge(0.5f, 0.5f);
		for (int32 Seed : {1000, 8919, 16838, 32676, 64352})
		{
			Sim->StartNewGame(Sim->GetLevel(), Seed);
			UEvoSimulationSubsystem::Get(Sim)->SetTimeSpeed(EEvoTimeSpeed::Paused);
			bool bIntroduced = false;
			for (int32 Minute = 0; Minute < 30; ++Minute)
			{
				if (!bIntroduced && Minute >= 5 && Sim->GetTotalPopulation() >= 60)
				{
					UEvoDevSubsystem::IntroducePredators(World, 8);
					bIntroduced = true;
				}
				Sim->RunFor(60.f);
				TArray<int32> Counts;
				Counts.Init(0, Sim->GetNumCells());
				for (const FEvoCreature& C : Sim->GetCreatures())
				{
					++Counts[C.Cell];
					Layers |= 1 << C.Layer;
					bValid &= C.Layer < EvoLayerCount && C.TargetLayer < EvoLayerCount && FMath::IsFinite(C.Energy);
					bValid &= C.Ecology.Trail.Num() <= 24;
				}
				for (int32 I = 0; I < Counts.Num(); ++I) { bValid &= Counts[I] == Sim->GetCreatureCounts()[I]; }
			}
			for (const FEvoSpecies& S : Sim->GetAllSpecies())
			{
				const FEvoEcologyRecord& E = S.Ecology;
				Abilities |= E.Discoveries;
				Routes += E.Routes.Num();
				bValid &= E.Routes.Num() <= 8;
				for (const FEvoRoute& Route : E.Routes)
				{
					bValid &= Route.Group >= Sim->GetConfig()->MigrationGroup;
					for (int32 I = 1; I < Route.Cells.Num(); ++I)
					{
						bValid &= Sim->GetGrid().GetNeighbors(Route.Cells[I-1]).Contains(Route.Cells[I]);
					}
				}
				Deposits += E.Dispersals;
				Competition += E.ContestedEnergy;
				Scraps += E.SharedRemains;
				Cases += E.Cases;
				Outbreaks += E.LastOutbreak >= 0.f;
				Transmitted += E.Transmissions;
				Recoveries += E.Recoveries;
				Carriers += E.Infestations;
				Drain += E.Drained;
				Herds += E.HerdMoves;
				Packs += E.PackHunts;
				Watches += E.Watches;
			}
			UE_LOG(LogEvolution, Display, TEXT("Ecology seed %d: cumulative layers=%x abilities=%x routes=%d"), Seed, Layers, Abilities, Routes);
		}
		bValid &= Layers == (1 << EvoLayerCount) - 1 && (Abilities & 0x3e) == 0x3e && Routes && Deposits && Competition > 0 && Scraps > 0;
		bValid &= Outbreaks && Transmitted && Recoveries && Carriers && Drain > 0 && Herds && Packs && Watches;
		UE_LOG(LogEvolution, Display, TEXT("Ecology: %s layers=%x abilities=%x routes=%d seed deposits=%d competition=%.1f scraps=%.1f cases=%d outbreaks(species)=%d transmitted=%d recoveries=%d parasites=%d drain=%.1f herd=%d pack=%d watch=%d"),
			bValid ? TEXT("PASSED") : TEXT("FAILED"), Layers, Abilities, Routes, Deposits, Competition, Scraps, Cases,
			Outbreaks, Transmitted, Recoveries, Carriers, Drain, Herds, Packs, Watches);
	}

	static FAutoConsoleCommandWithWorldAndArgs TestEcology(TEXT("evo.TestEcology"), TEXT("Check natural habitat use, migrations, interactions and health on five seeds"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Ecology));

	static void Mountain(const TArray<FString>& Args, UWorld* World) { Barrier(Args, World, false); }
	static void Island(const TArray<FString>& Args, UWorld* World) { Barrier(Args, World, true); }

	/**
	 * Common garden with controls: from the same state, the same random draws, the species is run once as it is
	 * and once with one gene shifted in every member; replicates restart the random stream. Survival, offspring and
	 * the gene at the end tell whether the shift is an advantage there and then. Also checks that mutations keep
	 * every individual in the lineage of its parent. The world is restored at the end.
	 */
	static void Advantage(const TArray<FString>& Args, UWorld* World)
	{
		auto* Sim = UEvoSimulation::Get(World);
		const UEvoGenomeConfig* Config = Sim ? Sim->GetGenomeConfig() : nullptr;
		if (!Sim || !Config || !Sim->HasWorld() || !Sim->GetLevel() || Args.Num() < 2) { UE_LOG(LogEvolution, Display, TEXT("evo.TestAdvantage <gene> <delta> [minutes] [replicates] [species]")); return; }
		const int32 Gene = Config->FindGene(FName(*Args[0]));
		const float Delta = FCString::Atof(*Args[1]);
		const float Minutes = Args.IsValidIndex(2) ? FCString::Atof(*Args[2]) : 10.f;
		const int32 Replicates = Args.IsValidIndex(3) ? FMath::Max(1, FCString::Atoi(*Args[3])) : 3;
		int32 SpeciesId = Args.IsValidIndex(4) ? FCString::Atoi(*Args[4]) : INDEX_NONE;
		if (SpeciesId == INDEX_NONE)
		{
			for (const FEvoSpecies& S : Sim->GetAllSpecies()) { if (!S.bExtinct && (SpeciesId == INDEX_NONE || S.Population > Sim->GetAllSpecies()[SpeciesId].Population)) { SpeciesId = S.Id; } }
		}
		if (Gene == INDEX_NONE || !Sim->GetAllSpecies().IsValidIndex(SpeciesId)) { UE_LOG(LogEvolution, Display, TEXT("evo.TestAdvantage: FAILED (unknown gene or species)")); return; }
		const int32 Lineage = Sim->GetAllSpecies()[SpeciesId].LineageId;
		FEvoSimulationSnapshot Start;
		Sim->CaptureSnapshot(Start);
		struct FOutcome { int32 Population = 0; int32 Births = 0; float Gene = 0.f; bool bLineages = true; };
		auto Run = [&](int32 Replicate, bool bTreated)
		{
			Sim->RestoreSnapshot(Sim->GetLevel(), Start);
			FEvoSimulationLab(*Sim).Reseed(Replicate);
			int32 BirthsBefore = 0;
			for (const FEvoSpecies& S : Sim->GetAllSpecies()) { if (S.LineageId == Lineage) { BirthsBefore += S.TotalBirths; } }
			if (bTreated) { FEvoSimulationLab(*Sim).ShiftGene(SpeciesId, Gene, Delta); }
			Sim->RunFor(Minutes * 60.f);
			FOutcome Out;
			double GeneSum = 0.0;
			TMap<int32, int32> SpeciesOf;
			for (const FEvoCreature& C : Sim->GetCreatures()) { if (C.bAlive) { SpeciesOf.Add(C.Id, C.SpeciesId); } }
			for (const FEvoCreature& C : Sim->GetCreatures())
			{
				if (!C.bAlive || !Sim->GetAllSpecies().IsValidIndex(C.SpeciesId)) { continue; }
				const FEvoSpecies& S = Sim->GetAllSpecies()[C.SpeciesId];
				// Mutations change genes, never the lineage: a child belongs to the lineage of its parent.
				if (const int32* ParentSpecies = SpeciesOf.Find(C.ParentId))
				{
					Out.bLineages &= Sim->GetAllSpecies()[*ParentSpecies].LineageId == S.LineageId;
				}
				if (S.LineageId == Lineage) { ++Out.Population; GeneSum += C.Genome.Genes[Gene]; }
			}
			for (const FEvoSpecies& S : Sim->GetAllSpecies()) { if (S.LineageId == Lineage) { Out.Births += S.TotalBirths; } }
			Out.Births -= BirthsBefore;
			Out.Gene = Out.Population > 0 ? static_cast<float>(GeneSum / Out.Population) : 0.f;
			return Out;
		};
		int32 Better = 0, Lineages = 0;
		double PopControl = 0.0, PopTreated = 0.0, BirthsControl = 0.0, BirthsTreated = 0.0;
		for (int32 R = 0; R < Replicates; ++R)
		{
			const FOutcome Control = Run(R, false);
			const FOutcome Treated = Run(R, true);
			PopControl += Control.Population; PopTreated += Treated.Population;
			BirthsControl += Control.Births; BirthsTreated += Treated.Births;
			Better += Treated.Population > Control.Population;
			Lineages += Control.bLineages && Treated.bLineages;
			UE_LOG(LogEvolution, Display, TEXT("  replicate %d: control %d alive, %d births, gene %.2f  |  %s %+.2f: %d alive, %d births, gene %.2f"), R + 1,
				Control.Population, Control.Births, Control.Gene, *Config->Genes[Gene].Id.ToString(), Delta, Treated.Population, Treated.Births, Treated.Gene);
		}
		Sim->RestoreSnapshot(Sim->GetLevel(), Start);
		const TCHAR* Verdict = PopTreated > PopControl * 1.1 && Better * 2 > Replicates ? TEXT("advantage")
			: (PopTreated < PopControl * 0.9 && Better * 2 < Replicates ? TEXT("disadvantage") : TEXT("no clear difference"));
		UE_LOG(LogEvolution, Display, TEXT("evo.TestAdvantage %s %+.2f on %s over %.0f min: %s (survivors %.0f vs %.0f, births %.0f vs %.0f, treated ahead in %d / %d); lineages %s"),
			*Config->Genes[Gene].Id.ToString(), Delta, *Sim->GetAllSpecies()[SpeciesId].Name.ToString(), Minutes, Verdict,
			PopTreated / Replicates, PopControl / Replicates, BirthsTreated / Replicates, BirthsControl / Replicates, Better, Replicates,
			Lineages == Replicates ? TEXT("PASSED") : TEXT("FAILED"));
	}

	static FAutoConsoleCommandWithWorldAndArgs TestAdvantage(TEXT("evo.TestAdvantage"), TEXT("evo.TestAdvantage <gene> <delta> [minutes] [replicates] [species]: common garden with controls (same state and draws, one gene shifted), plus a lineage check; the world is restored"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Advantage));
	static FAutoConsoleCommandWithWorldAndArgs TestTradeoffs(TEXT("evo.TestTradeoffs"), TEXT("evo.TestTradeoffs: every gene and every structure level must have a benefit and a cost (body, diet, comfort, habitats)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Tradeoffs));
	static FAutoConsoleCommandWithWorldAndArgs TestHeredity(TEXT("evo.TestHeredity"), TEXT("Check recombination, re-expression and shell costs"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Heredity));
	static FAutoConsoleCommandWithWorldAndArgs TestMountain(TEXT("evo.TestMountain"), TEXT("evo.TestMountain [seed]: split the herd, reopen the pass and check parentage"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Mountain));
	static FAutoConsoleCommandWithWorldAndArgs TestIsland(TEXT("evo.TestIsland"), TEXT("evo.TestIsland [seed]: split the herd on two small islands, join them and check parentage"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Island));
}
#endif
