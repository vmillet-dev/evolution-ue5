// Evolution — pictures of the world.

#include "Core/EvoPhotoSubsystem.h"
#include "Core/EvoPlayerController.h"
#include "Planet/EvoPlanet.h"
#include "Planet/EvoSkyEnvironment.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/App.h"
#include "UnrealClient.h"

UEvoPhotoSubsystem* UEvoPhotoSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UEvoPhotoSubsystem>() : nullptr;
}

TStatId UEvoPhotoSubsystem::GetStatId() const { RETURN_QUICK_DECLARE_CYCLE_STAT(UEvoPhotoSubsystem, STATGROUP_Tickables); }

AEvoOrbitCameraPawn* UEvoPhotoSubsystem::GetCamera() const
{
	const APlayerController* Player = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	return Player ? Cast<AEvoOrbitCameraPawn>(Player->GetPawn()) : nullptr;
}

void UEvoPhotoSubsystem::HoldSun(bool bHold) const
{
	for (TActorIterator<AEvoSkyEnvironment> It(GetWorld()); It; ++It)
	{
		const AEvoOrbitCameraPawn* Camera = bHold ? GetCamera() : nullptr;
		const FVector Side = Camera ? Camera->GetFocusDirection() : FVector::ZeroVector, Up = Camera ? Camera->GetScreenUp() : FVector::UpVector;
		// From behind the camera, raised and shifted to the left: soft relief.
		It->HoldSun(Camera ? (Side + Up * 0.55f - FVector::CrossProduct(Side, Up) * 0.6f).GetSafeNormal() : FVector::ZeroVector);
		return;
	}
}

bool UEvoPhotoSubsystem::IsDark(const FVector& Up) const
{
	for (TActorIterator<AEvoSkyEnvironment> It(GetWorld()); It; ++It) { return (It->GetSunDirection() | Up) < 0.4; }
	return false;
}

void UEvoPhotoSubsystem::HoldLight(const FVector& Direction, float Seconds) const { for (TActorIterator<AEvoSkyEnvironment> It(GetWorld()); It; ++It) { It->HoldSun(Direction.GetSafeNormal(), Seconds); return; } }

void UEvoPhotoSubsystem::EndLight(float Seconds) const { for (TActorIterator<AEvoSkyEnvironment> It(GetWorld()); It; ++It) { It->HoldSun(FVector::ZeroVector, Seconds); return; } }

void UEvoPhotoSubsystem::Frame(AEvoOrbitCameraPawn& Camera)
{
	const FShot& Shot = Queue[0];
	const auto* Player = Cast<AEvoPlayerController>(GetWorld()->GetFirstPlayerController());
	const AEvoPlanet* Planet = Player ? Player->GetPlanet() : nullptr;
	FVector Location;
	FVector2D Here;
	int32 Width = 0, Height = 0;
	if (!Planet || !Planet->GetCreatureLocation(Shot.Subject, Location)) { return; }
	Camera.LookAtRadius(FVector::Dist(Location, Planet->GetPlanetCenter()));
	Player->GetViewportSize(Width, Height);
	if (Width <= 0 || Height <= 0) { return; }
	if (!Player->ProjectWorldLocationToScreen(Location, Here) || Here.X < -Width || Here.X > 2 * Width || Here.Y < -Height || Here.Y > 2 * Height)
	{
		// It has gone far from where the camera was sent.
		Camera.JumpTo(Location - Planet->GetPlanetCenter(), Shot.Altitude);
		return;
	}
	// The view read is that of the frame before: a part of the way at each frame, a smaller one after going past it.
	const FVector2D Away = (FVector2D(Shot.Stand.X * Width, Shot.Stand.Y * Height) - Here) / Height;
	if ((Away | Off) < 0.) { Part = FMath::Max(0.5 * Part, 0.05); }
	Off = Away;
	if (Away.SizeSquared() > 1.e-6) { Camera.Slide(Part * Away.ClampAxes(-0.5, 0.5)); }
}

void UEvoPhotoSubsystem::Take(FShot&& Shot)
{
	if (Queue.IsEmpty()) { Asked = FPlatformTime::Seconds(); }
	Queue.Add(MoveTemp(Shot));
}

bool UEvoPhotoSubsystem::TakeNow(TFunction<void(int32, int32, const TArray<FColor>&)> Done)
{
	if (IsBusy() || CapturedNow.IsValid() || FScreenshotRequest::IsScreenshotRequested() || !GetWorld()->GetGameViewport() || !FApp::CanEverRender()) { return false; }
	CapturedNow = UGameViewportClient::OnScreenshotCaptured().AddWeakLambda(this, [this, Done = MoveTemp(Done)](int32 Width, int32 Height, const TArray<FColor>& Pixels)
	{
		const TFunction<void(int32, int32, const TArray<FColor>&)> Give = Done;
		UGameViewportClient::OnScreenshotCaptured().Remove(CapturedNow);
		CapturedNow.Reset();
		Give(Width, Height, Pixels);
	});
	FScreenshotRequest::RequestScreenshot(false);
	return true;
}

