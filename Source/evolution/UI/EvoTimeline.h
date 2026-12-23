// Evolution — a line of time: a life, a species, the history of the planet, a challenge.

#pragma once

#include "CoreMinimal.h"
#include "Components/Widget.h"
#include "EvoTimeline.generated.h"

class SEvoTimeline;

/** How a moment is marked. */
enum class EEvoMoment : uint8
{
	/** It happened. */
	Dot,
	/** It is planted on the curve, or expected: an open circle. */
	Open,
	/** Danger or end. */
	Ember,
	/** Its place is kept, something else is drawn there (a portrait). */
	Place
};

/** A moment of the line. Times are those of the simulation, in seconds. */
struct FEvoMoment
{
	float Time = 0.f;
	FText Title;
	FText Line;
	EEvoMoment Look = EEvoMoment::Dot;
	/** What a click gives back (INDEX_NONE: nothing to open). */
	int32 Id = INDEX_NONE;
	/** Who keeps its words when there is no room for all: the highest first. */
	int32 Weight = 0;
};

/** A quantity along time: a filled curve. */
struct FEvoTimeCurve
{
	TArray<FVector2f> Points;	// time, value
	FLinearColor Colour = FLinearColor::White;
	/** Of the ground under it, and how much it shows. */
	FLinearColor Ground = FLinearColor::White;
	float Fill = 0.12f;
	float Thickness = 2.f;
};

/** A date under the axis. */
struct FEvoTimeTick
{
	float Time = 0.f;
	FText Text;
	/** A season, not a year. */
	bool bLight = false;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FEvoMomentPicked, int32, Id);

/**
 * One widget for every line of time. Without a curve, the moments stand on the line itself and their words under it (a life). With curves, the axis is
 * at the bottom with its dates, and the moments are planted on the first curve with their words above or below, where there is room. Words never
 * overlap: the least important go first, and come back under the mouse.
 */
UCLASS()
class EVOLUTION_API UEvoTimeline : public UWidget
{
	GENERATED_BODY()

public:
	/** From, To: ends of the line. Now: what comes after it is dashed (0: nothing does). */
	void SetSpan(float From, float To, float InNow = 0.f);
	void SetMoments(TArray<FEvoMoment>&& InMoments);
	void SetCurves(TArray<FEvoTimeCurve>&& InCurves);
	void SetTicks(TArray<FEvoTimeTick>&& InTicks);

	const TArray<FEvoMoment>& GetMoments() const { return Moments; }
	/** Of a moment in the widget, in its own pixels: where its portrait goes. False before the first frame. */
	bool Locate(float Time, FVector2D& Out) const;

	/** A moment with an Id was clicked. */
	UPROPERTY(BlueprintAssignable, Category = "Timeline")
	FEvoMomentPicked OnPicked;

	/** Room at both ends, for the words of the first and of the last moment. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Timeline") float Margin = 85.f;
	/** Without a curve: height of the line. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Timeline") float LineHeight = 30.f;
	/** Highest value of the curves (0: that of the points, with a little room above). */
	float Ceiling = 0.f;

	virtual void ReleaseSlateResources(bool bReleaseChildren) override;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	friend class SEvoTimeline;
	void Changed();
	float Start = 0.f, End = 1.f, Now = 0.f;
	TArray<FEvoMoment> Moments;
	TArray<FEvoTimeCurve> Curves;
	TArray<FEvoTimeTick> Ticks;
	TSharedPtr<SEvoTimeline> Drawing;
};
