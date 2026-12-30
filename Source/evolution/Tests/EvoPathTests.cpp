// Evolution — the reference paths (DA_PathCatalog): each step of a staircase is an experiment, the trait against what came before it, on the same planets, where
// the pressure acts and where it does not. The verdict is fixed before the results are read. Seeds, repeats and margins are in the catalogue.

#include "Tests/EvoTestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Charter/EvoBodyQuantities.h"
#include "Charter/EvoPathCatalog.h"
#include "Simulation/EvoConfigAccess.h"
#include "Core/EvoSettings.h"
#include "Genetics/EvoBodyGraph.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Simulation/EvoHexGrid.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoSimulationLab.h"
#include "Simulation/EvoSimulationSnapshot.h"

namespace
{
	/** What a trait is worth: s = mean(W_B) / mean(W_A) - 1, W being the survivors per founder, with its 95 % interval. */
	struct FEstimate
	{
		/** Nobody survived without the trait: there is nothing to compare it with. */
		bool bIndeterminate = false;
		/** A trial filled the planet: it proves nothing. */
		bool bSaturated = false;
		float S = 0.f, Low = 0.f, High = 0.f;
		double MeanA = 0., MeanB = 0.;
	};
	enum class EVerdict : uint8 { Advantage, Disadvantage, Neutral, NotPositive, NotFavourable, Uncertain, Indeterminate, Saturated };
	const TCHAR* VerdictNames[] = { TEXT("avantage"), TEXT("désavantage"), TEXT("neutre"), TEXT("neutre ou défavorable"), TEXT("non favorable"), TEXT("à confirmer"), TEXT("indéterminé"), TEXT("saturé") };

	/** Each seed gives the mean of both arms. The interval comes from drawing whole seeds again: the two arms of a planet stay together. */
	FEstimate Estimate(const TArray<TPair<double, double>>& Seeds, int32 Resamplings, bool bSaturated, uint32 Draw)
	{
		FEstimate Out;
		Out.bSaturated = bSaturated;
		for (const TPair<double, double>& One : Seeds) { Out.MeanA += One.Key / Seeds.Num(); Out.MeanB += One.Value / Seeds.Num(); }
		Out.bIndeterminate = Out.MeanA <= 0.;
		if (Out.bIndeterminate) { return Out; }
		Out.S = static_cast<float>(Out.MeanB / Out.MeanA - 1.);
		FRandomStream Random(static_cast<int32>(Draw));
		TArray<float> Samples;
		for (int32 R = 0; R < Resamplings; ++R)
		{
			double A = 0., B = 0.;
			for (int32 I = 0; I < Seeds.Num(); ++I) { const TPair<double, double>& One = Seeds[Random.RandRange(0, Seeds.Num() - 1)]; A += One.Key; B += One.Value; }
			if (A > 0.) { Samples.Add(static_cast<float>(B / A - 1.)); }
		}
		Samples.Sort();
		Out.bIndeterminate = Samples.IsEmpty();
		if (Out.bIndeterminate) { return Out; }
		Out.Low = Samples[FMath::Clamp(FMath::FloorToInt(0.025f * Samples.Num()), 0, Samples.Num() - 1)];
		Out.High = Samples[FMath::Clamp(FMath::CeilToInt(0.975f * Samples.Num()) - 1, 0, Samples.Num() - 1)];
		return Out;
	}

	/** With a margin of equivalence: nothing is validated by lack of precision. */
	EVerdict Judge(const FEstimate& E, float Margin)
	{
		if (E.bIndeterminate) { return EVerdict::Indeterminate; }
		if (E.bSaturated) { return EVerdict::Saturated; }
		if (E.Low > 0.f) { return EVerdict::Advantage; }
		if (E.High < 0.f) { return EVerdict::Disadvantage; }
		if (E.Low >= -Margin && E.High <= Margin) { return E.S <= 0.f ? EVerdict::NotPositive : EVerdict::Neutral; }
		// No advantage beyond the margin, a disadvantage possible but not shown: enough where neutral or worse is expected, never where neutral is.
		return E.High <= Margin ? EVerdict::NotFavourable : EVerdict::Uncertain;
	}

