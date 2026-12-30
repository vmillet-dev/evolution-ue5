// Evolution — self-test of the body graph (phase 7B-1): legacy bodies unchanged, conversion, segments, continuity of growth,
// roles of the limbs, supports, keys, budgets, inheritance without new draws.

#include "Core/EvoTypes.h"
#include "Simulation/EvoSpeciesArchetype.h"
#include "Genetics/EvoBodyGraph.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationLab.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoLifeTypes.h"
#include "Save/EvoSaveSubsystem.h"
#include "Engine/GameInstance.h"
#include "UObject/Package.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"

#if !UE_BUILD_SHIPPING
namespace EvoBodyGraphTests
{
	/** Fields of the body plan added with the graph: the legacy oracle does not compute them. */
	static bool IsGraphField(const FName Name)
	{
		static const FName Fields[] = { TEXT("ExpressedPairs"), TEXT("PrincipalPairs"), TEXT("FreePairs"), TEXT("Traction"), TEXT("Uprightness"), TEXT("CenterOfMass"), TEXT("Support") };
		for (const FName Field : Fields) { if (Field == Name) { return true; } }
		return false;
	}

	static double ReadNumber(const FProperty* Property, const void* Struct)
	{
		const void* Value = Property->ContainerPtrToValuePtr<void>(Struct);
		if (const FNumericProperty* Numeric = CastField<FNumericProperty>(Property))
		{
			return Numeric->IsFloatingPoint() ? Numeric->GetFloatingPointPropertyValue(Value) : static_cast<double>(Numeric->GetSignedIntPropertyValue(Value));
		}
		if (const FEnumProperty* Enum = CastField<FEnumProperty>(Property))
		{
			return static_cast<double>(Enum->GetUnderlyingProperty()->GetSignedIntPropertyValue(Value));
		}
		return 0.0;
	}

	/** Every legacy field of two plans: exactly equal (Tolerance 0) or within a relative tolerance with an absolute floor. */
	static FString Differs(const FEvoBodyPlan& A, const FEvoBodyPlan& B, double Tolerance, bool bGraphFields = false)
	{
		for (TFieldIterator<FProperty> It(FEvoBodyPlan::StaticStruct()); It; ++It)
		{
			if (!bGraphFields && IsGraphField(It->GetFName())) { continue; }
			const double X = ReadNumber(*It, &A), Y = ReadNumber(*It, &B);
			const bool bSame = Tolerance <= 0.0 ? X == Y : FMath::Abs(X - Y) <= Tolerance * FMath::Max(1e-1, FMath::Max(FMath::Abs(X), FMath::Abs(Y)));
			if (!bSame) { return FString::Printf(TEXT("%s %.9g vs %.9g"), *It->GetName(), X, Y); }
		}
		return FString();
	}

	/** Largest relative change of any legacy effect between two plans (continuity sweeps). */
	static double Jump(const FEvoBodyPlan& A, const FEvoBodyPlan& B, FName& OutField)
	{
		double Worst = 0.0;
		for (TFieldIterator<FProperty> It(FEvoBodyPlan::StaticStruct()); It; ++It)
		{
			if (CastField<FFloatProperty>(*It) == nullptr) { continue; }
			const double X = ReadNumber(*It, &A), Y = ReadNumber(*It, &B);
			const double Change = FMath::Abs(X - Y) / FMath::Max(1.0, FMath::Max(FMath::Abs(X), FMath::Abs(Y)));
			if (Change > Worst) { Worst = Change; OutField = It->GetFName(); }
		}
		return Worst;
	}

