// Evolution — pictures of the world, as the player would see it from there, without the interface.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Core/EvoOrbitCameraPawn.h"
#include "EvoPhotoSubsystem.generated.h"

class UTexture2D;

/**
 * There is one view of the world: grass, close-up animals and light are dressed around the camera. To photograph a place, the camera of the player goes
 * there, behind a page that hides the world, waits until the place is dressed, and comes back exactly where it was. One picture at a time, in the
 * order they were asked for. The simulation never knows.
 */
UCLASS()
class EVOLUTION_API UEvoPhotoSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static UEvoPhotoSubsystem* Get(const UObject* WorldContextObject);

	struct FShot
	{
		/** Where the camera stands, from the centre of the planet (zero: where it is), and how high (fraction of the radius). */
		FVector Direction = FVector::ZeroVector;
		float Altitude = 0.15f;
		/** An animal to frame, wherever it goes meanwhile (INDEX_NONE: the place itself), and where its feet must stand on the picture (from 0 to 1, right and down). */
		int32 Subject = INDEX_NONE;
		FVector2D Stand = FVector2D(0.5, 0.5);
		/** Real seconds a place takes to dress. */
		float Settle = 0.5f;
		/** Lit from the upper left of the camera, whatever the hour there. */
		bool bDaylight = true;
		/** Null when no picture could be taken. The caller keeps the texture. */
		TFunction<void(UTexture2D*)> Done;
	};
	void Take(FShot&& Shot);
	/** What the player sees at this frame, without the interface: the camera does not move. False: no picture can be taken now. */
	bool TakeNow(TFunction<void(int32 Width, int32 Height, const TArray<FColor>& Pixels)> Done);
	/** Forgets the pictures asked for; the camera comes back at once. */
	void Cancel();
	bool IsBusy() const { return bAway || !Queue.IsEmpty(); }
	/** How light the darkest of the last two pictures is, from 0 to 1 (checks: a picture that shows nothing is black). */
	float GetLight() const { return FMath::Min(Light, LightBefore); }

	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickableWhenPaused() const override { return true; }
	virtual void Deinitialize() override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override { return WorldType == EWorldType::Game || WorldType == EWorldType::PIE; }

	/** The light comes from behind the camera, whatever the hour of that side of the planet; released, the sun is where it was. */
	void HoldSun(bool bHold) const;
	/** The light on someone who stands there (Up), seen by a camera that looks that way along the ground: from behind it, raised and shifted to the left. Left as it is when the sun is high enough there. */
	void LightUp(const FVector& Up, const FVector& Away, float Seconds) const;
	/** The light goes back to its course. */
	void EndLight(float Seconds) const;

private:
	AEvoOrbitCameraPawn* GetCamera() const;
	/** Moves the camera until the subject stands where it must. */
	void Frame(AEvoOrbitCameraPawn& Camera);
	/** How far the subject was from its place at the frame before, and how much of it is corrected at once (less after going past it). */
	FVector2D Off = FVector2D::ZeroVector;
	double Part = 0.5;
	void Receive(int32 Width, int32 Height, const TArray<FColor>& Pixels);
	void Return();

	TArray<FShot> Queue;
	/** The camera has left its place, kept here. */
	bool bAway = false;
	AEvoOrbitCameraPawn::FPlace Kept;
	bool bStanding = false;
	bool bAsked = false;
	float Light = 0.f;
	float LightBefore = 0.f;
	/** What the pictures cost: how long the camera was away, and its longest frame (log). */
	double Asked = 0.;
	double Left = 0.;
	float Longest = 0.f;
	int32 Taken = 0;
	double Since = 0.;
	int32 Frames = 0;
	FDelegateHandle Captured, CapturedNow;
};