	bool Meets(EVerdict Verdict, EEvoPathOutcome Expected)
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

	const UEvoPathCatalog* LoadCatalog()
	{
		const UEvoSimulationConfig* Config = UEvoProjectSettings::LoadRequired(UEvoProjectSettings::Get().SimulationConfig);
		return Config ? Config->PathCatalog.LoadSynchronous() : nullptr;
	}

	/** Settings of the simulation changed for an environment, as they were afterwards. */
	struct FScopedSettings
	{
		FScopedSettings(UEvoSimulationConfig& InConfig, const TMap<FString, float>& Settings) : Config(InConfig)
		{
			for (const TPair<FString, float>& One : Settings) { if (float Old = 0.f; EvoSettings::Read(Config, One.Key, Old)) { Before.Add(One.Key, Old); EvoSettings::Write(Config, One.Key, One.Value); } }
		}
		~FScopedSettings() { for (const TPair<FString, float>& One : Before) { EvoSettings::Write(Config, One.Key, One.Value); } }
		UEvoSimulationConfig& Config;
		TMap<FString, float> Before;
	};

	/** One step of a path on one island. */
	class FPathBench
	{
	public:
		FPathBench(FEvoTestGame& InGame, const FEvoPathStep& InStep) : Game(InGame), Sim(InGame.Simulation()), Genes(*Sim.GetGenomeConfig()), Step(InStep) {}

		struct FArm
		{
			int32 Alive = 0, Carriers = 0, Births = 0, Deaths = 0;
			/** Mean of the founders: what the body burns at rest, and the direct effect the step names. */
			double Burn = 0., Effect = 0.;
		};

		/** A round island, the rest of the planet under the sea; its climate brought to the environment, settled for two minutes without animals, then the founders. */
		bool Prepare(int32 Seed, const FEvoPathEnvironment& Place)
		{
			Game.StartAlone(Seed);
			FEvoSimulationSnapshot Start;
			Sim.CaptureSnapshot(Start);
			const FEvoHexGrid& Grid = Sim.GetGrid();
			FEvoSimulationSnapshot Planet = Start;
			Planet.Creatures.Reset();
			Planet.Species.Reset();
			Planet.Events.Reset();
			Planet.Life = FEvoLifeRegistry();
			TArray<int32> Island, Land;
			for (int32 Cell = 0; Cell < Grid.Num(); ++Cell)
			{
				const FVector3f P = Grid.GetCellCenter(Cell);
				const bool bIsland = P.X > 0.72f, bLake = bIsland && Place.LakeEvery > 0 && Cell % Place.LakeEvery == 0 && P.X > 0.76f;
				Planet.Altitude[Cell] = !bIsland ? -0.3f : bLake ? -0.12f : Place.Altitude + Place.Relief * FMath::Sin(17.f * P.Y) * FMath::Cos(13.f * P.Z);
				Planet.Fertility[Cell] = bIsland ? Place.Fertility : 0.3f;
				Planet.TemperatureOffset[Cell] = 0.f;
				if (bIsland) { Island.Add(Cell); }
				if (bIsland && !bLake) { Land.Add(Cell); }
			}
			Planet.HumiditySetting.Init(0.f, Grid.Num());
			Planet.SeaLevel = 0.f;
			Planet.Ground.Reset();
			Planet.TreeCover.Reset();
			Planet.Fruit.Reset();
			Planet.FoodStocks.Reset();
			Planet.Zones.Reset();
			Planet.Plantings.Reset();
			// Two passes: what the climate gives there, then the offsets that bring it to the environment.
			for (int32 Pass = 0; Pass < 2; ++Pass)
			{
				if (!Sim.RestoreSnapshot(Sim.GetLevel(), Planet)) { return false; }
				for (const int32 Cell : Island)
				{
					Planet.TemperatureOffset[Cell] += Place.Temperature - Sim.GetSettledTemperature(Cell);
					Planet.HumiditySetting[Cell] += Place.Humidity - Sim.GetSettledHumidity(Cell);
					Planet.Temperature[Cell] = Place.Temperature;
					Planet.Humidity[Cell] = Place.Humidity;
				}
			}
			if (!Sim.RestoreSnapshot(Sim.GetLevel(), Planet)) { return false; }
			Sim.RunFor(120.f);
			Sim.CaptureSnapshot(Prepared);
			Prepared.Species = Start.Species;
			Prepared.Events = Start.Events;
			Prepared.NextEventId = Start.NextEventId;
			Prepared.Research = Start.Research;
			// The founders of the seed, repeated: the natural variation of a population, nothing else.
			TArray<FEvoCreatureSave> Models;
			for (const FEvoCreatureSave& C : Start.Creatures) { if (C.SpeciesId == 0) { Models.Add(C); } }
			if (Models.IsEmpty()) { return false; }
			Prepared.Creatures.Reset();
			FRandomStream Random(Seed * 31 + 7);
			for (int32 I = 0; I < Step.Founders; ++I)
			{
				FEvoCreatureSave C = Models[I % Models.Num()];
				C.Id = I + 1;
				C.ParentId = C.OtherParentId = INDEX_NONE;
				C.Generation = 1;
				C.Cell = Land[Random.RandRange(0, Land.Num() - 1)];
				C.TargetCell = INDEX_NONE;
				C.Layer = C.TargetLayer = 0;
				C.State = EEvoCreatureState::Idle;
				C.Age *= Random.FRandRange(0.8f, 1.1f);
				C.Offspring = 0;
				Prepared.Creatures.Add(C);
			}
			Prepared.NextCreatureId = Step.Founders + 1;
			for (FEvoSpecies& S : Prepared.Species) { S.TotalBirths = 0; }
			return true;
		}

