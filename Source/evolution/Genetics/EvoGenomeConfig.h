// Evolution — data asset describing every gene (display, mutation range, energy cost).

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Genetics/EvoGenome.h"
#include "EvoGenomeConfig.generated.h"

struct FEvoCreatureTuning;
class UEvoEnvironmentFactor;

/** The three kinds of genes of the vision (2.1, 5.2): what the organism is, how its traits are expressed, how it tends to behave. */
UENUM(BlueprintType)
enum class EEvoGeneCategory : uint8
{
	/** Basic biology: size, metabolism, senses, tolerances, fertility... */
	Fundamental	UMETA(DisplayName = "Fundamental"),
	/** Regulation: how much a trait or a module is developed (proportions, fur density, pigments...). */
	Regulation	UMETA(DisplayName = "Regulation"),
	/** Behavioural predisposition: sociability, caution, aggressiveness... */
	Behaviour	UMETA(DisplayName = "Behaviour")
};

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

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
	EEvoGeneCategory Category = EEvoGeneCategory::Fundamental;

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
 * A morphological module: a body structure a genome has at some level (legs: number of pairs; a wing
 * or a shell: 0 absent, 1 present...). Levels change by rare structural mutations, one step at a time.
 */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoModuleDefinition
{
	GENERATED_BODY()

	/** Stable name used by formulas, visuals and saves to find the module. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
	FName Id;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display", meta = (MultiLine = true))
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Level", meta = (ClampMin = "0", ClampMax = "254"))
	int32 MinLevel = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Level", meta = (ClampMin = "0", ClampMax = "254"))
	int32 MaxLevel = 1;

	/** Level of genomes that do not set it (new modules added to an existing game, data made before). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Level", meta = (ClampMin = "0", ClampMax = "254"))
	int32 DefaultLevel = 0;

	/** Probability, at each birth, that the level moves one step up or down. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mutation", meta = (ClampMin = "0", ClampMax = "1"))
	float MutationChance = 0.01f;

	/** Extra fraction of basal energy burn for each level above MinLevel (the price of the structure). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Energy", meta = (ClampMin = "0"))
	float EnergyCostPerLevel = 0.05f;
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

	/**
	 * Gene list (at most 64). The index of a gene is its slot in every genome. Saves find genes by Id, so
	 * genes can be added, removed or reordered; genomes stored in data assets (levels, powers) use slots.
	 */
	UPROPERTY(EditAnywhere, Category = "Genes", meta = (TitleProperty = "Id"))
	TArray<FEvoGeneDefinition> Genes;

	/** Morphological modules (at most 16). Same rules as genes: the index is the slot, saves use the Id. */
	UPROPERTY(EditAnywhere, Category = "Modules", meta = (TitleProperty = "Id"))
	TArray<FEvoModuleDefinition> Modules;

	/** Set once Modules has been filled (configs made before modules get the Legs module on load). */
	UPROPERTY()
	bool bModulesInitialized = false;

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

	/** Module counting leg pairs: speed bonus, leg layout of the visuals (None = always 2 pairs). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Core modules")
	FName LegsModule = TEXT("Legs");

	// --- Mutation ---
	/** Probability that a given gene mutates at birth. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mutation", meta = (ClampMin = "0", ClampMax = "1"))
	float MutationChancePerGene = 0.6f;

	/** Global multiplier on every gene's sigma (tuning knob, also exposed as a console variable). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mutation", meta = (ClampMin = "0"))
	float GlobalMutationScale = 1.f;

	// --- Legacy: settings of the leg pairs before modules; they only build the Legs module of older configs ---
	UPROPERTY(EditAnywhere, Category = "Legacy", meta = (ClampMin = "0", ClampMax = "1"))
	float LegPairMutationChance = 0.01f;

	UPROPERTY(EditAnywhere, Category = "Legacy", meta = (ClampMin = "1", ClampMax = "3"))
	int32 MinLegPairs = 1;

	UPROPERTY(EditAnywhere, Category = "Legacy", meta = (ClampMin = "1", ClampMax = "3"))
	int32 MaxLegPairs = 3;

	UPROPERTY(EditAnywhere, Category = "Legacy", meta = (ClampMin = "0"))
	float LegPairEnergyCost = 0.08f;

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

	/** Speed bonus of each pair of legs beyond the second (malus with a single pair). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Energy", meta = (ClampMin = "0"))
	float LegPairSpeedBonus = 0.12f;

	// --- API ---
	int32 NumGenes() const { return FMath::Min(Genes.Num(), EvoMaxGenes); }
	int32 NumModules() const { return FMath::Min(Modules.Num(), EvoMaxModules); }

	/** Index of a module in genomes, INDEX_NONE if unknown. */
	UFUNCTION(BlueprintPure, Category = "Evolution|Genetics")
	int32 FindModule(FName ModuleId) const;

	/** Level of a named module in a genome (0 if the module does not exist). */
	UFUNCTION(BlueprintPure, Category = "Evolution|Genetics")
	int32 GetModuleLevel(const FEvoGenome& Genome, FName ModuleId) const;

	/** Leg pairs of a genome (2 when the config has no legs module). */
	UFUNCTION(BlueprintPure, Category = "Evolution|Genetics")
	int32 GetLegPairs(const FEvoGenome& Genome) const;

	int32 GetLegsModuleIndex() const { return GetCore().Legs; }

	/**
	 * Makes a genome coming from data (level, power, older save) valid for this config: unset or
	 * out-of-range module levels get their default (the legacy LegPairs field for the legs module).
	 */
	void Sanitize(FEvoGenome& Genome) const;

	/** Gene / module Ids in slot order: what saves store to find them again. */
	TArray<FName> MakeGeneLayout() const;
	TArray<FName> MakeModuleLayout() const;

	/** Gene layout of saves that did not store one (versions 1 to 3). */
	static TArray<FName> GetLegacyGeneLayout(int32 SaveVersion);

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
		int32 Legs = INDEX_NONE;
		bool bValid = false;
	};
	const FCoreIndices& GetCore() const;

	mutable FCoreIndices Core;

	/** Configs made before modules: builds the Legs module from the legacy settings. */
	void UpgradeModules();
};

/**
 * Moves genome values from one layout of gene / module Ids to another (a save made with another
 * gene list). Target slots missing from the source get GeneFill / ModuleFill.
 */
struct EVOLUTION_API FEvoGenomeRemap
{
	/** Per target slot: slot in the source layout, INDEX_NONE when the source does not have it. */
	TArray<int32> GeneSource;
	TArray<int32> ModuleSource;
	TArray<float> GeneFill;
	TArray<uint8> ModuleFill;
	bool bIdentity = true;

	/** Fills default to 0.5 for genes and EvoModuleUnset for modules (Sanitize then gives the default level). */
	static FEvoGenomeRemap Make(TConstArrayView<FName> SourceGenes, TConstArrayView<FName> SourceModules, TConstArrayView<FName> TargetGenes, TConstArrayView<FName> TargetModules);

	void Apply(FEvoGenome& Genome) const;
	/** Gene statistics: missing genes get GeneFill, or 0 for deviations. */
	void Apply(FEvoGeneVector& Vector, bool bDeviation) const;
};
