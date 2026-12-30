// Evolution — what is wrong in an asset, said where it is.

#include "Core/EvoDataCheck.h"

#if WITH_EDITOR
bool FEvoDataCheck::Must(bool bOK, const FString& Field, const FString& Value, const FString& Expected)
{
	if (!bOK)
	{
		bValid = false;
		Context.AddError(FText::AsCultureInvariant(FString::Printf(TEXT("%s, %s = %s: expected %s"), *Object.GetName(), *Field, *Value, *Expected)));
	}
	return bOK;
}

EDataValidationResult FEvoDataCheck::GetResult(EDataValidationResult Super) const
{
	return CombineDataValidationResults(Super, bValid ? EDataValidationResult::Valid : EDataValidationResult::Invalid);
}
#endif
