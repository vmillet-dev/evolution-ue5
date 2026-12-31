// Evolution — the planet written down: the format of the saves.

#pragma once

#include "CoreMinimal.h"
#include "Research/EvoResearchTypes.h"
#include "Simulation/EvoChronicleTypes.h"
#include "Simulation/EvoCreatureTypes.h"
#include "Simulation/EvoEventTypes.h"
#include "Simulation/EvoExperimentTypes.h"
#include "Simulation/EvoGameSetup.h"
#include "Simulation/EvoLifeTypes.h"
#include "Simulation/EvoSpeciesTypes.h"
#include "Simulation/EvoWorldEditTypes.h"
#include "Simulation/EvoWorldFields.h"
#include "EvoSimulationSnapshot.generated.h"

/** Saved form of a creature (derived stats are recomputed on load). */
USTRUCT()
struct EVOLUTION_API FEvoCreatureSave
{
	GENERATED_BODY()

	UPROPERTY() int32 Id = 0;
	UPROPERTY() int32 SpeciesId = 0;
	UPROPERTY() int32 Generation = 1;
	UPROPERTY() FEvoGenome Genome;
	UPROPERTY() int32 Cell = 0;
	UPROPERTY() float Energy = 0.f;
	UPROPERTY() float Health = 1.f;
	UPROPERTY() float Age = 0.f;
	UPROPERTY() float ReproCooldown = 0.f;
	UPROPERTY() float LifespanScale = 1.f;
	// Version 3: identity (missing in older saves: defaults mean unknown).
	UPROPERTY() int32 ParentId = INDEX_NONE;
	UPROPERTY() int32 OtherParentId = INDEX_NONE;
	UPROPERTY() float MutationDistance = 0.f;
	UPROPERTY() FEvoEcologyState Ecology;
	// Version 6: habitat layer (older saves: on the ground).
	UPROPERTY() uint8 Layer = 0;
	// Version 7: resume movement and decision timers, including glides in progress.
	UPROPERTY() int32 TargetCell = INDEX_NONE;
	UPROPERTY() int32 FacingCell = INDEX_NONE;
	UPROPERTY() uint8 TargetLayer = 0;
	UPROPERTY() float MoveProgress = 0.f;
	UPROPERTY() EEvoCreatureState State = EEvoCreatureState::Idle;
	UPROPERTY() float ThinkTimer = 0.f;
	UPROPERTY() float HuntTimer = 0.f;
	UPROPERTY() float FeedTimer = 0.f;
	// Version 12: life sheet.
	UPROPERTY() FEvoGeneOrigins Origins;
	UPROPERTY() int32 Offspring = 0;
	// Version 16: free limbs (older saves: empty hands, nobody carried). Food by Id: the food list may have changed.
	UPROPERTY() uint8 ActionKind = 0;
	UPROPERTY() uint8 ActionPhase = 0;
	UPROPERTY() float ActionTimer = 0.f;
	UPROPERTY() FName ActionFood;
	UPROPERTY() float ActionAmount = 0.f;
	UPROPERTY() int32 ActionTarget = INDEX_NONE;
	UPROPERTY() int32 ActionOrigin = INDEX_NONE;
	UPROPERTY() uint8 ActionPairKey = 0;
	UPROPERTY() int32 CarrierId = INDEX_NONE;
};

/** Saved offset layer of an environment factor. */
USTRUCT()
struct EVOLUTION_API FEvoFactorLayerSave
{
	GENERATED_BODY()

	UPROPERTY() FName Id;
	UPROPERTY() TArray<float> Offsets;
};

/** Saved stock of a food resource that has its own layer (carcasses; grass and fruit are saved as Biomass and Fruit). */
USTRUCT()
struct EVOLUTION_API FEvoFoodStockSave
{
	GENERATED_BODY()

	UPROPERTY() FName Id;
	UPROPERTY() TArray<float> Amounts;
};

