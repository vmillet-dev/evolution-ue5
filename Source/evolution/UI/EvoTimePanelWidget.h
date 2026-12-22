// Evolution — the season and the speed of time, at the top of the screen.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoUserWidget.h"
#include "Core/EvoTypes.h"
#include "EvoTimePanelWidget.generated.h"

class UButton;
class UImage;
class UTextBlock;

/** Season of the place the camera looks at, year of the planet, and the four speeds; the one in force is underlined. */
UCLASS(Abstract)
class EVOLUTION_API UEvoTimePanelWidget : public UEvoUserWidget
{
	GENERATED_BODY()

public:
	virtual bool CoversPoint(const FVector2D& ScreenPoint) const override;
	virtual bool ReadTip(const FVector2D& ScreenPoint, FEvoTip& OutTip, FGeometry& OutAnchor) const override;

protected:
	virtual void NativeConstruct() override;
	virtual void Refresh() override;

	UFUNCTION() void HandlePause() { SetSpeed(EEvoTimeSpeed::Paused); }
	UFUNCTION() void HandleNormal() { SetSpeed(EEvoTimeSpeed::Normal); }
	UFUNCTION() void HandleFast() { SetSpeed(EEvoTimeSpeed::Fast); }
	UFUNCTION() void HandleVeryFast() { SetSpeed(EEvoTimeSpeed::VeryFast); }
	void SetSpeed(EEvoTimeSpeed Speed);
	/** "Early summer, year 3", or only the year. */
	FText DescribeNow() const;

	/** In its place while time is stopped: that it is. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> SeasonText;
	/** The four speeds together: what answers the mouse in this panel. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> Speeds;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> PauseButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> NormalButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> FastButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> VeryFastButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> PauseMark;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> NormalMark;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> FastMark;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> VeryFastMark;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> PauseSign;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> NormalSign;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> FastText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> VeryFastText;
};
