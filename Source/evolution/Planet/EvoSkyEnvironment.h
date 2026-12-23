// Evolution — lighting and sky: orbiting sun, night fill light, starfield, post-process.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "EvoSkyEnvironment.generated.h"

class UDirectionalLightComponent;
class USkyLightComponent;
class UStaticMeshComponent;
class UPostProcessComponent;
class UMaterialParameterCollection;

/**
 * One warm sun turning around the planet (day and night), a faint cool fill light so the night
 * side stays readable, a starry sky dome and a light post-process. Publishes the sun direction
 * to a material parameter collection (water and atmosphere use it).
 */
UCLASS(Blueprintable)
class EVOLUTION_API AEvoSkyEnvironment : public AActor
{
	GENERATED_BODY()

public:
	AEvoSkyEnvironment();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Real seconds for a full day at x1 (time acceleration speeds it up, capped). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sky|Day cycle", meta = (ClampMin = "10"))
	float DayLength = 300.f;

	/** The day cycle never spins faster than this multiple (readable at x100). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sky|Day cycle")
	float MaxDayCycleSpeedup = 6.f;

	/** Tilt of the sun's path (degrees). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sky|Day cycle")
	float OrbitTilt = 23.f;

	/** Declination of the sun in degrees (12 before phase 7E; read from the simulation's season while a game runs). */
	UPROPERTY(VisibleInstanceOnly, Transient, Category = "Sun")
	float SunDeclination = 12.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sky|Day cycle")
	float StartAngle = 35.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sky|Sun")
	float SunDiskDistance = 250000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sky|Sun")
	float SunDiskScale = 60.f;

	/** Material parameter collection receiving "SunDirection". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sky|Materials")
	TObjectPtr<UMaterialParameterCollection> PlanetParameters;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sky|Materials")
	FName SunDirectionParameter = TEXT("SunDirection");

	/** Recapture the sky light periodically (seconds, 0 = only at start). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sky|Lighting")
	float SkyRecaptureInterval = 0.f;

	/** Current angle of the sun along its orbit (degrees). */
	UFUNCTION(BlueprintPure, Category = "Evolution|Sky")
	float GetSunAngle() const { return SunAngle; }

	UFUNCTION(BlueprintPure, Category = "Evolution|Sky")
	FVector GetSunDirection() const;

	/** Turns the sun so that it shines on a direction from the planet centre (photo mode, tests). */
	UFUNCTION(BlueprintCallable, Category = "Evolution|Sky")
	void PointSunAt(const FVector& Direction);

	/** The sun lights that side while a place is photographed, then goes back to its course (zero). Only the light of the picture changes. Seconds: it gets there little by little. */
	void HoldSun(const FVector& Direction, float Seconds = 0.f);
	bool IsHeld() const { return bHeld; }
	/** Hour (0 to 24, noon when the sun is the highest) of a place under the light shown now. Up: from the centre of the planet, in the world. */
	float GetHourAt(const FVector& Up) const;
	/** The light of another hour there. Only the picture changes: the living read the sun of the simulation. HoldSun(zero) gives it back. */
	void HoldHour(const FVector& Up, float Hour);

protected:
	/** Angle of the sun when it is noon there. */
	float GetNoonAngle(const FVector& Up) const;
	void ApplySunAngle();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> SunPivot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UDirectionalLightComponent> Sun;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UDirectionalLightComponent> FillLight;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> SunDisk;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USkyLightComponent> SkyLight;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> SkyDome;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UPostProcessComponent> PostProcess;

private:
	float SunAngle = 0.f;
	bool bPreviewSun = false;
	bool bHeld = false;
	bool bPreviewBefore = false;
	float AngleBefore = 0.f;
	/** What is left of the way to the angle wanted (degrees), and how much of the time is gone (0 to 1). */
	float Turn = 0.f, TurnSeconds = 0.f, TurnDone = 1.f;
	float RecaptureTimer = 0.f;
};
