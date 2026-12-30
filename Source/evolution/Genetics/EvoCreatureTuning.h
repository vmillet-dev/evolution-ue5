// Evolution — how the genes of an archetype translate into survival numbers.

#pragma once

#include "CoreMinimal.h"
#include "EvoCreatureTuning.generated.h"

/** How genes translate into survival numbers. */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoCreatureTuning
{
	GENERATED_BODY()

	// --- Size ---
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Size")
	float MinBodyMass = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Size")
	float MaxBodyMass = 2.0f;

	/** Energy storage per unit of mass. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Size")
	float EnergyPerMass = 60.f;

	/** Basal energy burn per second for a body of mass 1 (scales with mass^0.75). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Size")
	float BaseBurnPerMass = 0.9f;

	/** Fraction of the basal burn that does not depend on size (cost of being alive): gives big bodies an economy of scale. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Size", meta = (ClampMin = "0", ClampMax = "1"))
	float FixedBurnFraction = 0.65f;

	// --- Locomotion ---
	/** Cells per second at Speed gene 0. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Locomotion")
	float MinSpeed = 0.25f;

	/** Cells per second at Speed gene 1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Locomotion")
	float MaxSpeed = 0.9f;

	/** Extra burn while walking, per (cell/s) and per unit of mass. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Locomotion")
	float MoveBurnPerSpeed = 1.1f;

	// --- Senses ---
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Senses", meta = (ClampMin = "1", ClampMax = "6"))
	int32 MinVisionRings = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Senses", meta = (ClampMin = "1", ClampMax = "6"))
	int32 MaxVisionRings = 4;

	// --- Health ---
	/** Health regained per second outside environmental stress. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Health")
	float HealthRegenPerSecond = 0.05f;

	// --- Metabolism ---
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Metabolism")
	float MetabolismSpeedBonus = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Metabolism")
	float MetabolismBurnScale = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Metabolism")
	float MetabolismLifeScale = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Metabolism")
	float MetabolismGrowthScale = 0.6f;

	// --- Life cycle (simulation seconds) ---
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Life cycle")
	float Lifespan = 70.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Life cycle")
	float LifespanJitter = 0.15f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Life cycle")
	float MaturityAge = 14.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Life cycle")
	float ReproCooldown = 9.f;

	/** Energy fraction (of max) needed to give birth. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Life cycle", meta = (ClampMin = "0", ClampMax = "1"))
	float ReproEnergyThreshold = 0.7f;

	/** Energy fraction (of the newborn's max) given to the newborn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Life cycle", meta = (ClampMin = "0", ClampMax = "1"))
	float BirthEnergyFraction = 0.45f;

	/** Fraction of the parent's spent energy that reaches the newborn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Life cycle", meta = (ClampMin = "0.1", ClampMax = "1"))
	float ReproEfficiency = 0.8f;

	// --- Feeding ---
	/** Biomass eaten per second per unit of mass. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Feeding")
	float EatRatePerMass = 4.f;

	/** Energy gained per unit of biomass. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Feeding")
	float PlantEnergyValue = 1.15f;

	/** A cell with less biomass than this cannot be grazed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Feeding")
	float MinGrazeBiomass = 2.f;

	// --- Behaviour ---
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Behaviour")
	float ThinkInterval = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Behaviour", meta = (ClampMin = "0", ClampMax = "1"))
	float WanderChance = 0.15f;

	/** Score penalty per other creature in a candidate cell. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Behaviour")
	float CrowdPenalty = 6.f;

	/** Score penalty per ring of distance. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Behaviour")
	float DistancePenalty = 3.f;

	/** Carrying capacity: no birth in a cell holding this many creatures. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Behaviour")
	int32 MaxCreaturesPerCell = 5;
};
