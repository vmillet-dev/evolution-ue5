// Evolution — a thin line that measures: gauge, or slider when it answers the mouse.

#pragma once

#include "CoreMinimal.h"
#include "Components/Widget.h"
#include "EvoTrack.generated.h"

class SEvoTrack;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FEvoTrackMoved, float, Value);

/**
 * One piece for the gauges and the sliders of the interface: an empty line, the part that counts, and for a slider a round handle.
 * The part that counts starts at the left, or at an origin with its mark (the value that changes nothing). The line can also show a
 * scale of colours (temperature). Values go from 0 to 1; the owner gives them a meaning.
 */
UCLASS()
class EVOLUTION_API UEvoTrack : public UWidget
{
	GENERATED_BODY()

public:
	UEvoTrack();

	UFUNCTION(BlueprintCallable, Category = "Track")
	void SetValue(float InValue);

	UFUNCTION(BlueprintPure, Category = "Track")
	float GetValue() const { return Value; }

	/** Where the filled part starts (0: at the left, without a mark). */
	UFUNCTION(BlueprintCallable, Category = "Track")
	void SetOrigin(float InOrigin);

	UFUNCTION(BlueprintCallable, Category = "Track")
	void SetFill(const FLinearColor& Colour);

	/** Scale of colours over the whole line (empty: filled part only). */
	void SetScale(const TArray<FLinearColor>& Colours);

	/** A part of the line between two values, without any mark: what a species stands. */
	void SetRange(float Low, float High);

	/** The scale of colours is only seen between Origin and Value: a range on an empty line. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Track")
	bool bScaleInRange = false;

	/** Colour of the mark set by SetBefore. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Track")
	FLinearColor MarkColour;

	/** Mark of the value as it was, or of the mean (below 0: none). */
	void SetBefore(float InBefore);

	/** The player moved the handle. */
	UPROPERTY(BlueprintAssignable, Category = "Track")
	FEvoTrackMoved OnMoved;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Track", meta = (ClampMin = "0", ClampMax = "1"))
	float Value = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Track", meta = (ClampMin = "0", ClampMax = "1"))
	float Origin = 0.f;

	/** A slider: it has a handle and answers the mouse. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Track")
	bool bSlider = false;

	/** A slider of a menu or of a page: Left and Right move it when it has the keys. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Track", meta = (EditCondition = "bSlider"))
	bool IsFocusable = false;

	/** A mark across the line instead of a filled part: where a value stands on its scale, and where it stood (Before). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Track")
	bool bPointer = false;

	/** What a value has become: an open circle where it was (Before), a full one where it is, and the way between them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Track")
	bool bChange = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Track", meta = (ClampMin = "1"))
	float Thickness = 3.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Track", meta = (ClampMin = "4"))
	float HandleSize = 16.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Track")
	FLinearColor Fill;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Track")
	FLinearColor Empty;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Track")
	FLinearColor Handle;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Track")
	TArray<FLinearColor> Scale;

	virtual void SynchronizeProperties() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;
#if WITH_EDITOR
	virtual const FText GetPaletteCategory() override;
#endif

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	friend class SEvoTrack;
	float Before = -1.f;
	bool bMarkOrigin = true;
	void MoveTo(float NewValue);
	TSharedPtr<SEvoTrack> Line;
};