void UEvoPhotoSubsystem::Cancel()
{
	Queue.Reset();
	Return();
}

void UEvoPhotoSubsystem::Deinitialize()
{
	Queue.Reset();
	if (Captured.IsValid()) { UGameViewportClient::OnScreenshotCaptured().Remove(Captured); Captured.Reset(); }
	if (CapturedNow.IsValid()) { UGameViewportClient::OnScreenshotCaptured().Remove(CapturedNow); CapturedNow.Reset(); }
	Super::Deinitialize();
}

void UEvoPhotoSubsystem::Return()
{
	if (Captured.IsValid()) { UGameViewportClient::OnScreenshotCaptured().Remove(Captured); Captured.Reset(); }
	bStanding = bAsked = false;
	if (!bAway) { return; }
	bAway = false;
	HoldSun(false);
	if (AEvoOrbitCameraPawn* Camera = GetCamera()) { Camera->SetPlace(Kept); }
	UE_LOG(LogEvolution, Display, TEXT("Photos: %d taken in %.2f s, longest frame %.0f ms, light %.2f, subject %.3f away"), Taken, FPlatformTime::Seconds() - Left, 1000.f * Longest, GetLight(), Off.Size());
}

void UEvoPhotoSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	Longest = FMath::Max(Longest, float(FApp::GetDeltaTime()));
	if (Queue.IsEmpty()) { if (bAway && !bAsked) { Return(); } return; }
	AEvoOrbitCameraPawn* Camera = GetCamera();
	UGameViewportClient* View = GetWorld()->GetGameViewport();
	if (!Camera || !View || !FApp::CanEverRender())
	{
		const FShot Shot = MoveTemp(Queue[0]);
		Queue.RemoveAt(0);
		if (Shot.Done) { Shot.Done(nullptr); }
		return;
	}
	// The page that asked has the time to cover the world: moving the camera costs a long frame.
	if (!bAway && FPlatformTime::Seconds() - Asked < 0.25) { return; }
	if (!bStanding)
	{
		if (!bAway) { Kept = Camera->GetPlace(); bAway = true; Left = FPlatformTime::Seconds(); Longest = 0.f; Taken = 0; }
		Camera->LookAtRadius(0.f);
		if (!Queue[0].Direction.IsNearlyZero()) { Camera->JumpTo(Queue[0].Direction, Queue[0].Altitude); }
		Off = FVector2D::ZeroVector;
		Part = 0.5;
		HoldSun(Queue[0].bDaylight);
		bStanding = true;
		bAsked = false;
		Since = FPlatformTime::Seconds();
		Frames = 0;
		return;
	}
	++Frames;
	if (!bAsked && Frames >= 2) { Frame(*Camera); }
	if (bAsked)
	{
		// The picture never came: nobody waits for ever.
		if (FPlatformTime::Seconds() - Since > Queue[0].Settle + 4.) { Receive(0, 0, TArray<FColor>()); }
		return;
	}
	if (FPlatformTime::Seconds() - Since < Queue[0].Settle || Frames < 6) { return; }
	bAsked = true;
	Captured = UGameViewportClient::OnScreenshotCaptured().AddUObject(this, &UEvoPhotoSubsystem::Receive);
	FScreenshotRequest::RequestScreenshot(false);
}

void UEvoPhotoSubsystem::Receive(int32 Width, int32 Height, const TArray<FColor>& Pixels)
{
	UGameViewportClient::OnScreenshotCaptured().Remove(Captured);
	Captured.Reset();
	bStanding = bAsked = false;
	if (Queue.IsEmpty()) { return; }
	const FShot Shot = MoveTemp(Queue[0]);
	Queue.RemoveAt(0);
	UTexture2D* Picture = nullptr;
	if (Width > 0 && Height > 0 && Pixels.Num() >= Width * Height)
	{
		Picture = UTexture2D::CreateTransient(Width, Height, PF_B8G8R8A8);
		if (Picture)
		{
			Picture->SRGB = true;
			Picture->Filter = TF_Bilinear;
			Picture->NeverStream = true;
			FTexture2DMipMap& Mip = Picture->GetPlatformData()->Mips[0];
			FColor* Out = static_cast<FColor*>(Mip.BulkData.Lock(LOCK_READ_WRITE));
			for (int32 I = 0; I < Width * Height; ++I) { Out[I] = Pixels[I]; Out[I].A = 255; }
			Mip.BulkData.Unlock();
			Picture->UpdateResource();
			double Sum = 0.;
			int32 Read = 0;
			for (int32 I = 0; I < Width * Height; I += 997) { Sum += Pixels[I].R + Pixels[I].G + Pixels[I].B; ++Read; }
			LightBefore = Light;
			Light = float(Sum / FMath::Max(765 * Read, 1));
		}
	}
	Taken += Picture != nullptr;
	if (Shot.Done) { Shot.Done(Picture); }
}
