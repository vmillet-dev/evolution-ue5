// Evolution — biome definitions.

#include "Simulation/EvoBiomeSet.h"

#define LOCTEXT_NAMESPACE "EvoBiomes"

UEvoBiomeSet::UEvoBiomeSet()
{
	auto Define = [this](EEvoBiome Biome, const FText& Name, const FLinearColor& Bare, const FLinearColor& Lush, float Growth, float Capacity)
	{
		FEvoBiomeDefinition& Def = Biomes[static_cast<int32>(Biome)];
		Def.DisplayName = Name;
		Def.BareColor = Bare;
		Def.LushColor = Lush;
		Def.GrowthMultiplier = Growth;
		Def.CapacityMultiplier = Capacity;
	};

	// Linear colours, tuned to read as a soft, harmonious low poly palette.
	Define(EEvoBiome::Ocean,    LOCTEXT("Ocean", "Ocean"),       FLinearColor(0.10f, 0.25f, 0.40f), FLinearColor(0.10f, 0.25f, 0.40f), 0.f, 0.f);
	Define(EEvoBiome::Coast,    LOCTEXT("Coast", "Coast"),       FLinearColor(0.70f, 0.55f, 0.28f), FLinearColor(0.42f, 0.52f, 0.18f), 0.7f, 0.6f);
	Define(EEvoBiome::Plain,    LOCTEXT("Plain", "Plain"),       FLinearColor(0.52f, 0.40f, 0.17f), FLinearColor(0.13f, 0.38f, 0.07f), 1.f, 1.f);
	Define(EEvoBiome::Forest,   LOCTEXT("Forest", "Forest"),     FLinearColor(0.28f, 0.32f, 0.12f), FLinearColor(0.05f, 0.22f, 0.06f), 1.1f, 1.2f);
	Define(EEvoBiome::Desert,   LOCTEXT("Desert", "Desert"),     FLinearColor(0.78f, 0.48f, 0.20f), FLinearColor(0.60f, 0.48f, 0.20f), 0.35f, 0.35f);
	Define(EEvoBiome::Tundra,   LOCTEXT("Tundra", "Tundra"),     FLinearColor(0.42f, 0.40f, 0.34f), FLinearColor(0.22f, 0.32f, 0.22f), 0.5f, 0.55f);
	Define(EEvoBiome::Ice,      LOCTEXT("Ice", "Ice"),           FLinearColor(0.85f, 0.92f, 0.98f), FLinearColor(0.80f, 0.90f, 0.96f), 0.f, 0.f);
	Define(EEvoBiome::Mountain, LOCTEXT("Mountain", "Mountain"), FLinearColor(0.34f, 0.30f, 0.28f), FLinearColor(0.25f, 0.28f, 0.20f), 0.3f, 0.3f);
}

EEvoBiome UEvoBiomeSet::Classify(float Altitude, float Temperature, float Humidity, float TreeCover, bool bNextToWater) const
{
	if (Altitude < 0.f)
	{
		return EEvoBiome::Ocean;
	}
	if (Temperature < IceTemperature)
	{
		return EEvoBiome::Ice;
	}
	if (Altitude > MountainAltitude)
	{
		return EEvoBiome::Mountain;
	}
	if (bNextToWater && Altitude < CoastAltitude)
	{
		return EEvoBiome::Coast;
	}
	if (Temperature < TundraTemperature)
	{
		return EEvoBiome::Tundra;
	}
	if (Humidity < DesertMaxHumidity && Temperature > DesertMinTemperature)
	{
		return EEvoBiome::Desert;
	}
	if (Humidity > ForestMinHumidity && TreeCover >= ForestMinTreeCover)
	{
		return EEvoBiome::Forest;
	}
	return EEvoBiome::Plain;
}

#undef LOCTEXT_NAMESPACE
