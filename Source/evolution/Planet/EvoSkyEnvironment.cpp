// Evolution — lighting and sky.

#include "Planet/EvoSkyEnvironment.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PostProcessComponent.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialParameterCollection.h"

AEvoSkyEnvironment::AEvoSkyEnvironment()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	SunPivot = CreateDefaultSubobject<USceneComponent>(TEXT("SunPivot"));
	SunPivot->SetupAttachment(Root);

	Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
	Sun->SetupAttachment(SunPivot);
	Sun->SetIntensity(3.2f);
	// A narrower penumbra reduces temporal noise from the moving sun's virtual shadow map.
	Sun->LightSourceAngle = 1.2f;
	Sun->SetLightColor(FLinearColor(1.f, 0.95f, 0.86f));
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetCastShadows(true);
	Sun->ForwardShadingPriority = 1;

	FillLight = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("FillLight"));
	FillLight->SetupAttachment(SunPivot);
	FillLight->SetRelativeRotation(FRotator(0.f, 180.f, 0.f));
	FillLight->SetIntensity(0.7f);
	FillLight->SetLightColor(FLinearColor(0.5f, 0.72f, 0.95f));
	FillLight->SetMobility(EComponentMobility::Movable);
	FillLight->SetCastShadows(false);
	FillLight->SetAffectTranslucentLighting(true);

	SunDisk = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SunDisk"));
	SunDisk->SetupAttachment(SunPivot);
	SunDisk->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SunDisk->SetCastShadow(false);

	SkyLight = CreateDefaultSubobject<USkyLightComponent>(TEXT("SkyLight"));
	SkyLight->SetupAttachment(Root);
	SkyLight->SetMobility(EComponentMobility::Movable);
	SkyLight->SourceType = ESkyLightSourceType::SLS_CapturedScene;
	SkyLight->bLowerHemisphereIsBlack = false;
	SkyLight->SetIntensity(1.8f);

	SkyDome = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SkyDome"));
	SkyDome->SetupAttachment(Root);
	SkyDome->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SkyDome->SetCastShadow(false);
	SkyDome->SetRelativeScale3D(FVector(5000.f));

	PostProcess = CreateDefaultSubobject<UPostProcessComponent>(TEXT("PostProcess"));
	PostProcess->SetupAttachment(Root);
	PostProcess->bUnbound = true;

	FPostProcessSettings& PP = PostProcess->Settings;
	PP.bOverride_AutoExposureMethod = true;
	PP.AutoExposureMethod = EAutoExposureMethod::AEM_Manual;
	PP.bOverride_AutoExposureBias = true;
	PP.AutoExposureBias = -0.35f;
	PP.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
	PP.AutoExposureApplyPhysicalCameraExposure = false;
	PP.bOverride_BloomIntensity = true;
	PP.BloomIntensity = 0.4f;
	PP.bOverride_BloomThreshold = true;
	PP.BloomThreshold = 1.2f;
	PP.bOverride_VignetteIntensity = true;
	PP.VignetteIntensity = 0.38f;
	PP.bOverride_ColorSaturation = true;
	PP.ColorSaturation = FVector4(1.14f, 1.14f, 1.14f, 1.f);
	PP.bOverride_ColorContrast = true;
	PP.ColorContrast = FVector4(1.05f, 1.05f, 1.05f, 1.f);
	PP.bOverride_AmbientOcclusionIntensity = true;
	PP.AmbientOcclusionIntensity = 0.55f;
	PP.bOverride_AmbientOcclusionRadius = true;
	PP.AmbientOcclusionRadius = 120.f;
	PP.bOverride_SceneFringeIntensity = true;
	PP.SceneFringeIntensity = 0.f;
	PP.bOverride_MotionBlurAmount = true;
	PP.MotionBlurAmount = 0.f;
	PP.bOverride_LensFlareIntensity = true;
	PP.LensFlareIntensity = 0.15f;
}

void AEvoSkyEnvironment::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	SunAngle = StartAngle;
	ApplySunAngle();
}

void AEvoSkyEnvironment::BeginPlay()
{
	Super::BeginPlay();
	SunAngle = StartAngle;
	ApplySunAngle();
	if (SkyLight)
	{
		SkyLight->RecaptureSky();
	}
}

FVector AEvoSkyEnvironment::GetSunDirection() const
{
	// Direction from the planet towards the sun.
	return Sun ? -Sun->GetForwardVector() : FVector::UpVector;
}

