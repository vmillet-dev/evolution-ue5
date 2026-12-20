// Evolution — checks the charters, capacities, forms and reference paths against the real assets.

#pragma once

#include "CoreMinimal.h"

class UEvoGenomeConfig;
class UEvoSimulationConfig;
class UEvoPartCatalog;
class UEvoFieldSenseCatalog;
class UEvoFormCatalog;
class UEvoPathCatalog;

/** Everything a validation reads: the assets of the project, or copies made wrong on purpose. */
struct FEvoValidationSet
{
	UEvoGenomeConfig* Genome = nullptr;
	UEvoSimulationConfig* Simulation = nullptr;
	UEvoPartCatalog* Parts = nullptr;
	UEvoFieldSenseCatalog* Fields = nullptr;
	UEvoFormCatalog* Forms = nullptr;
	UEvoPathCatalog* Paths = nullptr;

	bool Load();
	/** Copies in memory: changing them never touches an asset. */
	FEvoValidationSet Duplicate() const;
};

struct FEvoValidationIssue
{
	/** A draft sheet only gets notes: what it still lacks. */
	bool bError = true;
	FString Asset;
	FString Entry;
	FString Field;
	FString Value;
	FString Expected;
	FString ToString() const;
};

/** -run=EvoBuildContent -ValidateEvolution: validates the project, then checks that wrong copies are refused. */
class FEvoEvolutionValidator
{
public:
	static TArray<FEvoValidationIssue> Validate(const FEvoValidationSet& Set);
	/** Returns the process exit code: 0 when the project is valid and every counter-example is refused. */
	static int32 Run();
};
