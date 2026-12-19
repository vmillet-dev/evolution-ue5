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

	// Linear colours: bright, saturated greens where plants grow, olive when grazed, warm sand and grey rock (art
	// direction of 12/2026: a colourful, clean toy planet). The terrain material adds beaches, rock and snow.
	Define(EEvoBiome::Ocean,    LOCTEXT("Ocean", "Ocean"),       FLinearColor(0.10f, 0.25f, 0.40f), FLinearColor(0.10f, 0.25f, 0.40f), 0.f, 0.f);
	Define(EEvoBiome::Coast,    LOCTEXT("Coast", "Coast"),       FLinearColor(0.54f, 0.43f, 0.22f), FLinearColor(0.19f, 0.41f, 0.04f), 0.7f, 0.6f);
	Define(EEvoBiome::Plain,    LOCTEXT("Plain", "Plain"),       FLinearColor(0.32f, 0.33f, 0.07f), FLinearColor(0.09f, 0.38f, 0.02f), 1.f, 1.f);
	Define(EEvoBiome::Forest,   LOCTEXT("Forest", "Forest"),     FLinearColor(0.16f, 0.29f, 0.05f), FLinearColor(0.05f, 0.27f, 0.02f), 1.1f, 1.2f);
	Define(EEvoBiome::Desert,   LOCTEXT("Desert", "Desert"),     FLinearColor(0.62f, 0.42f, 0.19f), FLinearColor(0.55f, 0.42f, 0.18f), 0.35f, 0.35f);
	Define(EEvoBiome::Tundra,   LOCTEXT("Tundra", "Tundra"),     FLinearColor(0.34f, 0.36f, 0.26f), FLinearColor(0.15f, 0.31f, 0.10f), 0.5f, 0.55f);
	Define(EEvoBiome::Ice,      LOCTEXT("Ice", "Ice"),           FLinearColor(0.85f, 0.92f, 0.97f), FLinearColor(0.80f, 0.90f, 0.96f), 0.f, 0.f);
	Define(EEvoBiome::Mountain, LOCTEXT("Mountain", "Mountain"), FLinearColor(0.29f, 0.28f, 0.26f), FLinearColor(0.16f, 0.28f, 0.10f), 0.3f, 0.3f);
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
