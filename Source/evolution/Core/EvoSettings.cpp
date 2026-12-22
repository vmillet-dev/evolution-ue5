// Evolution — project settings.

#include "Core/EvoSettings.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoBiomeSet.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Misc/CommandLine.h"
#include "Planet/EvoLensSet.h"
#include "UI/EvoUIStyle.h"

UEvoProjectSettings::UEvoProjectSettings()
{
	CategoryName = TEXT("Game");
	SectionName = TEXT("Evolution");
	UIStyle = TSoftObjectPtr<UEvoUIStyle>(FSoftObjectPath(TEXT("/Game/UI/DA_UIStyle.DA_UIStyle")));
	Lenses = TSoftObjectPtr<UEvoLensSet>(FSoftObjectPath(TEXT("/Game/UI/DA_Lenses.DA_Lenses")));
}

bool UEvoProjectSettings::IsScriptedRun()
{
	static const bool bScripted = FString(FCommandLine::Get()).Contains(TEXT("EvoScript="));
	return bScripted;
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
