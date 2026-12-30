// Evolution — what the rules of the world need to make sense.

#include "Simulation/EvoSimulationConfig.h"
#include "Core/EvoDataCheck.h"
#include "Ecology/EvoFoodResource.h"
#include "Ecology/EvoLandFeature.h"
#include "Environment/EvoEnvironmentFactor.h"
#include "Simulation/EvoSpeciesArchetype.h"

#if WITH_EDITOR
namespace EvoSimulationConfigPrivate
{
	/** The objects of these lists are told apart by their Id, all together. */
	struct FIds
	{
		FEvoDataCheck& Check;
		TSet<FName> Seen;

		template <typename T>
		void Add(const TArray<TObjectPtr<T>>& List, const TCHAR* Field)
		{
			for (int32 Index = 0; Index < List.Num(); ++Index)
			{
				const FName Id = List[Index] ? List[Index]->Id : NAME_None;
				bool bKnown = false;
				Seen.Add(Id, &bKnown);
				Check.Must(!bKnown || Id.IsNone(), FEvoDataCheck::At(Field, Index, TEXT("Id")), Id.ToString(), TEXT("a name used only once"));
			}
		}
	};
}

EDataValidationResult UEvoSimulationConfig::IsDataValid(FDataValidationContext& Context) const
{
	using namespace EvoSimulationConfigPrivate;
	FEvoDataCheck Check(*this, Context);
	FIds{ Check }.Add(EnvironmentFactors, TEXT("EnvironmentFactors"));
	FIds{ Check }.Add(Archetypes, TEXT("Archetypes"));
	// A tool plants a food or a feature of the land by its name alone.
	FIds Plantings{ Check };
	Plantings.Add(FoodResources, TEXT("FoodResources"));
	Plantings.Add(LandFeatures, TEXT("LandFeatures"));
	Check.Must(!Archetypes.IsEmpty(), TEXT("Archetypes"), TEXT("empty"), TEXT("at least one kind of animal"));
	Check.Must(StepsPerSecond >= 1, TEXT("StepsPerSecond"), StepsPerSecond, TEXT("1 or more"));
	Check.Must(ClimateUpdateInterval >= 1, TEXT("ClimateUpdateInterval"), ClimateUpdateInterval, TEXT("a whole number of steps, 1 or more"));
	Check.Must(MaxCreatures >= 1, TEXT("MaxCreatures"), MaxCreatures, TEXT("1 or more"));
	Check.Ids(Fields.Scent.Channels, TEXT("Fields.Scent.Channels"));
	Check.Must(Fields.Scent.Channels.Num() <= FEvoWorldFields::MaxScentChannels, TEXT("Fields.Scent.Channels"), Fields.Scent.Channels.Num(), FString::Printf(TEXT("%d at most: the others would never be laid"), FEvoWorldFields::MaxScentChannels));
	Check.Ids(Fields.Substrate.Kinds, TEXT("Fields.Substrate.Kinds"));
	return Check.GetResult(Super::IsDataValid(Context));
}
#endif
