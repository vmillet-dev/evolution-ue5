// Evolution — genome value type.

#include "Genetics/EvoGenome.h"

FEvoGenome::FEvoGenome()
{
	for (float& Gene : Genes)
	{
		Gene = 0.5f;
	}
	for (float& Allele : Latent)
	{
		Allele = -1.f;
	}
	for (uint8& Level : Modules)
	{
		Level = EvoModuleUnset;
	}
}
