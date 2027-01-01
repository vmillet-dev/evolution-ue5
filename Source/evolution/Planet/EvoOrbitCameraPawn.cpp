// Evolution — orbital camera.

#include "Planet/EvoOrbitCameraPawn.h"
#include "Core/EvoOptions.h"
#include "Core/EvoInputConfig.h"
#include "Planet/EvoPlanet.h"
#include "Simulation/EvoHexGrid.h"
#include "Simulation/EvoSimulation.h"
#include "Camera/CameraComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "UnrealClient.h"
#include "EnhancedInputComponent.h"
#include "InputActionValue.h"

AEvoOrbitCameraPawn::AEvoOrbitCameraPawn()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(Root);
	Camera->SetFieldOfView(50.f);

	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;
	SetCanBeDamaged(false);
}

void AEvoOrbitCameraPawn::SetFrozenLook(bool bFrozen, float Seconds, float Part)
{
	FrozenWanted = bFrozen ? FMath::Clamp(Part, 0.f, 1.f) : 0.f;
	FrozenPace = Seconds > 0.f ? 1.f / Seconds : 0.f;
	// At once: the engine may be paused, and this pawn with it.
	if (FrozenPace <= 0.f) { Frozen = FrozenWanted; ApplyFrozen(); }
}

void AEvoOrbitCameraPawn::ApplyFrozen()
{
	FPostProcessSettings& Look = Camera->PostProcessSettings;
	Look.bOverride_ColorSaturation = Frozen > 0.f;
	Look.ColorSaturation = FVector4(1., 1., 1., FMath::Lerp(1.f, FrozenSaturation, FMath::SmoothStep(0.f, 1.f, Frozen)));
}

AEvoPlanet* AEvoOrbitCameraPawn::FindPlanet()
{
	if (!Planet.IsValid())
	{
		Planet = AEvoPlanet::Find(this);
	}
	return Planet.Get();
}

void AEvoOrbitCameraPawn::BeginPlay()
{
	Super::BeginPlay();
	FindPlanet();
	Orientation = FRotator(28.f, 35.f, 0.f).Quaternion();
	FaceAnimals(true);
	Altitude = UEvoOptions::Values().bCalm ? StartAltitude : IntroAltitude;
	TargetAltitude = StartAltitude;
	UpdateCameraTransform();
}

void AEvoOrbitCameraPawn::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!Input || !InputConfig)
	{
		return;
	}
	if (InputConfig->Orbit)
	{
		Input->BindAction(InputConfig->Orbit, ETriggerEvent::Triggered, this, &ThisClass::HandleOrbit);
	}
	if (InputConfig->OrbitDrag)
	{
		Input->BindAction(InputConfig->OrbitDrag, ETriggerEvent::Started, this, &ThisClass::HandleOrbitDragStarted);
		Input->BindAction(InputConfig->OrbitDrag, ETriggerEvent::Completed, this, &ThisClass::HandleOrbitDragCompleted);
	}
	if (InputConfig->KeyboardOrbit)
	{
		Input->BindAction(InputConfig->KeyboardOrbit, ETriggerEvent::Triggered, this, &ThisClass::HandleKeyboardOrbit);
	}
	if (InputConfig->Zoom)
	{
		Input->BindAction(InputConfig->Zoom, ETriggerEvent::Triggered, this, &ThisClass::HandleZoom);
	}
}

void AEvoOrbitCameraPawn::HandleOrbit(const FInputActionValue& Value)
{
	if (bDragging)
	{
		// The ground follows the mouse, so the camera goes the other way.
		Orbit(-Value.Get<FVector2D>());
	}
}

void AEvoOrbitCameraPawn::HandleOrbitDragStarted(const FInputActionValue& Value)
{
	bDragging = true;
}

void AEvoOrbitCameraPawn::HandleOrbitDragCompleted(const FInputActionValue& Value)
{
	bDragging = false;
}

void AEvoOrbitCameraPawn::HandleKeyboardOrbit(const FInputActionValue& Value)
{
	// The camera goes where the arrow points.
	OrbitBy(Value.Get<FVector2D>(), GetWorld()->GetDeltaSeconds());
}

void AEvoOrbitCameraPawn::OrbitBy(const FVector2D& Way, float DeltaSeconds) { Orbit(Way * (KeyboardOrbitSpeed / FMath::Max(OrbitSensitivity, 0.001f)) * DeltaSeconds); }

