// Evolution — a whole animal in 3D, cut out over anything.

#pragma once

#include "CoreMinimal.h"
#include "Components/Image.h"
#include "Creatures/EvoPortraitSubsystem.h"
#include "EvoFigure.generated.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;
class UTexture;

/**
 * Whole body of a species, of an animal or of a form kept by the records, photographed in 3D (UEvoPortraitSubsystem), with its shadow on the floor.
 * Call one of the Show functions at each refresh: nothing is drawn for the few frames the picture takes. The size on screen is that of the brush, in the
 * shape of the picture (UEvoUIStyle > Portraits > Whole body).
 */
UCLASS()
class EVOLUTION_API UEvoFigure : public UImage
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Figure")
	void ShowSpecies(int32 SpeciesId);

	UFUNCTION(BlueprintCallable, Category = "Figure")
	void ShowCreature(int32 CreatureId);

	/** Scale: the same for all the forms shown together (UEvoPortraitSubsystem::MeasureForm); 0: the body fills the picture. */
	void ShowForm(const FEvoForm& Form, float Scale = 0.f);

	void ShowNothing() { Show(nullptr); }

	/** It no longer lives: without colours. */
	UFUNCTION(BlueprintCallable, Category = "Figure")
	void SetGone(bool bInGone);

	bool IsShown() const { return Shown != nullptr; }

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Figure")
	EEvoPicture Picture = EEvoPicture::Large;

	/** M_UIAnimal. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Figure")
	TObjectPtr<UMaterialInterface> FigureMaterial;

	/** Strength of the shadow on the floor (0: none). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Figure", meta = (ClampMin = "0", ClampMax = "1"))
	float Shadow = 0.45f;

	virtual void SynchronizeProperties() override;

private:
	void Show(UTexture* InPicture);

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Body;

	UPROPERTY(Transient)
	TObjectPtr<UTexture> Shown;

	bool bGone = false;
};
