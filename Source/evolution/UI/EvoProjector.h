// Evolution — places of the world on a widget that covers the screen, worked out once per frame for many points.

#pragma once

#include "CoreMinimal.h"

class APlayerController;
struct FGeometry;

struct EVOLUTION_API FEvoProjector
{
	/** Screen: geometry of a widget that covers the whole viewport; the points come out in its own pixels. */
	FEvoProjector(const APlayerController& Player, const FGeometry& Screen);

	bool IsReady() const { return bReady; }
	/** False behind the camera. A point outside the screen is still given. */
	bool Project(const FVector& World, FVector2D& Out) const;
	const FVector& GetCamera() const { return Camera; }
	const FVector2D& GetSize() const { return Size; }

private:
	FMatrix Matrix = FMatrix::Identity;
	FIntRect View;
	FVector2D Scale = FVector2D(1., 1.), Size = FVector2D::ZeroVector;
	FVector Camera = FVector::ZeroVector;
	bool bReady = false;
};
