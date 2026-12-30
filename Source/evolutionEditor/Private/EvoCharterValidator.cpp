// Evolution — the charters checked by the editor.

#include "EvoCharterValidator.h"
#include "EvoEvolutionValidator.h"
#include "Charter/EvoCharterCatalog.h"
#include "Charter/EvoFormCatalog.h"
#include "Charter/EvoPathCatalog.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Simulation/EvoSimulationConfig.h"

#define LOCTEXT_NAMESPACE "EvoCharterValidator"

bool UEvoCharterValidator::CanValidateAsset_Implementation(const FAssetData& InAssetData, UObject* InObject, FDataValidationContext& InContext) const
{
	return InObject && (InObject->IsA<UEvoGenomeConfig>() || InObject->IsA<UEvoSimulationConfig>() || InObject->IsA<UEvoPartCatalog>() || InObject->IsA<UEvoFieldSenseCatalog>() || InObject->IsA<UEvoFormCatalog>() || InObject->IsA<UEvoPathCatalog>());
}

EDataValidationResult UEvoCharterValidator::ValidateLoadedAsset_Implementation(const FAssetData& InAssetData, UObject* InAsset, FDataValidationContext& Context)
{
	FEvoValidationSet Project;
	if (!Project.Load())
	{
		AssetFails(InAsset, LOCTEXT("Missing", "DA_Genome and DA_SimulationConfig must name the four catalogues of the charters."));
		return GetValidationResult();
	}
	for (const FEvoValidationIssue& Issue : FEvoEvolutionValidator::Validate(Project))
	{
		if (Issue.Asset != InAsset->GetName()) { continue; }
		const FText Said = FText::FromString(Issue.ToString());
		if (Issue.bError) { AssetFails(InAsset, Said); } else { AssetWarning(InAsset, Said); }
	}
	if (GetValidationResult() != EDataValidationResult::Invalid) { AssetPasses(InAsset); }
	return GetValidationResult();
}

#undef LOCTEXT_NAMESPACE
