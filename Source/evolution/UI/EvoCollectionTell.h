// Evolution — what the collection says: those who live here and those who are gone, the animals remembered, the firsts of the planet.

#pragma once

#include "CoreMinimal.h"
#include "Genetics/EvoGenome.h"
#include "Simulation/EvoLifeTypes.h"

class UEvoSimulationSubsystem;
struct FEvoFirstDefinition;
struct FEvoSpecies;

/** The best of its kind on the whole planet, whatever its species. */
struct FEvoHero
{
	EEvoSpecimenKind Kind = EEvoSpecimenKind::First;
	int32 CreatureId = INDEX_NONE;
	int32 SpeciesId = INDEX_NONE;
	int32 Generation = 0;
	float Value = 0.f;
	/** It still lives; otherwise the body the records kept, and how it died (INDEX_NONE: not known). */
	bool bAlive = false;
	int32 Archetype = 0;
	FEvoGenome Genome;
	int32 DeathCause = INDEX_NONE;
	FText Name;
	/** "The longest life, 118 s". */
	FText Line;
};

/** A first of the planet, come or still to come. */
struct FEvoFirstSeen
{
	const FEvoFirstDefinition* What = nullptr;
	/** Its event, and when (below 0: not yet). */
	int32 EventId = INDEX_NONE;
	float Time = -1.f;
	bool HasCome() const { return Time >= 0.f; }
};

namespace EvoCollectionTell
{
	/** How many live now: the same count as the portraits of the bottom line. */
	int32 Alive(const UObject* WorldContext, const FEvoSpecies& Species);
	/** Everyone ever known here: the living, the most numerous ahead, then those who are gone, the last to go ahead. */
	TArray<int32> Species(const UObject* WorldContext, const UEvoSimulationSubsystem& Simulation);
	/** "164 alive", "minutes 12 to 31". */
	FText Life(const UObject* WorldContext, const FEvoSpecies& Species);
	/** One animal per kind of record. A life is only written down when it ends: the living are compared too. */
	TArray<FEvoHero> Heroes(const UEvoSimulationSubsystem& Simulation);
	/** Those the chronicle watches for, in the order of its asset: each keeps its place, come or not. */
	TArray<FEvoFirstSeen> Firsts(const UEvoSimulationSubsystem& Simulation);
}
