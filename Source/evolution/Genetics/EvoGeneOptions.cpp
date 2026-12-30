// Evolution — the names of the genome, for the editor.

#include "Genetics/EvoGeneOptions.h"
#include "Core/EvoSettings.h"
#include "Genetics/EvoGenomeConfig.h"

#if WITH_EDITOR
namespace EvoGeneOptionsPrivate
{
	const UEvoGenomeConfig& GetGenome()
	{
		return *UEvoProjectSettings::LoadRequired(UEvoProjectSettings::Get().GenomeConfig);
	}

	template <typename T>
	TArray<FName> GetIds(const TArray<T>& List)
	{
		TArray<FName> Out;
		Algo::Transform(List, Out, &T::Id);
		return Out;
	}
}

TArray<FName> UEvoGeneOptions::GetGenes()
{
	return EvoGeneOptionsPrivate::GetIds(EvoGeneOptionsPrivate::GetGenome().Genes);
}

TArray<FName> UEvoGeneOptions::GetModules()
{
	return EvoGeneOptionsPrivate::GetIds(EvoGeneOptionsPrivate::GetGenome().Modules);
}

TArray<FName> UEvoGeneOptions::GetGenesAndModules()
{
	TArray<FName> Out = GetGenes();
	Out.Append(GetModules());
	return Out;
}

TArray<FName> UEvoGeneOptions::GetTraits()
{
	return EvoGeneOptionsPrivate::GetIds(EvoGeneOptionsPrivate::GetGenome().Traits);
}
#endif
