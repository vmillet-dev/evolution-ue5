// Evolution — bench of the reference paths: each step of a staircase as a paired experiment, in its target environment
// and in its control, on whole seeds; selection coefficient with a 95 % interval and a verdict fixed in advance.

#include "Core/EvoTypes.h"
#include "Charter/EvoBodyQuantities.h"
#include "Charter/EvoPathCatalog.h"
#include "Charter/EvoPathSettings.h"
#include "Debug/EvoDevSubsystem.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Narrative/EvoJournalSubsystem.h"
#include "Simulation/EvoHexGrid.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationSnapshot.h"
#include "Simulation/EvoSimulationLab.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

#if !UE_BUILD_SHIPPING
namespace EvoPathBench
{
	/** One arm of one replicate. */
	struct FTrial
	{
		int32 Seed = 0, Replicate = 0;
		bool bTarget = true, bB = false;
		int32 Founders = 0, Alive = 0, Carriers = 0, Births = 0, Deaths = 0, Transmitted = 0;
		/** Mean basal burn (energy/s) and direct effect of the founders' bodies. */
		float Cost = 0.f, Effect = 0.f;
		int64 Steps = 0;
		double Ms = 0.0;
		uint32 Checksum = 0;
		bool bSaturated = false;
		float W() const { return Founders > 0 ? static_cast<float>(Alive) / Founders : 0.f; }
	};

	/** s = mean(W_B) / mean(W_A) - 1, and its interval from resampling whole seeds (both arms of a seed stay together). */
	struct FEstimate
	{
		bool bIndeterminate = false;
		bool bSaturated = false;
		float S = 0.f, Low = 0.f, High = 0.f;
		int32 Seeds = 0;
		double MeanA = 0.0, MeanB = 0.0;
	};

	enum class EVerdict : uint8 { Advantage, Disadvantage, Neutral, NotPositive, Uncertain, Indeterminate, Saturated, NotFavourable };
	static const TCHAR* VerdictNames[] = { TEXT("avantage"), TEXT("désavantage"), TEXT("neutre"), TEXT("neutre ou défavorable"), TEXT("à confirmer"), TEXT("indéterminé"), TEXT("saturé"), TEXT("non favorable") };

	/** Pure: per seed, the mean W of each arm over its replicates. */
	static FEstimate Estimate(const TArray<TPair<double, double>>& PerSeed, int32 Resamplings, bool bSaturated, uint32 RandomSeed)
	{
		FEstimate E;
		E.Seeds = PerSeed.Num();
		E.bSaturated = bSaturated;
		auto Ratio = [](double A, double B, bool& bNone) { bNone = A <= 0.0; return bNone ? 0.0 : B / A - 1.0; };
		for (const TPair<double, double>& P : PerSeed) { E.MeanA += P.Key; E.MeanB += P.Value; }
		bool bNone = false;
		E.S = static_cast<float>(Ratio(E.MeanA, E.MeanB, bNone));
		E.bIndeterminate = bNone || PerSeed.IsEmpty();
		E.MeanA /= FMath::Max(1, PerSeed.Num());
		E.MeanB /= FMath::Max(1, PerSeed.Num());
		if (E.bIndeterminate) { return E; }
		FRandomStream Random(static_cast<int32>(RandomSeed));
		TArray<float> Samples;
		for (int32 R = 0; R < Resamplings; ++R)
		{
			double A = 0.0, B = 0.0;
			for (int32 I = 0; I < PerSeed.Num(); ++I) { const TPair<double, double>& P = PerSeed[Random.RandRange(0, PerSeed.Num() - 1)]; A += P.Key; B += P.Value; }
			bool bEmpty = false;
			const double S = Ratio(A, B, bEmpty);
			if (!bEmpty) { Samples.Add(static_cast<float>(S)); }
		}
		Samples.Sort();
		if (Samples.IsEmpty()) { E.bIndeterminate = true; return E; }
		E.Low = Samples[FMath::Clamp(FMath::FloorToInt(0.025f * Samples.Num()), 0, Samples.Num() - 1)];
		E.High = Samples[FMath::Clamp(FMath::CeilToInt(0.975f * Samples.Num()) - 1, 0, Samples.Num() - 1)];
		return E;
	}

