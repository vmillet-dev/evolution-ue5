// Evolution — what the actions of the game need to be bound.

#include "Core/EvoInputConfig.h"
#include "Core/EvoDataCheck.h"
#include "InputAction.h"

#if WITH_EDITOR
EDataValidationResult UEvoInputConfig::IsDataValid(FDataValidationContext& Context) const
{
	FEvoDataCheck Check(*this, Context);
	for (TFieldIterator<FObjectProperty> It(GetClass()); It; ++It)
	{
		Check.Must(It->GetObjectPropertyValue_InContainer(this) != nullptr, It->GetName(), TEXT("None"), TEXT("an Input Action: the controller would never hear it"));
	}
	Check.Must(PowerSlots.Num() == 10, TEXT("PowerSlots"), PowerSlots.Num(), TEXT("10 actions, for the keys 1 to 9, then 0"));
	return Check.GetResult(Super::IsDataValid(Context));
}
#endif
