// Evolution — decorative wildlife (bird flocks, fish schools) that makes the planet feel inhabited.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "EvoAmbientLifeComponent.generated.h"

class AEvoPlanet;
class UStaticMesh;
class UMaterialInterface;
class UInstancedStaticMeshComponent;

UENUM(BlueprintType)
enum class EEvoAmbientHabitat : uint8
{
	/** Flies over land (birds). */
	Land,
	/** Swims under the sea surface (fish). */
	Sea
};

/** A kind of decorative animal moving in groups. Not simulated: pure ambience. */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoAmbientFlock
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flock")
	FName Name;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flock")
	TObjectPtr<UStaticMesh> Mesh;

	/** Should read per-instance custom data 0..2 for its colour (M_Creature does). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flock")
	TObjectPtr<UMaterialInterface> Material;

	/** Length of the mesh in its own units (along X, which must be its forward axis). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flock")
	float MeshLength = 100.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flock")
	EEvoAmbientHabitat Habitat = EEvoAmbientHabitat::Land;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flock", meta = (ClampMin = "0", ClampMax = "64"))
	int32 Groups = 6;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flock", meta = (ClampMin = "1", ClampMax = "64"))
	int32 PerGroup = 7;

	/** Height above sea level (Land) or depth below the water surface (Sea), fraction of the planet radius. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flock")
	float Height = 0.085f;

	/** Length of one animal relative to the cell spacing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flock")
	float Size = 0.12f;

	/** Cells per second. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flock")
	float Speed = 1.2f;

	/** Radius of the group, in cell spacings. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flock")
	float Spread = 0.9f;

	/** Seconds between two changes of direction. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flock")
	float TurnInterval = 6.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flock")
	FLinearColor Color = FLinearColor(0.9f, 0.9f, 0.9f);

	/** Wing beat / tail swim amplitude (degrees of roll / yaw oscillation). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flock")
	float WobbleDegrees = 10.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flock")
	bool bCastShadow = true;
};

/**
 * Birds glide over the land in loose V formations, fish schools roam the shallow seas. Groups
 * wander across the planet and turn back when they leave their habitat. Edit the flocks (meshes,
 * counts, speeds) in the Class Defaults of BP_Planet.
 *
 * They are not simulated: to never pass for a species, they are drawn as dark silhouettes (no
 * lineage colour, no eyes) and fade away when the camera comes down to where the simulated animals live.
 */
UCLASS(ClassGroup = (Evolution), meta = (BlueprintSpawnableComponent))
class EVOLUTION_API UEvoAmbientLifeComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UEvoAmbientLifeComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void OnUnregister() override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ambient life", meta = (TitleProperty = "Name"))
	TArray<FEvoAmbientFlock> Flocks;

	/** Colour every decorative animal is pulled towards (silhouettes, unlike the coloured simulated species). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ambient life|Readability")
	FLinearColor SilhouetteColor = FLinearColor(0.10f, 0.11f, 0.13f);

	/** 0 = the flock colours, 1 = plain silhouettes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ambient life|Readability", meta = (ClampMin = "0", ClampMax = "1"))
	float SilhouetteBlend = 0.8f;

	/** Camera altitude (fraction of the planet radius) under which decorative animals are hidden: close to the ground only simulated ones remain. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ambient life|Readability", meta = (ClampMin = "0"))
	float HideBelowAltitude = 0.18f;

	/** Altitude range over which they fade in above HideBelowAltitude. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ambient life|Readability", meta = (ClampMin = "0.01"))
	float FadeAltitudeRange = 0.2f;

	/** Current visibility (0..1) from the camera altitude. Rendering only. */
	UFUNCTION(BlueprintPure, Category = "Evolution|Planet")
	float GetVisibility() const { return Visibility; }

private:
	struct FGroup
	{
		FVector Direction = FVector::UpVector;	// position on the unit sphere
		FVector Heading = FVector::ForwardVector;	// tangent
		float TurnRate = 0.f;					// radians per second of heading change
		float TurnTimer = 0.f;
		int32 CellHint = INDEX_NONE;
		float Phase = 0.f;
	};

	struct FFlockRuntime
	{
		TWeakObjectPtr<UInstancedStaticMeshComponent> Ism;
		TArray<FGroup> Groups;
		TArray<FVector2f> MemberOffsets;		// per member, in group units (forward, right)
		TArray<FTransform> Transforms;
	};

	AEvoPlanet* GetPlanet() const;
	void Build();
	bool IsInHabitat(const FEvoAmbientFlock& Flock, const FVector& Direction, int32& InOutHint) const;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> FlockMeshes;

	TArray<FFlockRuntime> Runtime;
	int32 BuiltWorldGeneration = INDEX_NONE;
	FRandomStream Rng;
	float Visibility = 1.f;
	bool bHidden = false;
};
