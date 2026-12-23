// Evolution — the three sliders of a new planet.

#include "Planet/EvoPlanetSliders.h"

#define LOCTEXT_NAMESPACE "EvoSliders"

namespace EvoSliderCurves
{
	// Fine where a little more water changes everything (lakes, seas), quick towards the ocean.
	static float Ocean(float P) { return 0.05f + 0.95f * FMath::Pow(FMath::Clamp(P, 0.f, 1.f), 2.4f); }
	static float WaterOf(float Ocean) { return FMath::Pow(FMath::Clamp((Ocean - 0.05f) / 0.95f, 0.f, 1.f), 1.f / 2.4f); }
	// Life stands the cold better than the heat: more degrees on that side.
	static float Degrees(float P) { return (P < 0.5f ? 28.f : 20.f) * (FMath::Clamp(P, 0.f, 1.f) - 0.5f); }
	static float WarmthOf(float Degrees) { return FMath::Clamp(0.5f + Degrees / (Degrees < 0.f ? 28.f : 20.f), 0.f, 1.f); }
	constexpr float Flat = 0.12f, Steep = 0.9f;
	static float ReliefOf(const FEvoPlanetGenParams& P)
	{
		// Plains first (the height of the land), then ridges.
		const float Height = FMath::Clamp((P.LandHeight - Flat) / (1.f - Flat), 0.f, 1.f), Ridges = FMath::Clamp(P.RidgeStrength / 0.4f, 0.f, 1.f);
		return P.RidgeStrength > 0.4f ? FMath::Clamp(0.6f + 0.4f * (P.RidgeStrength - 0.4f) / (Steep - 0.4f), 0.f, 1.f) : 0.3f * (Height + Ridges);
	}
	static bool Same(float A, float B) { return FMath::Abs(A - B) < 1e-4f; }
}

FEvoPlanetSliders FEvoPlanetSliders::Read(const FEvoPlanetGenParams& Params)
{
	FEvoPlanetSliders Out;
	Out.Water = EvoSliderCurves::WaterOf(Params.OceanCoverage);
	Out.Warmth = EvoSliderCurves::WarmthOf(Params.GlobalTemperatureOffset);
	Out.Relief = EvoSliderCurves::ReliefOf(Params);
	return Out;
}

bool FEvoPlanetSliders::Apply(const FEvoPlanetGenParams& From, FEvoPlanetGenParams& Out) const
{
	Out = From;
	const FEvoPlanetSliders Before = Read(From);
	if (!EvoSliderCurves::Same(Water, Before.Water)) { Out.OceanCoverage = EvoSliderCurves::Ocean(Water); }
	if (!EvoSliderCurves::Same(Warmth, Before.Warmth)) { Out.GlobalTemperatureOffset = EvoSliderCurves::Degrees(Warmth); }
	if (Relief < Before.Relief - 1e-4f)
	{
		const float T = FMath::Clamp(Relief / FMath::Max(Before.Relief, 0.01f), 0.f, 1.f);
		Out.LandHeight = FMath::Lerp(FMath::Min(EvoSliderCurves::Flat, From.LandHeight), From.LandHeight, T);
		Out.RidgeStrength = FMath::Lerp(0.f, From.RidgeStrength, T);
	}
	else if (Relief > Before.Relief + 1e-4f)
	{
		const float T = FMath::Clamp((Relief - Before.Relief) / FMath::Max(1.f - Before.Relief, 0.01f), 0.f, 1.f);
		// The land rises first, the ridges go on growing.
		Out.LandHeight = FMath::Lerp(From.LandHeight, 1.f, FMath::Min(1.f, 2.f * T));
		Out.RidgeStrength = FMath::Lerp(From.RidgeStrength, FMath::Max(EvoSliderCurves::Steep, From.RidgeStrength), T);
	}
	return Out.Print() != From.Print();
}

FText FEvoPlanetSliders::GetWaterWord(float P)
{
	return P < 0.1f ? LOCTEXT("Water0", "hardly any") : P < 0.45f ? LOCTEXT("Water1", "a few lakes") : P < 0.68f ? LOCTEXT("Water2", "seas and lakes") : P < 0.84f ? LOCTEXT("Water3", "scattered lands")
		: P < 0.985f ? LOCTEXT("Water4", "an ocean and islands") : LOCTEXT("Water5", "nothing but water");
}

FText FEvoPlanetSliders::GetWarmthWord(float P)
{
	return P < 0.12f ? LOCTEXT("Warmth0", "frozen") : P < 0.3f ? LOCTEXT("Warmth1", "wintry") : P < 0.45f ? LOCTEXT("Warmth2", "fresh") : P < 0.58f ? LOCTEXT("Warmth3", "gentle") : P < 0.82f ? LOCTEXT("Warmth4", "warm") : LOCTEXT("Warmth5", "burning");
}

FText FEvoPlanetSliders::GetReliefWord(float P)
{
	return P < 0.06f ? LOCTEXT("Relief0", "flat everywhere") : P < 0.3f ? LOCTEXT("Relief1", "plains") : P < 0.62f ? LOCTEXT("Relief2", "rolling hills") : P < 0.88f ? LOCTEXT("Relief3", "mountains") : LOCTEXT("Relief4", "peaks everywhere");
}

#undef LOCTEXT_NAMESPACE
