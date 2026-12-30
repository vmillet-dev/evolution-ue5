// Evolution — two groups within a species.

#include "Simulation/EvoSplit.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Simulation/EvoSimulationConfig.h"

namespace
{
	/** Counts the two groups and works out their centres. False: one of them is empty, and the centres stay as they were. */
	bool CentreGroups(TConstArrayView<const float*> Genes, int32 NumGenes, FEvoPartition& Out)
	{
		double Sums[2][EvoMaxGenes] = {};
		Out.Count[1] = 0;
		for (int32 Member = 0; Member < Genes.Num(); ++Member)
		{
			const int32 Side = Out.InSecond[Member];
			Out.Count[1] += Side;
			for (int32 Gene = 0; Gene < NumGenes; ++Gene)
			{
				Sums[Side][Gene] += Genes[Member][Gene];
			}
		}
		Out.Count[0] = Genes.Num() - Out.Count[1];
		if (Out.Count[0] == 0 || Out.Count[1] == 0)
		{
			return false;
		}
		for (int32 Gene = 0; Gene < NumGenes; ++Gene)
		{
			Out.Centre[0][Gene] = static_cast<float>(Sums[0][Gene] / Out.Count[0]);
			Out.Centre[1][Gene] = static_cast<float>(Sums[1][Gene] / Out.Count[1]);
		}
		return true;
	}

	/** The member farthest from these genes. */
	int32 FindFarthest(TConstArrayView<const float*> Genes, const float* From, TFunctionRef<float(const float*, const float*)> Distance)
	{
		int32 Out = 0;
		float Far = -1.f;
		for (int32 Member = 0; Member < Genes.Num(); ++Member)
		{
			const float Here = Distance(Genes[Member], From);
			if (Here > Far)
			{
				Far = Here;
				Out = Member;
			}
		}
		return Out;
	}
}

FEvoPartition EvoSplit::Cluster(TConstArrayView<const float*> Genes, const float* Mean, int32 NumGenes, TFunctionRef<float(const float*, const float*)> Distance)
{
	FEvoPartition Out;
	Out.InSecond.Init(0, Genes.Num());
	if (Genes.IsEmpty())
	{
		return Out;
	}
	const int32 First = FindFarthest(Genes, Mean, Distance), Second = FindFarthest(Genes, Genes[First], Distance);
	FMemory::Memcpy(Out.Centre[0], Genes[First], sizeof(Out.Centre[0]));
	FMemory::Memcpy(Out.Centre[1], Genes[Second], sizeof(Out.Centre[1]));
	// Four rounds are enough for groups that stand apart, and those that do not are of no interest here.
	for (int32 Round = 0; Round < 4; ++Round)
	{
		for (int32 Member = 0; Member < Genes.Num(); ++Member)
		{
			Out.InSecond[Member] = Distance(Genes[Member], Out.Centre[1]) < Distance(Genes[Member], Out.Centre[0]);
		}
		if (!CentreGroups(Genes, NumGenes, Out))
		{
			break;
		}
	}
	return Out;
}

FEvoPartition EvoSplit::Share(TConstArrayView<const float*> Genes, TArray<uint8>&& InSecond, int32 NumGenes)
{
	FEvoPartition Out;
	Out.InSecond = MoveTemp(InSecond);
	CentreGroups(Genes, NumGenes, Out);
	return Out;
}

FEvoGroupGap EvoSplit::Compare(const FEvoGroupProfile (&Profiles)[2], const FEvoPartition& Groups, int32 NumFoods, const UEvoSimulationConfig& Rules, const UEvoGenomeConfig& Genome)
{
	const FEvoGroupProfile& A = Profiles[0];
	const FEvoGroupProfile& B = Profiles[1];
	FEvoGroupGap Out;

	// Visible body: size, coat, and the body plan's segment lengths (legs, trunk, neck, tail).
	const FEvoBodyPlanTuning& Plan = Genome.BodyPlan;
	for (const FName Id : { FName("Size"), FName("Fur"), Plan.LegLengthTrait, FName("Pigment"), Plan.BodyLengthTrait, Plan.NeckLengthTrait, Plan.TailLengthTrait })
	{
		const int32 Gene = Genome.FindGene(Id);
		if (Gene != INDEX_NONE)
		{
			Out.Shape = FMath::Max(Out.Shape, FMath::Abs(Groups.Centre[0][Gene] - Groups.Centre[1][Gene]));
		}
	}
	for (int32 Module = 0; Module < Genome.NumModules(); ++Module)
	{
		const FEvoModuleDefinition& Definition = Genome.Modules[Module];
		Out.Shape = FMath::Max(Out.Shape, FMath::Abs(A.Modules[Module] - B.Modules[Module]) / FMath::Max(1, Definition.MaxLevel - Definition.MinLevel));
	}
	Out.Body = FMath::Max(FMath::Max(FMath::Abs(A.Bearing - B.Bearing) / 4.f, FMath::Abs(A.Traction - B.Traction)),
		FMath::Max(FMath::Abs(A.Upright - B.Upright), FMath::Abs(A.Expressed - B.Expressed) / 8.f));

	Out.bClimate = FMath::Abs(A.Climate - B.Climate) >= Rules.ThermalGap && (A.Comfort - B.Comfort) * FMath::Sign(A.Climate - B.Climate) >= Rules.ThermalGap * 0.5f;

	Out.Canopy = FMath::Abs(A.Canopy - B.Canopy);
	Out.Climbers = FMath::Abs(A.Climbers - B.Climbers);
	Out.bCanopyNiche = Out.Canopy >= Rules.CanopyGap;
	// Every layer counts like the canopy (burrows, water, seabed, air, undergrowth), and so does a local diet apart.
	for (int32 Layer = 0; Layer < EvoLayerCount && Rules.bNicheAllLayers; ++Layer)
	{
		Out.bLayerNiche |= Layer != EvoCanopyLayer && FMath::Abs(A.Access[Layer] - B.Access[Layer]) >= Rules.CanopyGap;
	}
	// Overlap of the diets (Pianka): 1 for the same foods in the same shares.
	double Dot = 0.0, NormA = 0.0, NormB = 0.0;
	for (int32 Food = 0; Food < NumFoods; ++Food)
	{
		Dot += A.Diet[Food] * B.Diet[Food];
		NormA += A.Diet[Food] * A.Diet[Food];
		NormB += B.Diet[Food] * B.Diet[Food];
	}
	const float Overlap = NormA > 0.0 && NormB > 0.0 ? static_cast<float>(Dot / FMath::Sqrt(NormA * NormB)) : 1.f;
	Out.bDietNiche = Rules.NicheDietOverlap > 0.f && Overlap < Rules.NicheDietOverlap;
	return Out;
}