void AEvoOrbitCameraPawn::TurnAtEdges(float DeltaSeconds)
{
	const APlayerController* Player = GetController<APlayerController>();
	const UGameViewportClient* View = GetWorld()->GetGameViewport();
	FVector2D Mouse;
	if (!Player || !View || !View->Viewport || !View->Viewport->HasFocus() || !Player->GetMousePosition(Mouse.X, Mouse.Y))
	{
		return;
	}
	int32 Width = 0, Height = 0;
	Player->GetViewportSize(Width, Height);
	const FVector2D Way(Mouse.X <= 2. ? -1. : Mouse.X >= Width - 3. ? 1. : 0., Mouse.Y <= 2. ? 1. : Mouse.Y >= Height - 3. ? -1. : 0.);
	if (!Way.IsNearlyZero())
	{
		OrbitBy(Way, DeltaSeconds);
	}
}

void AEvoOrbitCameraPawn::HandleZoom(const FInputActionValue& Value)
{
	Zoom(Value.Get<float>());
}

void AEvoOrbitCameraPawn::Orbit(FVector2D Delta)
{
	if (!Delta.IsNearlyZero())
	{
		PendingOrbit += Delta;
		bHasFocusTarget = false;
		bTaken = true;
		StopFollowing();
	}
}

void AEvoOrbitCameraPawn::Zoom(float Steps)
{
	TargetAltitude = FMath::Clamp(TargetAltitude * FMath::Pow(1.f - ZoomStep, Steps * UEvoOptions::GetPace(UEvoOptions::Values().Zooming)), MinAltitude, MaxAltitude);
	bTaken = true;
}

void AEvoOrbitCameraPawn::FocusOnLocation(const FVector& WorldLocation, float InAltitude)
{
	const AEvoPlanet* P = FindPlanet();
	if (!P)
	{
		return;
	}
	FocusDirection = (WorldLocation - P->GetPlanetCenter()).GetSafeNormal();
	bHasFocusTarget = bTaken = bFlying = true;
	FollowedCreature = VisitedCreature = INDEX_NONE;
	if (InAltitude >= 0.f)
	{
		TargetAltitude = FMath::Clamp(InAltitude, MinAltitude, MaxAltitude);
	}
}

void AEvoOrbitCameraPawn::FaceAnimals(bool bAtOnce)
{
	const UEvoSimulation* Simulation = UEvoSimulation::Get(this);
	const AEvoPlanet* P = FindPlanet();
	FVector3f Middle = FVector3f::ZeroVector;
	if (Simulation)
	{
		for (const FEvoCreature& Creature : Simulation->GetCreatures())
		{
			Middle += Simulation->GetGrid().GetCellCenter(Creature.Cell);
		}
	}
	if (!P || !Middle.Normalize())
	{
		return;
	}
	if (bAtOnce)
	{
		Orientation = FRotationMatrix::MakeFromXZ(FVector(Middle), FVector::UpVector).ToQuat();
	}
	else
	{
		FocusOnLocation(P->GetPlanetCenter() + FVector(Middle));
	}
}

void AEvoOrbitCameraPawn::VisitCreature(int32 CreatureId, float InAltitude)
{
	FVector Location;
	const AEvoPlanet* P = FindPlanet();
	if (!P || !P->GetCreatureLocation(CreatureId, Location)) { return; }
	FocusOnLocation(Location, InAltitude);
	VisitedCreature = CreatureId;
	VisitTime = 0.f;
}

void AEvoOrbitCameraPawn::JumpTo(const FVector& Direction, float InAltitude)
{
	const FVector Dir = Direction.GetSafeNormal();
	const FVector Reference = FMath::Abs(Dir.Z) < 0.95f ? FVector::UpVector : FVector::ForwardVector;
	Orientation = FRotationMatrix::MakeFromXZ(Dir, Reference).ToQuat();
	Altitude = TargetAltitude = FMath::Clamp(InAltitude, MinAltitude, MaxAltitude);
	bHasFocusTarget = false;
	bTaken = true;
	FollowedCreature = VisitedCreature = INDEX_NONE;
	PendingOrbit = FVector2D::ZeroVector;
	UpdateCameraTransform();
	const AEvoPlanet* P = Planet.Get();
	UE_LOG(LogEvolution, Verbose, TEXT("Camera jump: altitude %.2f, distance to centre %.0f (planet radius %.0f)"), Altitude, P ? FVector::Dist(GetActorLocation(), P->GetPlanetCenter()) : -1.f, P ? P->PlanetRadius : -1.f);
}

