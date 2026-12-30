// Evolution — the names of the world, for the editor.

#include "Simulation/EvoWorldOptions.h"
#include "Core/EvoSettings.h"
#include "Ecology/EvoFoodResource.h"
#include "Ecology/EvoLandFeature.h"
#include "Environment/EvoEnvironmentFactor.h"
#include "Simulation/EvoSimulationConfig.h"

#if WITH_EDITOR
namespace EvoWorldOptionsPrivate
{
	const UEvoSimulationConfig& GetConfig()
	{
		return *UEvoProjectSettings::LoadRequired(UEvoProjectSettings::Get().SimulationConfig);
	}

	/** The Ids of the objects of a list that Keeps wants. */
	template <typename T, typename TKeeps>
	void AddIds(const TArray<TObjectPtr<T>>& List, TArray<FName>& Out, TKeeps Keeps)
	{
		for (const T* One : List)
		{
			if (One && Keeps(*One))
			{
				Out.Add(One->Id);
			}
		}
	}
}

TArray<FName> UEvoWorldOptions::GetFactors()
{
	TArray<FName> Out;
	EvoWorldOptionsPrivate::AddIds(EvoWorldOptionsPrivate::GetConfig().EnvironmentFactors, Out, [](const UEvoEnvironmentFactor&) { return true; });
	return Out;
}

TArray<FName> UEvoWorldOptions::GetPlantings()
{
	TArray<FName> Out;
	EvoWorldOptionsPrivate::AddIds(EvoWorldOptionsPrivate::GetConfig().FoodResources, Out, [](const UEvoFoodResource& Food) { return Food.bPlanted; });
	EvoWorldOptionsPrivate::AddIds(EvoWorldOptionsPrivate::GetConfig().LandFeatures, Out, [](const UEvoLandFeature&) { return true; });
	return Out;
}

TArray<FName> UEvoWorldOptions::GetFoodsAndPlantings()
{
	TArray<FName> Out;
	EvoWorldOptionsPrivate::AddIds(EvoWorldOptionsPrivate::GetConfig().FoodResources, Out, [](const UEvoFoodResource&) { return true; });
	EvoWorldOptionsPrivate::AddIds(EvoWorldOptionsPrivate::GetConfig().LandFeatures, Out, [](const UEvoLandFeature&) { return true; });
	return Out;
}

TArray<FName> UEvoWorldOptions::GetSubstrates()
{
	TArray<FName> Out;
	Algo::Transform(EvoWorldOptionsPrivate::GetConfig().Fields.Substrate.Kinds, Out, &FEvoSubstrateKind::Id);
	return Out;
}

TArray<FName> UEvoWorldOptions::GetScents()
{
	TArray<FName> Out;
	Algo::Transform(EvoWorldOptionsPrivate::GetConfig().Fields.Scent.Channels, Out, &FEvoScentChannel::Id);
	return Out;
}
#endif
