// Evolution — short visual feedback spawned where a power lands.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "EvoPowerEffect.generated.h"

class UStaticMeshComponent;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;

UENUM(BlueprintType)
enum class EEvoParticleMotion : uint8
{
	Rise		UMETA(DisplayName = "Rise (water, heat)"),
	Fall		UMETA(DisplayName = "Fall (snow, rain, seeds)"),
	Burst		UMETA(DisplayName = "Burst outwards"),
	Swirl		UMETA(DisplayName = "Swirl around")
};

/**
 * Base power effect: an expanding ring on the ground plus low poly particles. Everything is
 * tunable in the Blueprint child (colours come from the power definition). Add Niagara systems
 * or sounds in the Blueprint and use OnEffectStarted to drive them.
 */
UCLASS(Blueprintable, Abstract)
class EVOLUTION_API AEvoPowerEffect : public AActor
{
	GENERATED_BODY()

public:
	AEvoPowerEffect();

	/** Called by the power subsystem before FinishSpawning. */
	virtual void Setup(const FLinearColor& InColor, float InRadius, float InDelay);

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

	/** Blueprint hook: add custom FX here. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Evolution|Effect")
	void OnEffectStarted(FLinearColor EffectColor, float EffectRadius);

	/** Normalised time [0, 1] over Duration. */
	UFUNCTION(BlueprintPure, Category = "Evolution|Effect")
	float GetNormalizedAge() const { return FMath::Clamp(Age / FMath::Max(Duration, 0.01f), 0.f, 1.f); }

	virtual void UpdateEffect(float T);
	void UpdateParticles(float T);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Ring;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UInstancedStaticMeshComponent> Particles;

	/** Seconds. Kept short so the simulation stays visible. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Effect", meta = (ClampMin = "0.1"))
	float Duration = 1.6f;

	/** Ring radius relative to the power radius, at start and end. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Effect|Ring")
	float RingStartScale = 0.2f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Effect|Ring")
	float RingEndScale = 1.15f;

	/** Ring mesh radius in its own units (the mesh is scaled to match the power radius). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Effect|Ring")
	float RingMeshRadius = 100.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Effect|Ring")
	float RingIntensity = 4.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Effect|Particles", meta = (ClampMin = "0", ClampMax = "200"))
	int32 ParticleCount = 28;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Effect|Particles")
	EEvoParticleMotion ParticleMotion = EEvoParticleMotion::Rise;

	/** Particle size in world units. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Effect|Particles")
	float ParticleSize = 14.f;

	/** Particle mesh radius in its own units. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Effect|Particles")
	float ParticleMeshRadius = 50.f;

	/** Vertical travel, relative to the power radius. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Effect|Particles")
	float ParticleTravel = 0.9f;

	/** Seconds over which particles are emitted (staggered start). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Effect|Particles")
	float ParticleStagger = 0.5f;

	/** Colour multiplier for emissive parameters. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Effect")
	float ParticleIntensity = 3.f;

	/** Material parameter names. */
	UPROPERTY(EditDefaultsOnly, Category = "Effect|Material")
	FName ColorParameter = TEXT("Color");

	UPROPERTY(EditDefaultsOnly, Category = "Effect|Material")
	FName OpacityParameter = TEXT("Opacity");

	UPROPERTY(BlueprintReadOnly, Category = "Effect")
	FLinearColor Color = FLinearColor::White;

	UPROPERTY(BlueprintReadOnly, Category = "Effect")
	float Radius = 500.f;

	/** Real seconds before the effect actually happens (meteor fall). */
	UPROPERTY(BlueprintReadOnly, Category = "Effect")
	float Delay = 0.f;

	float Age = 0.f;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> RingMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> ParticleMaterial;

	TArray<FVector> ParticleSeeds;
	TArray<FTransform> ParticleTransforms;
};

/**
 * Meteor: a glowing rock falls from space during the impact delay, then flash, shockwave and debris.
 */
UCLASS(Blueprintable)
class EVOLUTION_API AEvoMeteorEffect : public AEvoPowerEffect
{
	GENERATED_BODY()

public:
	AEvoMeteorEffect();

protected:
	virtual void BeginPlay() override;
	virtual void UpdateEffect(float T) override;
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Rock;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Flash;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UInstancedStaticMeshComponent> Trail;

	/** Starting distance above the impact point, relative to the power radius. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Meteor")
	float FallHeight = 14.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Meteor")
	float RockSize = 0.35f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Meteor")
	float FlashScale = 0.55f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Meteor")
	int32 TrailLength = 14;

	/** Blueprint hook at the moment of impact (camera shake, sound...). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Evolution|Effect")
	void OnImpact();

private:
	FVector FallDirection = FVector::UpVector;
	TArray<FVector> TrailPositions;
	bool bImpacted = false;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> FlashMaterial;
};