void AEvoOrbitCameraPawn::SetPlace(const FPlace& Place)
{
	Orientation = Place.Orientation;
	Altitude = Place.Altitude;
	FocusRadius = 0.f;
	if (!bHasFocusTarget && FollowedCreature == INDEX_NONE)
	{
		TargetAltitude = Place.TargetAltitude;
		FollowedCreature = Place.Followed;
		bHasFocusTarget = Place.bFocus;
		FocusDirection = Place.Focus;
		VisitedCreature = Place.Visited;
	}
	PendingOrbit = FVector2D::ZeroVector;
	UpdateCameraTransform();
}

void AEvoOrbitCameraPawn::Slide(const FVector2D& Part)
{
	const float Reach = FMath::Clamp(Altitude, 0.03f, 3.f);
	Orientation = (Orientation * FQuat(FVector::UpVector, Part.X * Reach) * FQuat(FVector::RightVector, -Part.Y * 1.5f * Reach)).GetNormalized();
	UpdateCameraTransform();
}

void AEvoOrbitCameraPawn::SetWholeView(bool bWhole, float InAltitude, float InLift)
{
	const float Far = FMath::Clamp(InAltitude > 0.f ? InAltitude : WholeAltitude, MinAltitude, MaxAltitude);
	if (bWhole)
	{
		ViewLift = InLift >= 0.f ? InLift : WholeLift;
		// From one whole view to the other: only the height changes.
		if (bWholeView && !bTaken) { TargetAltitude = Far; }
	}
	if (bWhole == bWholeView) { return; }
	bWholeView = bWhole;
	VisitedCreature = INDEX_NONE;
	if (bWhole)
	{
		ReturnDirection = Orientation.GetAxisX();
		ReturnAltitude = TargetAltitude;
		ReturnFollowed = FollowedCreature;
		// Never from above a pole: the axis is seen from the side.
		FocusDirection = FVector(ReturnDirection.X, ReturnDirection.Y, FMath::Clamp(ReturnDirection.Z, -0.35, 0.35)).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
		TargetAltitude = Far;
		FollowedCreature = INDEX_NONE;
		bHasFocusTarget = true;
		bTaken = false;
	}
	else if (!bTaken)
	{
		FocusDirection = ReturnDirection;
		TargetAltitude = ReturnAltitude;
		FVector Place;
		const AEvoPlanet* P = FindPlanet();
		FollowedCreature = ReturnFollowed != INDEX_NONE && P && P->GetCreatureLocation(ReturnFollowed, Place) ? ReturnFollowed : INDEX_NONE;
		bHasFocusTarget = FollowedCreature == INDEX_NONE;
	}
}

void AEvoOrbitCameraPawn::FollowCreature(int32 CreatureId)
{
	bTaken = bFlying = true;
	FollowedCreature = CreatureId;
	VisitedCreature = INDEX_NONE;
	bHasFocusTarget = false;
	TargetAltitude = FMath::Clamp(FollowAltitude, MinAltitude, MaxAltitude);
}

void AEvoOrbitCameraPawn::FollowClose(int32 CreatureId, const FCloseUp& View)
{
	if (FollowedCreature != CreatureId) { FollowCreature(CreatureId); }
	TargetAltitude = MinAltitude;
	Close = View;
	CloseCreature = CreatureId;
	bClose = View.Distance > 0.f;
}

void AEvoOrbitCameraPawn::StopFollowing()
{
	FollowedCreature = VisitedCreature = INDEX_NONE;
}

float AEvoOrbitCameraPawn::GetAltitudeRatio() const
{
	return Altitude;
}

void AEvoOrbitCameraPawn::RotateTowards(const FVector& TargetDirection, float Alpha)
{
	const FVector Current = Orientation.GetAxisX();
	const FQuat Delta = FQuat::FindBetweenNormals(Current, TargetDirection.GetSafeNormal());
	Orientation = (FQuat::Slerp(FQuat::Identity, Delta, FMath::Clamp(Alpha, 0.f, 1.f)) * Orientation).GetNormalized();
}