	/** What an estimate says, with the margin of equivalence: nothing is validated by lack of precision. */
	static EVerdict Judge(const FEstimate& E, float Margin)
	{
		if (E.bIndeterminate) { return EVerdict::Indeterminate; }
		if (E.bSaturated) { return EVerdict::Saturated; }
		if (E.Low > 0.f) { return EVerdict::Advantage; }
		if (E.High < 0.f) { return EVerdict::Disadvantage; }
		if (E.Low >= -Margin && E.High <= Margin) { return E.S <= 0.f ? EVerdict::NotPositive : EVerdict::Neutral; }
		// No advantage beyond the margin, a disadvantage possible but not shown: neither neutral nor worse, but not favourable
		// (enough for a control expected neutral or worse, never for one expected neutral).
		if (E.High <= Margin) { return EVerdict::NotFavourable; }
		return EVerdict::Uncertain;
	}

	/** True when the verdict is what the step expects there. */
	static bool Meets(EVerdict Verdict, EEvoPathOutcome Expected)
	{
		switch (Expected)
		{
		case EEvoPathOutcome::Advantage: return Verdict == EVerdict::Advantage;
		case EEvoPathOutcome::Disadvantage: return Verdict == EVerdict::Disadvantage;
		case EEvoPathOutcome::Neutral: return Verdict == EVerdict::Neutral || Verdict == EVerdict::NotPositive;
		case EEvoPathOutcome::NeutralOrWorse: return Verdict == EVerdict::NotPositive || Verdict == EVerdict::Disadvantage || Verdict == EVerdict::Neutral || Verdict == EVerdict::NotFavourable;
		default: return true;
		}
	}

	struct FBench
	{
		UWorld* World = nullptr;
		UEvoSimulation* Sim = nullptr;
		const UEvoGenomeConfig* Genome = nullptr;
		const FEvoPathStep* Step = nullptr;
		FString PathId;
		TArray<FTrial> Trials;