/** Complete simulation state, versioned so old saves stay readable. */
USTRUCT()
struct EVOLUTION_API FEvoSimulationSnapshot
{
	GENERATED_BODY()

	/**
	 * 2: data-driven genes, archetypes, factor offsets, mutation layer. 3: individual parents, lineage records.
	 * 4: gene and module layouts (genomes found again by Id), modules (leg pairs became the Legs module).
	 * 5: structured events, event detection state of the species. 6: tree cover, fruit, creature habitat layers.
	 * 7: movement and timers, successful glides per species. 8: latent alleles and split diagnostics.
	 * 9: stocks of the food resources with their own layer (carcasses).
	 * 10: health, habitats, carried seeds, route history, hunting scraps and the last complete report.
	 * 11: experiment zones and blessings in progress.
	 * 12: planet shaped by the player (sea level, ground height).
	 * 13: body graph: genomes carry it once a change of structure touched their lineage (absent: built from
	 *     the modules, older saves need no conversion); provenance of pairs and changes of structure in the life
	 *     registry; body gap of splits; representative of ancestor forms; development failures as cause 21.
	 * 14: tips of the limbs in the body graph (digits, claw, opposition, dexterity); older graphs read plain paws.
	 * 15: surfaces of the limbs in the body graph (wing membrane, webbing); older graphs read bare limbs.
	 * 16: what the free limbs hold (food or a young, phase of the grasp) and the milestones of body forms in the
	 *     life registry; older saves: empty hands, no milestone yet.
	 * 17: fields of the world: last step of each field and the channels that cannot be rebuilt (scents and their
	 *     sources, weather, substrate, felt temperature, pending calls); older saves: no scent nor call, the rest computed at loading.
	 * 18: levers of the world: sky and calendar set by the player, lasting wind, weather and painted ground per cell,
	 *     emissions of the experiment zones; older saves: the config's sky, nothing painted.
	 * 19: setup of the game (interface, lot 4): the numbers of a planet made with sliders, the species and animals of the day a challenge was
	 *     decided; capacity of the plants and biome of each cell; older saves: the planet of their world, numbers not known, cells worked out again.
	 * 20: running totals of the selection reports and their next date, time lived by the established species (it pays divine energy), genes of the dead
	 *     whose young live (a hybrid bars a split as long as it lives); older saves: a fresh window, counted from the loading, no dead parent known. Outside of the simulation (UEvoSaveGame): impacts on their way, time left to undo a relief.
	 * 21: rainfall of each place (older saves: the same everywhere, their climate stays as it was).
	 */
	static constexpr int32 CurrentVersion = 21;

	/**
	 * Saves only write the fields that differ from their default value, and saves before version 3 never
	 * wrote this one: the default must stay 2 so they still read as version 2. CaptureSnapshot sets
	 * CurrentVersion, which differs from the default and is therefore always written. Never change it.
	 */
	static constexpr int32 UnwrittenVersion = 2;

	UPROPERTY() double NextStatsTime = 0.0;
	UPROPERTY() double NextHistoryTime = 0.0;
	UPROPERTY() double NextSpeciationTime = 0.0;
	/** Version 20: with the running totals of the species. */
	UPROPERTY() double NextSelectionReportTime = 0.0;
	UPROPERTY() double EstablishedSpeciesSeconds = 0.0;
	UPROPERTY() TArray<FName> FactorLayout;
	UPROPERTY() TArray<FName> FoodLayout;
	UPROPERTY() TArray<float> HuntRemains;
	UPROPERTY() int32 Version = UnwrittenVersion;
	UPROPERTY() int32 Seed = 0;
	UPROPERTY() int32 RandomState = 0;
	UPROPERTY() int32 GridSubdivisions = 16;
	UPROPERTY() double SimTime = 0.0;
	UPROPERTY() int64 StepCount = 0;
	UPROPERTY() int32 NextCreatureId = 0;
	UPROPERTY() float GlobalTemperatureDrift = 0.f;

