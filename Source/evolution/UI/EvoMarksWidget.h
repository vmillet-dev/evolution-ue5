// Evolution — marks planted in the world: a portrait and a number, or a pictogram, on a thin stem. One widget draws them all.

#pragma once

#include "CoreMinimal.h"
#include "Components/Widget.h"
#include "EvoMarksWidget.generated.h"

class SEvoMarks;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UTexture2D;

/** A mark on the screen (pixels of the widget): foot on the ground, stem, then a pill with a portrait and a number. */
struct FEvoHerdMark
{
	FVector2D Foot = FVector2D::ZeroVector;
	float Stem = 34.f;
	FText Number;
	/** Place in the list of the herds, or number of the news. */
	int32 Herd = INDEX_NONE;
	/** Ivory: the herd the tray speaks of. */
	bool bChosen = false;
	/** Ember outline. */
	bool bDanger = false;
	/** Species of this mark (INDEX_NONE: that of all the marks). */
	int32 SpeciesId = INDEX_NONE;
	/** In place of the portrait and the number (kept by the style asset). */
	UTexture2D* Sign = nullptr;
	/** Pill, worked out by the widget: what the mouse can click. */
	FBox2D Pill = FBox2D(ForceInit);
};

UCLASS()
class EVOLUTION_API UEvoMarksWidget : public UWidget
{
	GENERATED_BODY()

public:
	/** Marks of a species, and faint dots where the herds of the others are. A pill rises until it is free of the others and of Kept, and stays on the screen. */
	void SetMarks(int32 SpeciesId, TArray<FEvoHerdMark>&& InMarks, TArray<FVector2D>&& InDots, TArray<FBox2D>&& Kept);
	const TArray<FEvoHerdMark>& GetMarks() const { return Marks; }
	/** Herd whose mark is under a point of the screen (absolute pixels), INDEX_NONE outside of them. */
	int32 GetHerdAt(const FVector2D& ScreenPoint) const;

	/** M_UIPortrait. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Marks")
	TObjectPtr<UMaterialInterface> PortraitMaterial;

	virtual void ReleaseSlateResources(bool bReleaseChildren) override;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	friend class SEvoMarks;
	/** Portrait of a species, ready to be drawn (null: not photographed yet). */
	const FSlateBrush* FindFace(int32 SpeciesId) const;
	void ReadyFace(int32 SpeciesId);

	TArray<FEvoHerdMark> Marks;
	TArray<FVector2D> Dots;
	int32 Species = INDEX_NONE;
	/** One per species drawn lately: brush, material, picture, at the same place of each list. */
	TArray<int32> FaceSpecies;
	UPROPERTY(Transient) TArray<FSlateBrush> FaceBrushes;
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> Faces;
	UPROPERTY(Transient) TArray<TObjectPtr<UTexture>> Pictures;
	TSharedPtr<SEvoMarks> Drawing;
};
