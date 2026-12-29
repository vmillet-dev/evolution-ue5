// Evolution — self-test of the hands (phase 7D-1): one limb shared between running, grasping and digging, the cost of a
// hand, the access to fruit and tubers it opens, and the mutation of the tips. PASSED / FAILED in the log.

#include "Core/EvoTypes.h"
#include "Ecology/EvoFoodResource.h"
#include "Genetics/EvoBodyGraph.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoSpeciesArchetype.h"
#include "Simulation/EvoHexGrid.h"
#include "UObject/Package.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"

#if !UE_BUILD_SHIPPING
namespace EvoHandTests
{
	struct FTip
	{
		float Claw = 0.f;
		float Dexterity = 0.f;
		int32 Digits = 0;
		float Opposition = 0.f;
	};

	static const TCHAR* KindName(EEvoFoodAccessKind Kind)
	{
		switch (Kind)
		{
		case EEvoFoodAccessKind::Direct: return TEXT("direct");
		case EEvoFoodAccessKind::Reach: return TEXT("reach");
		case EEvoFoodAccessKind::Extraction: return TEXT("extraction");
		default: return TEXT("none");
		}
	}

	static void Run(const TArray<FString>& Args, UWorld* World)
	{
		UEvoSimulationSubsystem* Sim = World ? World->GetSubsystem<UEvoSimulationSubsystem>() : nullptr;
		const UEvoGenomeConfig* ConfigPtr = Sim ? Sim->GetGenomeConfig() : nullptr;
		if (!ConfigPtr) { UE_LOG(LogEvolution, Display, TEXT("evo.TestHands: FAILED (no genome config)")); return; }
		const UEvoGenomeConfig& Config = *ConfigPtr;
		const FEvoBodyGraphTuning& Tuning = Config.BodyGraph;
		int32 Failures = 0, Checks = 0;
		auto Check = [&](bool bCondition, const FString& What)
		{
			++Checks;
			if (!bCondition) { ++Failures; UE_LOG(LogEvolution, Warning, TEXT("  hands: %s"), *What); }
		};
		auto Phenotype = [Sim](const FEvoGenome& G) { return Sim->ComputePhenotype(G, 0); };
		const int32 Legs = Config.FindModule(Config.LegsModule);
		const FEvoGenome Default = Config.MakeDefaultGenome();

		// Bodies: the default quadruped with its graph, and a biped balanced by its tail with a free pair of arms in front.
		FEvoGenome Quadruped = Default;
		Config.MaterializeBodyGraph(Quadruped);
		auto FrontPair = [](FEvoGenome& G) -> FEvoAppendageGene&
		{
			int32 Best = 0;
			for (int32 I = 1; I < G.BodyGraph.NumPairs; ++I) { if (EvoBodyGraph::TrunkPosition(G.BodyGraph, G.BodyGraph.Pairs[I]) > EvoBodyGraph::TrunkPosition(G.BodyGraph, G.BodyGraph.Pairs[Best])) { Best = I; } }
			return G.BodyGraph.Pairs[Best];
		};
		auto WithTip = [&](FEvoGenome G, const FTip& Tip)
		{
			FEvoAppendageGene& P = FrontPair(G);
			P.Claw = Tip.Claw;
			P.Dexterity = Tip.Dexterity;
			P.Digits = static_cast<uint8>(Tip.Digits);
			P.Opposition = Tip.Opposition;
			return G;
		};
		FEvoGenome Biped = Default;
		if (Legs != INDEX_NONE) { Biped.SetModule(Legs, 1); }
		Biped.Set(Config.FindGene(Config.BodyPlan.TailLengthTrait), 0.85f);
		Config.MaterializeBodyGraph(Biped);
		{
			FEvoBodyGenome& Body = Biped.BodyGraph;
			FEvoAppendageGene& Arm = Body.Pairs[Body.NumPairs];
			Arm = FEvoAppendageGene();
			Arm.Key = Body.FreePairKey();
			Arm.Identity = Arm.Ancestral = EEvoAppendageIdentity::Arm;
			Arm.Origin = EEvoAppendageOrigin::Test;
			Arm.Growth = 0.7f;
			EvoBodyGraph::PlaceOnTrunk(Body, Arm, 0.34f);
			++Body.NumPairs;
		}

		// 1. Plain tips change nothing: a graph of plain paws is the legacy body, bit for bit.
		{
			const FEvoPhenotype A = Phenotype(Default), B = Phenotype(Quadruped);
			Check(A.Speed == B.Speed && A.BaseBurn == B.BaseBurn && A.BodyMass == B.BodyMass && A.Climbing == B.Climbing && B.Body.Grasp == 0.f && B.Body.Dig == 0.f && B.Developed.bCanonical,
				TEXT("plain paws change the legacy quadruped"));
			Check(EvoBodyGraph::DigitYield(Tuning, 0) == FMath::Clamp(Tuning.PawYield, 0.f, 1.f) && FMath::IsNearlyEqual(EvoBodyGraph::DigitYield(Tuning, 5), 1.f, 1e-5f)
				&& EvoBodyGraph::DigitYield(Tuning, 2) - EvoBodyGraph::DigitYield(Tuning, 1) < EvoBodyGraph::DigitYield(Tuning, 1) - EvoBodyGraph::DigitYield(Tuning, 0),
				TEXT("the yield of the digits does not saturate from PawYield to 1"));
		}

		// 2. A bearing forelimb that grasps: support first (little grasp, none on the move), a shorter stride, a cost.
		{
			const FEvoPhenotype Plain = Phenotype(Quadruped);
			const FEvoPhenotype Grasping = Phenotype(WithTip(Quadruped, { 0.f, 0.4f, 0, 0.f }));
			Check(Grasping.Body.Grasp > 0.f && Grasping.Body.CarryGrasp < 0.05f * Grasping.Body.Grasp + 1e-4f, FString::Printf(TEXT("a bearing forelimb grasps %.3f still and %.3f on the move"), Grasping.Body.Grasp, Grasping.Body.CarryGrasp));
			Check(Grasping.Speed < Plain.Speed && Grasping.Body.StrideSpent > 0.f, FString::Printf(TEXT("a grasping forelimb runs as fast (%.3f vs %.3f)"), Grasping.Speed, Plain.Speed));
			Check(Grasping.BaseBurn > Plain.BaseBurn, TEXT("dexterity costs nothing"));
			UE_LOG(LogEvolution, Display, TEXT("  hands: bearing forelimb, dexterity 0.4: grasp %.3f (carry %.3f), speed %.3f -> %.3f, burn %.4f -> %.4f"),
				Grasping.Body.Grasp, Grasping.Body.CarryGrasp, Plain.Speed, Grasping.Speed, Plain.BaseBurn, Grasping.BaseBurn);
		}

		// 3. Free arms: each step of the path adds grasp; a hand is named once it has digits and a thumb.
		float FreeGrasp = 0.f;
		FEvoGenome Hand;
		{
			const FTip Steps[] = { {}, { 0.5f, 0.35f, 0, 0.f }, { 0.5f, 0.35f, 4, 0.f }, { 0.5f, 0.35f, 4, 0.6f }, { 0.5f, 0.8f, 5, 0.9f } };
			const TCHAR* Names[] = { TEXT("plain arm"), TEXT("grasping claw"), TEXT("digits"), TEXT("thumb"), TEXT("dextrous hand") };
			float Previous = -1.f, PreviousBurn = 0.f;
			for (int32 S = 0; S < UE_ARRAY_COUNT(Steps); ++S)
			{
				const FEvoGenome G = WithTip(Biped, Steps[S]);
				const FEvoPhenotype P = Phenotype(G);
				UE_LOG(LogEvolution, Display, TEXT("  hands: %-14s grasp %.3f carry %.3f dig %.3f hands %d, burn %.4f, mass %.3f, climbing %.3f, speed %.3f"),
					Names[S], P.Body.Grasp, P.Body.CarryGrasp, P.Body.Dig, P.Body.Hands, P.BaseBurn, P.BodyMass, P.Climbing, P.Speed);
				Check(S == 0 ? P.Body.Grasp == 0.f : P.Body.Grasp > Previous, FString::Printf(TEXT("%s does not add grasp (%.3f after %.3f)"), Names[S], P.Body.Grasp, Previous));
				Check(S == 0 || P.BaseBurn > PreviousBurn || Steps[S].Dexterity == Steps[S - 1].Dexterity, FString::Printf(TEXT("%s costs nothing"), Names[S]));
				Check(FMath::IsNearlyEqual(P.Body.CarryGrasp, P.Body.Grasp, 1e-4f), TEXT("a free arm does not hold on the move what it holds still"));
				Check((P.Body.Hands > 0) == (Steps[S].Digits >= Tuning.HandDigits && Steps[S].Opposition >= Tuning.HandOpposition), FString::Printf(TEXT("%s is misnamed (%d hands)"), Names[S], P.Body.Hands));
				Previous = P.Body.Grasp;
				PreviousBurn = P.BaseBurn;
				if (S == 3) { FreeGrasp = P.Body.Grasp; Hand = G; }
			}
			// A claw digs, a hand grips the trunks better than the same arm without a tip.
			const FEvoPhenotype Plain = Phenotype(Biped), Clawed = Phenotype(WithTip(Biped, { 0.8f, 0.f, 0, 0.f }));
			Check(Clawed.Body.Dig > 0.f && Clawed.Body.Grasp == 0.f, TEXT("a claw does not dig, or grasps without dexterity"));
			Check(Phenotype(Hand).Body.Grip > Plain.Body.Grip, TEXT("a hand gives no grip on trunks"));
			// The budget of the limb: on a leg, more dexterity leaves less of it to run.
			const FEvoPhenotype Little = Phenotype(WithTip(Quadruped, { 0.f, 0.2f, 0, 0.f })), Much = Phenotype(WithTip(Quadruped, { 0.f, 0.8f, 0, 0.f }));
			Check(Much.Speed < Little.Speed && Much.Body.Grasp > Little.Body.Grasp, TEXT("the budget of a leg is not shared between running and grasping"));
		}

		// 4. Access to food: fruit picked faster and to the last pieces, tubers pulled out of the soil from the ground.
		const int32 Fruit = Sim->FindFood(TEXT("Fruit")), Tubers = Sim->FindFood(TEXT("Tubers"));
		const uint8 Canopy = static_cast<uint8>(EEvoHabitatLayer::Canopy), Ground = static_cast<uint8>(EEvoHabitatLayer::Ground), Burrow = static_cast<uint8>(EEvoHabitatLayer::Burrow);
		if (Fruit != INDEX_NONE)
		{
			const UEvoFoodResource* Food = Sim->GetFood(Fruit);
			Check(Food->ReachRate > 0.f && Food->ReachFloor > 0.f, TEXT("the fruit has no reach (upgrade of the config not applied)"));
			FEvoGenome Eater = Default;
			Eater.Set(Config.FindGene(TEXT("FruitDiet")), 0.8f);
			FEvoGenome HandEater = Hand;
			HandEater.Set(Config.FindGene(TEXT("FruitDiet")), 0.8f);
			FEvoGenome PlainEater = Biped;
			PlainEater.Set(Config.FindGene(TEXT("FruitDiet")), 0.8f);
			FEvoFoodAccess A, B, C;
			const bool bA = Sim->EvaluateFoodAccess(Phenotype(Eater), 0, Fruit, INDEX_NONE, Canopy, A);
			const bool bB = Sim->EvaluateFoodAccess(Phenotype(HandEater), 0, Fruit, INDEX_NONE, Canopy, B);
			const bool bC = Sim->EvaluateFoodAccess(Phenotype(PlainEater), 0, Fruit, INDEX_NONE, Canopy, C);
			// The legacy body eats as it did: its digestion trait, at its own rate, down to the usual floor.
			const FEvoPhenotype EaterBody = Phenotype(Eater);
			const float Trait = EaterBody.GetTrait(Config.FindTrait(Food->DigestionTrait), Food->DefaultDigestion);
			Check(bA && A.Kind == EEvoFoodAccessKind::Direct && A.RateScale == 1.f && A.Handling == 0.f && A.Digestion == Trait && A.Worth == A.DietScale * A.Digestion * Food->EnergyValue
				&& A.Value == Sim->GetFoodValue(EaterBody, 0, Fruit), TEXT("a legacy body does not reach fruit as before"));
			Check(bB && bC && B.Kind == EEvoFoodAccessKind::Reach && B.RateScale > C.RateScale && B.Floor < C.Floor && B.Handling > 0.f,
				FString::Printf(TEXT("a hand does not pick fruit better (%s rate %.2f floor %.2f against %s rate %.2f floor %.2f)"), KindName(B.Kind), B.RateScale, B.Floor, KindName(C.Kind), C.RateScale, C.Floor));
			UE_LOG(LogEvolution, Display, TEXT("  hands: fruit, plain arm %s rate %.2f floor %.2f; hand (grasp %.3f) %s rate %.2f floor %.2f handling %.3f"),
				KindName(C.Kind), C.RateScale, C.Floor, FreeGrasp, KindName(B.Kind), B.RateScale, B.Floor, B.Handling);
		}
		if (Tubers != INDEX_NONE)
		{
			const UEvoFoodResource* Food = Sim->GetFood(Tubers);
			Check(Food->bLimbExtraction && Food->ExtractDigestion > 0.f, TEXT("tubers cannot be pulled out (upgrade of the config not applied)"));
			FEvoFoodAccess Plain, Digger, Burrowed;
			Sim->EvaluateFoodAccess(Phenotype(Quadruped), 0, Tubers, INDEX_NONE, Ground, Plain);
			Check(Plain.Refusal == EEvoFoodRefusal::Strength, TEXT("a body without digging limbs is not refused tubers from the ground for lack of strength"));
			const FEvoGenome Clawed = WithTip(Biped, { 1.f, 0.6f, 4, 0.6f });
			const bool bDig = Sim->EvaluateFoodAccess(Phenotype(Clawed), 0, Tubers, INDEX_NONE, Ground, Digger);
			Check(bDig && Digger.Kind == EEvoFoodAccessKind::Extraction && Digger.RateScale > 0.f && Digger.RateScale <= Food->ExtractRate,
				FString::Printf(TEXT("a digging hand does not pull tubers out (%s, refusal %d)"), KindName(Digger.Kind), static_cast<int32>(Digger.Refusal)));
			// From the burrow, extraction only adds digestion.
			FEvoFoodAccess Below;
			Sim->EvaluateFoodAccess(Phenotype(Clawed), 0, Tubers, INDEX_NONE, Burrow, Burrowed);
			Sim->EvaluateFoodAccess(Phenotype(Biped), 0, Tubers, INDEX_NONE, Burrow, Below);
			Check(Burrowed.Digestion > Below.Digestion, TEXT("digging limbs add no digestion to tubers eaten in a burrow"));
			// The soil decides: where burrows cannot open (poor soil, water), no extraction; elsewhere, the stock does.
			const FEvoPhenotype ClawedBody = Phenotype(Clawed);
			int32 Hard = 0, Soft = 0;
			for (int32 Cell = 0; Cell < Sim->GetGrid().Num(); ++Cell)
			{
				FEvoFoodAccess There;
				const bool bReached = Sim->EvaluateFoodAccess(ClawedBody, 0, Tubers, Cell, Ground, There);
				Hard += !bReached && There.Refusal == EEvoFoodRefusal::Substrate;
				Soft += bReached && There.Kind == EEvoFoodAccessKind::Extraction;
			}
			Check(Hard > 0 && Soft > 0, FString::Printf(TEXT("the soil does not decide the extraction (%d hard cells, %d soft)"), Hard, Soft));
			UE_LOG(LogEvolution, Display, TEXT("  hands: tubers from the ground, digging hand %s rate %.2f digestion %.3f (burrow %.3f against %.3f); hard cell %d, soft cell %d"),
				KindName(Digger.Kind), Digger.RateScale, Digger.Digestion, Burrowed.Digestion, Below.Digestion, Hard, Soft);
		}

		// 5. Mutation of the tips: from their own stream (the reproduction stream ends where it did without them), locked or not.
		{
			UEvoGenomeConfig* Silent = DuplicateObject<UEvoGenomeConfig>(&Config, GetTransientPackage());
			Silent->BodyGraph.TipChance = Silent->BodyGraph.DigitChance = 0.f;
			int32 SameStream = 0, Tipped = 0, MaxDigits = 0, LockedChanges = 0, LockedStream = 0;
			constexpr int32 Births = 4000;
			for (int32 I = 0; I < Births; ++I)
			{
				FRandomStream With(1000 + I), Without(1000 + I), Shut(1000 + I);
				const FEvoGenome A = Config.Mutate(Quadruped, With, 1.f);
				const FEvoGenome B = Silent->Mutate(Quadruped, Without, 1.f);
				const FEvoGenome C = Config.Mutate(Quadruped, Shut, 1.f, 0, 0, 1u << static_cast<int32>(EEvoBodyOperation::Terminal));
				SameStream += With.GetCurrentSeed() == Without.GetCurrentSeed();
				LockedStream += Shut.GetCurrentSeed() == With.GetCurrentSeed();
				bool bTip = false, bLockedTip = false;
				for (int32 P = 0; P < A.BodyGraph.NumPairs; ++P)
				{
					bTip |= !A.BodyGraph.Pairs[P].HasPlainTip();
					MaxDigits = FMath::Max<int32>(MaxDigits, A.BodyGraph.Pairs[P].Digits);
				}
				for (int32 P = 0; P < C.BodyGraph.NumPairs; ++P) { bLockedTip |= !C.BodyGraph.Pairs[P].HasPlainTip(); }
				Tipped += bTip;
				LockedChanges += bLockedTip;
			}
			Check(SameStream == Births && LockedStream == Births, FString::Printf(TEXT("the tips change the reproduction stream (%d and %d births of %d unchanged)"), SameStream, LockedStream, Births));
			Check(Tipped > 0 && LockedChanges == 0 && MaxDigits <= FMath::Min(Config.Complexity.MaxDigits, EvoCapDigits),
				FString::Printf(TEXT("tips mutated in %d births of %d (%d while locked), at most %d digits"), Tipped, Births, LockedChanges, MaxDigits));
			// Inherited and marked as a change of the pair.
			FEvoGeneOrigins Origins;
			const FEvoGenome Tip = WithTip(Quadruped, { 0.f, 0.1f, 0, 0.f });
			Config.MarkMutations(Quadruped, Tip, Origins);
			Check(Origins.PairsMutated != 0, TEXT("a changed tip is not marked as a mutation of its pair"));
			FEvoBodyGenome Wild = Tip.BodyGraph;
			Wild.Pairs[0].Digits = 9;
			Wild.Pairs[0].Opposition = 3.f;
			EvoBodyGraph::Sanitize(Wild, EvoCapAxialSegments, EvoCapAppendagePairs, EvoCapSenseSlots);
			Check(Wild.Pairs[0].Digits <= EvoCapDigits && Wild.Pairs[0].Opposition <= 1.f, TEXT("tips out of range are not clamped"));
		}

		// 6. Wings and fins: surfaces take their share of the limb like a hand; a hand on a wing flies less.
		{
			auto WithSurface = [&](FEvoGenome G, float Vane, float Webbing, float Dexterity)
			{
				FEvoAppendageGene& P = FrontPair(G);
				P.Vane = Vane;
				P.Webbing = Webbing;
				P.Dexterity = Dexterity;
				return G;
			};
			const FEvoPhenotype Plain = Phenotype(Quadruped), Arm = Phenotype(Biped);
			const FEvoPhenotype WalkingWing = Phenotype(WithSurface(Quadruped, 1.f, 0.f, 0.f));
			// The same forelimb, freed from walking: all of it flies.
			FEvoGenome Freed = WithSurface(Quadruped, 1.f, 0.f, 0.f);
			FrontPair(Freed).Identity = FrontPair(Freed).Ancestral = EEvoAppendageIdentity::Arm;
			const FEvoPhenotype FreedWing = Phenotype(Freed);
			const FEvoPhenotype FreeWing = Phenotype(WithSurface(Biped, 1.f, 0.f, 0.f));
			const FEvoPhenotype HandWing = Phenotype(WithSurface(Biped, 1.f, 0.f, 0.6f));
			const FEvoPhenotype Paddle = Phenotype(WithSurface(Quadruped, 0.f, 1.f, 0.f));
			Check(Plain.Body.Lift == 0.f && Plain.Body.Paddle == 0.f && Arm.Body.Lift == 0.f, TEXT("limbs without surfaces lift or paddle"));
			Check(FreedWing.Body.Lift > WalkingWing.Body.Lift && WalkingWing.Body.Lift > 0.f, FString::Printf(TEXT("a free wing does not lift more than the same walking one (%.2f against %.2f)"), FreedWing.Body.Lift, WalkingWing.Body.Lift));
			Check(WalkingWing.Speed < Plain.Speed && WalkingWing.Body.StrideSpent > 0.f, TEXT("a wing on a walking forelimb runs as fast"));
			Check(FreeWing.BaseBurn > Arm.BaseBurn && FreeWing.BodyMass > Arm.BodyMass, TEXT("a wing membrane costs nothing"));
			Check(HandWing.Body.Lift < FreeWing.Body.Lift && HandWing.Body.Grasp > 0.f, TEXT("a hand on a wing does not take its share from flight"));
			Check(FreeWing.Body.WingPairs == 1 && Paddle.Body.FinPairs == 1 && Plain.Body.WingPairs == 0, TEXT("wings and fins are misnamed"));
			Check(Paddle.Body.Paddle > 0.f && Paddle.Body.SwimGait > Plain.Body.SwimGait && Paddle.Speed < Plain.Speed, TEXT("webbing does not trade running for swimming"));
			const bool bFlightRule = Sim->GetConfig()->Adaptations.ContainsByPredicate([](const FEvoAdaptationRule& R) { return R.Ability == EEvoAdaptation::Flight && R.MinLift > 0.f; });
			const bool bSwimRule = Sim->GetConfig()->Adaptations.ContainsByPredicate([](const FEvoAdaptationRule& R) { return R.Ability == EEvoAdaptation::Swimming && R.MinPaddle > 0.f; });
			Check(bFlightRule && bSwimRule, TEXT("no rule lets wings fly or webbing swim (upgrade of the config not applied)"));
			UE_LOG(LogEvolution, Display, TEXT("  wings: the same forelimbs freed lift %.2f"), FreedWing.Body.Lift);
			UE_LOG(LogEvolution, Display, TEXT("  wings: walking forelimbs lift %.2f (speed %.3f -> %.3f), free arms lift %.2f (mass %.3f -> %.3f, burn %.4f -> %.4f), with a hand %.2f (grasp %.3f); webbed forelimbs paddle %.2f, swim gait %.3f -> %.3f, speed %.3f"),
				WalkingWing.Body.Lift, Plain.Speed, WalkingWing.Speed, FreeWing.Body.Lift, Arm.BodyMass, FreeWing.BodyMass, Arm.BaseBurn, FreeWing.BaseBurn, HandWing.Body.Lift, HandWing.Body.Grasp,
				Paddle.Body.Paddle, Plain.Body.SwimGait, Paddle.Body.SwimGait, Paddle.Speed);

			// Mutation of the surfaces: a stream of their own (the reproduction stream and the tips draw as before), locked or not.
			UEvoGenomeConfig* Bare = DuplicateObject<UEvoGenomeConfig>(&Config, GetTransientPackage());
			Bare->BodyGraph.SurfaceChance = 0.f;
			const uint32 SurfaceLocks = (1u << static_cast<int32>(EEvoBodyOperation::Vane)) | (1u << static_cast<int32>(EEvoBodyOperation::Webbing));
			int32 SameStream = 0, SameTips = 0, Surfaced = 0, LockedSurfaces = 0;
			constexpr int32 Births = 4000;
			for (int32 I = 0; I < Births; ++I)
			{
				FRandomStream With(5000 + I), Without(5000 + I), Shut(5000 + I);
				const FEvoGenome A = Config.Mutate(Quadruped, With, 1.f);
				const FEvoGenome B = Bare->Mutate(Quadruped, Without, 1.f);
				const FEvoGenome C = Config.Mutate(Quadruped, Shut, 1.f, 0, 0, SurfaceLocks);
				SameStream += With.GetCurrentSeed() == Without.GetCurrentSeed() && Shut.GetCurrentSeed() == With.GetCurrentSeed();
				bool bTips = A.BodyGraph.NumPairs == B.BodyGraph.NumPairs, bSurface = false, bLocked = false;
				for (int32 P = 0; P < A.BodyGraph.NumPairs && bTips; ++P)
				{
					const FEvoAppendageGene& X = A.BodyGraph.Pairs[P];
					const FEvoAppendageGene& Y = B.BodyGraph.Pairs[P];
					bTips = X.Digits == Y.Digits && X.Claw == Y.Claw && X.Opposition == Y.Opposition && X.Dexterity == Y.Dexterity && X.Growth == Y.Growth;
					bSurface |= X.HasSurface();
				}
				for (int32 P = 0; P < C.BodyGraph.NumPairs; ++P) { bLocked |= C.BodyGraph.Pairs[P].HasSurface(); }
				SameTips += bTips;
				Surfaced += bSurface;
				LockedSurfaces += bLocked;
			}
			Check(SameStream == Births && SameTips == Births, FString::Printf(TEXT("surfaces change the other draws (%d streams and %d tips of %d unchanged)"), SameStream, SameTips, Births));
			Check(Surfaced > 0 && LockedSurfaces == 0, FString::Printf(TEXT("surfaces mutated in %d births of %d (%d while locked)"), Surfaced, Births, LockedSurfaces));
			FEvoGeneOrigins Origins;
			Config.MarkMutations(Quadruped, WithSurface(Quadruped, 0.1f, 0.f, 0.f), Origins);
			Check(Origins.PairsMutated != 0, TEXT("a changed surface is not marked as a mutation of its pair"));
		}

		// 7. Balance from the centre of mass: the legacy biped keeps its formula; arms and heavy hands in front of the feet
		// pull the body forward, a pair moved under the centre of mass steadies it.
		{
			// A biped with the default tail: its balance has no room to spare (the tail-heavy biped above stays at 1).
			FEvoGenome LegacyBiped = Default;
			if (Legs != INDEX_NONE) { LegacyBiped.SetModule(Legs, 1); }
			const FEvoPhenotype Old = Phenotype(LegacyBiped);
			FEvoGenome Own = LegacyBiped;
			Config.MaterializeBodyGraph(Own);
			const FEvoPhenotype Same = Phenotype(Own);
			Check(Same.Developed.BalanceLever == 0.f && Same.Body.Balance == Old.Body.Balance && Same.Speed == Old.Speed, FString::Printf(TEXT("the legacy biped changes with its own graph (lever %.6f)"), Same.Developed.BalanceLever));
			FEvoGenome WithArms = Own;
			{
				FEvoBodyGenome& Body = WithArms.BodyGraph;
				FEvoAppendageGene& Arm = Body.Pairs[Body.NumPairs];
				Arm = FEvoAppendageGene();
				Arm.Key = Body.FreePairKey();
				Arm.Identity = Arm.Ancestral = EEvoAppendageIdentity::Arm;
				Arm.Origin = EEvoAppendageOrigin::Test;
				Arm.Growth = 0.7f;
				EvoBodyGraph::PlaceOnTrunk(Body, Arm, 0.34f);
				++Body.NumPairs;
			}
			const FEvoPhenotype Armed = Phenotype(WithArms), Handed = Phenotype(WithTip(WithArms, { 0.5f, 0.8f, 5, 0.9f }));
			const FEvoPhenotype TailHeavy = Phenotype(Biped);
			Check(Armed.Developed.BalanceLever > 0.f && Armed.Body.Balance < Old.Body.Balance && Armed.Speed < Old.Speed, FString::Printf(TEXT("arms in front do not unbalance the biped (lever %.4f, balance %.3f against %.3f)"), Armed.Developed.BalanceLever, Armed.Body.Balance, Old.Body.Balance));
			Check(Handed.Developed.BalanceLever > Armed.Developed.BalanceLever && Handed.Body.Balance < Armed.Body.Balance, TEXT("a heavier hand does not pull further forward"));
			Check(TailHeavy.Body.Balance == 1.f, TEXT("a long tail does not carry the weight of the arms"));
			FEvoGenome Forward = WithArms;
			for (int32 P = 0; P < Forward.BodyGraph.NumPairs; ++P)
			{
				FEvoAppendageGene& Pair = Forward.BodyGraph.Pairs[P];
				EvoBodyGraph::PlaceOnTrunk(Forward.BodyGraph, Pair, EvoBodyGraph::TrunkPosition(Forward.BodyGraph, Pair) + 0.08f);
			}
			const FEvoPhenotype Moved = Phenotype(Forward);
			Check(Moved.Developed.BalanceLever < Armed.Developed.BalanceLever && Moved.Body.Balance > Armed.Body.Balance, FString::Printf(TEXT("pairs moved under the centre of mass do not steady the body (lever %.4f)"), Moved.Developed.BalanceLever));
			UE_LOG(LogEvolution, Display, TEXT("  balance: biped of default tail %.3f; with arms %.3f (lever %.4f girths, speed %.3f -> %.3f); with hands %.3f (lever %.4f); pairs 0.08 forward %.3f (lever %.4f, upright %.2f); long tail with arms %.3f"),
				Old.Body.Balance, Armed.Body.Balance, Armed.Developed.BalanceLever, Old.Speed, Armed.Speed, Handed.Body.Balance, Handed.Developed.BalanceLever, Moved.Body.Balance, Moved.Developed.BalanceLever, Moved.Body.Uprightness, TailHeavy.Body.Balance);
		}

		UE_LOG(LogEvolution, Display, TEXT("evo.TestHands: %s (%d checks, %d failed)"), Failures == 0 ? TEXT("PASSED") : TEXT("FAILED"), Checks, Failures);
	}

