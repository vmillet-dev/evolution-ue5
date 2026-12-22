// Evolution — genome configuration, mutation and stat derivation.

#include "Genetics/EvoGenomeConfig.h"
#include "Simulation/EvoLifeTypes.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Environment/EvoEnvironmentFactor.h"
#include "Algo/Sort.h"

UEvoGenomeConfig::UEvoGenomeConfig()
{
}

void UEvoGenomeConfig::PostLoad()
{
	Super::PostLoad();
	UpgradeModules();
	UpgradeTraits();
	UpgradeDefaults();
	Core.bValid = false;
}

void UEvoGenomeConfig::UpgradeDefaults()
{
	if (DefaultsVersion >= CurrentDefaultsVersion)
	{
		return;
	}
	if (DefaultsVersion < 1)
	{
		// Phase 7E-2: regulation of the body's heat, from ectotherm (0) to endotherm (1). Its upkeep is the thermal response's
		// (FEvoThermalSettings), not a gene cost: the founders' 0.5 burns exactly what bodies burnt before.
		if (FindGene(TEXT("Thermoregulation")) == INDEX_NONE && Genes.Num() < EvoMaxGenes)
		{
			FEvoGeneDefinition& Gene = Genes.AddDefaulted_GetRef();
			Gene.Id = TEXT("Thermoregulation");
			Gene.DisplayName = NSLOCTEXT("EvoGenome", "GeneThermoregulation", "Heat regulation");
			Gene.Description = NSLOCTEXT("EvoGenome", "GeneThermoregulationDesc", "Keeping the body warm: active in the cold and at night, but hungrier. Without it the body is thrifty, and slow in the cold.");
			Gene.UIColor = FLinearColor(0.98f, 0.42f, 0.30f);
			Gene.Category = EEvoGeneCategory::Fundamental;
			Gene.DefaultValue = 0.5f;
			Gene.MutationSigma = 0.05f;
			Gene.EnergyCost = 0.f;
		}
		const bool bTrait = Traits.ContainsByPredicate([](const FEvoTraitDefinition& T) { return T.Id == TEXT("Regulation"); });
		if (!bTrait && Traits.Num() < EvoMaxTraits)
		{
			FEvoTraitDefinition& Trait = Traits.AddDefaulted_GetRef();
			Trait.Id = TEXT("Regulation");
			Trait.DisplayName = NSLOCTEXT("EvoGenome", "TraitRegulation", "Heat regulation");
			Trait.Description = NSLOCTEXT("EvoGenome", "TraitRegulationDesc", "0 cold-blooded, 1 warm-blooded: activity in the cold against the energy it costs.");
			Trait.Base = 0.f;
			FEvoTraitTerm& Term = Trait.Terms.AddDefaulted_GetRef();
			Term.Gene = TEXT("Thermoregulation");
			Term.Weight = 1.f;
		}
	}
	DefaultsVersion = CurrentDefaultsVersion;
	Core.bValid = false;
}

void UEvoGenomeConfig::UpgradeTraits()
{
	if (bTraitsInitialized)
	{
		return;
	}
	bTraitsInitialized = true;
	if (Traits.Num() == 0)
	{
		BuildDefaultTraits();
	}
}

void UEvoGenomeConfig::BuildDefaultTraits()
{
	Traits.Reset();
	// Each default trait reads exactly the gene the formula used to read: the simulation does not change.
	auto Add = [this](FName Id, const TCHAR* FallbackId, const FText& Name, const FText& Description, FName Gene, float Neutral)
	{
		FEvoTraitDefinition& Trait = Traits.AddDefaulted_GetRef();
		Trait.Id = Id.IsNone() ? FName(FallbackId) : Id;
		Trait.DisplayName = Name;
		Trait.Description = Description;
		if (FindGene(Gene) != INDEX_NONE)
		{
			Trait.Base = 0.f;
			FEvoTraitTerm& Term = Trait.Terms.AddDefaulted_GetRef();
			Term.Gene = Gene;
			Term.Weight = 1.f;
		}
		else
		{
			Trait.Base = Neutral;
		}
	};
	Add(BodySizeTrait, TEXT("BodySize"), NSLOCTEXT("EvoGenome", "TraitBodySize", "Body size"),
		NSLOCTEXT("EvoGenome", "TraitBodySizeDesc", "How big the body grows: more energy reserves and priority at food, but slower and hungrier."), SizeGene, 0.5f);
	Add(LocomotionTrait, TEXT("Locomotion"), NSLOCTEXT("EvoGenome", "TraitLocomotion", "Locomotion"),
		NSLOCTEXT("EvoGenome", "TraitLocomotionDesc", "How fast the body moves on the ground."), SpeedGene, 0.5f);
	Add(PerceptionTrait, TEXT("Perception"), NSLOCTEXT("EvoGenome", "TraitPerception", "Perception"),
		NSLOCTEXT("EvoGenome", "TraitPerceptionDesc", "How far the creature notices food, comfort and danger."), VisionGene, 0.5f);
	Add(MetabolicRateTrait, TEXT("MetabolicRate"), NSLOCTEXT("EvoGenome", "TraitMetabolicRate", "Metabolic rate"),
		NSLOCTEXT("EvoGenome", "TraitMetabolicRateDesc", "How fast the body burns energy, grows and ages."), MetabolismGene, 0.5f);
	Add(FecundityTrait, TEXT("Fecundity"), NSLOCTEXT("EvoGenome", "TraitFecundity", "Fecundity"),
		NSLOCTEXT("EvoGenome", "TraitFecundityDesc", "How many young per birth."), FertilityGene, 0.f);
	Add(ArmourTrait, TEXT("Armour"), NSLOCTEXT("EvoGenome", "TraitArmour", "Armour"),
		NSLOCTEXT("EvoGenome", "TraitArmourDesc", "Horns and thick skin against predators."), DefenseGene, 0.f);

	// Canopy (only with its genes): every way of living in the trees has a price.
	auto AddTerm = [](FEvoTraitDefinition& Trait, FName Gene, float Weight)
	{
		FEvoTraitTerm& Term = Trait.Terms.AddDefaulted_GetRef();
		Term.Gene = Gene;
		Term.Weight = Weight;
	};
	if (FindGene(ClimbingGene) != INDEX_NONE)
	{
		FEvoTraitDefinition& Climbing = Traits.AddDefaulted_GetRef();
		Climbing.Id = ClimbingTrait.IsNone() ? FName(TEXT("Climbing")) : ClimbingTrait;
		Climbing.DisplayName = NSLOCTEXT("EvoGenome", "TraitClimbing", "Climbing");
		Climbing.Description = NSLOCTEXT("EvoGenome", "TraitClimbingDesc", "Reaching the canopy and moving from branch to branch; heavy bodies climb badly.");
		Climbing.Base = 0.f;
		AddTerm(Climbing, ClimbingGene, 1.f);
		if (FindGene(SizeGene) != INDEX_NONE)
		{
			AddTerm(Climbing, SizeGene, -0.3f);
		}
		// Long arms and clawed feet: a little slower on the ground.
		if (FEvoTraitDefinition* Locomotion = Traits.FindByPredicate([this](const FEvoTraitDefinition& T) { return T.Id == LocomotionTrait; }))
		{
			AddTerm(*Locomotion, ClimbingGene, -0.25f);
		}
	}
	if (FindGene(FruitDietGene) != INDEX_NONE)
	{
		FEvoTraitDefinition& Fruit = Traits.AddDefaulted_GetRef();
		Fruit.Id = FruitDigestionTrait.IsNone() ? FName(TEXT("FruitDigestion")) : FruitDigestionTrait;
		Fruit.DisplayName = NSLOCTEXT("EvoGenome", "TraitFruitDigestion", "Fruit digestion");
		Fruit.Description = NSLOCTEXT("EvoGenome", "TraitFruitDigestionDesc", "Energy drawn from fruit.");
		Fruit.Base = 0.5f;
		AddTerm(Fruit, FruitDietGene, 0.5f);
		FEvoTraitDefinition& Grass = Traits.AddDefaulted_GetRef();
		Grass.Id = GrassDigestionTrait.IsNone() ? FName(TEXT("GrassDigestion")) : GrassDigestionTrait;
		Grass.DisplayName = NSLOCTEXT("EvoGenome", "TraitGrassDigestion", "Grass digestion");
		Grass.Description = NSLOCTEXT("EvoGenome", "TraitGrassDigestionDesc", "Energy drawn from grass: a gut made for fruit digests it worse.");
		Grass.Base = 1.f;
		AddTerm(Grass, FruitDietGene, -0.4f);
	}
	Core.bValid = false;
}

