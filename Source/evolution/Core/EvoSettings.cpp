// Evolution — project settings.

#include "Core/EvoSettings.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoBiomeSet.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Core/EvoTypes.h"
#include "Objectives/EvoLevelDefinition.h"
#include "Misc/CommandLine.h"
#include "Planet/EvoLensSet.h"
#include "UI/EvoUIStyle.h"
#include "UI/EvoLoadingWidget.h"

UEvoProjectSettings::UEvoProjectSettings()
{
	CategoryName = TEXT("Game");
	SectionName = TEXT("Evolution");
	UIStyle = TSoftObjectPtr<UEvoUIStyle>(FSoftObjectPath(TEXT("/Game/UI/DA_UIStyle.DA_UIStyle")));
	Lenses = TSoftObjectPtr<UEvoLensSet>(FSoftObjectPath(TEXT("/Game/UI/DA_Lenses.DA_Lenses")));
	LoadingClass = TSoftClassPtr<UEvoLoadingWidget>(FSoftObjectPath(TEXT("/Game/UI/Widgets/WBP_Loading.WBP_Loading_C")));
}

bool UEvoProjectSettings::IsScriptedRun()
{
	static const bool bScripted = FString(FCommandLine::Get()).Contains(TEXT("EvoScript="));
	return bScripted;
}

TArray<UObject*> UEvoProjectSettings::LoadDefaults() const
{
	TArray<UObject*> Out = { SimulationConfig.LoadSynchronous(), GenomeConfig.LoadSynchronous(), BiomeSet.LoadSynchronous(), DefaultLevel.LoadSynchronous(),
		MenuBackgroundLevel.LoadSynchronous(), UIStyle.LoadSynchronous(), Lenses.LoadSynchronous(), LoadingClass.LoadSynchronous() };
	for (const TSoftObjectPtr<UEvoLevelDefinition>& Challenge : Challenges) { Out.Add(Challenge.LoadSynchronous()); }
	if (const int32 Lost = Out.RemoveAll([](const UObject* Asset) { return Asset == nullptr; }))
	{
		UE_LOG(LogEvolution, Error, TEXT("%d default assets of Project Settings > Game > Evolution cannot be loaded"), Lost);
	}
	return Out;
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
