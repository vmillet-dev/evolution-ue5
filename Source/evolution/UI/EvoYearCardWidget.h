// Evolution — the year ahead under the sky being prepared: what the grass gives, month after month, from the poles to the equator.

#pragma once

#include "CoreMinimal.h"
#include "Components/Widget.h"
#include "UI/EvoUserWidget.h"
#include "EvoYearCardWidget.generated.h"

class SEvoYearBand;
class UTextBlock;

/** Twelve months side by side: the year prepared, and above it, thinner, the year as it is now. */
UCLASS()
class EVOLUTION_API UEvoYearBand : public UWidget
{
	GENERATED_BODY()

public:
	void SetMonths(const TArray<FLinearColor>& InNow, const TArray<FLinearColor>& InNext);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Year") float NowHeight = 4.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Year") float NextHeight = 22.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Year") float Space = 7.f;

	virtual void ReleaseSlateResources(bool bReleaseChildren) override;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	friend class SEvoYearBand;
	TArray<FLinearColor> Now, Next;
	TSharedPtr<SEvoYearBand> Band;
};

UCLASS(Abstract)
class EVOLUTION_API UEvoYearCardWidget : public UEvoUserWidget
{
	GENERATED_BODY()

public:
	/** Growth of the grass in a month (0 to 11, from the depth of winter), at a distance from the equator, under a tilt. Checks read it too. */
	static float GetGrowth(const class UEvoSimulationSubsystem& Simulation, int32 Month, float Side, float Tilt);

protected:
	virtual void NativeConstruct() override;
	virtual void Refresh() override;

	static constexpr int32 Bands = 3;
	/** "Band0" to "Band2" from the poles to the equator, with "BandLife0"... and "BandRange0"... */
	UPROPERTY(Transient) TObjectPtr<UEvoYearBand> Years[Bands];
	UPROPERTY(Transient) TObjectPtr<UTextBlock> Life[Bands];
	UPROPERTY(Transient) TObjectPtr<UTextBlock> Range[Bands];
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> PossibleText;
};
