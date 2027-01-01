// Evolution — what the planet shows of its plants.

#include "Planet/EvoFloraSet.h"
#include "Core/EvoDataCheck.h"
#include "Core/EvoTypes.h"
#include "Engine/StaticMesh.h"

#if WITH_EDITOR
EDataValidationResult UEvoFloraSet::IsDataValid(FDataValidationContext& Context) const
{
	FEvoDataCheck Check(*this, Context);
	// The simulation grows forests from the edge of the snow to the great heat: a climate without its trees would show them as bare ground.
	for (int32 Degrees = 0; Degrees <= 40; ++Degrees)
	{
		float Share = 0.f;
		for (const FEvoFloraType& Type : Types)
		{
			const bool bGrows = Type.Layer == EEvoFloraLayer::Canopy && !Type.bLakeside && Degrees >= Type.TemperatureRange.X && Degrees <= Type.TemperatureRange.Y;
			Share += bGrows ? Type.BiomeWeights[static_cast<int32>(EEvoBiome::Forest)] : 0.f;
		}
		if (!Check.Must(Share >= 0.999f, FString::Printf(TEXT("Types (trees of a forest at %d degrees)"), Degrees), Share, TEXT("BiomeWeights that add up to 1 or more"))) { break; }
	}
	// A plant and what is left of it are two models of the same place: one without the other, and a cell that is eaten would change its plants.
	for (int32 Index = 0; Index < Types.Num(); ++Index)
	{
		const FEvoFloraType& Type = Types[Index];
		const int32 Whole = (Type.Mesh ? 1 : 0) + Type.Variants.Num();
		const bool bFood = Type.FoodDisplay == EEvoFoodDisplay::Ripeness;
		Check.Must(Type.Eaten.Num() == (bFood ? Whole : 0) && !Type.Eaten.Contains(nullptr), FEvoDataCheck::At(TEXT("Types"), Index, TEXT("Eaten")), Type.Eaten.Num(),
			bFood ? FString::Printf(TEXT("one model for each of the %d of %s"), Whole, *Type.Name.ToString()) : FString(TEXT("none, or FoodDisplay = Ripeness")));
	}
	for (int32 Index = 0; Index < Types.Num(); ++Index)
	{
		const UStaticMesh* Fruit = Types[Index].Fruit;
		const bool bHangs = Types.ContainsByPredicate([Fruit](const FEvoFloraType& One) { return One.Anchor == EEvoFloraAnchor::TreeCrown && (One.Mesh == Fruit || One.Variants.Contains(Fruit)); });
		Check.Must(!Fruit || bHangs, FEvoDataCheck::At(TEXT("Types"), Index, TEXT("Fruit")), GetNameSafe(Fruit), TEXT("one of the models of a type that hangs from the crowns"));
	}
	// A carpet that reaches its cap is thinned out evenly: a grazed meadow then shows as much grass as a lush one, and nobody sees what is left to eat.
	float Grass = 0.f;
	for (const FEvoGroundCoverType& Type : GroundCover)
	{
		Grass += Type.Source == EEvoGroundCoverSource::Grass ? Type.ItemsPerCell * Type.BiomeWeights[static_cast<int32>(EEvoBiome::Plain)] : 0.f;
	}
	// The cells around a camera near the ground. About half of their items stay (UEvoGroundCoverComponent).
	const float Cells = PI * FMath::Square(static_cast<float>(GroundCoverRadius.X) + 1.f) / 0.866f;
	Check.Must(Grass * Cells * 0.5f <= MaxGroundCoverItems, TEXT("GroundCover (grass of a plain)"), Grass, TEXT("fewer ItemsPerCell, or more MaxGroundCoverItems"));
	return Check.GetResult(Super::IsDataValid(Context));
}
#endif