void AEvoSkyEnvironment::PointSunAt(const FVector& Direction)
{
	const FVector Target = Direction.GetSafeNormal();
	float BestAngle = SunAngle;
	float BestDot = -2.f;
	auto Try = [&](float Angle)
	{
		SunAngle = FMath::Fmod(Angle + 360.f, 360.f);
		ApplySunAngle();
		if (const float Dot = GetSunDirection() | Target; Dot > BestDot) { BestDot = Dot; BestAngle = SunAngle; }
	};
	// Around the clock, then degree by degree around the best hour.
	for (int32 Hour = 0; Hour < 24; ++Hour) { Try(15.f * Hour); }
	const float Near = BestAngle;
	for (int32 Degree = -14; Degree <= 14; ++Degree) { Try(Near + Degree); }
	SunAngle = BestAngle;
	bPreviewSun = true;
	ApplySunAngle();
}

void AEvoSkyEnvironment::HoldSun(const FVector& Direction, float Seconds)
{
	const bool bHold = !Direction.IsNearlyZero();
	if (!bHold && !bHeld) { return; }
	const float Shown = SunAngle + Turn * (1.f - FMath::SmoothStep(0.f, 1.f, TurnDone));
	TurnDone = 1.f;
	if (bHold)
	{
		if (!bHeld) { AngleBefore = SunAngle; bPreviewBefore = bPreviewSun; }
		bHeld = true;
		PointSunAt(Direction);
	}
	else
	{
		bHeld = false;
		bPreviewSun = bPreviewBefore;
		SunAngle = AngleBefore;
	}
	if (Seconds > 0.f) { Turn = FMath::FindDeltaAngleDegrees(SunAngle, Shown); TurnSeconds = Seconds; TurnDone = 0.f; }
	ApplySunAngle();
}

float AEvoSkyEnvironment::GetNoonAngle(const FVector& Up) const
{
	// In the frame of the orbit the sun goes round the axis: it stands over the meridian of the place at noon.
	const FVector Local = FRotator(0.f, 0.f, OrbitTilt).Quaternion().UnrotateVector(GetActorTransform().InverseTransformVectorNoScale(Up));
	return FMath::Fmod(FMath::RadiansToDegrees(FMath::Atan2(Local.Y, Local.X)) + 540.f, 360.f);
}

float AEvoSkyEnvironment::GetHourAt(const FVector& Up) const { return FMath::Fmod(12.f + FMath::FindDeltaAngleDegrees(GetNoonAngle(Up), SunAngle) / 15.f + 24.f, 24.f); }

void AEvoSkyEnvironment::HoldHour(const FVector& Up, float Hour)
{
	if (!bHeld) { AngleBefore = SunAngle; bPreviewBefore = bPreviewSun; }
	bHeld = true;
	bPreviewSun = true;
	TurnDone = 1.f;
	SunAngle = FMath::Fmod(GetNoonAngle(Up) + (Hour - 12.f) * 15.f + 720.f, 360.f);
	ApplySunAngle();
}

void AEvoSkyEnvironment::ApplySunAngle()
{
	SunPivot->SetRelativeRotation(FRotator(0.f, 0.f, OrbitTilt).Quaternion() * FRotator(-SunDeclination, SunAngle + Turn * (1.f - FMath::SmoothStep(0.f, 1.f, TurnDone)), 0.f).Quaternion());
	SunDisk->SetRelativeLocation(FVector(-SunDiskDistance, 0.f, 0.f));
	SunDisk->SetRelativeScale3D(FVector(SunDiskScale));

	if (PlanetParameters && GetWorld())
	{
		UKismetMaterialLibrary::SetVectorParameterValue(this, PlanetParameters, SunDirectionParameter, FLinearColor(GetSunDirection()));
	}
}

void AEvoSkyEnvironment::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (const UEvoSimulation* Simulation = UEvoSimulation::Get(this); Simulation && Simulation->IsRunning())
	{
		const UEvoSimulationSubsystem* Clock = UEvoSimulationSubsystem::Get(this);
		if (!Clock->IsPaused() && !bHeld) { bPreviewSun = false; }
		if (!bPreviewSun) { SunAngle = Simulation->GetSunAngle(Clock->GetInterpolationAlpha() * Simulation->GetStepDuration()); }
		// The declination of the season (phase 7E-2): the sky follows the sun of the simulation.
		SunDeclination = Simulation->GetSunDeclination();
	}
	else if (!bHeld) { SunAngle = FMath::Fmod(SunAngle + 360.f * DeltaSeconds / DayLength, 360.f); }
	if (TurnDone < 1.f) { TurnDone = FMath::Min(1.f, TurnDone + DeltaSeconds / FMath::Max(TurnSeconds, 0.01f)); }
	ApplySunAngle();

	if (SkyRecaptureInterval > 0.f)
	{
		RecaptureTimer -= DeltaSeconds;
		if (RecaptureTimer <= 0.f)
		{
			RecaptureTimer = SkyRecaptureInterval;
			SkyLight->RecaptureSky();
		}
	}
}
