// Evolution — genome configuration, mutation and stat derivation.

#include "Genetics/EvoGenomeConfig.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Environment/EvoEnvironmentFactor.h"

UEvoGenomeConfig::UEvoGenomeConfig()
{
}

void UEvoGenomeConfig::PostLoad()
{
	Super::PostLoad();
	UpgradeModules();
	Core.bValid = false;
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
		Core.Size = FindGene(SizeGene);
		Core.Speed = FindGene(SpeedGene);
		Core.Vision = FindGene(VisionGene);
		Core.Metabolism = FindGene(MetabolismGene);
		Core.Fertility = FindGene(FertilityGene);
		Core.Defense = FindGene(DefenseGene);
		Core.Legs = FindModule(LegsModule);
		Core.bValid = true;
	}
	return Core;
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

FEvoGenome UEvoGenomeConfig::Mutate(const FEvoGenome& Parent, FRandomStream& Rng, float MutationScale) const
{
	FEvoGenome Child = Parent;
	const float Scale = GlobalMutationScale * MutationScale;

	for (int32 Index = 0; Index < NumGenes(); ++Index)
	{
		const FEvoGeneDefinition& Def = Genes[Index];
		if (Rng.FRand() < MutationChancePerGene)
		{
			// Box-Muller normal sample.
			const float U1 = FMath::Max(Rng.FRand(), 1e-6f);
			const float U2 = Rng.FRand();
			const float Normal = FMath::Sqrt(-2.f * FMath::Loge(U1)) * FMath::Cos(2.f * PI * U2);
			Child.Genes[Index] = Child.Genes[Index] + Normal * Def.MutationSigma * Scale;
		}
		Child.Genes[Index] = FMath::Clamp(Child.Genes[Index], Def.MinValue, Def.MaxValue);
	}

	// Structural mutations: a module gains or loses one level (rare).
	for (int32 Index = 0; Index < NumModules(); ++Index)
	{
		const FEvoModuleDefinition& Def = Modules[Index];
		if (Rng.FRand() < Def.MutationChance * Scale)
		{
			const int32 Delta = Rng.FRand() < 0.5f ? -1 : 1;
			Child.SetModule(Index, FMath::Clamp(Child.GetModule(Index) + Delta, Def.MinLevel, Def.MaxLevel));
		}
	}

	Child.Hue = FMath::Frac(Child.Hue + Rng.FRandRange(-HueDrift, HueDrift) + 1.f);
	return Child;
}

FEvoCreatureStats UEvoGenomeConfig::ComputeStats(const FEvoGenome& G, const FEvoCreatureTuning& T, TConstArrayView<TObjectPtr<UEvoEnvironmentFactor>> Factors) const
{
	const FCoreIndices& C = GetCore();
	FEvoCreatureStats S;

	const float Size = G.Get(C.Size);
	const float SpeedValue = G.Get(C.Speed);
	const float Vision = G.Get(C.Vision);
	const float Metabolism = G.Get(C.Metabolism);
	const float Fertility = C.Fertility != INDEX_NONE ? G.Get(C.Fertility) : 0.f;
	const float Defense = C.Defense != INDEX_NONE ? G.Get(C.Defense) : 0.f;
	const float MetaOffset = Metabolism - 0.5f;
	const int32 ExtraLegPairs = FMath::Max(0, GetLegPairs(G) - 1);

	S.BodyMass = FMath::Lerp(T.MinBodyMass, T.MaxBodyMass, Size);
	S.MaxEnergy = T.EnergyPerMass * S.BodyMass;

	// Every trait has a price: this is what makes selection interesting.
	float TraitCost = 1.f;
	for (int32 Index = 0; Index < NumGenes(); ++Index)
	{
		TraitCost += Genes[Index].EnergyCost * G.Genes[Index];
	}
	for (int32 Index = 0; Index < NumModules(); ++Index)
	{
		TraitCost += Modules[Index].EnergyCostPerLevel * FMath::Max(0, G.GetModule(Index) - Modules[Index].MinLevel);
	}

	const float MetabolismBurn = FMath::Max(0.3f, 1.f + MetaOffset * T.MetabolismBurnScale);
	const float MassFactor = T.FixedBurnFraction + (1.f - T.FixedBurnFraction) * FMath::Pow(S.BodyMass, 0.75f);
	S.BaseBurn = T.BaseBurnPerMass * MassFactor * TraitCost * MetabolismBurn;

	const float SizeLink = 1.f - SizeSpeedPenalty * Size;
	const float ArmourLink = 1.f - DefenseSpeedPenalty * Defense;
	const float LegBonus = 1.f + LegPairSpeedBonus * (ExtraLegPairs - 1);
	const float MetaSpeed = FMath::Max(0.3f, 1.f + MetaOffset * T.MetabolismSpeedBonus);
	S.Speed = FMath::Lerp(T.MinSpeed, T.MaxSpeed, SpeedValue) * SizeLink * ArmourLink * LegBonus * MetaSpeed;
	S.MoveBurn = T.MoveBurnPerSpeed * S.Speed * S.BodyMass * MetabolismBurn;

	S.EatRate = T.EatRatePerMass * S.BodyMass * FMath::Max(0.3f, 1.f + MetaOffset * 0.5f);
	S.VisionRings = FMath::Clamp(FMath::RoundToInt(FMath::Lerp(float(T.MinVisionRings), float(T.MaxVisionRings), Vision)), T.MinVisionRings, T.MaxVisionRings);

	const float LifeScale = FMath::Max(0.3f, 1.f - MetaOffset * T.MetabolismLifeScale);
	const float GrowthScale = FMath::Max(0.3f, 1.f - MetaOffset * T.MetabolismGrowthScale);
	S.Lifespan = T.Lifespan * LifeScale * FMath::Lerp(0.9f, 1.2f, Size);
	S.MaturityAge = T.MaturityAge * GrowthScale * FMath::Lerp(0.95f, 1.15f, Size);
	S.ReproCooldown = T.ReproCooldown * GrowthScale;
	S.LitterSize = FMath::Clamp(1 + FMath::FloorToInt(Fertility * MaxLitterSize * 0.999f), 1, FMath::Max(1, MaxLitterSize));
	S.Defense = Defense;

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

float UEvoGenomeConfig::GeneticDistance(const float* A, const float* B) const
{
	double Sum = 0.0;
	double Weights = 0.0;
	for (int32 Index = 0; Index < NumGenes(); ++Index)
	{
		const float W = Genes[Index].SpeciationWeight;
		const float Range = FMath::Max(Genes[Index].MaxValue - Genes[Index].MinValue, 0.05f);
		const float D = (A[Index] - B[Index]) / Range;
		Sum += W * D * D;
		Weights += W;
	}
	return Weights > 0.0 ? static_cast<float>(FMath::Sqrt(Sum / Weights)) : 0.f;
}

float UEvoGenomeConfig::GeneticDistance(const FEvoGenome& A, const FEvoGenome& B) const
{
	return GeneticDistance(A.Genes, B.Genes);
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
