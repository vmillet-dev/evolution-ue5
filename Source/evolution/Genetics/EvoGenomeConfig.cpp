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
	Core.bValid = false;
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
	return Genome;
}

FEvoGenome UEvoGenomeConfig::MakeGenome(const TMap<FName, float>& Values, int32 LegPairs, float Hue) const
{
	FEvoGenome Genome = MakeDefaultGenome();
	for (const TPair<FName, float>& Pair : Values)
	{
		Genome.Set(FindGene(Pair.Key), Pair.Value);
	}
	Genome.LegPairs = LegPairs;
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

	if (Rng.FRand() < LegPairMutationChance * Scale)
	{
		const int32 Delta = Rng.FRand() < 0.5f ? -1 : 1;
		Child.LegPairs = FMath::Clamp(Child.LegPairs + Delta, MinLegPairs, MaxLegPairs);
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
	const int32 ExtraLegPairs = FMath::Max(0, G.LegPairs - 1);

	S.BodyMass = FMath::Lerp(T.MinBodyMass, T.MaxBodyMass, Size);
	S.MaxEnergy = T.EnergyPerMass * S.BodyMass;

	// Every trait has a price: this is what makes selection interesting.
	float TraitCost = 1.f;
	for (int32 Index = 0; Index < NumGenes(); ++Index)
	{
		TraitCost += Genes[Index].EnergyCost * G.Genes[Index];
	}
	TraitCost += LegPairEnergyCost * ExtraLegPairs;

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
