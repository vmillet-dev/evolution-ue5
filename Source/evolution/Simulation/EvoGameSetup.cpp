// Evolution — what a planet was made from.

#include "Simulation/EvoGameSetup.h"

uint32 FEvoPlanetGenParams::Print() const
{
	const float Numbers[] = { float(GridSubdivisions), OceanCoverage, LandHeight, NoiseFrequency, float(NoiseOctaves), NoisePersistence, RidgeStrength, LandExponent, InitialPlantFraction, BaseFertility,
		GlobalTemperatureOffset, TemperatureDriftPerMinute, MaxTemperatureDrift, HumidityScale };
	uint32 Hash = FCrc::MemCrc32(Numbers, sizeof(Numbers));
	// Later numbers only once used: the planets made before them keep their print.
	if (RainContrast > 0.f) { Hash = FCrc::MemCrc32(&RainContrast, sizeof(RainContrast), Hash); }
	return FMath::Max(1u, Hash);
}

uint32 FEvoPlanetModel::Print() const
{
	uint32 Hash = FCrc::MemCrc32(Altitude.GetData(), Altitude.Num() * sizeof(float));
	Hash = FCrc::MemCrc32(TemperatureOffset.GetData(), TemperatureOffset.Num() * sizeof(float), Hash);
	Hash = FCrc::MemCrc32(HumiditySetting.GetData(), HumiditySetting.Num() * sizeof(float), Hash);
	Hash = FCrc::MemCrc32(Rainfall.GetData(), Rainfall.Num() * sizeof(float), Hash);
	// Levers of the world only once touched: the records of models made before them keep their print.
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
