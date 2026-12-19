// Evolution — deterministic heredity and barrier experiments.
#include "Debug/EvoDevSubsystem.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Planet/EvoHexGrid.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"

#if !UE_BUILD_SHIPPING
namespace EvoExperiments
{
	static void Heredity(const TArray<FString>& Args, UWorld* World)
	{
		auto* Sim = World->GetSubsystem<UEvoSimulationSubsystem>();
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
		auto* Sim = World->GetSubsystem<UEvoSimulationSubsystem>();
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
		if (bSea)
		{
			for (FEvoHabitat& H : Habitats)
			{
				if (H.Requires == EEvoAdaptation::Flight || H.Requires == EEvoAdaptation::Swimming) { H.MaxMass = 0.f; }
			}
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
		Sim->SetTimeSpeed(EEvoTimeSpeed::Paused);
		for (int32 Minute = 0; Minute < 60 && Sim->GetAllSpecies().Num() == 1; ++Minute)
		{
			Sim->RunHeadless(60.f);
			int32 Counts[2] = {};
			for (const auto& C : Sim->GetCreatures()) { ++Counts[Sim->GetGrid().GetCellCenter(C.Cell).Y > 0]; }
			UE_LOG(LogEvolution, Display, TEXT("Valleys t=%d min: %d / %d"), Minute + 1, Counts[0], Counts[1]);
			if (!Counts[0] || !Counts[1]) { break; }
		}
		const FEvoSpecies* Daughter = Sim->FindSpecies(1);
		if (!Daughter || Daughter->SplitKind != Expected)
		{
			UE_LOG(LogEvolution, Display, TEXT("%s %d: FAILED (no %s split, got %s)"), Name, Seed,
				*StaticEnum<EEvoSplitKind>()->GetNameStringByValue(static_cast<int64>(Expected)),
				Daughter ? *StaticEnum<EEvoSplitKind>()->GetNameStringByValue(static_cast<int64>(Daughter->SplitKind)) : TEXT("none"));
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
			Sim->RunHeadless(Sim->GetStepDuration());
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
		auto* Sim = World->GetSubsystem<UEvoSimulationSubsystem>();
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
			Sim->SetTimeSpeed(EEvoTimeSpeed::Paused);
			bool bIntroduced = false;
			for (int32 Minute = 0; Minute < 30; ++Minute)
			{
				if (!bIntroduced && Minute >= 5 && Sim->GetTotalPopulation() >= 60)
				{
					UEvoDevSubsystem::IntroducePredators(World, 8);
					bIntroduced = true;
				}
				Sim->RunHeadless(60.f);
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

	static FAutoConsoleCommandWithWorldAndArgs TestHeredity(TEXT("evo.TestHeredity"), TEXT("Check recombination, re-expression and shell costs"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Heredity));
	static FAutoConsoleCommandWithWorldAndArgs TestMountain(TEXT("evo.TestMountain"), TEXT("evo.TestMountain [seed]: split the herd, reopen the pass and check parentage"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Mountain));
	static FAutoConsoleCommandWithWorldAndArgs TestIsland(TEXT("evo.TestIsland"), TEXT("evo.TestIsland [seed]: split the herd on two small islands, join them and check parentage"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Island));
}
#endif
