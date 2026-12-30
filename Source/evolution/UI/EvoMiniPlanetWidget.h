// Evolution — the small planet: where the herds are, where the camera stands, one click to go there.

#pragma once

#include "CoreMinimal.h"
#include "Planet/EvoGlobePainter.h"
#include "UI/EvoUserWidget.h"
#include "EvoMiniPlanetWidget.generated.h"

class AEvoPlanet;
class UImage;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UTexture2D;

/**
 * A globe that turns with the camera: the image of the world, painted flat from time to time (FEvoGlobePainter) and wrapped by a material, not a
 * second view of it. Over it, one dot per herd in the colour of its species, those of the other side as hollow dots on the rim, and the
 * frame of what the screen shows. A click flies there; on a dot, to the herd.
 */
UCLASS(Abstract)
class EVOLUTION_API UEvoMiniPlanetWidget : public UEvoUserWidget
{
	GENERATED_BODY()

public:
	/** It takes the clicks itself, on its globe: visible to the mouse, unlike the panels that only hold buttons. */
	UEvoMiniPlanetWidget(const FObjectInitializer& Initializer) : Super(Initializer) { SetVisibilityInternal(ESlateVisibility::Visible); }

	/** Where a direction from the centre of the planet stands on the widget (its own pixels), and whether it is on the side shown. */
	FVector2D Project(const FVector3f& Direction, bool& bOutInFront) const;
	/** Direction under a point of the widget; false outside the globe. */
	bool Unproject(const FVector2D& Point, FVector3f& OutDirection) const;

	bool IsReady() const { return bPainted; }
	const FEvoGlobePainter& GetPainter() const { return Painter; }
	/** The cell a click at this point flies to (INDEX_NONE: outside the globe). */
	int32 GetCellAt(const FVector2D& Point) const;

	/** The herds of a species stand out, the others fade (INDEX_NONE: all alike). */
	void SetChosen(int32 SpeciesId) { Chosen = SpeciesId; }

	/** Only the disc: the planet can be clicked around it. */
	virtual bool CoversPoint(const FVector2D& ScreenPoint) const override;

protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual void Refresh() override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Cull, FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FCursorReply NativeOnCursorQuery(const FGeometry& Geometry, const FPointerEvent& Event) override;

	/** Image that shows the globe, ring included. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> Globe;

	/** M_UIGlobe. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Small planet")
	TObjectPtr<UMaterialInterface> GlobeMaterial;

	/** Width of the ring and radius of the globe (pixels at 1080p). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Small planet")
	float Diameter = 218.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Small planet")
	float GlobeRadius = 103.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Small planet")
	float DotSize = 11.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Small planet")
	FLinearColor Woods = FEvoGlobePainter::GetWoods();

	/** Only the globe: neither the herds nor the frame of what the screen shows. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Small planet")
	bool bBare = false;

	/** Real seconds between two paintings while only the plants change; a new relief is painted at once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Small planet", meta = (ClampMin = "0.5"))
	float PaintInterval = 6.f;

private:
	struct FDot
	{
		FVector3f Middle = FVector3f::UpVector;
		FLinearColor Colour = FLinearColor::White;
		int32 SpeciesId = INDEX_NONE;
		int32 Cell = INDEX_NONE;
		int32 Count = 0;
	};

	const AEvoPlanet* GetPlanet() const;
	void ReadCamera();
	/** The dot under a point (INDEX_NONE: none). */
	int32 FindDot(const FVector2D& Point) const;

	int32 Chosen = INDEX_NONE;
	FEvoGlobePainter Painter;
	UPROPERTY(Transient) TObjectPtr<UTexture2D> Map;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Skin;
	TArray<FDot> Dots;
	/** The camera in the space of the planet: towards it, and the sides of the screen. */
	FVector3f Front = FVector3f::ForwardVector, Right = FVector3f::RightVector, Up = FVector3f::UpVector;
	/** What the screen shows, in radii of the globe around its middle (X to the right, Y down); empty when it is the whole side. */
	FBox2D Seen = FBox2D(ForceInit);
	float PaintTimer = 0.f;
	int32 PaintedRelief = INDEX_NONE;
	int32 PaintedWorld = INDEX_NONE;
	bool bPainted = false;
};
