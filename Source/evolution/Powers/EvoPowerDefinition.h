// Evolution — data asset describing one divine power.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Powers/EvoPowerAction.h"
#include "Powers/EvoShelf.h"
#include "EvoPowerDefinition.generated.h"

class AEvoPowerEffect;
class UTexture2D;
class USoundBase;

/** Where a tool lives in the interface, by what the player wants to do. */
UENUM(BlueprintType)
enum class EEvoToolFamily : uint8
{
	/** Deduced from the actions (assets made before the families). */
	Auto			UMETA(DisplayName = "Deduced from the actions"),
	Terrain			UMETA(DisplayName = "Edit: terrain"),
	Vegetation		UMETA(DisplayName = "Edit: vegetation"),
	Climate			UMETA(DisplayName = "Edit: climate"),
	Wildlife		UMETA(DisplayName = "Edit: wildlife"),
	Protection		UMETA(DisplayName = "Powers: protection and evolution"),
	Disturbance		UMETA(DisplayName = "Powers: disturbances"),
	Laboratory		UMETA(DisplayName = "Lab")
};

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
#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display")
	FText DisplayName;

	/** One sentence: what it changes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display", meta = (MultiLine = true))
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display")
	TObjectPtr<UTexture2D> Icon;

	/** Place in the interface. Families Terrain to Wildlife are editing tools: free to repeat where the level allows it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display")
	EEvoToolFamily Family = EEvoToolFamily::Auto;

	/** Family of the bottom line it is shown in, and its place there from the left. Display only: what it costs, and whether it edits
	 *  freely, comes from Family above. None: deduced from Family. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display")
	EEvoShelf Shelf = EEvoShelf::None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display")
	int32 Order = 100;

	/** Its name under the pictogram, when DisplayName is too long for a tile. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display")
	FText ShortName;

	/** Map laid over the planet while the tool is in hand (FEvoHeatmapLayer::Id; None: no map). A lure shows the scent it lays. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display", meta = (GetOptions = "/Script/evolution.EvoPowerDefinition.GetLensOptions"))
	FName Lens;

#if WITH_EDITOR
	/** The maps of the project, and "Scent": the one of the channel the tool lays, whichever it is (GetLens). */
	UFUNCTION() static TArray<FName> GetLensOptions();
#endif

	EEvoShelf GetShelf() const;
	const FText& GetShortName() const { return ShortName.IsEmpty() ? DisplayName : ShortName; }
	/** Map of the tool as it is set now. */
	FName GetLens() const;

	/** Exceptional interventions: why use it, what can go wrong, what stays afterwards (one short sentence each). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display", meta = (MultiLine = true))
	FText Benefit;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display", meta = (MultiLine = true))
	FText Risk;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display", meta = (MultiLine = true))
	FText Trace;

	/** The family, deduced from the actions when the asset does not say. */
	UFUNCTION(BlueprintPure, Category = "Evolution|Powers")
	EEvoToolFamily GetFamily() const;

	UFUNCTION(BlueprintPure, Category = "Evolution|Powers")
	bool IsEditingTool() const { const EEvoToolFamily F = GetFamily(); return F >= EEvoToolFamily::Terrain && F <= EEvoToolFamily::Wildlife; }

	/** Editing tools painted with the shared brush (size, strength, softness) instead of RadiusCells. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect")
	bool bSharedBrush = true;

	bool UsesSharedBrush() const { return bSharedBrush && bContinuous && IsEditingTool(); }

	/** The strength and the edge of the brush count (not for a tool that brings the ground to a chosen value: only its size does). */
	bool HasBrushForce() const;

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

	/** A tool on the whole planet (sea level, sky and seasons): prepared and applied from the tray, always confirmed. */
	bool IsGlobalTool() const;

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
