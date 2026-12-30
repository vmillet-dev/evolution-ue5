// Evolution — what an innovation needs to be reached.

#include "Genetics/EvoInnovationDefinition.h"
#include "Core/EvoDataCheck.h"

#if WITH_EDITOR
EDataValidationResult UEvoInnovationDefinition::IsDataValid(FDataValidationContext& Context) const
{
	FEvoDataCheck Check(*this, Context);
	Check.Must(!Id.IsNone(), TEXT("Id"), TEXT("None"), TEXT("a stable name"));
	Check.Filled(DisplayName, TEXT("DisplayName"));
	Check.Must(!RequiredModule.IsNone() || !RequiredTrait.IsNone(), TEXT("RequiredModule"), TEXT("None"), TEXT("a module or a trait: every animal would have it"));
	return Check.GetResult(Super::IsDataValid(Context));
}
#endif
