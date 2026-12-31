// Evolution — the wind of the planet, where the plants feel it.

#include "Planet/EvoPlantWind.h"
#include "Engine/TextureRenderTarget2D.h"
#include "RenderingThread.h"
#include "Simulation/EvoSimulation.h"
#include "TextureResource.h"

namespace EvoPlantWindPrivate
{
	/** Real seconds to make up two thirds of a change: it is over in about a second. */
	constexpr float EaseSeconds = 0.35f;
	/** A change too small to be seen: the texture stays as it is. */
	constexpr float Unseen = 0.002f;
}

bool FEvoPlantWind::Follow(const UEvoSimulation& Simulation, float FullSpeed, float DeltaTime, bool bAtOnce)
{
	using namespace EvoPlantWindPrivate;
	const int32 Count = Simulation.GetNumCells();
	bAtOnce |= Cells.Num() != Count;
	Cells.SetNumZeroed(Count);
	const float Share = bAtOnce ? 1.f : 1.f - FMath::Exp(-DeltaTime / EaseSeconds);
	bool bChanged = bAtOnce;
	for (int32 Cell = 0; Cell < Count; ++Cell)
	{
		const FVector3f Gap = (Simulation.GetWind(Cell) / FMath::Max(FullSpeed, UE_KINDA_SMALL_NUMBER)).GetClampedToMaxSize(1.f) - Cells[Cell];
		if (bAtOnce || Gap.SizeSquared() > FMath::Square(Unseen))
		{
			Cells[Cell] += Gap * Share;
			bChanged = true;
		}
	}
	return bChanged;
}

void FEvoPlantWind::Write(UTextureRenderTarget2D& Texture, const FTransform& PlanetToWorld) const
{
	FTextureRenderTargetResource* Resource = Texture.GameThread_GetRenderTargetResource();
	const int32 Width = Texture.SizeX, Height = Texture.SizeY;
	if (!Resource || !ensureMsgf(Texture.GetFormat() == PF_FloatRGBA && Width * Height >= Cells.Num(), TEXT("%s does not hold a point per cell"), *Texture.GetName()))
	{
		return;
	}
	TArray<FFloat16Color> Points;
	Points.SetNumZeroed(Width * Height);
	for (int32 Cell = 0; Cell < Cells.Num(); ++Cell)
	{
		Points[Cell] = FFloat16Color(FLinearColor(FVector3f(PlanetToWorld.TransformVectorNoScale(FVector(Cells[Cell])))));
	}
	ENQUEUE_RENDER_COMMAND(EvoWritePlantWind)([Resource, Width, Height, Points = MoveTemp(Points)](FRHICommandListImmediate& RHICmdList)
	{
		if (FRHITexture* Target = Resource->GetRenderTargetTexture())
		{
			RHICmdList.UpdateTexture2D(Target, 0, FUpdateTextureRegion2D(0, 0, 0, 0, Width, Height), Width * sizeof(FFloat16Color), reinterpret_cast<const uint8*>(Points.GetData()));
		}
	});
}
