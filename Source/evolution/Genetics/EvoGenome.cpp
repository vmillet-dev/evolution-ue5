// Evolution — genome value type.

#include "Genetics/EvoGenome.h"

FEvoGenome::FEvoGenome()
{
	for (float& Gene : Genes)
	{
		Gene = 0.5f;
	}
	for (uint8& Level : Modules)
	{
		Level = EvoModuleUnset;
	}
}
