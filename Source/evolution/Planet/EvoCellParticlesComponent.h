// Evolution — animated specks over the cells (insects, swarms, flies, embers, sparkles).

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Planet/EvoFloraSet.h"
#include "EvoCellParticlesComponent.generated.h"

class AEvoPlanet;
class UEvoFloraSet;
class UEvoSimulationSubsystem;
class UInstancedStaticMeshComponent;

/**
 * Draws the particle effects of the flora set (UEvoFloraSet::Particles). Each effect reads one
 * quantity of the simulation per cell (a food stock, the heat of a fire, a mutation boost, recent
 * seeds) and animates specks over the strongest cells facing the camera. The camera only chooses
 * what is drawn: the simulation never reads anything from here.
 */
UCLASS(ClassGroup = (Evolution), meta = (BlueprintSpawnableComponent))
class EVOLUTION_API UEvoCellParticlesComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UEvoCellParticlesComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void OnUnregister() override;

	/** Value of a cell signal brought to 0..1 (shared with the vegetation). Food: resource index for FoodStock. */
	static float ReadSignal(const UEvoSimulationSubsystem& Simulation, EEvoCellSignal Signal, int32 Food, int32 Cell);

	/** Optional: another flora set than the vegetation's. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Particles")
	TObjectPtr<UEvoFloraSet> Flora;

	/** Real seconds between two choices of the cells drawn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Particles")
	float SelectInterval = 0.3f;

	/** Seconds for a cell's specks to appear or vanish. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Particles")
	float FadeSeconds = 0.8f;

	/** Particles currently drawn (all effects), for budget checks. */
	UFUNCTION(BlueprintPure, Category = "Evolution|Planet")
	int32 GetDrawnParticles() const { return DrawnParticles; }

	/** Particles and cells drawn by one effect this frame. */
	int32 GetEffectParticles(int32 Effect) const { return Effects.IsValidIndex(Effect) ? Effects[Effect].Drawn : 0; }
	int32 GetDrawnCells(int32 Effect) const { return Effects.IsValidIndex(Effect) ? Effects[Effect].Cells.Num() : 0; }
	int32 GetEffectCapacity(int32 Effect) const { return Effects.IsValidIndex(Effect) ? Effects[Effect].Capacity : 0; }

private:
	struct FActiveCell
	{
		int32 Cell = INDEX_NONE;
		float Signal = 0.f;
		float Alpha = 0.f;
		bool bSelected = false;
	};

	struct FEffectRuntime
	{
		TWeakObjectPtr<UInstancedStaticMeshComponent> Ism;
		int32 Food = INDEX_NONE;
		int32 Capacity = 0;
		int32 Drawn = 0;
		bool bWasEmpty = false;
		TArray<FActiveCell> Cells;
		TArray<FTransform> Transforms;
	};

	AEvoPlanet* GetPlanet() const;
	const UEvoFloraSet* GetFlora() const;
	void Build();
	void Select(const UEvoSimulationSubsystem& Simulation, const FVector& CameraLocal);
	float GetZoomBlend(const FVector& CameraLocal) const;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> EffectMeshes;

	TArray<FEffectRuntime> Effects;
	int32 BuiltWorldGeneration = INDEX_NONE;
	TWeakObjectPtr<const UEvoFloraSet> BuiltFlora;
	float SelectTimer = 0.f;
	int32 DrawnParticles = 0;
};
