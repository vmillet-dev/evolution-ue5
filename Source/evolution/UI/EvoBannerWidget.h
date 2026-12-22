// Evolution — banner for major events (objective complete, extinction...).

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoUserWidget.h"
#include "EvoBannerWidget.generated.h"

class UTextBlock;

/** Fades in, holds, fades out. Messages arriving meanwhile are queued. */
UCLASS(Abstract)
class EVOLUTION_API UEvoBannerWidget : public UEvoUserWidget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Evolution|UI")
	void ShowBanner(const FText& Title, const FText& Subtitle);

	/** Forgets what is shown and what waits: the news of a planet do not follow into the next one. */
	UFUNCTION()
	void Clear();

protected:
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** Blueprint hook (play a sound, an animation...). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Evolution|UI")
	void OnBannerShown(const FText& Title, const FText& Subtitle);

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> TitleText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> SubtitleText;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Banner")
	float FadeDuration = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Banner")
	float HoldDuration = 3.5f;

private:
	void StartNext();

	TArray<TPair<FText, FText>> Queue;
	float Age = -1.f;
};
