// Evolution — places of the world on the screen.

#include "UI/EvoProjector.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "Layout/Geometry.h"
#include "SceneView.h"

FEvoProjector::FEvoProjector(const APlayerController& Player, const FGeometry& Screen)
{
	const ULocalPlayer* Local = Player.GetLocalPlayer();
	FSceneViewProjectionData Data;
	Size = Screen.GetLocalSize();
	if (!Local || !Local->ViewportClient || !Local->ViewportClient->Viewport || !Local->GetProjectionData(Local->ViewportClient->Viewport, Data)) { return; }
	const FIntPoint Pixels = Local->ViewportClient->Viewport->GetSizeXY();
	if (Pixels.X <= 0 || Pixels.Y <= 0 || Size.X <= 1.) { return; }
	Matrix = Data.ComputeViewProjectionMatrix();
	View = Data.GetConstrainedViewRect();
	Scale = FVector2D(Size.X / Pixels.X, Size.Y / Pixels.Y);
	Camera = Player.PlayerCameraManager ? Player.PlayerCameraManager->GetCameraLocation() : FVector::ZeroVector;
	bReady = true;
}

bool FEvoProjector::Project(const FVector& World, FVector2D& Out) const
{
	FVector2D Pixel;
	if (!bReady || !FSceneView::ProjectWorldToScreen(World, View, Matrix, Pixel)) { return false; }
	Out = Pixel * Scale;
	return true;
}
