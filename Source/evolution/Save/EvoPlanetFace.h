// Evolution — what a planet looks like, beside its world: enough to show it without opening it.

#pragma once

#include "CoreMinimal.h"
#include "Genetics/EvoGenome.h"
#include "EvoPlanetFace.generated.h"

struct FEvoGlobeSource;

/** One of its species: enough to photograph an animal without its world. */
USTRUCT()
struct EVOLUTION_API FEvoFaceAnimal
{
	GENERATED_BODY()

	UPROPERTY() FText Species;
	UPROPERTY() FName Archetype;
	UPROPERTY() FEvoGenome Genome;
	UPROPERTY() int32 Living = 0;
};

/** Written in the file of a moment between its card and its world. */
USTRUCT()
struct EVOLUTION_API FEvoPlanetFace
{
	GENERATED_BODY()

	/** Grid, then five bytes per cell: colour seen from afar (red, green, blue), altitude (two bytes, 32767: the highest). */
	UPROPERTY() int32 Subdivisions = 0;
	UPROPERTY() TArray<uint8> Cells;
	/** Its most numerous species, and the layout of their genomes. */
	UPROPERTY() TArray<FEvoFaceAnimal> Animals;
	UPROPERTY() TArray<FName> GeneLayout;
	UPROPERTY() TArray<FName> ModuleLayout;
	/** What was lived there, a sentence each: the loading screen tells one. */
	UPROPERTY() TArray<FText> Lines;
	/** Firsts it has seen (FEvoFirstDefinition::Id), for the collection of all the planets. */
	UPROPERTY() TArray<FName> Firsts;
	/** Where the camera stood (altitude 0: not known). */
	UPROPERTY() FQuat View = FQuat::Identity;
	UPROPERTY() float ViewAltitude = 0.f;
	/** The world as the player left it, without the interface (a JPEG; empty: nobody was looking). */
	UPROPERTY() TArray<uint8> Picture;

	/** False: nothing is known of its globe. */
	bool HasGlobe() const { return Subdivisions > 0 && Cells.Num() > 0; }

	void SetGlobe(const FEvoGlobeSource& Source);
	/** Near: a grid of the same size is used again rather than made. */
	bool GetGlobe(FEvoGlobeSource& Out, const TSharedPtr<const struct FEvoHexGrid>& Near) const;
};