		/** The same founders with (B) or without (A) the trait, left alone for the minutes of the step. */
		FArm Run(int32 Draw, const FEvoPathEnvironment& Place, bool bWithTrait)
		{
			FArm Out;
			FEvoSimulationSnapshot World = Prepared;
			const FEvoPathVariant& Variant = bWithTrait ? Step.B : Step.A;
			for (FEvoCreatureSave& C : World.Creatures)
			{
				SetTraits(Step.Background, C.Genome);
				SetTraits(Variant, C.Genome);
				// A step that changes the limbs gives both arms a body graph: they follow the same rules of inheritance.
				if (!Step.Background.Appendages.IsEmpty() || !Step.A.Appendages.IsEmpty() || !Step.B.Appendages.IsEmpty())
				{
					Genes.Sanitize(C.Genome);
					Genes.MaterializeBodyGraph(C.Genome);
					SetLimbs(Step.Background, C.Genome);
					SetLimbs(Variant, C.Genome);
				}
				Genes.Sanitize(C.Genome);
				// Everybody starts with the same share of their own reserve.
				const FEvoPhenotype P = Sim.ComputePhenotype(C.Genome, 0);
				C.Energy = 0.75f * P.MaxEnergy;
				float Effect = 0.f;
				EvoBody::Read(Step.Effect, Genes, C.Genome, P, Effect);
				Out.Burn += P.BaseBurn / Step.Founders;
				Out.Effect += Effect / Step.Founders;
			}
			Sim.RestoreSnapshot(Sim.GetLevel(), World);
			// The same draws in both arms, unless the step shows the noise of the bench itself.
			FEvoSimulationLab(Sim).Reseed(Draw + (Step.bSeparateDraws && bWithTrait ? 500 : 0));
			if (Place.Hunters > 0) { Game.AddHunters(Place.Hunters); }
			const int32 Lineage = Sim.GetAllSpecies()[0].LineageId;
			Sim.RunFor(60.f * Step.Minutes);
			for (const FEvoCreature& C : Sim.GetCreatures())
			{
				if (!C.bAlive || Sim.GetAllSpecies()[C.SpeciesId].LineageId != Lineage) { continue; }
				++Out.Alive;
				Out.Carriers += Carries(C.Genome);
			}
			for (const FEvoSpecies& S : Sim.GetAllSpecies()) { if (S.LineageId == Lineage) { Out.Births += S.TotalBirths; } }
			Out.Deaths = Step.Founders + Out.Births - Out.Alive;
			return Out;
		}

