// Evolution — thin lines drawn over the world: the ring of a tool, the thread to the card that speaks of it, the axis of the planet.

#pragma once

#include "CoreMinimal.h"
#include "Components/Widget.h"
#include "EvoAimWidget.generated.h"

class SEvoAim;
class SEvoHandle;

/** A line through points of the screen (pixels of the widget), whole or dotted. */
struct FEvoAimLine
{
	TArray<FVector2f> Points;
	FLinearColor Colour = FLinearColor::White;
	float Thickness = 2.f;
	/** Length of a dash and of the gap after it (0: a whole line). */
	float Dash = 0.f;
	float Gap = 0.f;
	/** Above 0: a full disc of this radius at the first point, in place of a line. */
	float Disc = 0.f;
};

/** One widget for all the lines, whatever their number. It never answers the mouse. The HUD gives it new lines at each frame. */
UCLASS()
class EVOLUTION_API UEvoAimWidget : public UWidget
{
	GENERATED_BODY()

public:
	/** Drawn over what the player clicks: the mouse goes through it. */
	UEvoAimWidget() { SetVisibilityInternal(ESlateVisibility::HitTestInvisible); }

	void SetLines(TArray<FEvoAimLine>&& InLines);
	const TArray<FEvoAimLine>& GetLines() const { return Lines; }

	virtual void ReleaseSlateResources(bool bReleaseChildren) override;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	friend class SEvoAim;
	TArray<FEvoAimLine> Lines;
	TSharedPtr<SEvoAim> Drawing;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FEvoHandleDragged, FVector2D, ScreenPoint);

/** A round handle the player drags: end of the axis of the planet. */
UCLASS()
class EVOLUTION_API UEvoHandle : public UWidget
{
	GENERATED_BODY()

public:
	/** Where the mouse holds it, in the pixels of the screen. */
	UPROPERTY(BlueprintAssignable, Category = "Handle")
	FEvoHandleDragged OnDragged;

	/** Dot drawn, and the larger square that answers the mouse. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Handle") float DotSize = 20.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Handle") float GrabSize = 48.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Handle") FLinearColor Colour = FLinearColor::White;

	virtual void ReleaseSlateResources(bool bReleaseChildren) override;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	TSharedPtr<SEvoHandle> Dot;
};