	/** Version 4: gene / module Ids in the slot order of every genome of this snapshot. */
	UPROPERTY() TArray<FName> GeneLayout;
	UPROPERTY() TArray<FName> ModuleLayout;

	UPROPERTY() TArray<float> Altitude;
	UPROPERTY() TArray<float> Temperature;
	UPROPERTY() TArray<float> TemperatureOffset;
	UPROPERTY() TArray<float> TransientTemperature;
	UPROPERTY() TArray<float> Humidity;
	UPROPERTY() TArray<float> HumidityOffset;
	UPROPERTY() TArray<float> Fertility;
	UPROPERTY() TArray<float> Biomass;
	/** Version 19: what each cell can hold and its biome, as the systems last left them (they are worked out again every few steps, not at each one). A world put back
	 *  goes on exactly as it would have. Older saves: worked out again at loading. */
	UPROPERTY() TArray<float> PlantCapacity;
	UPROPERTY() TArray<uint8> Biome;
	UPROPERTY() TArray<float> MutationBoost;
	UPROPERTY() TArray<FEvoFactorLayerSave> FactorOffsets;
	/** Version 6 (older saves: trees at their capacity, fruit full). */
	UPROPERTY() TArray<float> TreeCover;
	UPROPERTY() TArray<float> Fruit;
	/** Version 9 (older saves: no carcass anywhere). */
	UPROPERTY() TArray<FEvoFoodStockSave> FoodStocks;

	UPROPERTY() TArray<FEvoCreatureSave> Creatures;
	UPROPERTY() TArray<FEvoSpecies> Species;

	/** Version 5: event history (oldest first), next event Id, climate drift of the last climate event. */
	UPROPERTY() TArray<FEvoEvent> Events;
	UPROPERTY() int32 NextEventId = 0;
	UPROPERTY() float ClimateEventDrift = 0.f;

	/** Version 11: experiment zones and blessings in progress (older saves: none). */
	UPROPERTY() TArray<FEvoExperimentZone> Zones;
	UPROPERTY() TArray<FEvoBlessing> Blessings;
	UPROPERTY() int32 NextZoneId = 0;
	UPROPERTY() int32 BlessingsGranted = 0;
	UPROPERTY() TArray<FEvoColony> Colonies;

	/** Version 12: sea level moved by the player and the height of the ground it uncovers (empty: never moved). */
	UPROPERTY() float SeaLevel = 0.f;
	UPROPERTY() TArray<float> Ground;
	/** Version 21: humidity each place owes to its rainfall (not the showers of the weather). */
	UPROPERTY() TArray<float> Rainfall;
	/** Version 12: lasting humidity set by the player, cover of the planted foods and land features (Id, cover per cell). */
	UPROPERTY() TArray<float> HumiditySetting;
	UPROPERTY() TArray<FEvoFoodStockSave> Plantings;
	/** Version 12: research of the planet (older saves: every gene possible, no tree). */
	UPROPERTY() FEvoResearchState Research;
	/** Version 12: gestures of the player, firsts and eras (older saves: the chronicle starts at loading). */
	UPROPERTY() FEvoChronicleState Chronicle;
	/** Version 12: who was born of whom (older saves: the animals alive at loading). */
	UPROPERTY() FEvoLifeRegistry Life;
	/** Version 20 (older saves: a dead parent is not known, its young bar no split). */
	UPROPERTY() FEvoLostParents LostParents;
	/** Version 12: how the game was started, and the model of planet it started from (to start again). */
	UPROPERTY() FEvoGameSetup Setup;
	UPROPERTY() FEvoPlanetModel StartModel;
	/** Version 17: fields of the world by Id (older saves: started from the state at loading, without traces). */
	UPROPERTY() TArray<FEvoFieldSave> Fields;
	/** Version 18: levers of the world: the sky, and per cell layers by Id ("Wind", "Weather", "Ground.<kind>"; absent: untouched). */
	UPROPERTY() FEvoSkyLevers Sky;
	UPROPERTY() TArray<FEvoModelLayer> CellLevers;
};
