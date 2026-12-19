// Evolution — data asset describing every gene (display, mutation range, energy cost).

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Genetics/EvoGenome.h"
#include "EvoGenomeConfig.generated.h"

struct FEvoCreatureTuning;
class UEvoEnvironmentFactor;

/** Designer-facing description of one gene. */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoGeneDefinition
{
	GENERATED_BODY()

	/** Stable name used by formulas, environment factors and creature visuals to find the gene. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
	FName Id;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display")
	FText DisplayName;

	/** One sentence: what the gene changes for survival. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display", meta = (MultiLine = true))
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display")
	FLinearColor UIColor = FLinearColor(0.4f, 0.8f, 0.7f);

	/** Value of the gene in genomes that do not set it (new genes added to an existing game). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mutation", meta = (ClampMin = "0", ClampMax = "1"))
	float DefaultValue = 0.5f;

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

	/** Weight of the gene in the genetic distance used to detect new species. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speciation", meta = (ClampMin = "0"))
	float SpeciationWeight = 1.f;
};

/**
 * Every gene lives here, so genetics can be extended and tuned without recompiling:
 * add an entry to Genes, then reference its Id from an environment factor (tolerance), a
 * creature visual part (shape) or one of the core gene slots below (body formulas).
 */
UCLASS(BlueprintType)
class EVOLUTION_API UEvoGenomeConfig : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UEvoGenomeConfig();

	/** Gene list (at most 16). The index of a gene in this list is its slot in every genome. */
	UPROPERTY(EditAnywhere, Category = "Genes", meta = (TitleProperty = "Id"))
	TArray<FEvoGeneDefinition> Genes;

	// --- Core genes: which gene drives each built-in formula (None = neutral value 0.5) ---
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Core genes")
	FName SizeGene = TEXT("Size");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Core genes")
	FName SpeedGene = TEXT("Speed");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Core genes")
	FName VisionGene = TEXT("Vision");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Core genes")
	FName MetabolismGene = TEXT("Metabolism");

	/** More offspring per birth, each with less energy (r / K strategy). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Core genes")
	FName FertilityGene = TEXT("Fertility");

	/** Horns and armour against predators. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Core genes")
	FName DefenseGene = TEXT("Defense");

	// --- Mutation ---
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

	// --- Linked genes ---
	/** A big body caps the reachable speed (0 = no link, 1 = max size halves speed). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Linked genes", meta = (ClampMin = "0", ClampMax = "1"))
	float SizeSpeedPenalty = 0.25f;

	/** Heavy horns and armour slow the creature down (fraction of speed lost at defense 1). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Linked genes", meta = (ClampMin = "0", ClampMax = "1"))
	float DefenseSpeedPenalty = 0.15f;

	/** Largest litter, reached at fertility 1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Linked genes", meta = (ClampMin = "1", ClampMax = "4"))
	int32 MaxLitterSize = 3;

	/** Energy cost of each pair of legs beyond the first (fraction of basal burn). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Energy", meta = (ClampMin = "0"))
	float LegPairEnergyCost = 0.08f;

	/** Speed bonus of each pair of legs beyond the first. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Energy", meta = (ClampMin = "0"))
	float LegPairSpeedBonus = 0.12f;

	// --- API ---
	int32 NumGenes() const { return FMath::Min(Genes.Num(), EvoMaxGenes); }

	/** Index of a gene in genomes, INDEX_NONE if unknown. */
	UFUNCTION(BlueprintPure, Category = "Evolution|Genetics")
	int32 FindGene(FName GeneId) const;

	/** A genome with every gene at its default value. */
	UFUNCTION(BlueprintPure, Category = "Evolution|Genetics")
	FEvoGenome MakeDefaultGenome() const;

	/** Default genome with some genes overridden by name. */
	FEvoGenome MakeGenome(const TMap<FName, float>& Values, int32 LegPairs = 2, float Hue = 0.33f) const;

	/** Value of a named gene in a genome (0.5 if the gene does not exist). */
	UFUNCTION(BlueprintPure, Category = "Evolution|Genetics")
	float GetGeneValue(const FEvoGenome& Genome, FName GeneId) const;

	/** Returns a mutated copy of Parent. */
	FEvoGenome Mutate(const FEvoGenome& Parent, FRandomStream& Rng, float MutationScale = 1.f) const;

	/** Derives the survival statistics of a genome (environment factors give the comfort ranges). */
	FEvoCreatureStats ComputeStats(const FEvoGenome& Genome, const FEvoCreatureTuning& Tuning, TConstArrayView<TObjectPtr<UEvoEnvironmentFactor>> Factors) const;

	/** Weighted genetic distance in [0, 1] (0 = identical). */
	float GeneticDistance(const FEvoGenome& A, const FEvoGenome& B) const;
	float GeneticDistance(const float* A, const float* B) const;

	UFUNCTION(BlueprintPure, Category = "Evolution|Genetics")
	FText GetGeneDisplayName(int32 GeneIndex) const { return Genes.IsValidIndex(GeneIndex) ? Genes[GeneIndex].DisplayName : FText::GetEmpty(); }

	UFUNCTION(BlueprintPure, Category = "Evolution|Genetics")
	FText GetGeneDescription(int32 GeneIndex) const { return Genes.IsValidIndex(GeneIndex) ? Genes[GeneIndex].Description : FText::GetEmpty(); }

	UFUNCTION(BlueprintPure, Category = "Evolution|Genetics")
	FLinearColor GetGeneColor(int32 GeneIndex) const { return Genes.IsValidIndex(GeneIndex) ? Genes[GeneIndex].UIColor : FLinearColor::White; }

	const FEvoGeneDefinition* GetGene(int32 GeneIndex) const { return Genes.IsValidIndex(GeneIndex) ? &Genes[GeneIndex] : nullptr; }

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif
	virtual void PostLoad() override;

private:
	struct FCoreIndices
	{
		int32 Size = INDEX_NONE;
		int32 Speed = INDEX_NONE;
		int32 Vision = INDEX_NONE;
		int32 Metabolism = INDEX_NONE;
		int32 Fertility = INDEX_NONE;
		int32 Defense = INDEX_NONE;
		bool bValid = false;
	};
	const FCoreIndices& GetCore() const;

	mutable FCoreIndices Core;
};
