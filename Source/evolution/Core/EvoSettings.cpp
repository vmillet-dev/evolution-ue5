// Evolution — project settings.

#include "Core/EvoSettings.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoBiomeSet.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Core/EvoTypes.h"
#include "Simulation/EvoLevelDefinition.h"
#include "Misc/CommandLine.h"
#include "Planet/EvoLensSet.h"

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

namespace EvoSettingsPrivate
{
	/** An asset the game cannot do without: built-in values stand for it, and the log names the one that is missing. */
	template <typename T>
	static T* LoadRequired(const TSoftObjectPtr<T>& Asset)
	{
		if (T* Loaded = Asset.LoadSynchronous()) { return Loaded; }
		UE_LOG(LogEvolution, Error, TEXT("Project Settings > Game > Evolution: '%s' cannot be loaded, built-in values stand for it"), *Asset.ToString());
		return GetMutableDefault<T>();
	}
}

TArray<UObject*> UEvoProjectSettings::LoadDefaults() const
{
	TArray<FSoftObjectPath> Paths = { SimulationConfig.ToSoftObjectPath(), GenomeConfig.ToSoftObjectPath(), BiomeSet.ToSoftObjectPath(), DefaultLevel.ToSoftObjectPath(),
		MenuBackgroundLevel.ToSoftObjectPath(), UIStyle.ToSoftObjectPath(), Lenses.ToSoftObjectPath(), LoadingClass.ToSoftObjectPath() };
	for (const TSoftObjectPtr<UEvoLevelDefinition>& Challenge : Challenges) { Paths.Add(Challenge.ToSoftObjectPath()); }
	TArray<UObject*> Out;
	for (const FSoftObjectPath& Path : Paths)
	{
		if (UObject* Asset = Path.TryLoad()) { Out.Add(Asset); }
		else { UE_LOG(LogEvolution, Error, TEXT("Project Settings > Game > Evolution: '%s' cannot be loaded"), *Path.ToString()); }
	}
	return Out;
}

UEvoSimulationConfig* UEvoProjectSettings::LoadSimulationConfig() const { return EvoSettingsPrivate::LoadRequired(SimulationConfig); }
UEvoGenomeConfig* UEvoProjectSettings::LoadGenomeConfig() const { return EvoSettingsPrivate::LoadRequired(GenomeConfig); }
UEvoBiomeSet* UEvoProjectSettings::LoadBiomeSet() const { return EvoSettingsPrivate::LoadRequired(BiomeSet); }
