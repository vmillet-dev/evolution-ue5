// Evolution — settings of the simulation config found by name.

#include "Simulation/EvoConfigAccess.h"
#include "Ecology/EvoFoodResource.h"
#include "Simulation/EvoSimulationConfig.h"
#include "UObject/UnrealType.h"

namespace EvoSettingsPrivate
{
	static const FProperty* Find(const UEvoSimulationConfig& Config, const FString& Key, const UObject*& OutOwner)
	{
		TArray<FString> Parts;
		Key.ParseIntoArray(Parts, TEXT("."));
		OutOwner = &Config;
		if (Parts.Num() == 3 && Parts[0] == TEXT("Food"))
		{
			const TObjectPtr<UEvoFoodResource>* Food = Config.FoodResources.FindByPredicate([&Parts](const UEvoFoodResource* F) { return F && F->Id == FName(*Parts[1]); });
			OutOwner = Food ? Food->Get() : nullptr;
			return OutOwner ? OutOwner->GetClass()->FindPropertyByName(*Parts[2]) : nullptr;
		}
		return Parts.Num() == 1 ? Config.GetClass()->FindPropertyByName(*Parts[0]) : nullptr;
	}
}

bool EvoSettings::Read(const UEvoSimulationConfig& Config, const FString& Key, float& Out)
{
	const UObject* Owner = nullptr;
	const FProperty* Property = EvoSettingsPrivate::Find(Config, Key, Owner);
	if (const FFloatProperty* Float = CastField<FFloatProperty>(Property)) { Out = Float->GetPropertyValue_InContainer(Owner); return true; }
	if (const FIntProperty* Int = CastField<FIntProperty>(Property)) { Out = static_cast<float>(Int->GetPropertyValue_InContainer(Owner)); return true; }
	if (const FBoolProperty* Bool = CastField<FBoolProperty>(Property)) { Out = Bool->GetPropertyValue_InContainer(Owner) ? 1.f : 0.f; return true; }
	return false;
}

bool EvoSettings::Write(UEvoSimulationConfig& Config, const FString& Key, float Value)
{
	const UObject* Found = nullptr;
	const FProperty* Property = EvoSettingsPrivate::Find(Config, Key, Found);
	UObject* Owner = const_cast<UObject*>(Found);
	if (const FFloatProperty* Float = CastField<FFloatProperty>(Property)) { Float->SetPropertyValue_InContainer(Owner, Value); return true; }
	if (const FIntProperty* Int = CastField<FIntProperty>(Property)) { Int->SetPropertyValue_InContainer(Owner, FMath::RoundToInt(Value)); return true; }
	if (const FBoolProperty* Bool = CastField<FBoolProperty>(Property)) { Bool->SetPropertyValue_InContainer(Owner, Value > 0.5f); return true; }
	return false;
}
