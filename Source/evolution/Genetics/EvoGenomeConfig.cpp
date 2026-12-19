// Evolution — genome configuration, mutation and stat derivation.

#include "Genetics/EvoGenomeConfig.h"
#include "Simulation/EvoSimulationConfig.h"

#define LOCTEXT_NAMESPACE "EvoGenetics"

UEvoGenomeConfig::UEvoGenomeConfig()
{
	auto Define = [this](EEvoGene Gene, const FText& Name, const FText& Description, const FLinearColor& Color, float Sigma, float Cost)
	{
		FEvoGeneDefinition& Def = Genes[EvoGene::Index(Gene)];
		Def.DisplayName = Name;
		Def.Description = Description;
		Def.UIColor = Color;
		Def.MutationSigma = Sigma;
		Def.EnergyCost = Cost;
	};

	Define(EEvoGene::Size, LOCTEXT("GeneSize", "Size"),
		LOCTEXT("GeneSizeDesc", "Bigger bodies store more energy and resist cold, but need more food."),
		FLinearColor(0.93f, 0.62f, 0.36f), 0.05f, 0.f);
	Define(EEvoGene::Speed, LOCTEXT("GeneSpeed", "Speed"),
		LOCTEXT("GeneSpeedDesc", "Longer legs reach food faster, at a higher energy cost."),
		FLinearColor(0.42f, 0.80f, 0.93f), 0.05f, 0.30f);
	Define(EEvoGene::Vision, LOCTEXT("GeneVision", "Vision"),
		LOCTEXT("GeneVisionDesc", "Bigger eyes spot food and better climates from further away."),
		FLinearColor(0.75f, 0.62f, 0.95f), 0.05f, 0.20f);
	Define(EEvoGene::ColdTolerance, LOCTEXT("GeneCold", "Cold tolerance"),
		LOCTEXT("GeneColdDesc", "A thick, pale fur protects from cold but suffers in the heat."),
		FLinearColor(0.70f, 0.88f, 1.00f), 0.08f, 0.22f);
	Define(EEvoGene::HeatTolerance, LOCTEXT("GeneHeat", "Heat tolerance"),
		LOCTEXT("GeneHeatDesc", "Large ears release heat: comfortable in hot lands, fragile in the cold."),
		FLinearColor(1.00f, 0.55f, 0.40f), 0.08f, 0.2f);
	Define(EEvoGene::Metabolism, LOCTEXT("GeneMetabolism", "Metabolism"),
		LOCTEXT("GeneMetabolismDesc", "A fast metabolism means faster growth and movement, but a shorter, hungrier life."),
		FLinearColor(0.60f, 0.92f, 0.52f), 0.05f, 0.f);
}

FEvoGenome UEvoGenomeConfig::Mutate(const FEvoGenome& Parent, FRandomStream& Rng, float MutationScale) const
{
	FEvoGenome Child = Parent;
	const float Scale = GlobalMutationScale * MutationScale;

	for (int32 Index = 0; Index < EvoGeneCount; ++Index)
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

void UEvoGenomeConfig::ComputeTemperatureLimits(const FEvoGenome& G, const FEvoCreatureTuning& T, float& OutColdLimit, float& OutHeatLimit) const
{
	const float Size = G.Get(EEvoGene::Size);
	const float Cold = G.Get(EEvoGene::ColdTolerance);
	const float Heat = G.Get(EEvoGene::HeatTolerance);

	OutColdLimit = FMath::Lerp(T.ColdLimitAtZero, T.ColdLimitAtOne, Cold) + T.HeatColdPenalty * Heat - T.SizeColdBonus * Size;
	OutHeatLimit = FMath::Lerp(T.HeatLimitAtZero, T.HeatLimitAtOne, Heat) - T.FurHeatPenalty * Cold - T.SizeHeatPenalty * Size;

	// Keep a minimal comfort window so no genome is unviable everywhere.
	if (OutHeatLimit < OutColdLimit + 8.f)
	{
		const float Mid = 0.5f * (OutHeatLimit + OutColdLimit);
		OutColdLimit = Mid - 4.f;
		OutHeatLimit = Mid + 4.f;
	}
}

FEvoCreatureStats UEvoGenomeConfig::ComputeStats(const FEvoGenome& G, const FEvoCreatureTuning& T) const
{
	FEvoCreatureStats S;

	const float Size = G.Get(EEvoGene::Size);
	const float SpeedGene = G.Get(EEvoGene::Speed);
	const float Vision = G.Get(EEvoGene::Vision);
	const float Metabolism = G.Get(EEvoGene::Metabolism);
	const float MetaOffset = Metabolism - 0.5f;
	const int32 ExtraLegPairs = FMath::Max(0, G.LegPairs - 1);

	S.BodyMass = FMath::Lerp(T.MinBodyMass, T.MaxBodyMass, Size);
	S.MaxEnergy = T.EnergyPerMass * S.BodyMass;

	// Every trait has a price: this is what makes selection interesting.
	float TraitCost = 1.f;
	for (int32 Index = 0; Index < EvoGeneCount; ++Index)
	{
		TraitCost += Genes[Index].EnergyCost * G.Genes[Index];
	}
	TraitCost += LegPairEnergyCost * ExtraLegPairs;

	const float MetabolismBurn = FMath::Max(0.3f, 1.f + MetaOffset * T.MetabolismBurnScale);
	const float MassFactor = T.FixedBurnFraction + (1.f - T.FixedBurnFraction) * FMath::Pow(S.BodyMass, 0.75f);
	S.BaseBurn = T.BaseBurnPerMass * MassFactor * TraitCost * MetabolismBurn;

	const float SizeLink = 1.f - SizeSpeedPenalty * Size;
	const float LegBonus = 1.f + LegPairSpeedBonus * (ExtraLegPairs - 1);
	const float MetaSpeed = FMath::Max(0.3f, 1.f + MetaOffset * T.MetabolismSpeedBonus);
	S.Speed = FMath::Lerp(T.MinSpeed, T.MaxSpeed, SpeedGene) * SizeLink * LegBonus * MetaSpeed;
	S.MoveBurn = T.MoveBurnPerSpeed * S.Speed * S.BodyMass * MetabolismBurn;

	S.EatRate = T.EatRatePerMass * S.BodyMass * FMath::Max(0.3f, 1.f + MetaOffset * 0.5f);
	S.VisionRings = FMath::Clamp(FMath::RoundToInt(FMath::Lerp(float(T.MinVisionRings), float(T.MaxVisionRings), Vision)), T.MinVisionRings, T.MaxVisionRings);

	ComputeTemperatureLimits(G, T, S.ColdLimit, S.HeatLimit);

	const float LifeScale = FMath::Max(0.3f, 1.f - MetaOffset * T.MetabolismLifeScale);
	const float GrowthScale = FMath::Max(0.3f, 1.f - MetaOffset * T.MetabolismGrowthScale);
	S.Lifespan = T.Lifespan * LifeScale * FMath::Lerp(0.9f, 1.2f, Size);
	S.MaturityAge = T.MaturityAge * GrowthScale * FMath::Lerp(0.95f, 1.15f, Size);
	S.ReproCooldown = T.ReproCooldown * GrowthScale;
	return S;
}

#undef LOCTEXT_NAMESPACE
