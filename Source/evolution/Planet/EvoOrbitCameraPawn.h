// Evolution — free orbital camera, from space down to ground level.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "EvoOrbitCameraPawn.generated.h"

class UCameraComponent;
class UEvoInputConfig;
class AEvoPlanet;
struct FInputActionValue;

/**
 * Orbits the planet with a quaternion (no gimbal lock at the poles). Zoom is continuous and
 * multiplicative; close to the ground the camera tilts towards the horizon. Can follow a
 * creature or fly to a point of interest.
 */
UCLASS(Blueprintable)
class EVOLUTION_API AEvoOrbitCameraPawn : public APawn
{
	GENERATED_BODY()

public:
	AEvoOrbitCameraPawn();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

	/** Rotates around the planet (screen-space delta in pixels). */
	UFUNCTION(BlueprintCallable, Category = "Evolution|Camera")
	void Orbit(FVector2D Delta);

	/** At the pace of the keyboard (-1 to 1, right and up). */
	void OrbitBy(const FVector2D& Way, float DeltaSeconds);
	/** The same towards the edge of the screen the mouse leans on. */
	void TurnAtEdges(float DeltaSeconds);

	/** Positive = zoom in. */
	UFUNCTION(BlueprintCallable, Category = "Evolution|Camera")
	void Zoom(float Steps);

	/** Flies to a world location; Altitude < 0 keeps the current one (fraction of the planet radius). */
	UFUNCTION(BlueprintCallable, Category = "Evolution|Camera")
	void FocusOnLocation(const FVector& WorldLocation, float Altitude = -1.f);

	/** Turns to the middle of the animals alive, wherever they stand: at once, or as a flight. Without animals, it stays where it is. */
	void FaceAnimals(bool bAtOnce);

	/** Flies to an animal, where it is now and not where it was: it walks meanwhile. Once they have met, the camera stays there and the animal goes its way. */
	void VisitCreature(int32 CreatureId, float InAltitude);

	/** Places the camera instantly above Direction (from the planet centre) at an altitude (fraction of radius). */
	UFUNCTION(BlueprintCallable, Category = "Evolution|Camera")
	void JumpTo(const FVector& Direction, float InAltitude);

	UFUNCTION(BlueprintCallable, Category = "Evolution|Camera")
	void FollowCreature(int32 CreatureId);

	/** Close to an animal, for a scene. */
	struct FCloseUp
	{
		/** From the camera to it (world units). */
		float Distance = 0.f;
		/** How far the camera moves aside (right, up), in shares of that distance. */
		FVector2D Aside = FVector2D::ZeroVector;
		/** The way the camera looks along the ground: it turns around the animal until then (zero: it keeps its own). */
		FVector Away = FVector::ZeroVector;
		/** From straight above (0) to level with the ground (90 degrees). */
		float Tilt = 67.f;
		/** Half of what must be seen of it: trees step aside that far, and further (world units). */
		float Clear = 0.f;
	};
	void FollowClose(int32 CreatureId, const FCloseUp& View);
	/** From there the camera rises again to the height it is given. */
	void EndClose() { bClose = false; }
	/** The animal seen from close, until the camera has left it, and half of what must be seen of it. */
	bool GetCloseUp(int32& OutCreature, float& OutClear) const { OutCreature = CloseCreature; OutClear = Close.Clear; return Closeness > 0.3f && CloseCreature != INDEX_NONE; }
	void SetHeight(float InAltitude) { TargetAltitude = FMath::Clamp(InAltitude, MinAltitude, MaxAltitude); }

	UFUNCTION(BlueprintCallable, Category = "Evolution|Camera")
	void StopFollowing();

	UFUNCTION(BlueprintPure, Category = "Evolution|Camera")
	int32 GetFollowedCreature() const { return FollowedCreature; }

	UFUNCTION(BlueprintPure, Category = "Evolution|Camera")
	bool IsFollowing() const { return FollowedCreature != INDEX_NONE; }

	/** On its way to a place or to an animal, and still far from it. */
	bool IsFlying() const { return bFlying; }

	/** Where the camera is, to come back exactly there after a picture taken elsewhere (UEvoPhotoSubsystem). */
	struct FPlace
	{
		FQuat Orientation = FQuat::Identity;
		float Altitude = 1.f;
		float TargetAltitude = 1.f;
		int32 Followed = INDEX_NONE;
		bool bFocus = false;
		FVector Focus = FVector::ForwardVector;
		int32 Visited = INDEX_NONE;
	};
	FPlace GetPlace() const { return { Orientation, Altitude, TargetAltitude, FollowedCreature, bHasFocusTarget, FocusDirection, VisitedCreature }; }
	/** Sent to a place or to an animal since it left, it goes there from here. */
	void SetPlace(const FPlace& Place);

	/** Turns around the planet at once, so that what stands on the screen moves by that part of its height (right, down). */
	void Slide(const FVector2D& Part);
	/** Looks at something that stands that far from the centre of the planet, in a tree or in flight (0: the ground). */
	void LookAtRadius(float Radius) { FocusRadius = Radius; }