		/** A round island around +X, the rest of the planet under the sea; climate brought to the environment, then settled
		 *  without animals. Founders are added afterwards, the same ones for A and B. */
		bool Prepare(int32 Seed, const FEvoPathEnvironment& Place, FEvoSimulationSnapshot& Out, TArray<int32>& OutLand)
		{
			Sim->StartNewGame(Sim->GetLevel(), Seed);
			FEvoSimulationSnapshot Start;
			Sim->CaptureSnapshot(Start);
			const FEvoHexGrid& Grid = Sim->GetGrid();
			FEvoSimulationSnapshot Planet = Start;
			Planet.Creatures.Reset();
			Planet.Species.Reset();
			Planet.Events.Reset();
			Planet.Life = FEvoLifeRegistry();
			OutLand.Reset();
			TArray<int32> Island;
			for (int32 Cell = 0; Cell < Grid.Num(); ++Cell)
			{
				const FVector3f P = Grid.GetCellCenter(Cell);
				const bool bIsland = P.X > 0.72f;
				const float Relief = Place.Relief * FMath::Sin(17.f * P.Y) * FMath::Cos(13.f * P.Z);
				const bool bLake = bIsland && Place.LakeEvery > 0 && Cell % Place.LakeEvery == 0 && P.X > 0.76f;
				Planet.Altitude[Cell] = !bIsland ? -0.3f : bLake ? -0.12f : Place.Altitude + Relief;
				Planet.Fertility[Cell] = bIsland ? Place.Fertility : 0.3f;
				Planet.TemperatureOffset[Cell] = 0.f;
				if (bIsland) { Island.Add(Cell); }
				if (bIsland && !bLake) { OutLand.Add(Cell); }
			}
			Planet.HumiditySetting.Init(0.f, Grid.Num());
			Planet.Ground.Reset();
			Planet.SeaLevel = 0.f;
			Planet.TreeCover.Reset();
			Planet.Fruit.Reset();
			Planet.FoodStocks.Reset();
			Planet.Zones.Reset();
			Planet.Plantings.Reset();
			// Two passes: what the climate model gives there, then the offsets that bring it to the environment.
			for (int32 Pass = 0; Pass < 2; ++Pass)
			{
				if (!Sim->RestoreSnapshot(Sim->GetLevel(), Planet)) { return false; }
				for (const int32 Cell : Island)
				{
					Planet.TemperatureOffset[Cell] += Place.Temperature - Sim->GetSettledTemperature(Cell);
					Planet.HumiditySetting[Cell] += Place.Humidity - Sim->GetSettledHumidity(Cell);
					Planet.Temperature[Cell] = Place.Temperature;
					Planet.Humidity[Cell] = Place.Humidity;
				}
			}
			// Trees start at their capacity from the climate of the snapshot, then everything settles for two minutes.
			if (!Sim->RestoreSnapshot(Sim->GetLevel(), Planet)) { return false; }
			UEvoSimulationSubsystem::Get(Sim)->SetTimeSpeed(EEvoTimeSpeed::Paused);
			Sim->RunFor(120.f);
			Sim->CaptureSnapshot(Out);
			Out.Species = Start.Species;
			Out.Events = Start.Events;
			Out.NextEventId = Start.NextEventId;
			Out.Research = Start.Research;
			// The founders of the seed, repeated: natural variation of a population, nothing else differs.
			Out.Creatures.Reset();
			TArray<FEvoCreatureSave> Models;
			for (const FEvoCreatureSave& C : Start.Creatures) { if (C.SpeciesId == 0) { Models.Add(C); } }
			if (Models.IsEmpty() || OutLand.IsEmpty()) { return false; }
			FRandomStream Random(Seed * 31 + 7);
			for (int32 I = 0; I < Step->Founders; ++I)
			{
				FEvoCreatureSave C = Models[I % Models.Num()];
				C.Id = I + 1;
				C.ParentId = C.OtherParentId = INDEX_NONE;
				C.Generation = 1;
				C.Cell = OutLand[Random.RandRange(0, OutLand.Num() - 1)];
				C.TargetCell = INDEX_NONE;
				C.Layer = C.TargetLayer = 0;
				C.State = EEvoCreatureState::Idle;
				C.Age *= Random.FRandRange(0.8f, 1.1f);
				C.Offspring = 0;
				Out.Creatures.Add(C);
			}
			Out.NextCreatureId = Step->Founders + 1;
			for (FEvoSpecies& S : Out.Species) { S.TotalBirths = 0; }
			return true;
		}

		void Apply(const FEvoPathVariant& Variant, FEvoGenome& G) const
		{
			for (const TPair<FName, float>& Gene : Variant.Genes)
			{
				const int32 I = Genome->FindGene(Gene.Key);
				if (I == INDEX_NONE) { continue; }
				G.Genes[I] = Gene.Value;
				if (G.Latent[I] >= 0.f) { G.Latent[I] = Gene.Value; }
			}
			for (const TPair<FName, int32>& Module : Variant.Modules) { G.SetModule(Genome->FindModule(Module.Key), Module.Value); }
		}

		/** The step changes the body graph: both arms get one, so that A and B follow the same rules of inheritance. */
		bool UsesBodyGraph() const { return !Step->Background.Appendages.IsEmpty() || !Step->A.Appendages.IsEmpty() || !Step->B.Appendages.IsEmpty(); }

		void AddAppendages(const FEvoPathVariant& Variant, FEvoGenome& G) const
		{
			FEvoBodyGenome& Body = G.BodyGraph;
			for (const FEvoPathAppendage& A : Variant.Appendages)
			{
				FEvoAppendageGene* Existing = nullptr;
				if (A.bChangeExisting)
				{
					for (int32 I = 0; I < Body.NumPairs && !Existing; ++I)
					{
						if (FMath::Abs(EvoBodyGraph::TrunkPosition(Body, Body.Pairs[I]) - A.Position) < 0.1f) { Existing = &Body.Pairs[I]; }
					}
				}
				if (!Existing && Body.NumPairs >= EvoCapAppendagePairs) { break; }
				FEvoAppendageGene& P = Existing ? *Existing : Body.Pairs[Body.NumPairs];
				if (!Existing)
				{
					P = FEvoAppendageGene();
					P.Key = Body.FreePairKey();
					EvoBodyGraph::PlaceOnTrunk(Body, P, A.Position);
					++Body.NumPairs;
				}
				P.Identity = P.Ancestral = A.Identity;
				P.Origin = EEvoAppendageOrigin::Test;
				P.Growth = A.Growth;
				P.Robustness = A.Robustness;
				P.Digits = static_cast<uint8>(FMath::Clamp(A.Digits, 0, EvoCapDigits));
				P.Claw = A.Claw;
				P.Opposition = A.Opposition;
				P.Dexterity = A.Dexterity;
			}
		}

