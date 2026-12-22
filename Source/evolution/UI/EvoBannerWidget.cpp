// Evolution — event banner.

#include "UI/EvoBannerWidget.h"
#include "Components/TextBlock.h"

void UEvoBannerWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetRenderOpacity(0.f);
	SetVisibility(ESlateVisibility::Collapsed);
}

void UEvoBannerWidget::ShowBanner(const FText& Title, const FText& Subtitle)
{
	Queue.Add(TPair<FText, FText>(Title, Subtitle));
	if (Age < 0.f)
	{
		StartNext();
	}
}

void UEvoBannerWidget::Clear()
{
	Queue.Reset();
	StartNext();
}

void UEvoBannerWidget::StartNext()
{
	if (Queue.Num() == 0)
	{
		Age = -1.f;
		SetRenderOpacity(0.f);
		SetVisibility(ESlateVisibility::Collapsed);
		return;
	}
	const TPair<FText, FText> Next = Queue[0];
	Queue.RemoveAt(0);
	SetText(TitleText, Next.Key);
	SetText(SubtitleText, Next.Value);
	SubtitleText->SetVisibility(Next.Value.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	Age = 0.f;
	SetVisibility(ESlateVisibility::HitTestInvisible);
	OnBannerShown(Next.Key, Next.Value);
}

void UEvoBannerWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	// Behind the pause menu nothing moves, announcements included.
	if (Age < 0.f || GetWorld()->IsPaused())
	{
		return;
	}

	Age += InDeltaTime;
	const float Total = FadeDuration * 2.f + HoldDuration;
	float Opacity = 1.f;
	if (Age < FadeDuration)
	{
		Opacity = Age / FadeDuration;
	}
	else if (Age > FadeDuration + HoldDuration)
	{
		Opacity = 1.f - (Age - FadeDuration - HoldDuration) / FadeDuration;
	}
	Opacity = FMath::Clamp(Opacity, 0.f, 1.f);
	SetRenderOpacity(Opacity);
	SetRenderTranslation(FVector2D(0.f, (1.f - Opacity) * -12.f));

	// Queued messages shorten the hold.
	if (Age >= Total || (Queue.Num() > 0 && Age > FadeDuration + 1.5f))
	{
		StartNext();
	}
}
