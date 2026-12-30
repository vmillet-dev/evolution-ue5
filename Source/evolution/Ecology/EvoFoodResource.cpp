// Evolution — what a food and a feature of the land need to make sense.

#include "Ecology/EvoFoodResource.h"
#include "Core/EvoDataCheck.h"
#include "Ecology/EvoLandFeature.h"

#if WITH_EDITOR
namespace EvoFoodResourcePrivate
{
	void CheckDrivers(const TArray<FEvoFoodDriver>& Drivers, FEvoDataCheck& Check)
	{
		for (int32 Index = 0; Index < Drivers.Num(); ++Index)
		{
			const FEvoFoodDriver& One = Drivers[Index];
			Check.Must(One.IsOrdered(), FString::Printf(TEXT("Drivers[%d]"), Index), FString::Printf(TEXT("%g, %g, %g, %g"), One.ZeroBelow, One.FullFrom, One.FullUntil, One.ZeroAbove), TEXT("ZeroBelow, FullFrom, FullUntil, ZeroAbove in this order"));
		}
	}
}

EDataValidationResult UEvoFoodResource::IsDataValid(FDataValidationContext& Context) const
{
	FEvoDataCheck Check(*this, Context);
	Check.Must(!Id.IsNone(), TEXT("Id"), TEXT("None"), TEXT("a stable name: the saves store its stocks by it"));
	Check.Filled(DisplayName, TEXT("DisplayName"));
	Check.Must(EnergyValue > 0.f, TEXT("EnergyValue"), EnergyValue, TEXT("more than 0"));
	Check.Must(!DigestionTrait.IsNone() || DefaultDigestion > 0.f, TEXT("DigestionTrait"), TEXT("None"), TEXT("the trait that digests it, or a DefaultDigestion above 0: otherwise nobody eats it"));
	Check.Must(!bLimbExtraction || ExtractLayer != Layer, TEXT("ExtractLayer"), TEXT("the layer it is eaten in"), TEXT("another layer, from which limbs pull it out"));
	Check.Must(!bShowHeatmap || !HeatmapLegend.IsEmpty(), TEXT("HeatmapLegend"), TEXT("empty"), TEXT("a legend for its map"));
	if (Source == EEvoFoodSource::Produced)
	{
		Check.Must(Capacity > 0.f, TEXT("Capacity"), Capacity, TEXT("more than 0: it would never grow"));
		Check.Must(GrowthRate > 0.f, TEXT("GrowthRate"), GrowthRate, TEXT("more than 0: it would never grow"));
		EvoFoodResourcePrivate::CheckDrivers(Drivers, Check);
	}
	return Check.GetResult(Super::IsDataValid(Context));
}

EDataValidationResult UEvoLandFeature::IsDataValid(FDataValidationContext& Context) const
{
	FEvoDataCheck Check(*this, Context);
	Check.Must(!Id.IsNone(), TEXT("Id"), TEXT("None"), TEXT("a stable name: the saves store its cover by it"));
	Check.Filled(DisplayName, TEXT("DisplayName"));
	EvoFoodResourcePrivate::CheckDrivers(Drivers, Check);
	return Check.GetResult(Super::IsDataValid(Context));
}
#endif
