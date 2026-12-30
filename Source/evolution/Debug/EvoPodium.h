// Evolution — reference bodies: one per way of moving, looked at in the game (evo.Podium) and measured by the tests.

#pragma once

#include "CoreMinimal.h"
#include "Genetics/EvoGenome.h"

#if !UE_BUILD_SHIPPING
class UEvoGenomeConfig;

namespace EvoPodium
{
	/** Ways the bodies move on the podium: on a ground, then from a layer of the habitat to another (EvoLayerMoves). */
	enum class EPath : uint8 { Walk, StartStop, Turn, Slope, Swim, Glide, Climb, Descend, Branch, Dig, TakeOff, Landing, Dive, Surface, ShoreIn, ShoreOut };

	struct FBody
	{
		FString Name;
		FEvoGenome Genome;
		TArray<EPath> Paths;
	};

	/** The bodies, in the order of the podium. */
	inline const TCHAR* const Names[] = { TEXT("Serpent"), TEXT("Serpent à bourgeons"), TEXT("Saurien bas"), TEXT("Quadrupède"), TEXT("Bipède à longue queue"), TEXT("Bipède à queue courte"), TEXT("Hexapode"), TEXT("Octopode"),
		TEXT("Long corps à huit paires"), TEXT("Long cou"), TEXT("Grimpeur"), TEXT("Planeur"), TEXT("Nageur"), TEXT("Bipède à mains"), TEXT("Bipède ailé"), TEXT("Quadrupède palmé") };
	TArray<FBody> MakeBodies(const UEvoGenomeConfig& Config);
}
#endif