		/** Signature (growth and tip) of the pair standing near a place of the trunk (0 when there is none). */
		float GrowthNear(const FEvoGenome& G, const FEvoPathAppendage& Wanted) const
		{
			FEvoBodyGenome Scratch;
			const FEvoBodyGenome& Body = Genome->ResolveBodyGenome(G, Scratch);
			for (int32 I = 0; I < Body.NumPairs; ++I)
			{
				const FEvoAppendageGene& P = Body.Pairs[I];
				if (P.Identity == Wanted.Identity && FMath::Abs(EvoBodyGraph::TrunkPosition(Body, P) - Wanted.Position) < 0.1f)
				{
					return P.Growth + P.Claw + P.Opposition + P.Dexterity + P.Digits / 5.f;
				}
			}
			return 0.f;
		}

		/** Carries B's version of what the step changes (rather than A's). */
		bool Carries(const FEvoGenome& G) const
		{
			int32 Closer = 0, Checked = 0;
			for (const TPair<FName, float>& Gene : Step->B.Genes)
			{
				const float* A = Step->A.Genes.Find(Gene.Key);
				const int32 I = Genome->FindGene(Gene.Key);
				if (!A || I == INDEX_NONE) { continue; }
				++Checked;
				Closer += FMath::Abs(G.Genes[I] - Gene.Value) < FMath::Abs(G.Genes[I] - *A);
			}
			for (const TPair<FName, int32>& Module : Step->B.Modules)
			{
				++Checked;
				Closer += G.GetModule(Genome->FindModule(Module.Key)) == Module.Value;
			}
			for (const FEvoPathAppendage& Wanted : Step->B.Appendages)
			{
				// A's version of that pair: the same place in A, or none.
				const FEvoPathAppendage* InA = Step->A.Appendages.FindByPredicate([&Wanted](const FEvoPathAppendage& X) { return X.Identity == Wanted.Identity && FMath::Abs(X.Position - Wanted.Position) < 0.1f; });
				const float Growth = GrowthNear(G, Wanted);
				++Checked;
				Closer += FMath::Abs(Growth - Wanted.Signature()) < FMath::Abs(Growth - (InA ? InA->Signature() : 0.f));
			}
			return Checked > 0 && Closer * 2 > Checked;
		}

