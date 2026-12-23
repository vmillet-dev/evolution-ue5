// Evolution — an animal in 3D in a round frame.

#pragma once

#include "CoreMinimal.h"
#include "Components/Image.h"
#include "EvoPortraitDisc.generated.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;
class UTexture;

/**
 * Round portrait of a species or of an animal: thin ring, dark disc, the animal photographed in 3D (UEvoPortraitSubsystem). Call ShowSpecies or
 * ShowCreature at each refresh: the disc stays empty for the few frames the picture takes, and follows the species when it changes.
 */
UCLASS()
class EVOLUTION_API UEvoPortraitDisc : public UImage
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Portrait")
	void ShowSpecies(int32 SpeciesId);

	UFUNCTION(BlueprintCallable, Category = "Portrait")
	void ShowCreature(int32 CreatureId);

	/** A body kept by the records. */
	void ShowForm(const struct FEvoForm& Form);

	/** The picture has come: until then the disc is empty. */
	bool IsShown() const { return Shown != nullptr; }

	/** It no longer lives: without colours. */
	UFUNCTION(BlueprintCallable, Category = "Portrait")
	void SetGone(bool bInGone);

	/** The ring turns to ember. */
	UFUNCTION(BlueprintCallable, Category = "Portrait")
	void SetDanger(bool bInDanger);

	/** The ring turns to ivory: the species chosen. */
	UFUNCTION(BlueprintCallable, Category = "Portrait")
	void SetChosen(bool bInChosen);

	/** Whole width, ring included, in pixels at 1080p. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Portrait", meta = (ClampMin = "16"))
	float Diameter = 64.f;

	/** Ring and the space between it and the disc (0: no ring). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Portrait", meta = (ClampMin = "0"))
	float RingWidth = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Portrait", meta = (ClampMin = "0"))
	float Gap = 3.f;

	/** M_UIPortrait. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Portrait")
	TObjectPtr<UMaterialInterface> DiscMaterial;

	virtual void SynchronizeProperties() override;

private:
	void Show(UTexture* Picture);
	void ApplyRing();

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Disc;

	UPROPERTY(Transient)
	TObjectPtr<UTexture> Shown;

	bool bDanger = false;
	bool bChosen = false;
	bool bGone = false;
};