	private:
		void SetTraits(const FEvoPathVariant& Variant, FEvoGenome& G) const
		{
			for (const TPair<FName, float>& One : Variant.Genes)
			{
				const int32 Gene = Genes.FindGene(One.Key);
				if (Gene == INDEX_NONE) { continue; }
				G.Genes[Gene] = One.Value;
				if (G.Latent[Gene] >= 0.f) { G.Latent[Gene] = One.Value; }
			}
			for (const TPair<FName, int32>& One : Variant.Modules) { G.SetModule(Genes.FindModule(One.Key), One.Value); }
		}
		static void SetLimbs(const FEvoPathVariant& Variant, FEvoGenome& G)
		{
			FEvoBodyGenome& Body = G.BodyGraph;
			for (const FEvoPathAppendage& Limb : Variant.Appendages)
			{
				FEvoAppendageGene* Pair = nullptr;
				for (int32 I = 0; Limb.bChangeExisting && I < Body.NumPairs && !Pair; ++I) { if (IsNear(Body, Body.Pairs[I], Limb)) { Pair = &Body.Pairs[I]; } }
				if (!Pair)
				{
					if (Body.NumPairs >= EvoCapAppendagePairs) { break; }
					Pair = &Body.Pairs[Body.NumPairs];
					*Pair = FEvoAppendageGene();
					Pair->Key = Body.FreePairKey();
					EvoBodyGraph::PlaceOnTrunk(Body, *Pair, Limb.Position);
					++Body.NumPairs;
				}
				Pair->Identity = Pair->Ancestral = Limb.Identity;
				Pair->Origin = EEvoAppendageOrigin::Test;
				Pair->Growth = Limb.Growth;
				Pair->Robustness = Limb.Robustness;
				Pair->Digits = static_cast<uint8>(FMath::Clamp(Limb.Digits, 0, EvoCapDigits));
				Pair->Claw = Limb.Claw;
				Pair->Opposition = Limb.Opposition;
				Pair->Dexterity = Limb.Dexterity;
			}
		}
		static bool IsNear(const FEvoBodyGenome& Body, const FEvoAppendageGene& Pair, const FEvoPathAppendage& Limb) { return FMath::Abs(EvoBodyGraph::TrunkPosition(Body, Pair) - Limb.Position) < 0.1f; }

		/** Closer to the trait than to what came before it. */
		bool Carries(const FEvoGenome& G) const
		{
			int32 Closer = 0, Checked = 0;
			for (const TPair<FName, float>& One : Step.B.Genes)
			{
				const float* Before = Step.A.Genes.Find(One.Key);
				const int32 Gene = Genes.FindGene(One.Key);
				if (!Before || Gene == INDEX_NONE) { continue; }
				++Checked;
				Closer += FMath::Abs(G.Genes[Gene] - One.Value) < FMath::Abs(G.Genes[Gene] - *Before);
			}
			for (const TPair<FName, int32>& One : Step.B.Modules) { ++Checked; Closer += G.GetModule(Genes.FindModule(One.Key)) == One.Value; }
			FEvoBodyGenome Scratch;
			const FEvoBodyGenome& Body = Genes.ResolveBodyGenome(G, Scratch);
			for (const FEvoPathAppendage& Limb : Step.B.Appendages)
			{
				const FEvoPathAppendage* Before = Step.A.Appendages.FindByPredicate([&Limb](const FEvoPathAppendage& One) { return One.Identity == Limb.Identity && FMath::Abs(One.Position - Limb.Position) < 0.1f; });
				float Now = 0.f;
				for (int32 I = 0; I < Body.NumPairs; ++I)
				{
					const FEvoAppendageGene& P = Body.Pairs[I];
					if (P.Identity == Limb.Identity && IsNear(Body, P, Limb)) { Now = P.Growth + P.Claw + P.Opposition + P.Dexterity + P.Digits / 5.f; break; }
				}
				++Checked;
				Closer += FMath::Abs(Now - Limb.Signature()) < FMath::Abs(Now - (Before ? Before->Signature() : 0.f));
			}
			return Checked > 0 && Closer * 2 > Checked;
		}

		FEvoTestGame& Game;
		UEvoSimulation& Sim;
		const UEvoGenomeConfig& Genes;
		const FEvoPathStep& Step;
		FEvoSimulationSnapshot Prepared;
	};
}