int32 UEvoGenomeConfig::FindTrait(FName TraitId) const
{
	if (TraitId.IsNone())
	{
		return INDEX_NONE;
	}
	const int32 Count = NumTraits();
	for (int32 Index = 0; Index < Count; ++Index)
	{
		if (Traits[Index].Id == TraitId)
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

float UEvoGenomeConfig::ComputeTrait(const FEvoGenome& Genome, int32 TraitIndex) const
{
	const FCoreIndices& C = GetCore();
	if (!C.Traits.IsValidIndex(TraitIndex))
	{
		return 0.f;
	}
	const FEvoTraitDefinition& Def = Traits[TraitIndex];
	const FResolvedTrait& Resolved = C.Traits[TraitIndex];
	if (Resolved.RequiredModule != INDEX_NONE && Genome.GetModule(Resolved.RequiredModule) <= 0)
	{
		return Def.MinValue;
	}
	float Value = Def.Base;
	for (const FResolvedTerm& Term : Resolved.Terms)
	{
		const float Amount = Term.Gene != INDEX_NONE ? Genome.Genes[Term.Gene] : static_cast<float>(Genome.GetModule(Term.Module));
		Value += Term.Weight * (Term.Threshold > 0.f ? FMath::Max(0.f, Amount - Term.Threshold) : Amount);
	}
	return FMath::Clamp(Value, Def.MinValue, FMath::Max(Def.MinValue, Def.MaxValue));
}

void UEvoGenomeConfig::ComputeTraits(const FEvoGenome& Genome, float* Out) const
{
	for (int32 Index = 0; Index < NumTraits(); ++Index)
	{
		Out[Index] = ComputeTrait(Genome, Index);
	}
}

float UEvoGenomeConfig::GetTraitValue(const FEvoGenome& Genome, FName TraitId) const
{
	return ComputeTrait(Genome, FindTrait(TraitId));
}

float UEvoGenomeConfig::GetBodySize(const FEvoGenome& Genome) const
{
	const int32 Index = GetCore().BodySize;
	return Index != INDEX_NONE ? ComputeTrait(Genome, Index) : 0.5f;
}

void UEvoGenomeConfig::UpgradeModules()
{
	if (bModulesInitialized)
	{
		return;
	}
	bModulesInitialized = true;
	if (Modules.Num() > 0 || FindModule(LegsModule) != INDEX_NONE)
	{
		return;
	}
	// Same rules as the former leg pairs settings: the simulation behaves exactly as before.
	FEvoModuleDefinition& Legs = Modules.AddDefaulted_GetRef();
	Legs.Id = LegsModule.IsNone() ? FName(TEXT("Legs")) : LegsModule;
	Legs.DisplayName = NSLOCTEXT("EvoGenome", "LegsModule", "Legs");
	Legs.Description = NSLOCTEXT("EvoGenome", "LegsModuleDesc", "Pairs of legs: more legs run faster but cost energy.");
	Legs.MinLevel = MinLegPairs;
	Legs.MaxLevel = MaxLegPairs;
	Legs.DefaultLevel = FMath::Clamp(2, MinLegPairs, MaxLegPairs);
	Legs.MutationChance = LegPairMutationChance;
	Legs.EnergyCostPerLevel = LegPairEnergyCost;
}

#if WITH_EDITOR
void UEvoGenomeConfig::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
	Core.bValid = false;
}
#endif

int32 UEvoGenomeConfig::FindGene(FName GeneId) const
{
	if (GeneId.IsNone())
	{
		return INDEX_NONE;
	}
	const int32 Count = NumGenes();
	for (int32 Index = 0; Index < Count; ++Index)
	{
		if (Genes[Index].Id == GeneId)
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

int32 UEvoGenomeConfig::FindModule(FName ModuleId) const
{
	if (ModuleId.IsNone())
	{
		return INDEX_NONE;
	}
	const int32 Count = NumModules();
	for (int32 Index = 0; Index < Count; ++Index)
	{
		if (Modules[Index].Id == ModuleId)
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

int32 UEvoGenomeConfig::GetModuleLevel(const FEvoGenome& Genome, FName ModuleId) const
{
	return Genome.GetModule(FindModule(ModuleId));
}

int32 UEvoGenomeConfig::GetLegPairs(const FEvoGenome& Genome) const
{
	const int32 Legs = GetCore().Legs;
	return Legs != INDEX_NONE ? Genome.GetModule(Legs) : 2;
}

void UEvoGenomeConfig::Sanitize(FEvoGenome& Genome) const
{
	const int32 Legs = GetCore().Legs;
	for (int32 Index = 0; Index < NumModules(); ++Index)
	{
		const FEvoModuleDefinition& Def = Modules[Index];
		const int32 Low = FMath::Clamp(Def.MinLevel, 0, 254);
		const int32 High = FMath::Clamp(Def.MaxLevel, Low, 254);
		uint8& Level = Genome.Modules[Index];
		if (Level == EvoModuleUnset)
		{
			const bool bLegacyLegs = Index == Legs && Genome.LegPairs >= Low && Genome.LegPairs <= High;
			Level = static_cast<uint8>(bLegacyLegs ? Genome.LegPairs : FMath::Clamp(Def.DefaultLevel, Low, High));
		}
		else
		{
			Level = static_cast<uint8>(FMath::Clamp<int32>(Level, Low, High));
		}
	}
	// The legacy field has done its job: back to its default so it is not written again.
	Genome.LegPairs = 2;
	// A body graph within the budgets, and the Legs module as its projection.
	if (Genome.BodyGraph.IsPresent())
	{
		EvoBodyGraph::Sanitize(Genome.BodyGraph, Complexity.MaxAxialSegments, Complexity.MaxAppendagePairs, Complexity.MaxSenseSlots);
		SyncBodyProjection(Genome);
	}
}

TArray<FName> UEvoGenomeConfig::MakeGeneLayout() const
{
	TArray<FName> Layout;
	for (int32 Index = 0; Index < NumGenes(); ++Index)
	{
		Layout.Add(Genes[Index].Id);
	}
	return Layout;
}

TArray<FName> UEvoGenomeConfig::MakeModuleLayout() const
{
	TArray<FName> Layout;
	for (int32 Index = 0; Index < NumModules(); ++Index)
	{
		Layout.Add(Modules[Index].Id);
	}
	return Layout;
}

TArray<FName> UEvoGenomeConfig::GetLegacyGeneLayout(int32 SaveVersion)
{
	// Gene order of the genome config these saves were made with (version 1 had the first six only).
	static const TCHAR* Names[] = { TEXT("Size"), TEXT("Speed"), TEXT("Vision"), TEXT("ColdTolerance"), TEXT("HeatTolerance"),
		TEXT("Metabolism"), TEXT("DroughtTolerance"), TEXT("LungCapacity"), TEXT("Fertility"), TEXT("Defense") };
	const int32 Count = SaveVersion < 2 ? 6 : UE_ARRAY_COUNT(Names);
	TArray<FName> Layout;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		Layout.Add(Names[Index]);
	}
	return Layout;
}

const UEvoGenomeConfig::FCoreIndices& UEvoGenomeConfig::GetCore() const
{
	if (!Core.bValid)
	{
		Core.BodySize = FindTrait(BodySizeTrait);
		Core.Locomotion = FindTrait(LocomotionTrait);
		Core.Perception = FindTrait(PerceptionTrait);
		Core.MetabolicRate = FindTrait(MetabolicRateTrait);
		Core.Fecundity = FindTrait(FecundityTrait);
		Core.Armour = FindTrait(ArmourTrait);
		Core.Climbing = FindTrait(ClimbingTrait);
		Core.Legs = FindModule(LegsModule);
		Core.BodyLength = FindTrait(BodyPlan.BodyLengthTrait);
		Core.NeckLength = FindTrait(BodyPlan.NeckLengthTrait);
		Core.TailLength = FindTrait(BodyPlan.TailLengthTrait);
		Core.LegLength = FindTrait(BodyPlan.LegLengthTrait);
		Core.TailModule = FindModule(BodyPlan.TailModule);
		Core.Antennae = FindModule(AntennaeModule);
		Core.Traits.Reset();
		for (int32 Index = 0; Index < NumTraits(); ++Index)
		{
			FResolvedTrait& Resolved = Core.Traits.AddDefaulted_GetRef();
			Resolved.RequiredModule = FindModule(Traits[Index].RequiredModule);
			for (const FEvoTraitTerm& Term : Traits[Index].Terms)
			{
				FResolvedTerm Out;
				Out.Gene = FindGene(Term.Gene);
				Out.Module = Out.Gene == INDEX_NONE ? FindModule(Term.Module) : INDEX_NONE;
				Out.Weight = Term.Weight;
				Out.Threshold = Term.Threshold;
				if (Out.Gene != INDEX_NONE || Out.Module != INDEX_NONE)
				{
					Resolved.Terms.Add(Out);
				}
			}
		}
		Core.bValid = true;
		// The default genome is the reference body: its relative factors are all 1. Always the legacy formulas (the default
		// genome has no body graph): the reference never depends on the development it serves to measure.
		const FEvoGenome Default = MakeDefaultGenome();
		float DefaultTraits[EvoMaxTraits] = {};
		ComputeTraits(Default, DefaultTraits);
		Core.ReferenceBody = ComputeLegacyBodyPlan(Default, DefaultTraits, Core, FMath::Clamp(GetLegPairs(Default), 0, 8));
		Core.ReferenceSize = Core.BodySize != INDEX_NONE ? DefaultTraits[Core.BodySize] : 0.5f;
	}
	return Core;
}

UEvoGenomeConfig::FAxialLengths UEvoGenomeConfig::ComputeAxialLengths(const FEvoGenome& G, const float* TraitValues, const FCoreIndices& C) const
{
	const FEvoBodyPlanTuning& T = BodyPlan;
	auto Read = [TraitValues](int32 Index, float Missing) { return Index != INDEX_NONE ? FMath::Clamp(TraitValues[Index], 0.f, 1.f) : Missing; };
	auto Range = [](const FVector2D& R, float Alpha) { return FMath::Lerp(static_cast<float>(R.X), static_cast<float>(R.Y), Alpha); };
	const int32 TailLevel = C.TailModule != INDEX_NONE ? G.GetModule(C.TailModule) : 1;
	FAxialLengths L;
	L.LegMiddle = FMath::Max(0.05f, Range(T.LegLength, 0.5f));
	L.Trunk = FMath::Max(0.5f, Range(T.TrunkLength, Read(C.BodyLength, 0.2f)));
	L.Neck = FMath::Max(0.f, Range(T.NeckLength, Read(C.NeckLength, 0.25f)));
	L.Tail = TailLevel > 0 ? FMath::Max(0.f, Range(T.TailLength, Read(C.TailLength, 0.4f)) * (1.f + T.TailGrowthPerLevel * (TailLevel - 1))) : 0.f;
	L.Leg = FMath::Max(0.05f, Range(T.LegLength, Read(C.LegLength, 0.5f)));
	L.Head = T.HeadLength;
	L.Girth = FMath::Pow(L.Trunk, -0.5f * T.ElongationThinning);
	return L;
}

FEvoBodyPlan UEvoGenomeConfig::ComputeLegacyBodyPlan(const FEvoGenome& G, const float* TraitValues, const FCoreIndices& C, int32 InPairs, float LegScale) const
{
	// The phase 6 formulas, unchanged (Docs/PLANS_DU_CORPS.md): the oracle every legacy body must still match.
	const FEvoBodyPlanTuning& T = BodyPlan;
	const FAxialLengths L = ComputeAxialLengths(G, TraitValues, C);
	FEvoBodyPlan B;
	const int32 Pairs = FMath::Clamp(InPairs, 0, 8);
	const bool bBiped = Pairs == 1;
	B.LegPairs = Pairs;
	B.Form = Pairs == 0 ? EEvoBodyForm::Serpentine : Pairs == 1 ? EEvoBodyForm::Biped : Pairs == 2 ? EEvoBodyForm::Quadruped : Pairs == 3 ? EEvoBodyForm::Hexapod : EEvoBodyForm::Octopod;

	// Geometry (girths).
	const float LegMiddle = L.LegMiddle;
	B.TrunkLength = L.Trunk;
	B.NeckLength = L.Neck;
	B.TailLength = L.Tail;
	B.LegLength = Pairs > 0 ? FMath::Max(0.05f, L.Leg * LegScale) : 0.f;
	B.HeadLength = L.Head;
	B.Girth = L.Girth;
	B.HipHeight = B.LegLength;
	const float TrunkRaise = bBiped ? B.TrunkLength * T.BipedTrunkRaise : 0.f;
	B.HeadHeight = B.HipHeight + 0.5f + B.NeckLength * T.NeckRaise + TrunkRaise;
	B.TotalLength = B.TrunkLength + B.NeckLength + B.HeadLength + B.TailLength;

	// Mass: volume of the segments (a long trunk is thinner).
	B.MassScale = T.TrunkVolume * FMath::Pow(B.TrunkLength, 1.f - T.ElongationThinning) + T.HeadVolume * B.HeadLength
		+ T.NeckVolume * B.NeckLength + T.TailVolume * B.TailLength + T.LegVolume * 2.f * Pairs * B.LegLength;

	// Stature, grazing, balance.
	B.Stature = B.HeadHeight;
	const float GrazeGap = FMath::Max(0.f, B.HipHeight + 0.5f * TrunkRaise - (B.NeckLength + T.GrazeAllowance));
	B.GrazeEase = 1.f / (1.f + T.GrazeGapPenalty * GrazeGap);
	B.Balance = bBiped ? FMath::Clamp(T.BipedBalanceBase + T.BipedTailBalance * (B.TailLength - T.BipedNeckWeight * B.NeckLength), 0.5f, 1.f) : 1.f;
	const float TrunkSpan = FMath::Max(0.1f, T.TrunkLength.Y - T.TrunkLength.X);
	const float TailSpan = FMath::Max(0.1f, T.TailLength.Y);
	B.Undulation = FMath::Clamp(T.UndulationTrunk * (B.TrunkLength - T.TrunkLength.X) / TrunkSpan + T.UndulationTail * B.TailLength / TailSpan - T.UndulationPerPair * Pairs, 0.f, 1.f);

	// Locomotion per medium.
	if (Pairs == 0)
	{
		B.GroundGait = FMath::Min(T.CrawlMax, T.CrawlBase + T.CrawlPerLength * (B.TrunkLength - 1.f) + T.CrawlPerTail * B.TailLength);
		B.BurrowGait = T.BurrowLegless + T.BurrowPerLength * (B.TrunkLength - 1.f);
		B.Grip = T.CoilBase + T.CoilPerLength * (B.TrunkLength - 1.f);
		B.MoveCost = T.CrawlMoveCost;
	}
	else
	{
		const float Crowding = FMath::Max(0.f, Pairs * B.LegLength * T.LegRoom / B.TrunkLength - 1.f);
		B.GroundGait = FMath::Pow(B.LegLength / LegMiddle, T.StrideExponent)
			* (bBiped ? 1.f : FMath::Max(0.3f, 1.f - T.ExtraPairSpeedLoss * (Pairs - 2)))
			/ (1.f + T.CrowdingPenalty * Crowding)
			* FMath::Max(0.3f, 1.f - T.TrunkSag * FMath::Max(0.f, B.TrunkLength - T.SagFrom))
			* (1.f - T.BalanceSpeedWeight * (1.f - B.Balance));
		B.BurrowGait = FMath::Max(0.2f, 1.f + T.BurrowPerPair * (Pairs - 2))
			/ (1.f + T.BurrowLegDrag * FMath::Max(0.f, B.LegLength - LegMiddle) + T.BurrowNeckDrag * FMath::Max(0.f, B.NeckLength - 1.f));
		B.Grip = bBiped ? T.BipedGrip : 1.f + T.GripPerPair * (Pairs - 2);
		B.MoveCost = FMath::Max(0.3f, 1.f + T.LegMoveCost * (B.LegLength / LegMiddle - 1.f)) * FMath::Max(0.3f, 1.f + T.PairMoveCost * (Pairs - 2));
	}
	B.SwimGait = FMath::Max(0.3f, 1.f + T.SwimUndulation * B.Undulation - T.SwimLegDrag * Pairs * FMath::Max(0.f, B.LegLength - LegMiddle));
	B.Grip = (B.Grip + T.TailGrip * B.TailLength) * (1.f - T.BalanceGripWeight * (1.f - B.Balance));
	B.LoadPenalty = FMath::Pow(FMath::Sqrt(2.f / FMath::Max(Pairs == 0 ? 2 : Pairs, 1)), T.LoadExponent);
	return B;
}

namespace EvoBodyPlanPrivate
{
	/** Blends every number of two legacy plans (their pair counts are next to each other). */
	static void Blend(FEvoBodyPlan& A, const FEvoBodyPlan& B, float Alpha)
	{
		auto Mix = [Alpha](float& X, float Y) { X = FMath::Lerp(X, Y, Alpha); };
		Mix(A.TrunkLength, B.TrunkLength);
		Mix(A.NeckLength, B.NeckLength);
		Mix(A.TailLength, B.TailLength);
		Mix(A.LegLength, B.LegLength);
		Mix(A.HeadLength, B.HeadLength);
		Mix(A.Girth, B.Girth);
		Mix(A.HipHeight, B.HipHeight);
		Mix(A.HeadHeight, B.HeadHeight);
		Mix(A.TotalLength, B.TotalLength);
		Mix(A.MassScale, B.MassScale);
		Mix(A.Stature, B.Stature);
		Mix(A.GrazeEase, B.GrazeEase);
		Mix(A.Balance, B.Balance);
		Mix(A.GroundGait, B.GroundGait);
		Mix(A.BurrowGait, B.BurrowGait);
		Mix(A.SwimGait, B.SwimGait);
		Mix(A.Grip, B.Grip);
		Mix(A.MoveCost, B.MoveCost);
		Mix(A.LoadPenalty, B.LoadPenalty);
		Mix(A.Undulation, B.Undulation);
	}

	/**
	 * A legacy plan on one pair stands half upright, balanced by its tail. With its pair far forward of the pelvis the body
	 * cannot rear up: no raised trunk, nothing to balance, the rear drags.
	 */
	static void Stance(FEvoBodyPlan& B, float Uprightness, const FEvoBodyPlanTuning& T, const FEvoBodyGraphTuning& G)
	{
		const float U = FMath::Clamp(Uprightness, 0.f, 1.f);
		const float FullRaise = B.TrunkLength * T.BipedTrunkRaise;
		B.HeadHeight -= (1.f - U) * FullRaise;
		B.Stature = B.HeadHeight;
		const float OldBalance = B.Balance;
		B.Balance = FMath::Lerp(1.f, OldBalance, U);
		const float SpeedBefore = FMath::Max(0.05f, 1.f - T.BalanceSpeedWeight * (1.f - OldBalance));
		const float GripBefore = FMath::Max(0.05f, 1.f - T.BalanceGripWeight * (1.f - OldBalance));
		B.GroundGait *= (1.f - T.BalanceSpeedWeight * (1.f - B.Balance)) / SpeedBefore * FMath::Lerp(G.DraggedRearGait, 1.f, U);
		B.Grip *= (1.f - T.BalanceGripWeight * (1.f - B.Balance)) / GripBefore;
		const float GrazeGap = FMath::Max(0.f, B.HipHeight + 0.5f * FullRaise * U - (B.NeckLength + T.GrazeAllowance));
		B.GrazeEase = 1.f / (1.f + T.GrazeGapPenalty * GrazeGap);
	}

	/**
	 * A plan on one pair whose centre of mass stands further in front of its feet than in the legacy biped of the same
	 * lengths leans forward: balance (and with it speed and grip) as if its tail were lighter. Further back: steadier.
	 */
	static void Lean(FEvoBodyPlan& B, float Lever, const FEvoBodyPlanTuning& T, const FEvoBodyGraphTuning& G)
	{
		if (B.LegPairs != 1 || Lever == 0.f) { return; }
		const float OldBalance = B.Balance;
		// From the legacy formula before its clamp: a long tail has balance to spare before arms in front tip the body over.
		const float Raw = T.BipedBalanceBase + T.BipedTailBalance * (B.TailLength - T.BipedNeckWeight * B.NeckLength);
		B.Balance = FMath::Clamp(Raw - G.BalancePerLever * Lever, 0.5f, 1.f);
		if (B.Balance == OldBalance) { return; }
		const float SpeedBefore = FMath::Max(0.05f, 1.f - T.BalanceSpeedWeight * (1.f - OldBalance));
		const float GripBefore = FMath::Max(0.05f, 1.f - T.BalanceGripWeight * (1.f - OldBalance));
		B.GroundGait *= (1.f - T.BalanceSpeedWeight * (1.f - B.Balance)) / SpeedBefore;
		B.Grip *= (1.f - T.BalanceGripWeight * (1.f - B.Balance)) / GripBefore;
	}

	static EEvoBodyForm FormOf(int32 Pairs)
	{
		return Pairs <= 0 ? EEvoBodyForm::Serpentine : Pairs == 1 ? EEvoBodyForm::Biped : Pairs == 2 ? EEvoBodyForm::Quadruped : Pairs == 3 ? EEvoBodyForm::Hexapod : EEvoBodyForm::Octopod;
	}
}

FEvoBodyPlan UEvoGenomeConfig::ComputeRawBodyPlan(const FEvoGenome& G, const float* TraitValues, const FCoreIndices& C, const FEvoDevelopedBody& D) const
{
	using namespace EvoBodyPlanPrivate;
	const FEvoBodyPlanTuning& T = BodyPlan;
	const FEvoBodyGraphTuning& GT = BodyGraph;
	// The legacy formulas count adult leg pairs: the bearing pairs, counted continuously, take their place. Between two whole
	// numbers the plan blends the two legacy bodies, so a pair growing into a support changes the body without any jump.
	const float Bearing = FMath::Clamp(D.BearingPairs, 0.f, 8.f);
	const int32 Whole = FMath::Min(FMath::FloorToInt(Bearing), 8);
	const float Part = Bearing - Whole;
	FEvoBodyPlan B = ComputeLegacyBodyPlan(G, TraitValues, C, Whole, D.BearingGrowth);
	Lean(B, D.BalanceLever, T, GT);
	if (Whole == 1 && D.Uprightness < 1.f) { Stance(B, D.Uprightness, T, GT); }
	if (Part > 0.f && Whole < 8)
	{
		FEvoBodyPlan Next = ComputeLegacyBodyPlan(G, TraitValues, C, Whole + 1, D.BearingGrowth);
		Lean(Next, D.BalanceLever, T, GT);
		if (Whole + 1 == 1 && D.Uprightness < 1.f) { Stance(Next, D.Uprightness, T, GT); }
		Blend(B, Next, Part);
		B.LegPairs = FMath::RoundToInt(Bearing);
		B.Form = FormOf(B.LegPairs);
	}

	// What the legacy formulas cannot see: limbs that do not bear (they weigh, push and drag), partly grown bearing limbs.
	// Exactly nothing for a legacy body, whose limbs are all adult and bearing.
	if (!D.bCanonical)
	{
		// The legacy plans above counted Bearing adult pairs of this length (linear in the count, so the blend too).
		const float BearingLeg = FMath::Max(0.05f, ComputeAxialLengths(G, TraitValues, C).Leg * D.BearingGrowth);
		B.MassScale += D.LimbVolume - T.LegVolume * 2.f * Bearing * BearingLeg;
		if (D.Traction > 0.f)
		{
			B.Grip += GT.TractionGrip * D.Traction;
			B.BurrowGait *= 1.f + GT.TractionBurrow * D.Traction;
			B.SwimGait *= 1.f + GT.TractionSwim * D.Traction;
		}
		if (D.Drag > 0.f)
		{
			B.MoveCost *= 1.f + GT.DragMoveCost * D.Drag;
			B.Undulation = FMath::Clamp(B.Undulation - GT.DragUndulation * D.Drag, 0.f, 1.f);
		}
		// Hands (phase 7D): bearing limbs that also grasp or dig run with a shorter stride; tips hold on trunks.
		if (D.StrideSpent > 0.f) { B.GroundGait *= FMath::Max(0.05f, 1.f - GT.StrideLoss * D.StrideSpent); }
		if (D.GraspGrip > 0.f) { B.Grip += D.GraspGrip; }
		// Webbed limbs paddle (wings act through the gliding and flight rules, FEvoBodyPlan::Lift).
		if (D.Paddle > 0.f) { B.SwimGait *= 1.f + GT.PaddleSwim * D.Paddle; }
	}
	B.Grasp = D.Grasp;
	B.CarryGrasp = D.CarryGrasp;
	B.Dig = D.Dig;
	B.StrideSpent = D.StrideSpent;
	B.Hands = D.Hands;
	B.Lift = D.Lift;
	B.Paddle = D.Paddle;
	B.WingPairs = D.Wings;
	B.FinPairs = D.Fins;
	// Bearing legs where the graph puts them, front to back (bodies of their own graph only: legacy ones keep their layout).
	B.bLegPlaces = !D.bConverted;
	B.NumLegs = 0;
	if (B.bLegPlaces)
	{
		int32 Order[EvoCapAppendagePairs];
		for (int32 I = 0; I < D.NumPairs; ++I)
		{
			if (D.Pairs[I].Role == EEvoLimbRole::Principal && D.Pairs[I].Identity == EEvoAppendageIdentity::Leg) { Order[B.NumLegs++] = I; }
		}
		Algo::Sort(MakeArrayView(Order, B.NumLegs), [&D](int32 L, int32 R) { return D.Pairs[L].X != D.Pairs[R].X ? D.Pairs[L].X > D.Pairs[R].X : D.Pairs[L].Key < D.Pairs[R].Key; });
		for (int32 K = 0; K < B.NumLegs; ++K)
		{
			B.LegPlace[K] = D.Pairs[Order[K]].X / FMath::Max(B.TrunkLength, 0.1f);
			B.LegSpan[K] = D.Pairs[Order[K]].Length;
			B.LegVane[K] = D.Pairs[Order[K]].Vane;
			B.LegWebbing[K] = D.Pairs[Order[K]].Webbing;
		}
	}
	// The pairs that do not bear are drawn as they are: a bud is seen as a bud.
	B.NumStubs = 0;
	for (int32 I = 0; I < D.NumPairs && B.NumStubs < FEvoBodyPlan::MaxStubs; ++I)
	{
		const FEvoDevelopedPair& P = D.Pairs[I];
		if (P.Role == EEvoLimbRole::Principal) { continue; }
		B.StubPlace[B.NumStubs] = P.X / FMath::Max(B.TrunkLength, 0.1f);
		B.StubLength[B.NumStubs] = P.Length;
		B.StubSection[B.NumStubs] = P.Section;
		B.StubPush[B.NumStubs] = FMath::Clamp(P.Traction, 0.f, 1.f);
		B.StubDigits[B.NumStubs] = P.Digits;
		B.StubOpposition[B.NumStubs] = P.Opposition;
		B.StubClaw[B.NumStubs] = P.Claw;
		B.StubVane[B.NumStubs] = P.Vane;
		B.StubWebbing[B.NumStubs] = P.Webbing;
		++B.NumStubs;
	}
	B.ExpressedPairs = D.ExpressedPairs;
	B.PrincipalPairs = D.BearingPairs;
	B.FreePairs = D.FreePairs;
	B.Traction = D.Traction;
	B.Uprightness = D.Uprightness;
	B.CenterOfMass = D.CenterOfMass;
	B.Support = D.Support;
	return B;
}

void UEvoGenomeConfig::MakeRelative(FEvoBodyPlan& B, const FCoreIndices& C) const
{
	const FEvoBodyPlan& R = C.ReferenceBody;
	auto Relative = [](float Value, float Reference) { return Reference > KINDA_SMALL_NUMBER ? Value / Reference : Value; };
	const FVector2D& Clamp = BodyPlan.MassScaleClamp;
	B.MassScale = FMath::Clamp(Relative(B.MassScale, R.MassScale), static_cast<float>(Clamp.X), FMath::Max(static_cast<float>(Clamp.X), static_cast<float>(Clamp.Y)));
	B.Stature = Relative(B.Stature, R.Stature);
	B.Girth = Relative(B.Girth, R.Girth);
	B.GroundGait = Relative(B.GroundGait, R.GroundGait);
	B.BurrowGait = Relative(B.BurrowGait, R.BurrowGait);
	B.SwimGait = Relative(B.SwimGait, R.SwimGait);
	B.Grip = Relative(B.Grip, R.Grip);
	B.MoveCost = Relative(B.MoveCost, R.MoveCost);
	B.LoadPenalty = Relative(B.LoadPenalty, R.LoadPenalty);
}

FEvoBodyPlan UEvoGenomeConfig::ComputeBodyPlan(const FEvoGenome& Genome, const float* TraitValues, const FEvoDevelopedBody& Developed) const
{
	const FCoreIndices& C = GetCore();
	FEvoBodyPlan B = ComputeRawBodyPlan(Genome, TraitValues, C, Developed);
	MakeRelative(B, C);
	return B;
}

FEvoBodyPlan UEvoGenomeConfig::ComputeBodyPlan(const FEvoGenome& Genome, const float* TraitValues) const
{
	FEvoDevelopedBody Developed;
	DevelopBody(Genome, TraitValues, Developed);
	return ComputeBodyPlan(Genome, TraitValues, Developed);
}

FEvoBodyPlan UEvoGenomeConfig::ComputeBodyPlan(const FEvoGenome& Genome) const
{
	float Values[EvoMaxTraits] = {};
	ComputeTraits(Genome, Values);
	return ComputeBodyPlan(Genome, Values);
}

FEvoBodyPlan UEvoGenomeConfig::ComputeOracleBodyPlan(const FEvoGenome& Genome) const
{
	const FCoreIndices& C = GetCore();
	float Values[EvoMaxTraits] = {};
	ComputeTraits(Genome, Values);
	FEvoBodyPlan B = ComputeLegacyBodyPlan(Genome, Values, C, FMath::Clamp(GetLegPairs(Genome), 0, 8));
	MakeRelative(B, C);
	return B;
}

FEvoBodyGenome UEvoGenomeConfig::ConvertBodyGenome(const FEvoGenome& Genome) const
{
	const FCoreIndices& C = GetCore();
	const bool bTail = C.TailModule == INDEX_NONE || Genome.GetModule(C.TailModule) > 0;
	const bool bAntennae = C.Antennae != INDEX_NONE && Genome.GetModule(C.Antennae) > 0;
	return EvoBodyGraph::MakeLegacy(BodyGraph, FMath::Clamp(GetLegPairs(Genome), 0, EvoCapAppendagePairs), bTail, bAntennae);
}

const FEvoBodyGenome& UEvoGenomeConfig::ResolveBodyGenome(const FEvoGenome& Genome, FEvoBodyGenome& Scratch) const
{
	if (Genome.BodyGraph.IsPresent()) { return Genome.BodyGraph; }
	Scratch = ConvertBodyGenome(Genome);
	return Scratch;
}

void UEvoGenomeConfig::MaterializeBodyGraph(FEvoGenome& Genome) const
{
	if (!Genome.BodyGraph.IsPresent()) { Genome.BodyGraph = ConvertBodyGenome(Genome); }
}

void UEvoGenomeConfig::DevelopBody(const FEvoGenome& Genome, const float* TraitValues, FEvoDevelopedBody& Out) const
{
	const FCoreIndices& C = GetCore();
	FEvoBodyGenome Scratch;
	const FEvoBodyGenome& Body = ResolveBodyGenome(Genome, Scratch);
	const FAxialLengths L = ComputeAxialLengths(Genome, TraitValues, C);
	FEvoBodyDevelopmentInput In;
	In.TrunkLength = L.Trunk;
	In.NeckLength = L.Neck;
	In.TailLength = L.Tail;
	In.HeadLength = L.Head;
	In.LegLength = L.Leg;
	In.Girth = L.Girth;
	In.Locomotion = C.Locomotion != INDEX_NONE ? FMath::Clamp(TraitValues[C.Locomotion], 0.f, 1.f) : 0.5f;
	In.SizeOffset = (C.BodySize != INDEX_NONE ? TraitValues[C.BodySize] : 0.5f) - C.ReferenceSize;
	In.ReferenceVolume = C.ReferenceBody.MassScale;
	In.MassClamp = BodyPlan.MassScaleClamp;
	Out.bConverted = !Genome.BodyGraph.IsPresent();
	EvoBodyGraph::Develop(Body, In, BodyPlan, BodyGraph, Out);
}

void UEvoGenomeConfig::SyncBodyProjection(FEvoGenome& Genome) const
{
	const int32 Legs = GetCore().Legs;
	if (!Genome.BodyGraph.IsPresent() || Legs == INDEX_NONE) { return; }
	float Values[EvoMaxTraits] = {};
	ComputeTraits(Genome, Values);
	FEvoDevelopedBody Developed;
	DevelopBody(Genome, Values, Developed);
	// Saturated at the module's range (4 pairs): the graph keeps the full number.
	const FEvoModuleDefinition& Def = Modules[Legs];
	Genome.SetModule(Legs, FMath::Clamp(FMath::RoundToInt(Developed.BearingPairs), Def.MinLevel, Def.MaxLevel));
}

FEvoGenome UEvoGenomeConfig::MakeDefaultGenome() const
{
	FEvoGenome Genome;
	for (int32 Index = 0; Index < NumGenes(); ++Index)
	{
		Genome.Genes[Index] = Genes[Index].DefaultValue;
	}
	for (int32 Index = 0; Index < NumModules(); ++Index)
	{
		Genome.SetModule(Index, FMath::Clamp(Modules[Index].DefaultLevel, Modules[Index].MinLevel, Modules[Index].MaxLevel));
	}
	return Genome;
}

FEvoGenome UEvoGenomeConfig::MakeGenome(const TMap<FName, float>& Values, int32 LegPairs, float Hue) const
{
	FEvoGenome Genome = MakeDefaultGenome();
	for (const TPair<FName, float>& Pair : Values)
	{
		Genome.Set(FindGene(Pair.Key), Pair.Value);
	}
	if (GetCore().Legs != INDEX_NONE)
	{
		const FEvoModuleDefinition& Legs = Modules[GetCore().Legs];
		Genome.SetModule(GetCore().Legs, FMath::Clamp(LegPairs, Legs.MinLevel, Legs.MaxLevel));
	}
	Genome.Hue = Hue;
	return Genome;
}

float UEvoGenomeConfig::GetGeneValue(const FEvoGenome& Genome, FName GeneId) const
{
	return Genome.Get(FindGene(GeneId));
}

void UEvoGenomeConfig::MarkMutations(const FEvoGenome& Inherited, const FEvoGenome& Child, FEvoGeneOrigins& Origins) const
{
	uint64 Genes64 = 0;
	uint32 Modules32 = 0;
	for (int32 I = 0; I < NumGenes(); ++I) { if (FMath::Abs(Child.Genes[I] - Inherited.Genes[I]) >= GetNotableMutation(I)) { Genes64 |= 1ull << I; } }
	for (int32 I = 0; I < NumModules(); ++I) { if (Child.Modules[I] != Inherited.Modules[I]) { Modules32 |= 1u << I; } }
	Origins.Mutated = static_cast<int64>(Genes64);
	Origins.ModulesMutated = static_cast<int32>(Modules32);
	// Body graph: a pair that was not handed down as it is, and among them those that woke up from dormancy.
	Origins.PairsMutated = Origins.PairsReexpressed = 0;
	if (Child.BodyGraph.IsPresent())
	{
		FEvoBodyGenome Scratch;
		const FEvoBodyGenome& Before = ResolveBodyGenome(Inherited, Scratch);
		const FEvoBodyGenome& After = Child.BodyGraph;
		for (int32 I = 0; I < After.NumPairs; ++I)
		{
			const FEvoAppendageGene& P = After.Pairs[I];
			const int32 Old = Before.FindPair(P.Key);
			const bool bChanged = Old == INDEX_NONE || Before.Pairs[Old].Identity != P.Identity || Before.Pairs[Old].Growth != P.Growth
				|| Before.Pairs[Old].Robustness != P.Robustness || Before.Pairs[Old].Position != P.Position || Before.Pairs[Old].Anchor != P.Anchor
				|| Before.Pairs[Old].Digits != P.Digits || Before.Pairs[Old].Claw != P.Claw || Before.Pairs[Old].Opposition != P.Opposition
				|| Before.Pairs[Old].Dexterity != P.Dexterity || Before.Pairs[Old].Vane != P.Vane || Before.Pairs[Old].Webbing != P.Webbing;
			if (bChanged) { Origins.PairsMutated |= static_cast<uint8>(1u << I); }
			if (Old != INDEX_NONE && Before.Pairs[Old].IsDormant() && P.IsExpressed()) { Origins.PairsReexpressed |= static_cast<uint8>(1u << I); }
		}
	}
}

FEvoGenome UEvoGenomeConfig::Recombine(const FEvoGenome& A, const FEvoGenome& B, FRandomStream& Rng, FEvoGeneOrigins* OutOrigins) const
{
	FEvoGenome Child;
	Child.Hue = Rng.FRand() < 0.5f ? A.Hue : B.Hue;
	for (int32 I = 0; I < NumGenes(); ++I)
	{
		const bool bExpressA = Rng.FRand() < 0.5f;
		if (OutOrigins && !bExpressA) { OutOrigins->Father = static_cast<int64>(static_cast<uint64>(OutOrigins->Father) | (1ull << I)); }
		auto Transmit = [&](const FEvoGenome& G)
		{
			return Genes[I].bDiploid && G.Latent[I] >= 0.f && Rng.FRand() < 0.5f ? G.Latent[I] : G.Genes[I];
		};
		Child.Genes[I] = Transmit(bExpressA ? A : B);
		if (Genes[I].bDiploid)
		{
			Child.Latent[I] = Transmit(bExpressA ? B : A);
		}
	}
	for (int32 I = 0; I < NumModules(); ++I)
	{
		const bool bFromA = Rng.FRand() < 0.5f;
		Child.Modules[I] = bFromA ? A.Modules[I] : B.Modules[I];
		if (OutOrigins && !bFromA) { OutOrigins->ModulesFather |= 1 << I; }
	}
	// Body graph: no draw at all while neither parent has one (lineages before any change of structure draw as before).
	if (A.BodyGraph.IsPresent() || B.BodyGraph.IsPresent())
	{
		FEvoBodyGenome ScratchA, ScratchB;
		const FEvoBodyGenome& GA = ResolveBodyGenome(A, ScratchA);
		const FEvoBodyGenome& GB = ResolveBodyGenome(B, ScratchB);
		// The axis and the head come whole from one parent.
		const bool bAxisFromA = Rng.FRand() < 0.5f;
		FEvoBodyGenome Body = bAxisFromA ? GA : GB;
		Body.NumPairs = 0;
		for (FEvoAppendageGene& P : Body.Pairs) { P = FEvoAppendageGene(); }
		// Pairs are homologous by key: every key of either parent, in ascending order, from one parent each. A parent
		// without that key hands down its absence; a dormant pair is handed down dormant.
		uint8 Keys[2 * EvoCapAppendagePairs];
		int32 NumKeys = 0;
		for (const FEvoBodyGenome* G : { &GA, &GB })
		{
			for (int32 I = 0; I < G->NumPairs; ++I)
			{
				bool bSeen = false;
				for (int32 K = 0; K < NumKeys && !bSeen; ++K) { bSeen = Keys[K] == G->Pairs[I].Key; }
				if (!bSeen) { Keys[NumKeys++] = G->Pairs[I].Key; }
			}
		}
		Algo::Sort(MakeArrayView(Keys, NumKeys));
		for (int32 K = 0; K < NumKeys; ++K)
		{
			const bool bFromA = Rng.FRand() < 0.5f;
			const FEvoBodyGenome& From = bFromA ? GA : GB;
			const int32 Index = From.FindPair(Keys[K]);
			if (Index == INDEX_NONE || Body.NumPairs >= EvoCapAppendagePairs) { continue; }
			FEvoAppendageGene& P = Body.Pairs[Body.NumPairs];
			P = From.Pairs[Index];
			// Its anchor may not exist on the axis the child got: the same place on the nearest homologous trunk segment.
			const int32 Segment = Body.FindSegment(P.Anchor);
			const int32 SourceSegment = From.FindSegment(P.Anchor);
			const bool bSameRegion = Segment != INDEX_NONE && SourceSegment != INDEX_NONE && Body.Segments[Segment].Region == From.Segments[SourceSegment].Region;
			if (!bSameRegion) { EvoBodyGraph::PlaceOnTrunk(Body, P, EvoBodyGraph::TrunkPosition(From, From.Pairs[Index])); }
			if (OutOrigins && !bFromA) { OutOrigins->PairsFather |= static_cast<uint8>(1u << Body.NumPairs); }
			++Body.NumPairs;
		}
		EvoBodyGraph::Sanitize(Body, Complexity.MaxAxialSegments, Complexity.MaxAppendagePairs, Complexity.MaxSenseSlots);
		Child.BodyGraph = Body;
		SyncBodyProjection(Child);
	}
	return Child;
}

FText UEvoGenomeConfig::GetTraitLabel(FName Id) const
{
	const int32 Gene = FindGene(Id), Module = FindModule(Id);
	if (Gene == INDEX_NONE && Module == INDEX_NONE && Id == EvoBodyTraits::Buds) { return NSLOCTEXT("EvoGenome", "TraitBuds", "Limb buds"); }
	return Gene != INDEX_NONE ? Genes[Gene].DisplayName : Module != INDEX_NONE ? Modules[Module].DisplayName : FText::FromName(Id);
}

void UEvoGenomeConfig::MutateBody(FEvoGenome& Child, FRandomStream& Rng, float Scale, uint32 Locks) const
{
	const FEvoBodyGraphTuning& T = BodyGraph;
	FEvoBodyGenome Scratch;
	FEvoBodyGenome Body = ResolveBodyGenome(Child, Scratch);
	bool bChanged = false;
	auto Locked = [Locks](EEvoBodyOperation Op) { return ((Locks >> static_cast<int32>(Op)) & 1) != 0; };
	auto Roll = [&Rng, Scale](float Chance) { return Rng.FRand() < Chance * Scale; };
	auto Normal = [&Rng]()
	{
		const float U1 = FMath::Max(Rng.FRand(), 1e-6f);
		const float U2 = Rng.FRand();
		return FMath::Sqrt(-2.f * FMath::Loge(U1)) * FMath::Cos(2.f * PI * U2);
	};
	const int32 MaxPairs = FMath::Clamp(Complexity.MaxAppendagePairs, 0, EvoCapAppendagePairs);
	const int32 MaxSegments = FMath::Clamp(Complexity.MaxAxialSegments, 1, EvoCapAxialSegments);
	// Tips of the limbs (phase 7D) draw from their own stream, derived from the state of the reproduction stream without
	// advancing it: the draws of every other mutation stay those of phase 7B.
	FRandomStream Tips(static_cast<int32>(HashCombineFast(static_cast<uint32>(Rng.GetCurrentSeed()), 0x7D1u)));
	auto TipRoll = [&Tips, Scale](float Chance) { return Tips.FRand() < Chance * Scale; };
	auto TipNormal = [&Tips]()
	{
		const float U1 = FMath::Max(Tips.FRand(), 1e-6f);
		const float U2 = Tips.FRand();
		return FMath::Sqrt(-2.f * FMath::Loge(U1)) * FMath::Cos(2.f * PI * U2);
	};
	const int32 MaxDigits = FMath::Clamp(Complexity.MaxDigits, 0, EvoCapDigits);
	const bool bTipLocked = Locked(EEvoBodyOperation::Terminal);
	// Wing membranes and webbing (phase 7D) draw from a stream of their own too: the tips keep the draws of phase 7D-1.
	FRandomStream Surfaces(static_cast<int32>(HashCombineFast(static_cast<uint32>(Rng.GetCurrentSeed()), 0x7D1Bu)));
	const bool bVaneLocked = Locked(EEvoBodyOperation::Vane);
	const bool bWebbingLocked = Locked(EEvoBodyOperation::Webbing);

	// Pair by pair, in the order of the array (the order the keys appeared in).
	for (int32 I = 0; I < Body.NumPairs; ++I)
	{
		FEvoAppendageGene& P = Body.Pairs[I];
		if (P.IsDormant())
		{
			if (Roll(T.WakeChance) && !Locked(EEvoBodyOperation::Wake))
			{
				// Atavism: the ancestral limb comes back as a bud, not as the adult it once was.
				P.Identity = P.Ancestral;
				P.Growth = T.WakeGrowth;
				P.Origin = EEvoAppendageOrigin::Reexpressed;
				P.OriginCarrier = EvoBodyThisBirth;
				bChanged = true;
			}
			continue;
		}
		if (!P.IsExpressed()) { continue; }
		// The tip: three continuous characters by small steps, the digits one at a time. Every lot is drawn, locked or not.
		for (float* Character : { &P.Dexterity, &P.Opposition, &P.Claw })
		{
			if (!TipRoll(T.TipChance)) { continue; }
			const float Step = TipNormal() * T.TipSigma;
			if (!bTipLocked) { *Character = FMath::Clamp(*Character + Step, 0.f, 1.f); bChanged = true; }
		}
		if (TipRoll(T.DigitChance))
		{
			const int32 Delta = Tips.FRand() < 0.5f ? -1 : 1;
			const int32 Digits = FMath::Clamp(static_cast<int32>(P.Digits) + Delta, 0, MaxDigits);
			if (!bTipLocked && Digits != P.Digits) { P.Digits = static_cast<uint8>(Digits); bChanged = true; }
		}
		// Surfaces: a membrane along the limb and webbing between the digits, each by small steps, drawn locked or not.
		for (int32 Which = 0; Which < 2; ++Which)
		{
			if (Surfaces.FRand() >= T.SurfaceChance * Scale) { continue; }
			const float U1 = FMath::Max(Surfaces.FRand(), 1e-6f);
			const float U2 = Surfaces.FRand();
			const float Step = FMath::Sqrt(-2.f * FMath::Loge(U1)) * FMath::Cos(2.f * PI * U2) * T.SurfaceSigma;
			float& Surface = Which == 0 ? P.Vane : P.Webbing;
			if (!(Which == 0 ? bVaneLocked : bWebbingLocked)) { Surface = FMath::Clamp(Surface + Step, 0.f, 1.f); bChanged = true; }
		}
		if (Roll(T.GrowthChance))
		{
			const float Step = Normal() * T.GrowthSigma;
			if (!Locked(EEvoBodyOperation::Growth))
			{
				P.Growth = FMath::Clamp(P.Growth + Step, 0.f, 1.f);
				// Regulation that brings a limb to nothing switches it off: it stays in the genome, dormant.
				if (P.Growth <= 0.f) { P.Identity = EEvoAppendageIdentity::None; }
				bChanged = true;
			}
		}
		if (Roll(T.RobustnessChance))
		{
			const float Step = Normal() * T.RobustnessSigma;
			if (!Locked(EEvoBodyOperation::Robustness)) { P.Robustness = FMath::Clamp(P.Robustness + Step, 0.f, 1.f); bChanged = true; }
		}
		if (Roll(T.PositionChance))
		{
			const float Step = Normal() * T.PositionSigma;
			const int32 Segment = Body.FindSegment(P.Anchor);
			if (!Locked(EEvoBodyOperation::Position) && Segment != INDEX_NONE && Body.Segments[Segment].Region == EEvoAxialRegion::Trunk)
			{
				EvoBodyGraph::PlaceOnTrunk(Body, P, FMath::Clamp(EvoBodyGraph::TrunkPosition(Body, P) + Step, -0.5f, 0.5f));
				bChanged = true;
			}
		}
		if (Roll(T.LossChance) && !Locked(EEvoBodyOperation::Loss) && P.Identity != EEvoAppendageIdentity::None)
		{
			P.Identity = EEvoAppendageIdentity::None;
			bChanged = true;
		}
		if (Roll(T.IdentityChance))
		{
			const EEvoAppendageIdentity New = static_cast<EEvoAppendageIdentity>(Rng.RandRange(static_cast<int32>(EEvoAppendageIdentity::Leg), static_cast<int32>(EEvoAppendageIdentity::Fin)));
			if (!Locked(EEvoBodyOperation::Identity) && P.Identity != EEvoAppendageIdentity::None && New != P.Identity)
			{
				P.Identity = P.Ancestral = New;
				P.Origin = EEvoAppendageOrigin::Mutation;
				P.OriginCarrier = EvoBodyThisBirth;
				bChanged = true;
			}
		}
	}
	// A new bud somewhere along the trunk (at the cap: nothing happens, nothing more is drawn).
	if (Roll(T.BudChance) && Body.NumPairs < MaxPairs)
	{
		const float Place = Rng.FRandRange(static_cast<float>(T.BudPlaces.X), static_cast<float>(T.BudPlaces.Y));
		const uint8 Key = Body.FreePairKey();
		if (!Locked(EEvoBodyOperation::Bud) && Key != 0)
		{
			FEvoAppendageGene& P = Body.Pairs[Body.NumPairs++];
			P = FEvoAppendageGene();
			P.Key = Key;
			P.Identity = P.Ancestral = EEvoAppendageIdentity::Leg;
			P.Origin = EEvoAppendageOrigin::Mutation;
			P.OriginCarrier = EvoBodyThisBirth;
			P.Growth = T.BudGrowth;
			P.Robustness = 0.5f;
			EvoBodyGraph::PlaceOnTrunk(Body, P, Place);
			bChanged = true;
		}
	}
	const int32 TrunkCount = Body.CountRegion(EEvoAxialRegion::Trunk);
	if (Roll(T.DuplicationChance) && Body.NumSegments < MaxSegments)
	{
		const int32 Which = Rng.RandRange(0, FMath::Max(0, TrunkCount - 1));
		if (!Locked(EEvoBodyOperation::Duplication)) { bChanged |= EvoBodyGraph::SplitTrunkSegment(Body, EvoBodyGraph::TrunkSegment(Body, Which)); }
	}
	if (Roll(T.DeletionChance) && TrunkCount > 1)
	{
		const int32 Which = Rng.RandRange(0, TrunkCount - 1);
		if (!Locked(EEvoBodyOperation::Deletion)) { bChanged |= EvoBodyGraph::MergeTrunkSegment(Body, EvoBodyGraph::TrunkSegment(Body, Which)); }
	}
	if (bChanged)
	{
		// From its first change of structure on, the lineage carries its own graph.
		EvoBodyGraph::Sanitize(Body, MaxSegments, MaxPairs, Complexity.MaxSenseSlots);
		Child.BodyGraph = Body;
	}
}

bool UEvoGenomeConfig::IsViable(const FEvoPhenotype& P, float* OutSeconds) const
{
	const float Seconds = P.BaseBurn > KINDA_SMALL_NUMBER ? P.MaxEnergy / P.BaseBurn : UE_BIG_NUMBER;
	if (OutSeconds) { *OutSeconds = Seconds; }
	return FMath::IsFinite(P.BaseBurn) && FMath::IsFinite(P.MaxEnergy) && Seconds >= BodyGraph.MinReserveSeconds;
}

FEvoGenome UEvoGenomeConfig::Mutate(const FEvoGenome& Parent, FRandomStream& Rng, float MutationScale, uint64 GeneLocks, uint32 ModuleLocks, uint32 BodyLocks) const
{
	FEvoGenome Child = Parent;
	const float Scale = GlobalMutationScale * MutationScale;

	for (int32 Index = 0; Index < NumGenes(); ++Index)
	{
		const FEvoGeneDefinition& Def = Genes[Index];
		const float Chance = Def.Category == EEvoGeneCategory::Regulation ? RegulationChance : MutationChancePerGene;
		if (Rng.FRand() < Chance)
		{
			// Box-Muller normal sample.
			const float U1 = FMath::Max(Rng.FRand(), 1e-6f);
			const float U2 = Rng.FRand();
			const float Normal = FMath::Sqrt(-2.f * FMath::Loge(U1)) * FMath::Cos(2.f * PI * U2);
			// A gene still locked by research draws its lot but does not move: opening it changes nothing in those alive.
			if (!((GeneLocks >> Index) & 1)) { Child.Genes[Index] = Child.Genes[Index] + Normal * Def.MutationSigma * Scale; }
		}
		Child.Genes[Index] = FMath::Clamp(Child.Genes[Index], Def.MinValue, Def.MaxValue);
	}

	// Structural mutations: a module gains or loses one level (rare). Not the Legs module: since phase 7B-2 the pairs of
	// appendages change through the body graph (buds, growth, loss, re-expression) and the module only projects it.
	const int32 LegsModuleIndex = GetCore().Legs;
	for (int32 Index = 0; Index < NumModules(); ++Index)
	{
		if (Index == LegsModuleIndex) { continue; }
		const FEvoModuleDefinition& Def = Modules[Index];
		if (Rng.FRand() < Def.MutationChance * Scale)
		{
			const int32 Delta = Rng.FRand() < 0.5f ? -1 : 1;
			if ((ModuleLocks >> Index) & 1) { continue; }
			Child.SetModule(Index, FMath::Clamp(Child.GetModule(Index) + Delta, Def.MinLevel, Def.MaxLevel));
		}
	}
	// Research that keeps the legs module shut keeps the structure of the limbs as it is (their growth still varies).
	uint32 Locks = BodyLocks;
	if (LegsModuleIndex != INDEX_NONE && ((ModuleLocks >> LegsModuleIndex) & 1))
	{
		Locks |= (1u << static_cast<int32>(EEvoBodyOperation::Bud)) | (1u << static_cast<int32>(EEvoBodyOperation::Wake)) | (1u << static_cast<int32>(EEvoBodyOperation::Loss));
	}
	MutateBody(Child, Rng, Scale, Locks);

	Child.Hue = FMath::Frac(Child.Hue + Rng.FRandRange(-HueDrift, HueDrift) + 1.f);
	// The genes changed what the graph develops into (muscles, lengths): its projection follows.
	if (Child.BodyGraph.IsPresent()) { SyncBodyProjection(Child); }
	return Child;
}

FEvoPhenotype UEvoGenomeConfig::ComputePhenotype(const FEvoGenome& G, const FEvoCreatureTuning& T, TConstArrayView<TObjectPtr<UEvoEnvironmentFactor>> Factors) const
{
	const FCoreIndices& C = GetCore();
	FEvoPhenotype S;

	// Genotype -> traits -> physiology: the formulas only see the body, never the genes.
	ComputeTraits(G, S.Traits);
	const float Size = S.GetTrait(C.BodySize, 0.5f);
	const float SpeedValue = S.GetTrait(C.Locomotion, 0.5f);
	const float Vision = S.GetTrait(C.Perception, 0.5f);
	const float Metabolism = S.GetTrait(C.MetabolicRate, 0.5f);
	const float Fertility = S.GetTrait(C.Fecundity, 0.f);
	const float Defense = S.GetTrait(C.Armour, 0.f);
	const float MetaOffset = Metabolism - 0.5f;
	// The shape of the body (segments, legs) weighs, moves and stands in its own way: the inherited graph develops first
	// (mass, then supports), then the plan summarises it for the simulation and the renderer.
	DevelopBody(G, S.Traits, S.Developed);
	S.Body = ComputeBodyPlan(G, S.Traits, S.Developed);
	const FEvoBodyPlan& Body = S.Body;
	const float StatureSight = FMath::Clamp(BodyPlan.StaturePerception * (Body.Stature - 1.f), -BodyPlan.MaxStaturePerception, BodyPlan.MaxStaturePerception);
	const float Sight = FMath::Clamp(Vision + StatureSight, 0.f, 1.f);

	auto Trait = [&](FName Id, float Neutral) { return S.GetTrait(FindTrait(Id), Neutral); };
	S.Sociability = Trait(TEXT("Sociability"), 0.5f);
	S.Aggression = Trait(TEXT("Aggression"), 0.5f);
	S.Caution = Trait(TEXT("Caution"), 0.5f);
	S.Fins = Trait(TEXT("Fins"), 0.f);
	S.Resistance = Trait(TEXT("Immunity"), 0.f);
	S.Perception = Sight;
	const float Shell = Trait(TEXT("Shell"), 0.f);
	S.BodyMass = FMath::Lerp(T.MinBodyMass, T.MaxBodyMass, Size) * Body.MassScale;
	S.MaxEnergy = T.EnergyPerMass * S.BodyMass;

	// Every trait has a price: this is what makes selection interesting.
	float TraitCost = 1.f;
	for (int32 Index = 0; Index < NumGenes(); ++Index)
	{
		TraitCost += Genes[Index].EnergyCost * G.Genes[Index];
	}
	for (int32 Index = 0; Index < NumModules(); ++Index)
	{
		// Leg pairs pay by what they developed: a bud does not pay an adult leg (exactly the level for adult legs).
		const float Level = Index == C.Legs ? S.Developed.UpkeepPairs : static_cast<float>(G.GetModule(Index));
		TraitCost += Modules[Index].EnergyCostPerLevel * FMath::Max(0.f, Level - static_cast<float>(Modules[Index].MinLevel));
	}

	const float MetabolismBurn = FMath::Max(0.3f, 1.f + MetaOffset * T.MetabolismBurnScale);
	const float MassFactor = T.FixedBurnFraction + (1.f - T.FixedBurnFraction) * FMath::Pow(S.BodyMass, 0.75f);
	S.BaseBurn = T.BaseBurnPerMass * MassFactor * TraitCost * MetabolismBurn;

	// Muscles, size, armour and metabolism give a base speed; the body plan decides what it becomes in each medium.
	const float SizeLink = 1.f - SizeSpeedPenalty * Size;
	const float ArmourLink = FMath::Max(0.2f, 1.f - DefenseSpeedPenalty * Defense * Body.LoadPenalty);
	const float ShellLink = FMath::Max(0.2f, 1.f - Shell * (0.18f + 0.16f * Size) * Body.LoadPenalty);
	const float MetaSpeed = FMath::Max(0.3f, 1.f + MetaOffset * T.MetabolismSpeedBonus);
	S.BaseSpeed = FMath::Lerp(T.MinSpeed, T.MaxSpeed, SpeedValue) * SizeLink * ArmourLink * MetaSpeed * ShellLink;
	S.Speed = S.BaseSpeed * Body.GroundGait;
	S.MoveBurn = T.MoveBurnPerSpeed * S.Speed * S.BodyMass * MetabolismBurn * Body.MoveCost;

	S.EatRate = T.EatRatePerMass * S.BodyMass * FMath::Max(0.3f, 1.f + MetaOffset * 0.5f);
	S.VisionRings = FMath::Clamp(FMath::RoundToInt(FMath::Lerp(float(T.MinVisionRings), float(T.MaxVisionRings), Sight)), T.MinVisionRings, T.MaxVisionRings);

	const float LifeScale = FMath::Max(0.3f, 1.f - MetaOffset * T.MetabolismLifeScale);
	const float GrowthScale = FMath::Max(0.3f, 1.f - MetaOffset * T.MetabolismGrowthScale);
	S.Lifespan = T.Lifespan * LifeScale * FMath::Lerp(0.9f, 1.2f, Size);
	S.MaturityAge = T.MaturityAge * GrowthScale * FMath::Lerp(0.95f, 1.15f, Size);
	S.ReproCooldown = T.ReproCooldown * GrowthScale;
	S.LitterSize = FMath::Clamp(1 + FMath::FloorToInt(Fertility * MaxLitterSize * 0.999f), 1, FMath::Max(1, MaxLitterSize));
	S.Defense = Defense;
	S.Climbing = S.GetTrait(C.Climbing, 0.f) * (1.f - Shell * 0.5f) * Body.Grip;

	const int32 NumFactors = FMath::Min(Factors.Num(), EvoMaxFactors);
	for (int32 Index = 0; Index < NumFactors; ++Index)
	{
		if (const UEvoEnvironmentFactor* Factor = Factors[Index])
		{
			S.Tolerance[Index] = Factor->ComputeComfortRange(G, *this);
		}
	}
	return S;
}

FEvoGeneScales UEvoGenomeConfig::MakeGeneScales(uint64 Ignored) const
{
	FEvoGeneScales Out;
	Out.Ignored = Ignored;
	for (int32 Index = 0; Index < NumGenes(); ++Index)
	{
		if ((Ignored >> Index) & 1) { continue; }
		const FEvoGeneDefinition& Gene = Genes[Index];
		Out.Scales.Add({ Index, Gene.SpeciationWeight, FMath::Max(Gene.MaxValue - Gene.MinValue, 0.05f) });
		Out.Weights += Gene.SpeciationWeight;
	}
	return Out;
}

float FEvoGeneScales::Distance(const float* A, const float* B) const
{
	double Sum = 0.0;
	for (const FScale& Scale : Scales)
	{
		const float D = (A[Scale.Gene] - B[Scale.Gene]) / Scale.Range;
		Sum += Scale.Weight * D * D;
	}
	return Weights > 0.0 ? static_cast<float>(FMath::Sqrt(Sum / Weights)) : 0.f;
}

float UEvoGenomeConfig::GeneticDistance(const float* A, const float* B, uint64 Ignored) const
{
	return MakeGeneScales(Ignored).Distance(A, B);
}

float UEvoGenomeConfig::GeneticDistance(const FEvoGenome& A, const FEvoGenome& B, uint64 Ignored) const
{
	return GeneticDistance(A.Genes, B.Genes, Ignored);
}

// ------------------------------------------------------------------------------------------------

FEvoGenomeRemap FEvoGenomeRemap::Make(TConstArrayView<FName> SourceGenes, TConstArrayView<FName> SourceModules, TConstArrayView<FName> TargetGenes, TConstArrayView<FName> TargetModules)
{
	FEvoGenomeRemap Remap;
	auto Build = [&Remap](TConstArrayView<FName> Source, TConstArrayView<FName> Target, int32 Capacity, TArray<int32>& OutSource)
	{
		const int32 Count = FMath::Min(Target.Num(), Capacity);
		OutSource.Init(INDEX_NONE, Count);
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const int32 Found = Source.IndexOfByKey(Target[Index]);
			OutSource[Index] = (Found != INDEX_NONE && Found < Capacity) ? Found : INDEX_NONE;
			Remap.bIdentity &= OutSource[Index] == Index;
		}
		Remap.bIdentity &= FMath::Min(Source.Num(), Capacity) == Count;
	};
	Build(SourceGenes, TargetGenes, EvoMaxGenes, Remap.GeneSource);
	Build(SourceModules, TargetModules, EvoMaxModules, Remap.ModuleSource);
	Remap.GeneFill.Init(0.5f, Remap.GeneSource.Num());
	Remap.ModuleFill.Init(EvoModuleUnset, Remap.ModuleSource.Num());
	return Remap;
}

void FEvoGenomeRemap::Apply(FEvoGenome& Genome) const
{
	if (bIdentity)
	{
		return;
	}
	const FEvoGenome Source = Genome;
	for (int32 Index = 0; Index < EvoMaxGenes; ++Index)
	{
		const int32 From = GeneSource.IsValidIndex(Index) ? GeneSource[Index] : INDEX_NONE;
		Genome.Latent[Index] = From != INDEX_NONE ? Source.Latent[From] : -1.f;
		Genome.Genes[Index] = From != INDEX_NONE ? Source.Genes[From] : (GeneFill.IsValidIndex(Index) ? GeneFill[Index] : 0.5f);
	}
	for (int32 Index = 0; Index < EvoMaxModules; ++Index)
	{
		const int32 From = ModuleSource.IsValidIndex(Index) ? ModuleSource[Index] : INDEX_NONE;
		Genome.Modules[Index] = From != INDEX_NONE ? Source.Modules[From] : (ModuleFill.IsValidIndex(Index) ? ModuleFill[Index] : EvoModuleUnset);
	}
}

void FEvoGenomeRemap::Apply(FEvoGeneVector& Vector, bool bDeviation) const
{
	if (bIdentity)
	{
		return;
	}
	const FEvoGeneVector Source = Vector;
	for (int32 Index = 0; Index < EvoMaxGenes; ++Index)
	{
		const int32 From = GeneSource.IsValidIndex(Index) ? GeneSource[Index] : INDEX_NONE;
		const float Fill = bDeviation ? 0.f : (GeneFill.IsValidIndex(Index) ? GeneFill[Index] : 0.f);
		Vector.Values[Index] = From != INDEX_NONE ? Source.Values[From] : Fill;
	}
}
