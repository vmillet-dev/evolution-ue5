// Evolution — primary game module.

#include "evolution.h"
#include "Core/EvoTypes.h"
#include "Modules/ModuleManager.h"

DEFINE_LOG_CATEGORY(LogEvolution);

FLinearColor FEvoColorRamp::Evaluate(float Value) const
{
	if (Stops.Num() == 0)
	{
		return FLinearColor::Black;
	}
	if (Stops.Num() == 1)
	{
		return Stops[0];
	}
	const float T = FMath::Clamp((Value - Min) / FMath::Max(Max - Min, KINDA_SMALL_NUMBER), 0.f, 1.f) * (Stops.Num() - 1);
	const int32 Index = FMath::Min(FMath::FloorToInt(T), Stops.Num() - 2);
	return FLinearColor::LerpUsingHSV(Stops[Index], Stops[Index + 1], T - Index);
}

IMPLEMENT_PRIMARY_GAME_MODULE(FDefaultGameModuleImpl, evolution, "evolution");
