// Evolution — data asset describing every gene (display, mutation range, energy cost).

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Genetics/EvoGenome.h"
#include "EvoGenomeConfig.generated.h"

struct FEvoCreatureTuning;

/** Designer-facing description of one gene. */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoGeneDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display")
	FText DisplayName;

	/** One sentence: what the gene changes for survival. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display", meta = (MultiLine = true))
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display")
	FLinearColor UIColor = FLinearColor(0.4f, 0.8f, 0.7f);

	/** Standard deviation of the random variation applied at each birth. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mutation", meta = (ClampMin = "0", ClampMax = "0.5"))
	float MutationSigma = 0.05f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mutation", meta = (ClampMin = "0", ClampMax = "1"))
	float MinValue = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mutation", meta = (ClampMin = "0", ClampMax = "1"))
	float MaxValue = 1.f;

	/** Extra fraction of basal energy burn when the gene is at 1 (the price of the trait). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Energy", meta = (ClampMin = "0"))
	float EnergyCost = 0.25f;
};

/**
 * Every gene parameter lives here so the genetics can be tuned without recompiling.
 */
UCLASS(BlueprintType)
class EVOLUTION_API UEvoGenomeConfig : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UEvoGenomeConfig();

	UPROPERTY(EditAnywhere, Category = "Genes", meta = (ArraySizeEnum = "/Script/evolution.EEvoGene"))
	FEvoGeneDefinition Genes[6];

	/** Probability that a given gene mutates at birth. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mutation", meta = (ClampMin = "0", ClampMax = "1"))
	float MutationChancePerGene = 0.6f;

	/** Global multiplier on every gene's sigma (tuning knob, also exposed as a console variable). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mutation", meta = (ClampMin = "0"))
	float GlobalMutationScale = 1.f;

	/** Rare structural mutation: gain or lose a pair of legs. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mutation", meta = (ClampMin = "0", ClampMax = "1"))
	float LegPairMutationChance = 0.01f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mutation", meta = (ClampMin = "1", ClampMax = "3"))
	int32 MinLegPairs = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mutation", meta = (ClampMin = "1", ClampMax = "3"))
	int32 MaxLegPairs = 3;

	/** Hue drift per birth (lineage colour stays recognisable). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mutation", meta = (ClampMin = "0", ClampMax = "0.1"))
	float HueDrift = 0.004f;

	/** Linked genes: a big body caps the reachable speed (0 = no link, 1 = max size halves speed). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Linked genes", meta = (ClampMin = "0", ClampMax = "1"))
	float SizeSpeedPenalty = 0.25f;

	/** Energy cost of each pair of legs beyond the first (fraction of basal burn). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Energy", meta = (ClampMin = "0"))
	float LegPairEnergyCost = 0.08f;

	/** Speed bonus of each pair of legs beyond the first. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Energy", meta = (ClampMin = "0"))
	float LegPairSpeedBonus = 0.12f;

	/** Returns a mutated copy of Parent. */
	FEvoGenome Mutate(const FEvoGenome& Parent, FRandomStream& Rng, float MutationScale = 1.f) const;

	/** Derives the survival statistics of a genome. */
	FEvoCreatureStats ComputeStats(const FEvoGenome& Genome, const FEvoCreatureTuning& Tuning) const;

	/** Temperature limits only (used by the UI and objectives). */
	void ComputeTemperatureLimits(const FEvoGenome& Genome, const FEvoCreatureTuning& Tuning, float& OutColdLimit, float& OutHeatLimit) const;

	UFUNCTION(BlueprintPure, Category = "Evolution|Genetics")
	FText GetGeneDisplayName(EEvoGene Gene) const { return Genes[EvoGene::Index(Gene)].DisplayName; }

	UFUNCTION(BlueprintPure, Category = "Evolution|Genetics")
	FText GetGeneDescription(EEvoGene Gene) const { return Genes[EvoGene::Index(Gene)].Description; }

	UFUNCTION(BlueprintPure, Category = "Evolution|Genetics")
	FLinearColor GetGeneColor(EEvoGene Gene) const { return Genes[EvoGene::Index(Gene)].UIColor; }

	const FEvoGeneDefinition& GetGene(EEvoGene Gene) const { return Genes[EvoGene::Index(Gene)]; }
};