IMPLEMENT_COMPLEX_AUTOMATION_TEST(FEvoVerdictTest, "Evolution.Rapide.Verdicts", EvoTest::Quick)

namespace
{
	/** Results made up on purpose: every planet moves both arms together, plus a little noise of its own in each. */
	TArray<TPair<double, double>> MakeSeeds(double A, double B, double Spread)
	{
		TArray<TPair<double, double>> Out;
		for (int32 I = 0; I < 10; ++I)
		{
			const double Planet = Spread * ((I * 37 % 11) / 10. - 0.5);
			Out.Add({ A + Planet + 0.3 * Spread * ((I * 53 % 13) / 12. - 0.5), B + Planet + 0.3 * Spread * ((I * 29 % 7) / 6. - 0.5) });
		}
		return Out;
	}
	struct FVerdictCase { const TCHAR* Name; double A, B, Spread; EVerdict Expected; bool bSaturated = false; };
	const FVerdictCase VerdictCases[] = {
		{ TEXT("Deux fois la meme chose"), 1.2, 1.2, 0., EVerdict::NotPositive },
		{ TEXT("Trente pour cent de mieux"), 1., 1.3, 0.2, EVerdict::Advantage },
		{ TEXT("Trente pour cent de moins"), 1., 0.7, 0.2, EVerdict::Disadvantage },
		{ TEXT("Beaucoup de bruit, aucune difference"), 1., 1., 1.6, EVerdict::Uncertain },
		{ TEXT("Personne ne survit sans le caractere"), 0., 0.5, 0., EVerdict::Indeterminate },
		{ TEXT("Trois pour mille de mieux, dans la marge"), 1., 1.003, 0.05, EVerdict::Neutral },
		{ TEXT("Deux pour cent de moins, imprecis"), 1., 0.98, 0.3, EVerdict::NotFavourable },
		{ TEXT("Trente pour cent de mieux sur une planete pleine"), 1., 1.3, 0.2, EVerdict::Saturated, true } };
}

void FEvoVerdictTest::GetTests(TArray<FString>& OutNames, TArray<FString>& OutCommands) const
{
	for (int32 I = 0; I < UE_ARRAY_COUNT(VerdictCases); ++I) { OutNames.Add(VerdictCases[I].Name); OutCommands.Add(FString::FromInt(I)); }
}

bool FEvoVerdictTest::RunTest(const FString& Index)
{
	const FVerdictCase& Case = VerdictCases[FCString::Atoi(*Index)];
	const FEstimate E = Estimate(MakeSeeds(Case.A, Case.B, Case.Spread), 4000, Case.bSaturated, 7);
	TestEqual(FString::Printf(TEXT("Verdict pour s = %+.3f, entre %+.3f et %+.3f"), E.S, E.Low, E.High), FString(VerdictNames[static_cast<int32>(Judge(E, 0.02f))]), FString(VerdictNames[static_cast<int32>(Case.Expected)]));
	return true;
}

/** One test per step of a path. Each trial is written in Saved/Automation/Telemetry/Voies.csv. */
IMPLEMENT_COMPLEX_AUTOMATION_TEST(FEvoPathExperiment, "Evolution.Experiences.Voies", EvoTest::Long)

void FEvoPathExperiment::GetTests(TArray<FString>& OutNames, TArray<FString>& OutCommands) const
{
	const UEvoPathCatalog* Catalog = LoadCatalog();
	if (!Catalog) { return; }
	for (const FEvoPath& Path : Catalog->Paths)
	{
		for (const FEvoPathStep& Step : Path.Steps) { OutNames.Add(FString::Printf(TEXT("%s.%s"), *Path.Id.ToString(), *Step.Id.ToString())); OutCommands.Add(FString::Printf(TEXT("%s %s"), *Path.Id.ToString(), *Step.Id.ToString())); }
	}
}