	static void Run(const TArray<FString>& Args, UWorld* World)
	{
		const auto* Sim = UEvoSimulation::Get(World);
		const UEvoGenomeConfig* ConfigPtr = Sim ? Sim->GetGenomeConfig() : nullptr;
		if (!ConfigPtr) { UE_LOG(LogEvolution, Display, TEXT("evo.TestBodyGraph: FAILED (no genome config)")); return; }
		const UEvoGenomeConfig& Config = *ConfigPtr;
		const FEvoBodyGraphTuning& Tuning = Config.BodyGraph;
		int32 Failures = 0, Checks = 0;
		auto Check = [&](bool bCondition, const FString& What)
		{
			++Checks;
			if (!bCondition) { ++Failures; UE_LOG(LogEvolution, Warning, TEXT("  body graph: %s"), *What); }
		};
		const int32 Legs = Config.FindModule(Config.LegsModule);
		const FEvoGenome Default = Config.MakeDefaultGenome();
		auto Phenotype = [Sim](const FEvoGenome& G) { return Sim->ComputePhenotype(G, 0); };
		auto WithPairs = [&](FEvoGenome G, int32 Pairs) { if (Legs != INDEX_NONE) { G.SetModule(Legs, Pairs); } return G; };

		// 1. Legacy bodies: the developed plan is the oracle's, bit for bit, the materialised graph changes nothing.
		TArray<FEvoGenome> Legacy;
		Legacy.Add(Default);
		for (int32 A = 0; A < Sim->GetNumArchetypes(); ++A)
		{
			if (const UEvoSpeciesArchetype* Archetype = Sim->GetArchetype(A)) { Legacy.Add(Config.MakeGenome(Archetype->FounderGenes, Archetype->FounderLegPairs)); }
		}
		for (int32 M = 0; M < Config.NumModules(); ++M)
		{
			for (int32 Level = Config.Modules[M].MinLevel; Level <= Config.Modules[M].MaxLevel; ++Level) { FEvoGenome G = Default; G.SetModule(M, Level); Legacy.Add(G); }
		}
		FRandomStream Random(4242);
		for (int32 I = 0; I < 1000; ++I)
		{
			FEvoGenome G = Default;
			const bool bCorner = I % 4 == 0;
			for (int32 Gene = 0; Gene < Config.NumGenes(); ++Gene)
			{
				const FEvoGeneDefinition& Def = Config.Genes[Gene];
				G.Genes[Gene] = bCorner ? (Random.FRand() < 0.5f ? Def.MinValue : Def.MaxValue) : Random.FRandRange(Def.MinValue, Def.MaxValue);
			}
			for (int32 M = 0; M < Config.NumModules(); ++M) { G.SetModule(M, Random.RandRange(Config.Modules[M].MinLevel, Config.Modules[M].MaxLevel)); }
			Legacy.Add(G);
		}
		int32 Identical = 0, Explicit = 0, Reported = 0;
		float LowestSupport = UE_BIG_NUMBER, LowestLoad = 0.f;
		int32 LowestPairs = 0;
		for (const FEvoGenome& G : Legacy)
		{
			const FEvoPhenotype P = Phenotype(G);
			const FString Diff = Differs(P.Body, Config.ComputeOracleBodyPlan(G), 0.0);
			Identical += Diff.IsEmpty();
			if (!Diff.IsEmpty() && Reported++ < 10) { UE_LOG(LogEvolution, Warning, TEXT("  body graph: legacy body with %d pairs differs from the oracle: %s"), Config.GetLegPairs(G), *Diff); }
			Check(P.Developed.bConverted && P.Developed.bCanonical, TEXT("a legacy body is not canonical"));
			if (P.Developed.NumPairs > 0 && P.Developed.Support < LowestSupport)
			{
				LowestSupport = P.Developed.Support;
				LowestLoad = P.Developed.Load;
				LowestPairs = P.Developed.NumPairs;
			}
			FEvoGenome WithGraph = G;
			Config.MaterializeBodyGraph(WithGraph);
			const FEvoPhenotype Q = Phenotype(WithGraph);
			const bool bSame = Differs(P.Body, Q.Body, 0.0, true).IsEmpty() && P.BaseBurn == Q.BaseBurn && P.Speed == Q.Speed && P.BodyMass == Q.BodyMass && P.MoveBurn == Q.MoveBurn && P.Climbing == Q.Climbing;
			Explicit += bSame;
		}
		Check(Identical == Legacy.Num(), FString::Printf(TEXT("%d legacy bodies of %d equal to the oracle"), Identical, Legacy.Num()));
		Check(Explicit == Legacy.Num(), FString::Printf(TEXT("%d legacy bodies of %d unchanged with their graph made explicit"), Explicit, Legacy.Num()));
		Check(LowestSupport >= 1.f, FString::Printf(TEXT("a legacy body is not carried (support %.3f, load %.3f, %d pairs): raise PowerBase or lower MinSupport"), LowestSupport, LowestLoad, LowestPairs));

		// A long legless body on which pairs are grown (the bench's long body of the legs path).
		FEvoGenome Long = WithPairs(Default, 0);
		Long.Set(Config.FindGene(Config.BodyPlan.BodyLengthTrait), 0.7f);
		Long.Set(Config.FindGene(Config.BodyPlan.TailLengthTrait), 0.6f);
		Long.Set(Config.FindGene(Config.BodyPlan.LegLengthTrait), 0.3f);
		auto Grown = [&](FEvoGenome G, float Position, float Growth, float Robustness = 0.5f)
		{
			Config.MaterializeBodyGraph(G);
			FEvoBodyGenome& Body = G.BodyGraph;
			const uint8 Key = Body.FreePairKey();
			FEvoAppendageGene& Pair = Body.Pairs[Body.NumPairs++];
			Pair = FEvoAppendageGene();
			Pair.Key = Key;
			Pair.Identity = Pair.Ancestral = EEvoAppendageIdentity::Leg;
			Pair.Origin = EEvoAppendageOrigin::Test;
			Pair.Growth = Growth;
			Pair.Robustness = Robustness;
			EvoBodyGraph::PlaceOnTrunk(Body, Pair, Position);
			Config.Sanitize(G);
			return G;
		};

		// 2. Splitting a segment at equal total length keeps volume, centre of mass and the plan.
		{
			FEvoGenome G = WithPairs(Default, 2);
			Config.MaterializeBodyGraph(G);
			FEvoGenome Split = G;
			FEvoBodyGenome& Body = Split.BodyGraph;
			const float Places[2] = { EvoBodyGraph::TrunkPosition(Body, Body.Pairs[0]), EvoBodyGraph::TrunkPosition(Body, Body.Pairs[1]) };
			const int32 TrunkIndex = 1;
			for (int32 I = Body.NumSegments; I > TrunkIndex + 1; --I) { Body.Segments[I] = Body.Segments[I - 1]; }
			Body.Segments[TrunkIndex].Weight = 0.4f;
			Body.Segments[TrunkIndex + 1] = Body.Segments[TrunkIndex];
			Body.Segments[TrunkIndex + 1].Key = EvoBodyKeys::Segment(EEvoAxialRegion::Trunk, 1);
			Body.Segments[TrunkIndex + 1].Weight = 0.6f;
			++Body.NumSegments;
			for (int32 I = 0; I < 2; ++I) { EvoBodyGraph::PlaceOnTrunk(Body, Body.Pairs[I], Places[I]); }
			Config.Sanitize(Split);
			const FEvoPhenotype A = Phenotype(G), B = Phenotype(Split);
			Check(B.Developed.NumSegments == A.Developed.NumSegments + 1, TEXT("the split trunk does not have two segments"));
			Check(FMath::IsNearlyEqual(A.Developed.Volume, B.Developed.Volume, 1e-5f * A.Developed.Volume), FString::Printf(TEXT("splitting the trunk changes the volume (%.7f, %.7f)"), A.Developed.Volume, B.Developed.Volume));
			Check(FMath::IsNearlyEqual(A.Developed.CenterOfMass, B.Developed.CenterOfMass, 1e-4f), FString::Printf(TEXT("splitting the trunk moves the centre of mass (%.6f, %.6f)"), A.Developed.CenterOfMass, B.Developed.CenterOfMass));
			Check(Differs(A.Body, B.Body, 1e-5, true).IsEmpty(), FString::Printf(TEXT("splitting the trunk changes the plan: %s"), *Differs(A.Body, B.Body, 1e-5, true)));
			Check(B.Developed.Pairs[0].Key == A.Developed.Pairs[0].Key && B.Developed.Pairs[1].Key == A.Developed.Pairs[1].Key, TEXT("splitting the trunk renumbers the pairs"));
		}

		// 3. Continuity of growth: nothing at 0, then no jump from a bud to an adult pair, front or pelvis.
		{
			const FEvoPhenotype Legless = Phenotype(Long);
			const FEvoPhenotype Zero = Phenotype(Grown(Long, 0.34f, 0.f));
			Check(Differs(Legless.Body, Zero.Body, 1e-6).IsEmpty(), FString::Printf(TEXT("a pair at growth 0 changes the body: %s"), *Differs(Legless.Body, Zero.Body, 1e-6)));
			const FEvoPhenotype E1 = Phenotype(Grown(Long, 0.34f, 1e-3f)), E2 = Phenotype(Grown(Long, 0.34f, 2e-3f));
			FName Field;
			Check(Jump(Zero.Body, E1.Body, Field) < 1e-2 && Jump(E1.Body, E2.Body, Field) < 1e-2, FString::Printf(TEXT("growth 0, e, 2e jumps (%s)"), *Field.ToString()));
			for (const float Position : { 0.34f, Tuning.PelvisPosition })
			{
				FEvoBodyPlan Previous = Zero.Body;
				double Worst = 0.0;
				FName WorstField;
				for (int32 Step = 1; Step <= 200; ++Step)
				{
					const FEvoBodyPlan Next = Phenotype(Grown(Long, Position, Step / 200.f)).Body;
					FName F;
					const double J = Jump(Previous, Next, F);
					if (J > Worst) { Worst = J; WorstField = F; }
					Previous = Next;
				}
				Check(Worst < 0.05, FString::Printf(TEXT("growth at %.2f jumps by %.3f in %s between two steps of 0.005"), Position, Worst, *WorstField.ToString()));
			}
		}

		// 4. Roles: a bud pushes without bearing, a small pair alone does not lift the trunk, an adult pair does.
		{
			const FEvoPhenotype None = Phenotype(Long);
			const FEvoPhenotype Bud = Phenotype(Grown(Long, 0.34f, 0.15f));
			const FEvoDevelopedPair& BudPair = Bud.Developed.Pairs[0];
			Check(Bud.Developed.NumPairs == 1 && BudPair.Role == EEvoLimbRole::Auxiliary && BudPair.Bearing == 0.f, TEXT("a bud is not an auxiliary limb"));
			Check(Bud.Body.Traction > 0.f && Bud.Body.LegPairs == 0 && Bud.Body.PrincipalPairs == 0.f, FString::Printf(TEXT("a bud gives no traction or lifts the body (traction %.3f)"), Bud.Body.Traction));
			Check(Bud.Body.Grip > None.Body.Grip && Bud.Body.BurrowGait > None.Body.BurrowGait, TEXT("a bud gives no grip or digging"));
			Check(Bud.BaseBurn > None.BaseBurn && Bud.BaseBurn - None.BaseBurn < 0.05f * (Phenotype(WithPairs(Long, 1)).BaseBurn - None.BaseBurn), TEXT("a bud pays nothing, or as much as an adult leg"));
			Check(Bud.Body.MoveCost > None.Body.MoveCost, TEXT("a bud does not drag"));
			const FEvoPhenotype Small = Phenotype(Grown(Long, Tuning.PelvisPosition, 0.3f));
			Check(Small.Body.LegPairs == 0 && Small.Body.PrincipalPairs < 0.01f && Small.Body.HipHeight < 0.05f, FString::Printf(TEXT("a small pair alone lifts the trunk (bearing %.3f)"), Small.Body.PrincipalPairs));
			const FEvoPhenotype Adult = Phenotype(Grown(Long, Tuning.PelvisPosition, 1.f));
			Check(Adult.Body.LegPairs == 1 && Adult.Body.Uprightness == 1.f, TEXT("an adult pair at the pelvis does not stand upright"));
			Check(Differs(Adult.Body, Phenotype(WithPairs(Long, 1)).Body, 1e-5).IsEmpty(), FString::Printf(TEXT("a grown pair at the pelvis is not the legacy biped: %s"), *Differs(Adult.Body, Phenotype(WithPairs(Long, 1)).Body, 1e-5)));
			const FEvoPhenotype Front = Phenotype(Grown(Long, 0.34f, 1.f));
			Check(Front.Body.LegPairs == 1 && Front.Body.Uprightness < 0.5f && Front.Body.HeadHeight < Adult.Body.HeadHeight && Front.Body.GroundGait < Adult.Body.GroundGait,
				FString::Printf(TEXT("one pair at the front rears up like a biped (upright %.2f)"), Front.Body.Uprightness));
			// The same slender limbs carry a light, muscular body better than a heavy, weak one.
			FEvoGenome Heavy = Long, Light = Long;
			Heavy.Set(Config.FindGene(FName(TEXT("Size"))), 1.f);
			Heavy.Set(Config.FindGene(FName(TEXT("Speed"))), 0.f);
			Light.Set(Config.FindGene(FName(TEXT("Size"))), 0.f);
			Light.Set(Config.FindGene(FName(TEXT("Speed"))), 1.f);
			const FEvoPhenotype Sags = Phenotype(Grown(Heavy, Tuning.PelvisPosition, 1.f, 0.2f)), Holds = Phenotype(Grown(Light, Tuning.PelvisPosition, 1.f, 0.2f));
			Check(Sags.Body.Support < 1.f && Sags.Body.Support < Holds.Body.Support && Sags.Body.PrincipalPairs < Holds.Body.PrincipalPairs,
				FString::Printf(TEXT("slender limbs carry a heavy body as well as a light one (support %.2f / %.2f, bearing %.2f / %.2f)"), Sags.Body.Support, Holds.Body.Support, Sags.Body.PrincipalPairs, Holds.Body.PrincipalPairs));
		}

		// 5. Removing a support: the key stays, the pair sleeps, the body stands on what is left.
		{
			FEvoGenome G = WithPairs(Default, 2);
			Config.MaterializeBodyGraph(G);
			const uint8 FrontKey = G.BodyGraph.Pairs[0].Key;
			G.BodyGraph.Pairs[1].Identity = EEvoAppendageIdentity::None;
			Config.Sanitize(G);
			const FEvoPhenotype P = Phenotype(G);
			Check(P.Developed.DormantPairs == 1 && G.BodyGraph.Pairs[1].IsDormant() && G.BodyGraph.Pairs[0].Key == FrontKey, TEXT("the lost pair is not kept dormant under its key"));
			Check(P.Body.LegPairs == 1 && P.Body.Uprightness < 1.f && G.GetModule(Legs) == 1, TEXT("losing the rear pair does not leave a body on its front pair"));
			Check(G.BodyGraph.FreePairKey() == 3, TEXT("a dormant key is given again"));
		}

		// 6. Five to eight pairs: the graph keeps them, the module saturates at its range.
		{
			FEvoGenome G = WithPairs(Default, 0);
			G.Set(Config.FindGene(Config.BodyPlan.BodyLengthTrait), 1.f);
			G.BodyGraph = EvoBodyGraph::MakeLegacy(Tuning, 8, true, false);
			Config.Sanitize(G);
			const FEvoPhenotype P = Phenotype(G);
			Check(P.Body.ExpressedPairs == 8 && P.Body.LegPairs == 8 && P.Body.PrincipalPairs == 8.f, FString::Printf(TEXT("eight pairs develop into %d expressed, %d legs"), P.Body.ExpressedPairs, P.Body.LegPairs));
			Check(G.GetModule(Legs) == Config.Modules[Legs].MaxLevel, TEXT("the Legs module is not saturated at its range"));
			Check(G.BodyGraph.FreePairKey() == 9, TEXT("the first free key after eight pairs is not 9"));
			FEvoGenome Over = G;
			Over.BodyGraph.NumPairs = 200;
			Config.Sanitize(Over);
			Check(Over.BodyGraph.NumPairs <= FMath::Min(Config.Complexity.MaxAppendagePairs, EvoCapAppendagePairs), TEXT("more pairs than the budget survive"));
		}

		// 7. Damaged data is repaired: no trunk, duplicate keys, values out of range.
		{
			FEvoGenome G = WithPairs(Default, 2);
			Config.MaterializeBodyGraph(G);
			FEvoBodyGenome& Body = G.BodyGraph;
			Body.Segments[1].Region = EEvoAxialRegion::Tail;
			Body.Pairs[1].Key = Body.Pairs[0].Key;
			Body.Pairs[0].Growth = std::numeric_limits<float>::quiet_NaN();
			Body.Pairs[0].Position = 7.f;
			Config.Sanitize(G);
			Check(G.BodyGraph.CountRegion(EEvoAxialRegion::Trunk) == 1 && G.BodyGraph.NumPairs == 1 && FMath::IsFinite(G.BodyGraph.Pairs[0].Growth) && G.BodyGraph.Pairs[0].Position <= 1.f,
				TEXT("a damaged graph is not repaired"));
			const FEvoPhenotype P = Phenotype(G);
			Check(FMath::IsFinite(P.BaseBurn) && FMath::IsFinite(P.Body.MassScale) && FMath::IsFinite(P.Developed.CenterOfMass), TEXT("a repaired graph develops into non-finite numbers"));
		}

		// 8. Inheritance: no graph, no new draw; a graph is inherited whole and the Legs draw does not touch it.
		{
			FRandomStream R1(77), R2(77);
			const FEvoGenome A = WithPairs(Default, 2), B = WithPairs(Default, 1);
			const FEvoGenome Child = Config.Recombine(A, B, R1);
			Config.Recombine(A, B, R2);
			Check(!Child.BodyGraph.IsPresent() && R1.GetCurrentSeed() == R2.GetCurrentSeed(), TEXT("a cross without graphs gets one"));
			FEvoGenome WithBud = Grown(Long, 0.34f, 0.15f);
			int32 Projected = 0;
			FRandomStream R3(91);
			for (int32 I = 0; I < 2000; ++I)
			{
				const FEvoGenome Mutant = Config.Mutate(WithBud, R3, 30.f);
				FEvoGenome Synced = Mutant;
				Config.SyncBodyProjection(Synced);
				Projected += Synced.GetModule(Legs) == Mutant.GetModule(Legs);
			}
			Check(Projected == 2000, FString::Printf(TEXT("mutations left the Legs module off its projection (%d of 2000)"), Projected));
			// Homologous pairs by key: a bud only one parent carries reaches about half of the young, provenance marked.
			FEvoGenome Plain = Long;
			Config.MaterializeBodyGraph(Plain);
			int32 WithIt = 0, Marked = 0, Crosses = 4000;
			FRandomStream R4(5);
			for (int32 I = 0; I < Crosses; ++I)
			{
				FEvoGeneOrigins Origins;
				const FEvoGenome Young = Config.Recombine(I % 2 ? WithBud : Plain, I % 2 ? Plain : WithBud, R4, &Origins);
				const int32 Bud = Young.BodyGraph.FindPair(WithBud.BodyGraph.Pairs[0].Key);
				WithIt += Bud != INDEX_NONE;
				// The bud comes from the parent that has it: the father in the even crosses.
				Marked += Bud != INDEX_NONE && ((Origins.PairsFather >> Bud) & 1) == (I % 2 == 0 ? 1 : 0);
			}
			Check(WithIt > Crosses * 0.45f && WithIt < Crosses * 0.55f && Marked == WithIt, FString::Printf(TEXT("a bud of one parent reaches %d young of %d (%d with the right parent)"), WithIt, Crosses, Marked));
		}

		// 10. Structural mutations, class by class, on copies of the settings.
		{
			auto Only = [&](TFunctionRef<void(FEvoBodyGraphTuning&)> Set)
			{
				UEvoGenomeConfig* Copy = DuplicateObject<UEvoGenomeConfig>(&Config, GetTransientPackage());
				FEvoBodyGraphTuning& T = Copy->BodyGraph;
				T.BudChance = T.GrowthChance = T.RobustnessChance = T.PositionChance = T.LossChance = T.WakeChance = T.DuplicationChance = T.DeletionChance = T.IdentityChance = 0.f;
				T.TipChance = T.DigitChance = 0.f;
				Set(T);
				for (FEvoGeneDefinition& Gene : Copy->Genes) { Gene.MutationSigma = 0.f; }
				return Copy;
			};
			const FEvoGenome Quadruped = WithPairs(Default, 2);
			FRandomStream R(11);
			// Buds appear small, never as an adult limb, with their carrier to be named by the birth.
			int32 Buds = 0, Adults = 0;
			FRandomStream RB(13);
			for (int32 I = 0; I < 20000; ++I)
			{
				const FEvoGenome Mutant = Config.Mutate(WithPairs(Long, 0), RB, 1.f);
				for (int32 P = 0; P < Mutant.BodyGraph.NumPairs; ++P)
				{
					const FEvoAppendageGene& Pair = Mutant.BodyGraph.Pairs[P];
					Buds += Pair.Origin == EEvoAppendageOrigin::Mutation && Pair.OriginCarrier == EvoBodyThisBirth;
					Adults += Pair.Growth > Tuning.BudGrowth + 6.f * Tuning.GrowthSigma;
				}
			}
			Check(Buds > 0 && Adults == 0, FString::Printf(TEXT("%d buds in 20 000 legless births, %d appeared already grown"), Buds, Adults));
			// Loss: every pair falls dormant under its key; the module follows.
			const UEvoGenomeConfig* Losing = Only([](FEvoBodyGraphTuning& T) { T.LossChance = 1.f; });
			const FEvoGenome Lost = Losing->Mutate(Quadruped, R, 1.f);
			Check(Lost.BodyGraph.NumPairs == 2 && Lost.BodyGraph.Pairs[0].IsDormant() && Lost.BodyGraph.Pairs[1].IsDormant() && Lost.GetModule(Legs) == 0
				&& Lost.BodyGraph.Pairs[0].Key == 1 && Lost.BodyGraph.Pairs[1].Key == 2, TEXT("lost pairs are not kept dormant under their keys"));
			// Wake: the ancestral leg comes back as a bud, re-expressed, its carrier to be stamped.
			const UEvoGenomeConfig* Waking = Only([](FEvoBodyGraphTuning& T) { T.WakeChance = 1.f; });
			FEvoGenome Woken = Waking->Mutate(Lost, R, 1.f);
			const FEvoAppendageGene& Back = Woken.BodyGraph.Pairs[0];
			Check(Back.Identity == EEvoAppendageIdentity::Leg && Back.Growth == Tuning.WakeGrowth && Back.Origin == EEvoAppendageOrigin::Reexpressed && Back.OriginCarrier == EvoBodyThisBirth,
				TEXT("a dormant pair does not come back as a re-expressed bud"));
			FEvoGeneOrigins WakeOrigins;
			Waking->MarkMutations(Lost, Woken, WakeOrigins);
			Check(WakeOrigins.PairsReexpressed == 3 && WakeOrigins.PairsMutated == 3, TEXT("the re-expression is not marked"));
			EvoBodyGraph::StampCarrier(Woken.BodyGraph, 42);
			Check(Woken.BodyGraph.Pairs[0].OriginCarrier == 42 && Woken.BodyGraph.Pairs[1].OriginCarrier == 42, TEXT("the carrier of an atavism is not written"));
			// Several generations dormant, inherited silently, then awake.
			FEvoGenome Line = Lost;
			FRandomStream RL(17);
			for (int32 G = 0; G < 10; ++G) { Line = Config.Recombine(Line, Lost, RL); }
			Check(Line.BodyGraph.NumPairs == 2 && Line.BodyGraph.Pairs[0].IsDormant() && Line.BodyGraph.Pairs[0].Ancestral == EEvoAppendageIdentity::Leg, TEXT("dormancy is not handed down over generations"));
			// At the cap, a bud changes nothing.
			const UEvoGenomeConfig* Budding = Only([](FEvoBodyGraphTuning& T) { T.BudChance = 1.f; });
			FEvoGenome Full = Default;
			Full.BodyGraph = EvoBodyGraph::MakeLegacy(Tuning, 8, true, false);
			Check(Budding->Mutate(Full, R, 1.f).BodyGraph.NumPairs == 8 && Budding->Mutate(Quadruped, R, 1.f).BodyGraph.NumPairs == 3, TEXT("buds ignore the cap, or do not appear"));
			// Duplication keeps the body, deletion never takes the last trunk segment.
			const UEvoGenomeConfig* Doubling = Only([](FEvoBodyGraphTuning& T) { T.DuplicationChance = 1.f; });
			const FEvoGenome Doubled = Doubling->Mutate(Quadruped, R, 1.f);
			Check(Doubled.BodyGraph.CountRegion(EEvoAxialRegion::Trunk) == 2 && Differs(Phenotype(Doubled).Body, Phenotype(Quadruped).Body, 1e-5).IsEmpty(),
				FString::Printf(TEXT("a duplicated trunk segment changes the body: %s"), *Differs(Phenotype(Doubled).Body, Phenotype(Quadruped).Body, 1e-5)));
			const UEvoGenomeConfig* Merging = Only([](FEvoBodyGraphTuning& T) { T.DeletionChance = 1.f; });
			Check(Merging->Mutate(Doubled, R, 1.f).BodyGraph.CountRegion(EEvoAxialRegion::Trunk) == 1 && !Merging->Mutate(Quadruped, R, 1.f).BodyGraph.IsPresent(),
				TEXT("deletion takes the last trunk segment, or does not merge"));
			// Locks stop every class without changing the draws.
			const UEvoGenomeConfig* Everything = Only([](FEvoBodyGraphTuning& T) { T.BudChance = T.GrowthChance = T.RobustnessChance = T.PositionChance = T.LossChance = T.DuplicationChance = T.DeletionChance = 1.f; });
			FRandomStream Open(23), Shut(23);
			const FEvoGenome Changed = Everything->Mutate(Quadruped, Open, 1.f);
			const FEvoGenome Kept = Everything->Mutate(Quadruped, Shut, 1.f, 0, 0, 0xFFFFFFFFu);
			Check(Changed.BodyGraph.IsPresent() && !Kept.BodyGraph.IsPresent() && Open.GetCurrentSeed() == Shut.GetCurrentSeed(), TEXT("locks change the draws, or do not stop the mutations"));
		}

		// 11. Viability: every legacy body develops; a body whose reserves cannot cover its start does not.
		{
			const UEvoSpeciesArchetype* Archetype = Sim->GetArchetype(0);
			float Lowest = UE_BIG_NUMBER;
			int32 Viable = 0;
			for (const FEvoGenome& G : Legacy)
			{
				float Seconds = 0.f;
				Viable += Config.IsViable(Phenotype(G), &Seconds);
				Lowest = FMath::Min(Lowest, Seconds);
			}
			Check(Viable == Legacy.Num(), FString::Printf(TEXT("%d legacy bodies of %d are viable (lowest reserve %.1f s for a threshold of %.1f s)"), Viable, Legacy.Num(), Lowest, Tuning.MinReserveSeconds));
			UE_LOG(LogEvolution, Display, TEXT("  body graph: lowest reserve of a legacy body %.1f s (viability threshold %.1f s)"), Lowest, Tuning.MinReserveSeconds);
			FEvoPhenotype Starved = Phenotype(Default);
			Starved.BaseBurn = Starved.MaxEnergy / FMath::Max(1.f, 0.5f * Tuning.MinReserveSeconds);
			Check(!Config.IsViable(Starved) && Archetype, TEXT("a body that burns its reserves at once is viable"));
		}

		// 12. In a game: conceptions that do not develop are paid by the parent, leave no carcass, never count as births or deaths of the living.
		{
			auto* MutableSim = const_cast<UEvoSimulation*>(Sim);
			UEvoGenomeConfig& Live = const_cast<UEvoGenomeConfig&>(Config);
			const int32 Seed = Sim->GetSeed();
			const float Threshold = Live.BodyGraph.MinReserveSeconds;
			MutableSim->StartNewGame(Sim->GetLevel(), 8919);
			UEvoSimulationSubsystem::Get(MutableSim)->SetTimeSpeed(EEvoTimeSpeed::Paused);
			MutableSim->RunFor(60.f);
			int32 Before = 0, BirthsBefore = 0;
			for (const FEvoSpecies& S : Sim->GetAllSpecies()) { Before += S.Population; BirthsBefore += S.TotalBirths; }
			Live.BodyGraph.MinReserveSeconds = 1.0e6f;
			MutableSim->RunFor(60.f);
			Live.BodyGraph.MinReserveSeconds = Threshold;
			int32 Failed = 0, After = 0, BirthsAfter = 0, Conceptions = 0;
			for (const FEvoSpecies& S : Sim->GetAllSpecies())
			{
				After += S.Population;
				BirthsAfter += S.TotalBirths;
				Failed += S.DeathsByCause.IsValidIndex(EvoDeath::Development()) ? S.DeathsByCause[EvoDeath::Development()] : 0;
				Conceptions += S.SelectionTally.Conceptions;
			}
			Check(Failed > 0 && BirthsAfter == BirthsBefore && After <= Before,
				FString::Printf(TEXT("non-viable conceptions: %d failed of %d conceived, births %d -> %d, population %d -> %d"), Failed, Conceptions, BirthsBefore, BirthsAfter, Before, After));
			Check(Sim->GetDeathCauseName(EvoDeath::Development()).ToString().Len() > 0, TEXT("the development cause has no name"));
			UE_LOG(LogEvolution, Display, TEXT("  body graph: one minute without viable young: %d conceptions failed, population %d -> %d"), Failed, Before, After);
			MutableSim->StartNewGame(Sim->GetLevel(), Seed);
		}

		// 13. Filiation and save v13: where a bud started, the line it came down, and a world with graphs saved and read back.
		{
			auto* MutableSim = const_cast<UEvoSimulation*>(Sim);
			UEvoGenomeConfig& Live = const_cast<UEvoGenomeConfig&>(Config);
			const int32 Seed = Sim->GetSeed();
			const float BudChance = Live.BodyGraph.BudChance;
			MutableSim->StartNewGame(Sim->GetLevel(), 8919);
			UEvoSimulationSubsystem::Get(MutableSim)->SetTimeSpeed(EEvoTimeSpeed::Paused);
			Live.BodyGraph.BudChance = 0.3f;
			MutableSim->RunFor(240.f);
			Live.BodyGraph.BudChance = BudChance;
			const FEvoLifeRegistry& Life = Sim->GetLifeRegistry();
			int32 BudRecords = 0;
			for (const FEvoBodyChange& Change : Life.BodyChanges) { BudRecords += Change.Kind == EEvoBodyOperation::Bud && Change.Genome.BodyGraph.FindPair(Change.Key) != INDEX_NONE; }
			// A living animal carrying a pair that started in an ancestor: the line from that ancestor down to it.
			int32 Traced = 0, Steps = 0, Broken = 0;
			for (const FEvoCreature& C : Sim->GetCreatures())
			{
				for (int32 P = 0; P < C.Genome.BodyGraph.NumPairs && Traced < 20; ++P)
				{
					const FEvoAppendageGene& Pair = C.Genome.BodyGraph.Pairs[P];
					if (Pair.OriginCarrier < 0 || Pair.OriginCarrier == C.Id) { continue; }
					TArray<int32> Path;
					if (!Sim->TraceBodyPair(C.Id, Pair.Key, Path)) { continue; }
					++Traced;
					Steps += Path.Num();
					Broken += Path.Num() < 2 || Path[0] != Pair.OriginCarrier || Path.Last() != C.Id;
					for (int32 K = 1; K < Path.Num(); ++K)
					{
						const int32 Index = Life.Find(Path[K]);
						Broken += Index == INDEX_NONE || (Life.Mothers[Index] != Path[K - 1] && Life.Fathers[Index] != Path[K - 1]);
					}
				}
			}
			Check(BudRecords > 0 && Traced > 0 && Broken == 0, FString::Printf(TEXT("filiation: %d buds recorded with their genome, %d pairs traced to their carrier (%d steps), %d broken lines"), BudRecords, Traced, Steps, Broken));
			UE_LOG(LogEvolution, Display, TEXT("  body graph: %d changes of structure recorded, %d pairs traced to their carrier in %d steps"), Life.BodyChanges.Num(), Traced, Steps);
			// Eight pairs, one of them dormant, in a living animal: saved, read back, the same world.
			FEvoGenome Wide = Sim->GetCreatures()[0].Genome;
			Wide.BodyGraph = EvoBodyGraph::MakeLegacy(Tuning, 8, true, true);
			Wide.BodyGraph.Pairs[3].Identity = EEvoAppendageIdentity::None;
			Live.Sanitize(Wide);
			const int32 WideId = Sim->GetCreatures()[0].Id;
			FEvoSimulationLab(*MutableSim).SetGenome(WideId, Wide);
			UEvoSaveSubsystem* Saves = World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<UEvoSaveSubsystem>() : nullptr;
			const uint32 Before = Sim->ComputeStateChecksum();
			const int32 Changes = Life.BodyChanges.Num();
			const bool bSaved = Saves && Saves->SaveWorldToSlot(World, TEXT("EvoBodyGraphTest")) && Saves->LoadWorldFromSlot(World, TEXT("EvoBodyGraphTest"));
			// Reading the same save twice gives the same world, and its graphs are the ones saved.
			const uint32 Loaded = Sim->ComputeStateChecksum();
			const bool bAgain = bSaved && Saves->LoadWorldFromSlot(World, TEXT("EvoBodyGraphTest"));
			const FEvoCreature* Back = Sim->FindCreature(WideId);
			Check(bAgain && Sim->ComputeStateChecksum() == Loaded, FString::Printf(TEXT("a world with body graphs does not read back the same (%08x, %08x)"), Loaded, Sim->ComputeStateChecksum()));
			UE_LOG(LogEvolution, Display, TEXT("  body graph: checksum %08x live, %08x after save and load"), Before, Loaded);
			Check(Back && Back->Genome.BodyGraph == Wide.BodyGraph && Back->Phenotype.Body.ExpressedPairs == 7 && Back->Phenotype.Developed.DormantPairs == 1,
				TEXT("eight pairs and a dormant one do not survive a save"));
			Check(Sim->GetLifeRegistry().BodyChanges.Num() == Changes, TEXT("the changes of structure are lost in a save"));
			MutableSim->StartNewGame(Sim->GetLevel(), Seed);
		}

		// 9. Sense slots of the head, for phase 7F.
		{
			const FEvoPhenotype P = Phenotype(Default);
			bool bEye = false, bEar = false, bSnout = false;
			for (int32 I = 0; I < P.Developed.NumAnchors; ++I)
			{
				const FEvoHeadAnchor& A = P.Developed.Anchors[I];
				bEye |= A.Kind == EEvoSenseSlotKind::Eye && A.bPaired;
				bEar |= A.Kind == EEvoSenseSlotKind::Ear;
				bSnout |= A.Kind == EEvoSenseSlotKind::Snout && !A.bPaired;
				Check(A.X > P.Developed.Segments[0].Start, TEXT("a sense slot is not on the head"));
			}
			Check(bEye && bEar && bSnout, TEXT("the head lacks eyes, ears or snout slots"));
		}

		UE_LOG(LogEvolution, Display, TEXT("evo.TestBodyGraph: %s (%d checks, %d failed; %d legacy bodies identical to the oracle, lowest support of a legacy body %.3f; sizeof genome %d, body graph %d, developed body %d, phenotype %d)"),
			Failures == 0 ? TEXT("PASSED") : TEXT("FAILED"), Checks, Failures, Identical, LowestSupport,
			int32(sizeof(FEvoGenome)), int32(sizeof(FEvoBodyGenome)), int32(sizeof(FEvoDevelopedBody)), int32(sizeof(FEvoPhenotype)));
	}

	/** Where the changes of structure started, and the line a pair of a living animal came down. */
	static void Changes(const TArray<FString>& Args, UWorld* World)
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

	static FAutoConsoleCommandWithWorldAndArgs ChangesCommand(TEXT("evo.BodyChanges"), TEXT("evo.BodyChanges [creature]: where the changes of structure of the body graph started; with a creature, the line each of its pairs came down"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Changes));

	static FAutoConsoleCommandWithWorldAndArgs Command(TEXT("evo.TestBodyGraph"), TEXT("evo.TestBodyGraph: legacy bodies equal to the oracle, segments, continuity of growth, roles of the limbs, supports, keys, budgets, inheritance (PASSED / FAILED)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Run));
}
#endif
