// Evolution — the postcard made of a photograph: its name in large and the place under it, over a picture that goes into the night at its foot.

#pragma once

#include "CoreMinimal.h"

class UTexture2D;

namespace EvoPostcard
{
	/** Shares of the height of the picture: left and bottom margins, the two lines, what separates them. */
	constexpr float Margin = 0.052f, Title = 0.086f, Line = 0.031f, Between = 0.012f;

	EVOLUTION_API FLinearColor NightColour();
	/** What comes over the picture, stretched, under the words. */
	EVOLUTION_API UTexture2D* MakeNight();
	/** Draws the whole at the size of the picture. False: nothing can be drawn here. */
	EVOLUTION_API bool Print(const TArray<FColor>& Picture, int32 Width, int32 Height, const FText& InTitle, const FText& InLine, TArray<FColor>& Out);
}
