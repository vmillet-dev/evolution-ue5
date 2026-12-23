// Evolution — the drawing behind the research tree: a sky, the horizon of the planet, and one fibre per node that rises from it.

#pragma once

#include "CoreMinimal.h"
#include "Components/Widget.h"
#include "EvoGrove.generated.h"

class SEvoGrove;

/** A line from the ground to a node. */
struct FEvoFibre
{
	TArray<FVector2f> Points;
	FLinearColor Colour = FLinearColor::White;
	float Thickness = 1.3f;
	/** Part of it already grown, from the ground (0 to 1). */
	float Grown = 1.f;
};

/** Sky, planet and fibres. The discs, their names and the cards are widgets laid over it: it never answers the mouse. */
UCLASS()
class EVOLUTION_API UEvoGrove : public UWidget
{
	GENERATED_BODY()

public:
	/** Fibres in the order they are painted. */
	void SetFibres(TArray<FEvoFibre>&& InFibres);
	/** Where the trunk stands. */
	void SetAxis(float InAxis);
	/** Height of the horizon there, in pixels of the widget. */
	float GetGround(float X) const;
	int32 GetNumFibres() const { return Fibres.Num(); }
	/** Triangles sent to the screen for the planet at the last frame (checks). */
	int32 GetNumTriangles() const { return NumTriangles; }

	/** Radius of the planet on the page, and how high its edge stands at the axis. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grove") float Radius = 3000.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grove") float Top = 934.f;
	/** Edge of the planet, just under it, and deeper. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grove") FLinearColor Edge = FLinearColor::FromSRGBColor(FColor(0x2F, 0x62, 0x63));
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grove") FLinearColor Under = FLinearColor::FromSRGBColor(FColor(0x1D, 0x43, 0x46));
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grove") FLinearColor Deep = FLinearColor::FromSRGBColor(FColor(0x13, 0x2A, 0x2E));
	/** Light of the air over the horizon, and how high it goes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grove") FLinearColor Air = FLinearColor::FromSRGBColor(FColor(0xA9, 0xD6, 0xDF, 0x4D));
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grove") float AirHeight = 130.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grove") int32 Stars = 46;
	/** No star above this height (the bar of the tabs). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grove") float SkyTop = 92.f;

	virtual void ReleaseSlateResources(bool bReleaseChildren) override;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	friend class SEvoGrove;
	TArray<FEvoFibre> Fibres;
	float Axis = 960.f;
	mutable int32 NumTriangles = 0;
	TSharedPtr<SEvoGrove> Drawing;
};
