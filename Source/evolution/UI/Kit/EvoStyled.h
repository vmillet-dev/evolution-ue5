// Evolution — what the pieces of the interface have in common: their look is asked of the style asset, never copied from it.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "UI/EvoUIStyle.h"
#include "EvoStyled.generated.h"

UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class UEvoStyled : public UInterface
{
	GENERATED_BODY()
};

/**
 * A piece that says what it is (a caption, a danger, a pane of glass) and lets DA_UIStyle say how that looks. It asks again when the player wants a
 * stronger contrast or larger letters, and in the designer as soon as one of its settings changes.
 */
class IEvoStyled
{
	GENERATED_BODY()

public:
	virtual void ApplyStyle() = 0;
};

namespace EvoKit
{
	/** Role of the colour of a text or of a pictogram; anything else is left as it is. */
	EVOLUTION_API void SetTone(class UWidget* Piece, EEvoTone Tone, float Opacity = 1.f);

	/** Does the player go from piece to piece without a mouse? A ring then shows the one that has the keys. */
	EVOLUTION_API bool IsWalking();
}
