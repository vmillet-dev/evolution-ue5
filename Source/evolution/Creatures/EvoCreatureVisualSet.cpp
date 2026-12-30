// Evolution — data-driven creature appearance.

#include "Creatures/EvoCreatureVisualSet.h"
#include "Core/EvoDataCheck.h"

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

#if WITH_EDITOR
EDataValidationResult UEvoCreatureVisualSet::IsDataValid(FDataValidationContext& Context) const
{
	FEvoDataCheck Check(*this, Context);
	Check.Must(!Skeleton.bEnabled || Skeleton.BeadMesh != nullptr, TEXT("Skeleton.BeadMesh"), TEXT("None"), TEXT("the piece bodies are made of"));
	Check.Must(SizeScaleRange.X > 0. && SizeScaleRange.X <= SizeScaleRange.Y, TEXT("SizeScaleRange"), SizeScaleRange.ToString(), TEXT("a smallest size above 0, and not above the largest"));
	// With the skeleton, parts can also ride on its bones.
	static const TSet<FName> Bones = { TEXT("Body"), TEXT("Trunk"), TEXT("Head"), TEXT("Tail") };
	TSet<FName> Names;
	for (int32 Index = 0; Index < Parts.Num(); ++Index)
	{
		const FEvoCreaturePart& Part = Parts[Index];
		Check.Must(!Part.Name.IsNone() && !Names.Contains(Part.Name), FEvoDataCheck::At(TEXT("Parts"), Index, TEXT("Name")), Part.Name.ToString(), TEXT("a name used only once"));
		Names.Add(Part.Name);
		const bool bParent = Part.Parent.IsNone() || (Part.Parent != Part.Name && FindPart(Part.Parent) != INDEX_NONE) || (Skeleton.bEnabled && Bones.Contains(Part.Parent));
		Check.Must(bParent, FEvoDataCheck::At(TEXT("Parts"), Index, TEXT("Parent")), Part.Parent.ToString(), TEXT("another part of this set, or a bone of its skeleton"));
		Check.Must(Part.MeshExtent.GetMin() > 0., FEvoDataCheck::At(TEXT("Parts"), Index, TEXT("MeshExtent")), Part.MeshExtent.ToString(), TEXT("half of the size of the mesh, above 0"));
	}
	for (int32 Index = 0; Index < BehaviourEffects.Num(); ++Index)
	{
		Check.Must(BehaviourEffects[Index].Mesh != nullptr, FEvoDataCheck::At(TEXT("BehaviourEffects"), Index, TEXT("Mesh")), TEXT("None"), TEXT("what its particles look like"));
		Check.Must(BehaviourEffects[Index].Lifetime > 0.f, FEvoDataCheck::At(TEXT("BehaviourEffects"), Index, TEXT("Lifetime")), BehaviourEffects[Index].Lifetime, TEXT("more than 0 seconds"));
	}
	return Check.GetResult(Super::IsDataValid(Context));
}
#endif