		FTrial Run(const FEvoSimulationSnapshot& Prepared, const FEvoPathEnvironment& Place, int32 Seed, int32 Replicate, bool bB)
		{
			FTrial T;
			T.Seed = Seed;
			T.Replicate = Replicate;
			T.bB = bB;
			T.Founders = Step->Founders;
			FEvoSimulationSnapshot Arm = Prepared;
			double CostSum = 0.0, EffectSum = 0.0;
			for (FEvoCreatureSave& C : Arm.Creatures)
			{
				Apply(Step->Background, C.Genome);
				Apply(bB ? Step->B : Step->A, C.Genome);
				if (UsesBodyGraph())
				{
					Genome->Sanitize(C.Genome);
					Genome->MaterializeBodyGraph(C.Genome);
					AddAppendages(Step->Background, C.Genome);
					AddAppendages(bB ? Step->B : Step->A, C.Genome);
				}
				Genome->Sanitize(C.Genome);
				// Both arms start with the same share of their own reserve.
				const FEvoPhenotype P = Sim->ComputePhenotype(C.Genome, 0);
				C.Energy = 0.75f * P.MaxEnergy;
				CostSum += P.BaseBurn;
				float Effect = 0.f;
				EvoBody::Read(Step->Effect, *Genome, C.Genome, P, Effect);
				EffectSum += Effect;
			}
			T.Cost = static_cast<float>(CostSum / FMath::Max(1, Arm.Creatures.Num()));
			T.Effect = static_cast<float>(EffectSum / FMath::Max(1, Arm.Creatures.Num()));
			Sim->RestoreSnapshot(Sim->GetLevel(), Arm);
			UEvoSimulationSubsystem::Get(Sim)->SetTimeSpeed(EEvoTimeSpeed::Paused);
			// Same draws in A and B unless the step asks for separate ones (noise of the bench).
			FEvoSimulationLab(*Sim).Reseed(Seed + 1000 * Replicate + (Step->bSeparateDraws && bB ? 500 : 0));
			for (const FEvoCreature& C : Sim->GetCreatures())
			{
				// Nobody may start in a layer it cannot live in.
				if (!Sim->CanOccupy(C, C.Cell, C.Layer)) { UE_LOG(LogEvolution, Warning, TEXT("  path bench: founder %d cannot stand in its layer"), C.Id); }
			}
			if (Place.Hunters > 0) { UEvoDevSubsystem::IntroducePredators(World, Place.Hunters); }
			const int32 Lineage = Sim->GetAllSpecies().IsValidIndex(0) ? Sim->GetAllSpecies()[0].LineageId : 0;
			const int64 StepsBefore = Sim->GetStepCount();
			const double Start = FPlatformTime::Seconds();
			Sim->RunFor(Step->Minutes * 60.f);
			T.Ms = (FPlatformTime::Seconds() - Start) * 1000.0;
			T.Steps = Sim->GetStepCount() - StepsBefore;
			for (const FEvoCreature& C : Sim->GetCreatures())
			{
				if (!C.bAlive || !Sim->GetAllSpecies().IsValidIndex(C.SpeciesId) || Sim->GetAllSpecies()[C.SpeciesId].LineageId != Lineage) { continue; }
				++T.Alive;
				const bool bCarrier = Carries(C.Genome);
				T.Carriers += bCarrier;
				T.Transmitted += bCarrier && C.Generation > 1;
			}
			for (const FEvoSpecies& S : Sim->GetAllSpecies()) { if (S.LineageId == Lineage) { T.Births += S.TotalBirths; } }
			T.Deaths = T.Founders + T.Births - T.Alive;
			T.Checksum = Sim->ComputeStateChecksum();
			T.bSaturated = T.Alive >= Sim->GetConfig()->PathCatalog.LoadSynchronous()->Saturation * Sim->GetCapacity();
			return T;
		}
	};

	/** Applies the settings of an environment and gives the previous values back. */
	static TMap<FString, float> Configure(UEvoSimulationConfig& Config, const TMap<FString, float>& Settings)
	{
		TMap<FString, float> Previous;
		for (const TPair<FString, float>& Setting : Settings)
		{
			float Old = 0.f;
			if (EvoSettings::Read(Config, Setting.Key, Old)) { Previous.Add(Setting.Key, Old); EvoSettings::Write(Config, Setting.Key, Setting.Value); }
		}
		return Previous;
	}

	static FString CsvHeader() { return TEXT("voie,etape,milieu,graine,repetition,bras,version,N0,NT,porteurs,naissances,deces,cout,effet,pas,ms,empreinte\n"); }