bool FEvoPathExperiment::RunTest(const FString& Parameters)
{
	FString PathId, StepId;
	Parameters.Split(TEXT(" "), &PathId, &StepId);
	const UEvoPathCatalog* Catalog = LoadCatalog();
	const FEvoPathStep* Step = Catalog ? Catalog->Find(FName(*PathId), FName(*StepId)) : nullptr;
	if (!TestNotNull(TEXT("La marche est dans le catalogue"), Step)) { return false; }
	if (!Step->Waiting.IsEmpty()) { AddInfo(FString::Printf(TEXT("En attente : %s"), *Step->Waiting)); return true; }

	SetTelemetryStorage(TEXT("Voies"));
	const FEvoTestProfile Profile;
	for (const bool bTarget : { true, false })
	{
		const FEvoPathEnvironment& Place = bTarget ? Step->Target : Step->Control;
		FEvoTestGame Game;
		Game.StartAlone(Catalog->FirstSeed);
		const FScopedSettings Settings(*Game.Simulation().GetConfig(), Place.Settings);
		FPathBench Bench(Game, *Step);
		TArray<TPair<double, double>> Seeds;
		double Carriers = 0., Burn[2] = {}, Effect[2] = {};
		bool bSaturated = false;
		const double Weight = 1. / (Catalog->Seeds * Catalog->Repeats);
		for (int32 Index = 0; Index < Catalog->Seeds; ++Index)
		{
			const int32 Seed = Catalog->FirstSeed + 7919 * Index;
			if (!TestTrue(FString::Printf(TEXT("L'île de la graine %d est prête"), Seed), Bench.Prepare(Seed, Place))) { return false; }
			double Survivors[2] = {};
			for (int32 Repeat = 0; Repeat < Catalog->Repeats; ++Repeat)
			{
				for (const bool bWithTrait : { false, true })
				{
					const FPathBench::FArm Arm = Bench.Run(Seed + 1000 * Repeat, Place, bWithTrait);
					Survivors[bWithTrait] += double(Arm.Alive) / Step->Founders / Catalog->Repeats;
					Burn[bWithTrait] += Weight * Arm.Burn;
					Effect[bWithTrait] += Weight * Arm.Effect;
					Carriers += bWithTrait && Arm.Alive > 0 ? Weight * Arm.Carriers / Arm.Alive : 0.;
					bSaturated |= Arm.Alive >= Catalog->Saturation * Game.Simulation().GetCapacity();
					AddTelemetryData({ { TEXT("Vivants"), double(Arm.Alive) }, { TEXT("Porteurs"), double(Arm.Carriers) }, { TEXT("Naissances"), double(Arm.Births) }, { TEXT("Morts"), double(Arm.Deaths) } },
						FString::Printf(TEXT("%s / graine %d / essai %d / %s"), bTarget ? TEXT("milieu") : TEXT("temoin"), Seed, Repeat + 1, bWithTrait ? TEXT("avec") : TEXT("sans")));
				}
			}
			Seeds.Add({ Survivors[0], Survivors[1] });
		}
		const FEstimate E = Estimate(Seeds, Catalog->Resamplings, bSaturated, GetTypeHash(Step->Id) ^ (bTarget ? 1u : 2u));
		const EVerdict Verdict = Judge(E, Catalog->NeutralMargin);
		const EEvoPathOutcome Expected = bTarget ? Step->ExpectedTarget : Step->ExpectedControl;
		const FString Line = FString::Printf(TEXT("%s (%s) : %.3f survivants par fondateur sans, %.3f avec, s = %+.3f entre %+.3f et %+.3f : %s, attendu %s. Porteurs %.0f %%, dépense au repos %.3f puis %.3f, %s %.3f puis %.3f"),
			*Place.Name, bTarget ? TEXT("milieu visé") : TEXT("témoin"), E.MeanA, E.MeanB, E.S, E.Low, E.High, VerdictNames[static_cast<int32>(Verdict)], *UEnum::GetDisplayValueAsText(Expected).ToString(),
			100. * Carriers, Burn[0], Burn[1], *Step->Effect.ToString(), Effect[0], Effect[1]) + (Seeds.Num() < Catalog->MinSeeds ? TEXT(" (exploratoire : trop peu de planètes)") : TEXT(""));
		// What the catalogue expects is a claim about the world, not a rule of the code: broken, it is pointed out.
		if (Meets(Verdict, Expected)) { AddInfo(Line); }
		else { AddWarning(Line); }
	}
	return true;
}

#endif