	/** Control runs: the chances of the tip mutations for this session (the asset is not saved). */
	static void TipChance(const TArray<FString>& Args, UWorld* World)
	{
		UEvoSimulationSubsystem* Sim = World ? World->GetSubsystem<UEvoSimulationSubsystem>() : nullptr;
		UEvoGenomeConfig* Config = Sim ? Sim->GetGenomeConfig() : nullptr;
		if (!Config) { return; }
		if (Args.Num() >= 1) { Config->BodyGraph.TipChance = FMath::Clamp(FCString::Atof(*Args[0]), 0.f, 1.f); }
		if (Args.Num() >= 2) { Config->BodyGraph.DigitChance = FMath::Clamp(FCString::Atof(*Args[1]), 0.f, 1.f); }
		UE_LOG(LogEvolution, Display, TEXT("evo.TipChance: tips %.3f, digits %.3f per expressed pair and birth"), Config->BodyGraph.TipChance, Config->BodyGraph.DigitChance);
	}

	static FAutoConsoleCommandWithWorldAndArgs TipChanceCommand(TEXT("evo.TipChance"), TEXT("evo.TipChance [tips] [digits]: chances of the mutations of the limb tips for this session (control runs: 0 0)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&TipChance));

	static FAutoConsoleCommandWithWorldAndArgs Command(TEXT("evo.TestHands"), TEXT("evo.TestHands: limbs shared between running, grasping and digging, costs, access to fruit and tubers, mutation of the tips (PASSED / FAILED)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Run));
}
#endif
