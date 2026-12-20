// Evolution — settings of the simulation config found by name, for the environments of the path bench.

#pragma once

#include "CoreMinimal.h"

class UEvoSimulationConfig;

namespace EvoSettings
{
	/** A number, whole number or switch of the config by property name, or of a food by Food.<Id>.<Property>. */
	EVOLUTION_API bool Read(const UEvoSimulationConfig& Config, const FString& Key, float& Out);
	EVOLUTION_API bool Write(UEvoSimulationConfig& Config, const FString& Key, float Value);
}
