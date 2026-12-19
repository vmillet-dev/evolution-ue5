// Evolution — data asset describing one divine power.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Powers/EvoPowerAction.h"
#include "EvoPowerDefinition.generated.h"

class AEvoPowerEffect;
class UTexture2D;
class USoundBase;

/**
 * A power is data: display, cost, brush, and a list of actions run on the zone (raise the ground,
 * cool, kill a fraction of the creatures...). Duplicate an asset and edit its actions to make a new
 * power; write a Blueprint action for anything the built-in actions cannot do.
 */
UCLASS(BlueprintType)
class EVOLUTION_API UEvoPowerDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display")
	FText DisplayName;

	/** One sentence: what it changes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display", meta = (MultiLine = true))
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display")
	TObjectPtr<UTexture2D> Icon;

	/** Brush and effect colour. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display")
	FLinearColor Color = FLinearColor(0.4f, 0.8f, 1.f);

	/** What the power does, in order. */
	UPROPERTY(EditAnywhere, Instanced, BlueprintReadOnly, Category = "Effect")
	TArray<TObjectPtr<UEvoPowerAction>> Actions;

	template<class T>
	T* FindAction() const
	{
		for (UEvoPowerAction* Action : Actions)
		{
			if (T* Found = Cast<T>(Action)) { return Found; }
		}
		return nullptr;
	}

	/** Brush radius in cells. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect", meta = (ClampMin = "0", ClampMax = "12"))
	float RadiusCells = 2.f;

	/** Divine energy cost per application. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect", meta = (ClampMin = "0"))
	float Cost = 5.f;

	/** Keeps applying while the button is held. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect")
	bool bContinuous = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect", meta = (EditCondition = "bContinuous", ClampMin = "0.05"))
	float RepeatInterval = 0.2f;

	/** Dangerous powers ask for a second click and show the zone first. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect")
	bool bRequiresConfirmation = false;

	/** Terrain powers can be undone for free for a few seconds (Ctrl+Z). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect")
	bool bUndoable = false;

	/** Visual effect spawned where the power lands (Blueprint child of AEvoPowerEffect). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Feedback")
	TSubclassOf<AEvoPowerEffect> EffectClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Feedback")
	TObjectPtr<USoundBase> Sound;

	/** Real seconds before the actions run (a meteor falling); the effect is spawned at once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Feedback", meta = (ClampMin = "0"))
	float ImpactDelay = 0.f;
};
