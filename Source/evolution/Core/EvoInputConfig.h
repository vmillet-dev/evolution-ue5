// Evolution — every input action used by the game, gathered in one data asset.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "EvoInputConfig.generated.h"

class UInputAction;
class UInputMappingContext;

/**
 * Enhanced Input setup: rebind keys in the mapping context asset, no code involved.
 */
UCLASS(BlueprintType)
class EVOLUTION_API UEvoInputConfig : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputMappingContext> MappingContext;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	int32 MappingPriority = 0;

	// Camera
	/** Mouse delta (Axis2D), applied while OrbitDrag is held. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<UInputAction> Orbit;

	/** Right mouse button held. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<UInputAction> OrbitDrag;

	/** Keyboard orbit (Axis2D, WASD / arrows). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<UInputAction> KeyboardOrbit;

	/** Mouse wheel (Axis1D). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<UInputAction> Zoom;

	// Gameplay
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gameplay")
	TObjectPtr<UInputAction> UsePower;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gameplay")
	TObjectPtr<UInputAction> Cancel;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gameplay")
	TObjectPtr<UInputAction> TogglePause;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gameplay")
	TObjectPtr<UInputAction> SpeedUp;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gameplay")
	TObjectPtr<UInputAction> SpeedDown;

	/** Ctrl + Z (the controller checks Ctrl). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gameplay")
	TObjectPtr<UInputAction> Undo;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gameplay")
	TObjectPtr<UInputAction> CycleHeatmap;

	/** P: only the world and the animal followed stay on screen, or everything comes back. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gameplay")
	TObjectPtr<UInputAction> Observe;

	/** Tab: the next herd of the species chosen (of the most numerous one when none is). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gameplay")
	TObjectPtr<UInputAction> NextHerd;

	/** F: follow the animal chosen, or let it go. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gameplay")
	TObjectPtr<UInputAction> Follow;

	/** L: the book of the planet. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gameplay")
	TObjectPtr<UInputAction> Book;

	/** Hotkeys 1 to 9, then 0: a family of tools, then a tool of it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gameplay")
	TArray<TObjectPtr<UInputAction>> PowerSlots;
};
