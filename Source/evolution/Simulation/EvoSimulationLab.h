// Evolution — hands laid directly on a simulation, for experiments and tests.

#pragma once

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING
#include "Simulation/EvoSimulation.h"

/**
 * What the game never does: choose the genome of an animal, put it somewhere, kill it, let the animals live alone. Every function leaves the world
 * consistent (counts per cell, lists, abilities) and goes through the code an animal would, so an experiment measures the rules of the game.
 * Not in the Shipping build.
 */
class EVOLUTION_API FEvoSimulationLab
{
public:
	explicit FEvoSimulationLab(UEvoSimulation& InSimulation) : S(InSimulation) {}

	// ---- One living animal (false: it is not alive)

	/** Another genome, phenotype and abilities worked out again: it becomes a young adult of that body, fed and healthy. */
	bool SetGenome(int32 CreatureId, const FEvoGenome& Genome);
	/** Energy, as a share of what it can hold. */
	bool SetEnergy(int32 CreatureId, float Fraction);
	/** Takes away a share of its health: it heals by itself where it lives well. */
	bool Hurt(int32 CreatureId, float Share);
	/** Puts it in a cell and a layer with the young it holds; its move is dropped. */
	bool Place(int32 CreatureId, int32 Cell, uint8 Layer);
	/** Starts a move to a cell (its own or a neighbour) and a layer, as its decisions would; a move under way is dropped. */
	bool StartMove(int32 CreatureId, int32 Cell, uint8 Layer);
	/** Makes it the young of another, at this share of its maturity age. */
	bool MakeYoung(int32 CreatureId, int32 ParentId, float AgeShare);
	/** Makes it the child of two others: their genes mixed as in a birth, and one more young for each of them. */
	bool MakeChild(int32 CreatureId, int32 MotherId, int32 FatherId);
	/** Makes no decision before that many seconds: it stays where it is, and eats. */
	bool Rest(int32 CreatureId, float Seconds);
	/** Fed, rested and ready to breed at its next step. */
	bool ReadyToBreed(int32 CreatureId);
	/** Starts a grasp as its own decision would: food of its cell, or one of its young. */
	bool TakeFood(int32 CreatureId, int32 FoodIndex);
	bool TakeYoung(int32 CarrierId, int32 YoungId);
	/** Flees an attack from its own cell. */
	bool Flee(int32 CreatureId);
	/** Dies: a load is dropped on the spot. */
	bool Kill(int32 CreatureId, EEvoDeathCause Cause = EEvoDeathCause::Catastrophe);

	// ---- All of them

	/** The animals alone for some steps: no climate, no plants, no decay, so that the stocks change only by what they eat, take and drop. */
	void StepCreatures(int32 Steps);
	/** Shifts a gene in every living member of a species (both alleles), phenotypes worked out again. */
	void ShiftGene(int32 SpeciesId, int32 Gene, float Delta);
	/** Every animal counted as born on the planet. */
	void MakeNatives();
	/** Looks now for a species that has parted in two, as the simulation does from time to time. */
	void CheckSpecies() { S.UpdateSpeciation(); }
	/** Told of each litter paid for: its mother, her mate (null: alone), the young. Must not touch the world. */
	void OnConception(TFunction<void(const FEvoGenome&, const FEvoGenome*, TConstArrayView<FEvoGenome>)> Told) { S.OnConception = MoveTemp(Told); }

	// ---- The world

	/** Restarts the random stream from the seed and a salt: replicates of an experiment. */
	void Reseed(int32 Salt);
	/** Choices of research without a milestone. */
	void GrantChoices(int32 Count) { S.Research.Choices += Count; }
	/** The fields as they stand, to set a wind, a fog or a ground for a controlled test, which puts them back. */
	FEvoWorldFields& Fields() { return S.WorldFields; }
	/** Leaves that much of a food in a cell. */
	void SetStock(int32 FoodIndex, int32 Cell, float Amount) { S.GetFoodLayer(FoodIndex)[Cell] = Amount; }
	/** Works out again the effects of the ground from its shares, the felt temperature, and the calendar and the sun of a step. */
	void RemixGround() { S.MixSubstrateEffects(); }
	void RefreshHeat() { S.ComputeFeltTemperature(); }
	void SetCalendar(int64 Step) { S.UpdateSun(Step); }

	// ---- Rules asked directly

	/** Whether an animal digests a food well enough to eat it. */
	bool GetFoodDigestion(const FEvoCreature& C, int32 FoodIndex, float& OutScale, float& OutDigestion) const { return S.GetFoodDigestion(C.Phenotype, C.Archetype, FoodIndex, OutScale, OutDigestion); }
	/** What an animal gets out of each food, as its next decision will read it: worked out before, or now if a rule has changed since. */
	TConstArrayView<FEvoMeal> GetMeals(int32 CreatureId) { FEvoCreature* C = Find(CreatureId); return C ? MakeArrayView(S.GetMeals(*C), S.GetNumFoods()) : TConstArrayView<FEvoMeal>(); }
	bool CanLandGlide(const FEvoCreature& C, int32 Target, uint8 TargetLayer) const { return S.CanLandGlide(C, Target, TargetLayer); }

private:
	FEvoCreature* Find(int32 CreatureId);

	UEvoSimulation& S;
};

#endif
