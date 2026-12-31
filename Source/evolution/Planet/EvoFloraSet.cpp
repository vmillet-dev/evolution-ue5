// Evolution — what the planet shows of its plants.

#include "Planet/EvoFloraSet.h"
#include "Core/EvoDataCheck.h"
#include "Core/EvoTypes.h"

#if WITH_EDITOR
EDataValidationResult UEvoFloraSet::IsDataValid(FDataValidationContext& Context) const
{
	FEvoDataCheck Check(*this, Context);
	// The simulation grows forests from the edge of the snow to the great heat: a climate without its trees would show them as bare ground.
	for (int32 Degrees = 0; Degrees <= 40; ++Degrees)
	{
		float Share = 0.f;
		for (const FEvoFloraType& Type : Types)
		{
			const bool bGrows = Type.Layer == EEvoFloraLayer::Canopy && !Type.bLakeside && Degrees >= Type.TemperatureRange.X && Degrees <= Type.TemperatureRange.Y;
			Share += bGrows ? Type.BiomeWeights[static_cast<int32>(EEvoBiome::Forest)] : 0.f;
		}
		if (!Check.Must(Share >= 0.999f, FString::Printf(TEXT("Types (trees of a forest at %d degrees)"), Degrees), Share, TEXT("BiomeWeights that add up to 1 or more"))) { break; }
	}
	return Check.GetResult(Super::IsDataValid(Context));
}
#endif