void AEvoOrbitCameraPawn::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	AEvoPlanet* P = FindPlanet();
	if (!P)
	{
		return;
	}

	if (Frozen != FrozenWanted) { Frozen = FMath::FInterpConstantTo(Frozen, FrozenWanted, DeltaSeconds, FrozenPace); ApplyFrozen(); }

	float FollowRadius = 0.f;
	const bool bCalm = UEvoOptions::Values().bCalm;
	// Arrived within two and a half degrees of the place.
	constexpr double Arrived = 0.99905;
	bFlying = false;
	if (FollowedCreature != INDEX_NONE)
	{
		FVector Location;
		if (P->GetCreatureLocation(FollowedCreature, Location))
		{
			FollowRadius = FVector::Dist(Location, P->GetPlanetCenter());
			// From far away, there at once; then it goes on following smoothly.
			const bool bFar = (Orientation.GetAxisX() | (Location - P->GetPlanetCenter()).GetSafeNormal()) < Arrived;
			RotateTowards(Location - P->GetPlanetCenter(), bCalm && bFar ? 1.f : 1.f - FMath::Exp(-FocusSpeed * 2.f * DeltaSeconds));
			bFlying = (Orientation.GetAxisX() | (Location - P->GetPlanetCenter()).GetSafeNormal()) < Arrived;
		}
		else
		{
			FollowedCreature = INDEX_NONE;
		}
	}
	else if (bHasFocusTarget)
	{
		// The animal visited walks meanwhile. After a second the chase tightens: one that runs while time goes fast is met too. Dead on the way: the place where it was seen last.
		FVector Location;
		float Pace = FocusSpeed;
		if (VisitedCreature != INDEX_NONE && P->GetCreatureLocation(VisitedCreature, Location))
		{
			FocusDirection = (Location - P->GetPlanetCenter()).GetSafeNormal();
			VisitTime += DeltaSeconds;
			Pace *= FMath::Square(FMath::Max(1.f, VisitTime));
		}
		// Fewer moves asked for: there at once.
		RotateTowards(FocusDirection, bCalm ? 1.f : 1.f - FMath::Exp(-Pace * DeltaSeconds));
		bFlying = (Orientation.GetAxisX() | FocusDirection) < Arrived;
		// They have met once it stands in the middle of the picture (one degree): closer to the edge it would walk out before its card comes.
		if ((Orientation.GetAxisX() | FocusDirection) > 0.99985) { VisitedCreature = INDEX_NONE; }
		if ((Orientation.GetAxisX() | FocusDirection) > 0.99995f)
		{
			bHasFocusTarget = false;
		}
	}

	// Orbit speed scales with height so the ground never races by.
	const float DegreesPerPixel = OrbitSensitivity * UEvoOptions::GetPace(UEvoOptions::Values().Turning) * FMath::Clamp(Altitude, 0.03f, 3.f);
	const FVector2D Step = PendingOrbit * FMath::Min(1.f, OrbitSmoothing * DeltaSeconds);
	PendingOrbit -= Step;
	const float Yaw = -Step.X * DegreesPerPixel;
	const float Pitch = -Step.Y * DegreesPerPixel;
	if (Yaw != 0.f || Pitch != 0.f)
	{
		Orientation = (Orientation * FQuat(FVector::UpVector, FMath::DegreesToRadians(Yaw)) * FQuat(FVector::RightVector, FMath::DegreesToRadians(Pitch))).GetNormalized();
	}
	if (bAutoRotate)
	{
		Orientation = (Orientation * FQuat(FVector::UpVector, FMath::DegreesToRadians(AutoRotateSpeed * DeltaSeconds))).GetNormalized();
	}

	// Smooth zoom in log space (continuous from orbit to ground).
	const float ZoomAlpha = 1.f - FMath::Exp(-ZoomSmoothing * DeltaSeconds);
	Altitude = FMath::Exp(FMath::Lerp(FMath::Loge(FMath::Max(Altitude, 0.001f)), FMath::Loge(FMath::Max(TargetAltitude, 0.001f)), ZoomAlpha));
	Lift = FMath::FInterpTo(Lift, bWholeView ? ViewLift : 0.f, DeltaSeconds, FocusSpeed);

	Closeness = bCalm ? (bClose ? 1.f : 0.f) : FMath::FInterpTo(Closeness, bClose ? 1.f : 0.f, DeltaSeconds, FocusSpeed);
	if (!bClose && Closeness < 0.001f) { Closeness = 0.f; }
	if (FollowRadius > 0.f || Closeness <= 0.f) { CloseRadius = FollowRadius; }
	if (bClose && !Close.Away.IsNearlyZero())
	{
		// Around it, the short way.
		const FVector Dir = Orientation.GetAxisX(), Top = Orientation.GetAxisZ(), Wanted = FVector::VectorPlaneProject(Close.Away, Dir).GetSafeNormal();
		const double Angle = FMath::Atan2(FVector::CrossProduct(Top, Wanted) | Dir, Top | Wanted);
		Orientation = (FQuat(Dir, Angle * (bCalm ? 1. : 1. - FMath::Exp(-FocusSpeed * DeltaSeconds))) * Orientation).GetNormalized();
	}

	UpdateCameraTransform(FollowRadius);
}

