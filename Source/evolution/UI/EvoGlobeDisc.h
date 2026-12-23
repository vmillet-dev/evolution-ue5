// Evolution — a planet painted on a globe, in a disc.

#pragma once

#include "CoreMinimal.h"
#include "Components/Image.h"
#include "EvoGlobeDisc.generated.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;
class UTexture2D;

/** Shows a map painted flat (FEvoGlobePainter) as a globe turned towards a place, with or without a ring around it: the planets kept, the planet about to be made. */
UCLASS()
class EVOLUTION_API UEvoGlobeDisc : public UImage
{
	GENERATED_BODY()

public:
	/** Null: a plain sea, until there is something to show. */
	void SetMap(UTexture2D* InMap);
	/** Degrees of the point in the middle of the disc. */
	void SetView(float Longitude, float Latitude);
	void SetDiameter(float InDiameter);
	void SetRing(float Width, float InGap, const FLinearColor& Colour);
	bool HasMap() const { return Map != nullptr; }

	/** M_UIGlobe. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Globe")
	TObjectPtr<UMaterialInterface> GlobeMaterial;

	/** Of the planet itself, in pixels at 1080p. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Globe", meta = (ClampMin = "8"))
	float Diameter = 300.f;

	/** A ring around it, and the space between the two (no ring: 0). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Globe", meta = (ClampMin = "0"))
	float RingWidth = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Globe", meta = (ClampMin = "0"))
	float Gap = 5.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Globe")
	FLinearColor RingColour = FLinearColor::White;

	virtual void SynchronizeProperties() override;

private:
	void Dress();
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Skin;
	UPROPERTY(Transient) TObjectPtr<UTexture2D> Map;
	float Longitude = 0.f, Latitude = 15.f;
};
