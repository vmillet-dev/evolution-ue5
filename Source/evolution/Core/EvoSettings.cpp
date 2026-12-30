// Evolution — project settings.

#include "Core/EvoSettings.h"
#include "Core/EvoTypes.h"

UEvoProjectSettings::UEvoProjectSettings()
{
	CategoryName = TEXT("Game");
	SectionName = TEXT("Evolution");
	UIStyle = TSoftObjectPtr<UEvoUIStyle>(FSoftObjectPath(TEXT("/Game/UI/DA_UIStyle.DA_UIStyle")));
	Lenses = TSoftObjectPtr<UEvoLensSet>(FSoftObjectPath(TEXT("/Game/UI/DA_Lenses.DA_Lenses")));
	LoadingClass = TSoftClassPtr<UEvoLoadingWidget>(FSoftObjectPath(TEXT("/Game/UI/Widgets/WBP_Loading.WBP_Loading_C")));
}

void UEvoProjectSettings::ReportMissing(const FSoftObjectPath& Path)
{
	UE_LOG(LogEvolution, Error, TEXT("Project Settings > Game > Evolution: '%s' cannot be loaded, built-in values stand for it"), *Path.ToString());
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