void AEvoOrbitCameraPawn::UpdateCameraTransform(float FollowRadius)
{
	const AEvoPlanet* P = Planet.Get();
	if (!P)
	{
		return;
	}

	const FVector Center = P->GetPlanetCenter();
	const float Radius = P->PlanetRadius;
	const FVector Dir = Orientation.GetAxisX();
	const FVector Up = Orientation.GetAxisZ();

	// Focus point on the ground under the orbit direction.
	float SurfaceRadius = P->GetWaterRadius();
	const FEvoHexGrid* Grid = P->GetGrid();
	const TConstArrayView<float> Altitudes = P->GetAltitudes();
	if (Grid && Grid->Num() > 0 && Altitudes.Num() == Grid->Num())
	{
		const int32 Cell = Grid->FindNearestCell(FVector3f(Dir));
		SurfaceRadius = FMath::Max(SurfaceRadius, P->AltitudeToRadius(Altitudes[Cell]));
	}
	// Keep the focus on the creature's layer as it climbs and glides.
	const float Usual = FMath::Max3(SurfaceRadius, FollowRadius, FocusRadius);
	const FVector Focus = Center + Dir * (CloseRadius > 0.f ? FMath::Lerp(Usual, CloseRadius, Closeness) : Usual);

	// Tilt towards the horizon near the ground.
	const float TiltT = 1.f - FMath::Clamp(Altitude / FMath::Max(TiltStartAltitude, 0.01f), 0.f, 1.f);
	const float Tilt = FMath::DegreesToRadians(FMath::Lerp(GroundTilt * TiltT * TiltT * (3.f - 2.f * TiltT), Close.Tilt, Closeness));
	const FVector Back = Dir * FMath::Cos(Tilt) - Up * FMath::Sin(Tilt);
	float Height = FMath::Max(Radius * (1.f + Altitude) - SurfaceRadius, Radius * 0.01f);
	if (Closeness > 0.f && Close.Distance > 0.f) { Height = FMath::Exp(FMath::Lerp(FMath::Loge(Height), FMath::Loge(Close.Distance), Closeness)); }
	FVector Position = Focus + Back * Height;

	// Never go through the relief.
	if (Grid && Grid->Num() > 0 && Altitudes.Num() == Grid->Num())
	{
		const FVector CamDir = (Position - Center).GetSafeNormal();
		const int32 Cell = Grid->FindNearestCell(FVector3f(CamDir));
		float MinRadius = FMath::Max(P->AltitudeToRadius(Altitudes[Cell]), P->GetWaterRadius()) + Radius * 0.012f;
		// Close to a small animal, as close to the ground as it is.
		if (Closeness > 0.f) { MinRadius = FMath::Lerp(MinRadius, P->GetGroundOrWaterRadius(CamDir, Cell) + FMath::Min(0.25f * Close.Distance, Radius * 0.012f), Closeness); }
		if ((Position - Center).Size() < MinRadius)
		{
			Position = Center + CamDir * MinRadius;
		}
	}

	const FRotator Rotation = FRotationMatrix::MakeFromXZ(Focus - Position, Up).Rotator();
	const FVector Shift = (FRotationMatrix(Rotation).GetScaledAxis(EAxis::Y) * FramingOffset.X + FRotationMatrix(Rotation).GetScaledAxis(EAxis::Z) * (FramingOffset.Y - Lift)) * Radius;
	const FVector Beside = (FRotationMatrix(Rotation).GetScaledAxis(EAxis::Y) * Close.Aside.X + FRotationMatrix(Rotation).GetScaledAxis(EAxis::Z) * Close.Aside.Y) * Height * Closeness;
	SetActorLocationAndRotation(Position + Shift + Beside, Rotation);
}
