// Evolution — side profile of an animal drawn from its genome (gallery of ancestors, codex, life sheet).

#pragma once

#include "CoreMinimal.h"
#include "Rendering/DrawElements.h"

class UEvoGenomeConfig;
struct FEvoGenome;

namespace EvoPortrait
{
	/** Pixels per girth at which the whole body fits in a frame. */
	float FitGirth(const UEvoGenomeConfig& Config, const FEvoGenome& Genome, float Width, float Height);

	/** Base: middle of the ground line. U: pixels of one girth (the width of the trunk). Nothing is stored: any form of the past can be redrawn. */
	void Draw(FSlateWindowElementList& Elements, const FPaintGeometry& Paint, int32& Z, const UEvoGenomeConfig& Config, const FEvoGenome& G, const FVector2D& Base, float U);
}