	static bool RunStep(UWorld* World, const UEvoPathCatalog& Catalog, const FEvoPath& Path, const FEvoPathStep& Step, int32 FirstSeed, int32 Seeds, int32 Replicates, FString& Summary)
	{
		auto* Sim = UEvoSimulation::Get(World);
		if (!Step.Waiting.IsEmpty())
		{
			UE_LOG(LogEvolution, Display, TEXT("evo.TestPath %s/%s: waiting (%s)"), *Path.Id.ToString(), *Step.Id.ToString(), *Step.Waiting);
			Summary += FString::Printf(TEXT("%s,%s,en attente,,,,,,,,,\n"), *Path.Id.ToString(), *Step.Id.ToString());
			return true;
		}
		FBench Bench;
		Bench.World = World;
		Bench.Sim = Sim;
		Bench.Genome = Sim->GetGenomeConfig();
		Bench.Step = &Step;
		Bench.PathId = Path.Id.ToString();
		const FString Revision = FString::Printf(TEXT("v%d"), Catalog.DefaultsVersion);
		FString Csv = CsvHeader();
		bool bExpected = true;
		FString Line;
		for (const bool bTarget : { true, false })
		{
			const FEvoPathEnvironment& Place = bTarget ? Step.Target : Step.Control;
			const TMap<FString, float> Previous = Configure(*Sim->GetConfig(), Place.Settings);
			TArray<TPair<double, double>> PerSeed;
			bool bSaturated = false;
			double Carriers = 0.0, Cost[2] = {}, Effect[2] = {};
			for (int32 K = 0; K < Seeds; ++K)
			{
				const int32 Seed = FirstSeed + 7919 * K;
				FEvoSimulationSnapshot Prepared;
				TArray<int32> Land;
				if (!Bench.Prepare(Seed, Place, Prepared, Land)) { UE_LOG(LogEvolution, Warning, TEXT("  path bench: seed %d could not be prepared"), Seed); continue; }
				double WA = 0.0, WB = 0.0;
				for (int32 R = 0; R < Replicates; ++R)
				{
					for (const bool bB : { false, true })
					{
						FTrial T = Bench.Run(Prepared, Place, Seed, R, bB);
						T.bTarget = bTarget;
						(bB ? WB : WA) += T.W() / Replicates;
						bSaturated |= T.bSaturated;
						Cost[bB] += T.Cost / (Seeds * Replicates);
						Effect[bB] += T.Effect / (Seeds * Replicates);
						if (bB) { Carriers += T.Alive > 0 ? static_cast<double>(T.Carriers) / T.Alive / (Seeds * Replicates) : 0.0; }
						Csv += FString::Printf(TEXT("%s,%s,%s,%d,%d,%s,%s,%d,%d,%d,%d,%d,%.4f,%.4f,%lld,%.1f,%08x\n"), *Bench.PathId, *Step.Id.ToString(), bTarget ? TEXT("cible") : TEXT("temoin"),
							Seed, R + 1, bB ? TEXT("B") : TEXT("A"), *Revision, T.Founders, T.Alive, T.Carriers, T.Births, T.Deaths, T.Cost, T.Effect, T.Steps, T.Ms, T.Checksum);
					}
				}
				PerSeed.Add({ WA, WB });
			}
			Configure(*Sim->GetConfig(), Previous);
			const FEstimate E = Estimate(PerSeed, Catalog.Resamplings, bSaturated, GetTypeHash(Step.Id) ^ (bTarget ? 1u : 2u));
			const EVerdict Verdict = Judge(E, Catalog.NeutralMargin);
			const EEvoPathOutcome Expected = bTarget ? Step.ExpectedTarget : Step.ExpectedControl;
			const bool bMet = Meets(Verdict, Expected);
			const bool bExploratory = E.Seeds < Catalog.MinSeeds;
			bExpected &= bMet;
			UE_LOG(LogEvolution, Display, TEXT("  %s %-28s W(A)=%.3f W(B)=%.3f  s=%+.3f [%+.3f, %+.3f]  %s%s, attendu %s : %s  (porteurs B %.0f %%, coût %.3f -> %.3f, %s %.3f -> %.3f)"),
				bTarget ? TEXT("cible ") : TEXT("témoin"), *Place.Name, E.MeanA, E.MeanB, E.S, E.Low, E.High, VerdictNames[static_cast<int32>(Verdict)], bExploratory ? TEXT(" (exploratoire)") : TEXT(""),
				*StaticEnum<EEvoPathOutcome>()->GetNameStringByValue(static_cast<int64>(Expected)), bMet ? TEXT("conforme") : TEXT("NON CONFORME"),
				100.0 * Carriers, Cost[0], Cost[1], *Step.Effect.ToString(), Effect[0], Effect[1]);
			Line += FString::Printf(TEXT(",%s,%.4f,%.4f,%.4f,%.4f,%.4f,%s,%s"), *Place.Name, E.MeanA, E.MeanB, E.S, E.Low, E.High, VerdictNames[static_cast<int32>(Verdict)], bMet ? TEXT("conforme") : TEXT("non conforme"));
		}
		const FString Folder = FPaths::ProjectSavedDir() / TEXT("Paths");
		FFileHelper::SaveStringToFile(Csv, *(Folder / FString::Printf(TEXT("%s_%s_%d_s%d_r%d.csv"), *Bench.PathId, *Step.Id.ToString(), FirstSeed, Seeds, Replicates)), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
		Summary += FString::Printf(TEXT("%s,%s,%d,%d,%d%s\n"), *Bench.PathId, *Step.Id.ToString(), FirstSeed, Seeds, Replicates, *Line);
		UE_LOG(LogEvolution, Display, TEXT("evo.TestPath %s/%s: %s (%s)"), *Bench.PathId, *Step.Id.ToString(), bExpected ? TEXT("marche conforme à ce qui était attendu") : TEXT("marche NON conforme : revoir le mécanisme et son compromis"), *Step.Title);
		return bExpected;
	}

	/** evo.TestPath <path|all> <step|all> [seed] [replicates] [seeds] */
	static void TestPath(const TArray<FString>& Args, UWorld* World)
	{
		auto* Sim = UEvoSimulation::Get(World);
		const UEvoPathCatalog* Catalog = Sim && Sim->GetConfig() ? Sim->GetConfig()->PathCatalog.LoadSynchronous() : nullptr;
		if (!Catalog || !Sim->GetLevel() || Args.Num() < 2) { UE_LOG(LogEvolution, Display, TEXT("evo.TestPath <path|all> <step|all> [first seed] [replicates] [seeds]: FAILED (no path catalogue or arguments)")); return; }
		const int32 FirstSeed = Args.IsValidIndex(2) ? FCString::Atoi(*Args[2]) : 1000;
		const int32 Replicates = Args.IsValidIndex(3) ? FMath::Max(1, FCString::Atoi(*Args[3])) : 3;
		const int32 Seeds = Args.IsValidIndex(4) ? FMath::Max(1, FCString::Atoi(*Args[4])) : 10;

		// Everything here plays with copies: the game, its journal, its speed and its settings come back as they were.
		FEvoSimulationSnapshot Before;
		Sim->CaptureSnapshot(Before);
		const uint32 BeforeSum = Sim->ComputeStateChecksum();
		const EEvoTimeSpeed Speed = UEvoSimulationSubsystem::Get(Sim)->GetTimeSpeed();
		UEvoJournalSubsystem* Journal = UEvoJournalSubsystem::Get(World);
		const TArray<FEvoJournalEntry> Entries = Journal ? Journal->GetEntries() : TArray<FEvoJournalEntry>();
		Sim->SetExperiment(true);
		FString Summary = TEXT("voie,etape,graine,graines,repetitions,cible,W_A,W_B,s,bas,haut,verdict,attendu,temoin,W_A,W_B,s,bas,haut,verdict,attendu\n");
		int32 Steps = 0, Conform = 0;
		const double Start = FPlatformTime::Seconds();
		for (const FEvoPath& Path : Catalog->Paths)
		{
			if (Args[0] != TEXT("all") && Path.Id != FName(*Args[0])) { continue; }
			for (const FEvoPathStep& Step : Path.Steps)
			{
				if (Args[1] != TEXT("all") && Step.Id != FName(*Args[1])) { continue; }
				const bool bReady = Step.Waiting.IsEmpty();
				const bool bMet = RunStep(World, *Catalog, Path, Step, FirstSeed, Seeds, Replicates, Summary);
				Steps += bReady;
				Conform += bReady && bMet;
			}
		}
		Sim->RestoreSnapshot(Sim->GetLevel(), Before);
		Sim->SetExperiment(false);
		UEvoSimulationSubsystem::Get(Sim)->SetTimeSpeed(Speed);
		if (Journal) { Journal->SetEntries(Entries); }
		const bool bRestored = Sim->ComputeStateChecksum() == BeforeSum;
		FFileHelper::SaveStringToFile(Summary, *(FPaths::ProjectSavedDir() / TEXT("Paths") / FString::Printf(TEXT("summary_%s_%s_%d_s%d_r%d.csv"), *Args[0], *Args[1], FirstSeed, Seeds, Replicates)), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
		UE_LOG(LogEvolution, Display, TEXT("evo.TestPath: %d / %d steps as expected over %d seeds x %d replicates in %.0f s; world %s"), Conform, Steps, Seeds, Replicates, FPlatformTime::Seconds() - Start,
			bRestored ? TEXT("restored") : TEXT("NOT RESTORED"));
	}

	/** The statistics alone, on made-up results whose answer is known. */
	static void TestStats(const TArray<FString>& Args, UWorld* World)
	{
		struct FCase { const TCHAR* Name; TArray<TPair<double, double>> Seeds; EVerdict Expected; };
		auto Make = [](double A, double B, double Spread, int32 Count)
		{
			TArray<TPair<double, double>> Out;
			// Each seed shifts both arms (a richer world), plus a noise of its own in each arm.
			for (int32 I = 0; I < Count; ++I)
			{
				const double World = Spread * ((I * 37 % 11) / 10.0 - 0.5), OwnA = 0.3 * Spread * ((I * 53 % 13) / 12.0 - 0.5), OwnB = 0.3 * Spread * ((I * 29 % 7) / 6.0 - 0.5);
				Out.Add({ A + World + OwnA, B + World + OwnB });
			}
			return Out;
		};
		const FCase Cases[] = {
			{ TEXT("A = B"), Make(1.2, 1.2, 0.0, 10), EVerdict::NotPositive },
			{ TEXT("B 30 % better"), Make(1.0, 1.3, 0.2, 10), EVerdict::Advantage },
			{ TEXT("B 30 % worse"), Make(1.0, 0.7, 0.2, 10), EVerdict::Disadvantage },
			{ TEXT("noisy, no difference"), Make(1.0, 1.0, 1.6, 10), EVerdict::Uncertain },
			{ TEXT("every A extinct"), Make(0.0, 0.5, 0.0, 10), EVerdict::Indeterminate },
			{ TEXT("B 0.3 % better, within"), Make(1.0, 1.003, 0.05, 10), EVerdict::Neutral },
			{ TEXT("B 2 % worse, wide below"), Make(1.0, 0.98, 0.3, 10), EVerdict::NotFavourable } };
		int32 Passed = 0;
		for (const FCase& Case : Cases)
		{
			const FEstimate E = Estimate(Case.Seeds, 4000, false, 7);
			const EVerdict Verdict = Judge(E, 0.02f);
			Passed += Verdict == Case.Expected;
			UE_LOG(LogEvolution, Display, TEXT("  %-22s s=%+.3f [%+.3f, %+.3f] -> %s (expected %s)"), Case.Name, E.S, E.Low, E.High, VerdictNames[static_cast<int32>(Verdict)], VerdictNames[static_cast<int32>(Case.Expected)]);
		}
		const bool bSaturation = Judge(Estimate(Make(1.0, 1.3, 0.2, 10), 400, true, 7), 0.02f) == EVerdict::Saturated;
		UE_LOG(LogEvolution, Display, TEXT("evo.TestPathStats: %s (%d / %d verdicts, saturation %s)"), Passed == UE_ARRAY_COUNT(Cases) && bSaturation ? TEXT("PASSED") : TEXT("FAILED"), Passed, int32(UE_ARRAY_COUNT(Cases)), bSaturation ? TEXT("refused") : TEXT("ACCEPTED"));
	}

	static FAutoConsoleCommandWithWorldAndArgs PathCommand(TEXT("evo.TestPath"), TEXT("evo.TestPath <path|all> <step|all> [first seed] [replicates] [seeds]: each step of a reference path, A against B in its target environment and its control, on whole seeds (CSV in Saved/Paths); the world is restored"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&TestPath));
	static FAutoConsoleCommandWithWorldAndArgs StatsCommand(TEXT("evo.TestPathStats"), TEXT("evo.TestPathStats: the verdicts of the path bench on made-up results whose answer is known"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&TestStats));
}
#endif
