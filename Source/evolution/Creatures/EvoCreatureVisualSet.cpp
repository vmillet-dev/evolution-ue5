// Evolution — data-driven creature appearance.

#include "Creatures/EvoCreatureVisualSet.h"

int32 UEvoCreatureVisualSet::FindPart(FName PartName) const
{
	if (PartName.IsNone())
	{
		return INDEX_NONE;
	}
	return Parts.IndexOfByPredicate([PartName](const FEvoCreaturePart& Part) { return Part.Name == PartName; });
}

void FEvoRegulationLook::Apply(const FLinearColor& Base, float Regulation, float Cold, float Heat, FLinearColor& OutBody, FLinearColor& OutExtremities, float& OutGirth) const
{
	const float R = FMath::Clamp(Regulation, 0.f, 1.f);
	// How far from the founders, on each side: a coat above, bare skin below. Exactly the base look at Neutral.
	const float Above = FMath::Clamp((R - Neutral) / FMath::Max(0.01f, 1.f - Neutral), 0.f, 1.f);
	const float Below = FMath::Clamp((Neutral - R) / FMath::Max(0.01f, Neutral), 0.f, 1.f);
	OutBody = Base;
	if (Above > 0.f) { OutBody = FMath::Lerp(OutBody, CoatColor, CoatBlend * Above); }
	if (Below > 0.f) { OutBody = FMath::Lerp(OutBody, BareColor, BareBlend * Below); }
	OutBody.A = Base.A;
	// What the body does now: raises its coat in the cold, flushes the zones that shed heat in the heat (only if it regulates).
	OutGirth = FMath::Max(0.5f, 1.f + CoatGirth * Above + BareGirth * Below + FluffGirth * FMath::Clamp(Cold, 0.f, 1.f) * R);
	const float Flush = FlushBlend * FMath::Clamp(Heat, 0.f, 1.f) * R;
	OutExtremities = Flush > 0.f ? FMath::Lerp(OutBody, FlushColor, Flush) : OutBody;
	OutExtremities.A = Base.A;
}
