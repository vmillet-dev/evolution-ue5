// Evolution — what a kind of animal needs to live and to be seen.

#include "Simulation/EvoSpeciesArchetype.h"
#include "Core/EvoDataCheck.h"

#if WITH_EDITOR
EDataValidationResult UEvoSpeciesArchetype::IsDataValid(FDataValidationContext& Context) const
{
	FEvoDataCheck Check(*this, Context);
	Check.Must(!Id.IsNone(), TEXT("Id"), TEXT("None"), TEXT("a stable name: the saves store its species by it"));
	Check.Filled(DisplayName, TEXT("DisplayName"));
	Check.Must(Visuals != nullptr, TEXT("Visuals"), TEXT("None"), TEXT("an appearance: its animals would be invisible"));
	Check.Must(Tuning.MinBodyMass > 0.f && Tuning.MinBodyMass <= Tuning.MaxBodyMass, TEXT("Tuning.MinBodyMass"), Tuning.MinBodyMass, TEXT("above 0, and not above MaxBodyMass"));
	Check.Must(Tuning.MinSpeed > 0.f && Tuning.MinSpeed <= Tuning.MaxSpeed, TEXT("Tuning.MinSpeed"), Tuning.MinSpeed, TEXT("above 0, and not above MaxSpeed"));
	Check.Must(Tuning.MinVisionRings <= Tuning.MaxVisionRings, TEXT("Tuning.MinVisionRings"), Tuning.MinVisionRings, TEXT("not above MaxVisionRings"));
	return Check.GetResult(Super::IsDataValid(Context));
}
#endif
