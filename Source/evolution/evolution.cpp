// Evolution — primary game module.

#include "evolution.h"
#include "Core/EvoTypes.h"
#include "Modules/ModuleManager.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Tests/EvoTestProfile.h"
#endif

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

FLinearColor FEvoColorRamp::EvaluateOver(const FLinearColor& Ground, float Value) const
{
	const float T = FMath::Clamp((Value - Min) / FMath::Max(Max - Min, KINDA_SMALL_NUMBER), 0.f, 1.f) * (Stops.Num() - 1);
	// A straight line from the ground: a grey has no hue to turn from.
	return Stops.Num() > 1 && T < 1.f ? FMath::Lerp(Ground, Stops[1], T) : Evaluate(Value);
}

class FEvolutionModule : public FDefaultGameModuleImpl
{
#if WITH_DEV_AUTOMATION_TESTS
public:
	virtual void StartupModule() override
	{
		FDefaultGameModuleImpl::StartupModule();
		EvoTest::RememberSettingsAtStartup();
	}
#endif
};

IMPLEMENT_PRIMARY_GAME_MODULE(FEvolutionModule, evolution, "evolution");