	/** Direction, from the centre of the planet, of the ground in the middle of the screen (close to the ground the camera stands back from it). */
	FVector GetFocusDirection() const { return Orientation.GetAxisX(); }
	/** Direction of the top of the screen along the ground. */
	FVector GetScreenUp() const { return Orientation.GetAxisZ(); }

	/** Height above sea level as a fraction of the planet radius. */
	UFUNCTION(BlueprintPure, Category = "Evolution|Camera")
	float GetAltitudeRatio() const;

	/** Steps back until the whole planet is seen, from its side: above the tools (tool "Sky and seasons", the default height), or behind a page that names it (another
	 *  height, another lift). Then goes back where it was, to the animal it followed, unless the player has moved meanwhile. */
	void SetWholeView(bool bWhole, float InAltitude = 0.f, float InLift = -1.f);

	/** Behind the pause menu the world loses its colours, like a photograph. Seconds: little by little, when nothing lives any more. Part: not all of them (0 to 1). */
	void SetFrozenLook(bool bFrozen, float Seconds = 0.f, float Part = 1.f);

	/** What is left of the colours then (0: none, 1: all). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Pause", meta = (ClampMin = "0", ClampMax = "1"))
	float FrozenSaturation = 0.12f;

	/** Height of that view, and how far up it lifts the planet (fraction of its radius) to leave room for the tools. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Whole view")
	float WholeAltitude = 6.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Whole view")
	float WholeLift = 0.18f;

	/** Slowly spins around the planet (main menu background). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera")
	bool bAutoRotate = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera")
	float AutoRotateSpeed = 4.f;

	/** Shifts the framing sideways / vertically (fraction of the planet radius), e.g. to leave room for a menu. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera")
	FVector2D FramingOffset = FVector2D::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UEvoInputConfig> InputConfig;

	/** Closest height above the sea surface (fraction of radius). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Zoom")
	float MinAltitude = 0.045f;

	/** Furthest height above the sea surface (fraction of radius). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Zoom")
	float MaxAltitude = 6.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Zoom")
	float StartAltitude = 2.2f;

	/** The planet appears with a zoom from deep space. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Zoom")
	float IntroAltitude = 9.f;

	/** Fraction of the height removed per wheel notch. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Zoom", meta = (ClampMin = "0.01", ClampMax = "0.6"))
	float ZoomStep = 0.16f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Zoom")
	float ZoomSmoothing = 6.f;

	/** Degrees of orbit per pixel of drag at altitude 1 (scales with height). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Orbit")
	float OrbitSensitivity = 0.12f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Orbit")
	float KeyboardOrbitSpeed = 60.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Orbit")
	float OrbitSmoothing = 12.f;

	/** Camera pitch towards the horizon at minimum altitude (degrees). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Tilt")
	float GroundTilt = 62.f;

	/** Tilt starts below this altitude (fraction of radius). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Tilt")
	float TiltStartAltitude = 0.7f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Follow")
	float FollowAltitude = 0.16f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Follow")
	float FocusSpeed = 3.f;

protected:
	void HandleOrbit(const FInputActionValue& Value);
	void HandleOrbitDragStarted(const FInputActionValue& Value);
	void HandleOrbitDragCompleted(const FInputActionValue& Value);
	void HandleKeyboardOrbit(const FInputActionValue& Value);
	void HandleZoom(const FInputActionValue& Value);

	AEvoPlanet* FindPlanet();
	void UpdateCameraTransform(float FollowRadius = 0.f);
	void RotateTowards(const FVector& TargetDirection, float Alpha);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UCameraComponent> Camera;

private:
	TWeakObjectPtr<AEvoPlanet> Planet;

	/** X axis = direction from the planet centre to the camera; Z axis = screen up. */
	FQuat Orientation = FQuat::Identity;
	FVector2D PendingOrbit = FVector2D::ZeroVector;
	float Altitude = 9.f;
	float TargetAltitude = 2.2f;
	bool bDragging = false;

	int32 FollowedCreature = INDEX_NONE;
	/** The one it is flying to, until they meet, and for how long (seconds). */
	int32 VisitedCreature = INDEX_NONE;
	float VisitTime = 0.f;
	bool bHasFocusTarget = false;
	bool bFlying = false;
	FVector FocusDirection = FVector::ForwardVector;

	float FocusRadius = 0.f;
	bool bWholeView = false;
	/** The player took the camera while the whole planet was shown. */
	bool bTaken = false;
	float Lift = 0.f;
	float Frozen = 0.f, FrozenWanted = 0.f, FrozenPace = 0.f;
	void ApplyFrozen();
	/** The close-up under way, how much of it there is (0 to 1), and how far from the centre of the planet the animal stood last. */
	FCloseUp Close;
	int32 CloseCreature = INDEX_NONE;
	bool bClose = false;
	float Closeness = 0.f;
	float CloseRadius = 0.f;
	FVector ReturnDirection = FVector::ForwardVector;
	float ReturnAltitude = 1.f;
	int32 ReturnFollowed = INDEX_NONE;
	/** Of the whole view under way. */
	float ViewLift = 0.f;
};
