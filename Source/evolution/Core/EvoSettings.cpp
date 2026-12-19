// Evolution — project settings.

#include "Core/EvoSettings.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoBiomeSet.h"
#include "Genetics/EvoGenomeConfig.h"

UEvoProjectSettings::UEvoProjectSettings()
{
	CategoryName = TEXT("Game");
	SectionName = TEXT("Evolution");
}

UEvoSimulationConfig* UEvoProjectSettings::LoadSimulationConfig() const
{
	if (UEvoSimulationConfig* Config = SimulationConfig.LoadSynchronous())
	{
		return Config;
	}
	return GetMutableDefault<UEvoSimulationConfig>();
}

UEvoGenomeConfig* UEvoProjectSettings::LoadGenomeConfig() const
{
	if (UEvoGenomeConfig* Config = GenomeConfig.LoadSynchronous())
	{
		return Config;
	}
	return GetMutableDefault<UEvoGenomeConfig>();
}

UEvoBiomeSet* UEvoProjectSettings::LoadBiomeSet() const
{
	if (UEvoBiomeSet* Set = BiomeSet.LoadSynchronous())
	{
		return Set;
	}
	return GetMutableDefault<UEvoBiomeSet>();
}
