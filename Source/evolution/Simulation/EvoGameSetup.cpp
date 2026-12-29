// Evolution — what a planet was made from.

#include "Simulation/EvoGameSetup.h"

uint32 FEvoPlanetGenParams::Print() const
{
	const float Numbers[] = { float(GridSubdivisions), OceanCoverage, LandHeight, NoiseFrequency, float(NoiseOctaves), NoisePersistence, RidgeStrength, LandExponent, InitialPlantFraction, BaseFertility,
		GlobalTemperatureOffset, TemperatureDriftPerMinute, MaxTemperatureDrift, HumidityScale };
	return FMath::Max(1u, FCrc::MemCrc32(Numbers, sizeof(Numbers)));
}

uint32 FEvoPlanetModel::Print() const
{
	uint32 Hash = FCrc::MemCrc32(Altitude.GetData(), Altitude.Num() * sizeof(float));
	Hash = FCrc::MemCrc32(TemperatureOffset.GetData(), TemperatureOffset.Num() * sizeof(float), Hash);
	Hash = FCrc::MemCrc32(HumiditySetting.GetData(), HumiditySetting.Num() * sizeof(float), Hash);
	// Levers of the world (phase 7E-3) only once touched: the records of models made before them keep their print.
	if (SeasonTilt >= 0.f || DaySeconds > 0.f || YearSeconds > 0.f)
	{
		const float Sky[3] = { SeasonTilt, DaySeconds, YearSeconds };
		Hash = FCrc::MemCrc32(Sky, sizeof(Sky), Hash);
	}
	for (const FEvoModelLayer& Layer : Levers)
	{
		Hash = FCrc::StrCrc32(*Layer.Id.ToString(), Hash);
		Hash = FCrc::MemCrc32(Layer.Values.GetData(), Layer.Values.Num() * sizeof(float), Hash);
	}
	return FMath::Max(1u, Hash);
}
