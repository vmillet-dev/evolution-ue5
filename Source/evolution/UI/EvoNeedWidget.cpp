// Evolution — one need of an animal.

#include "UI/EvoNeedWidget.h"
#include "Components/Image.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"

#define LOCTEXT_NAMESPACE "EvoBook"

void UEvoNeedWidget::Setup(FName Need, const FText& InLabel, float Urgency)
{
	if (const TObjectPtr<UTexture2D>* Texture = Icons.Find(Need); Texture && *Texture) { Icon->SetBrushFromTexture(*Texture); }
	const FLinearColor Tone = FMath::Lerp(Calm, Urgent, Urgency);
	Icon->SetColorAndOpacity(Tone);
	Gauge->SetPercent(Urgency);
	Gauge->SetFillColorAndOpacity(Tone);
	SetText(Label, FText::Format(LOCTEXT("NeedState", "{0}: {1}"), InLabel, Urgency < 0.05f ? LOCTEXT("NeedNone", "none") : Urgency < 0.45f ? LOCTEXT("NeedSlight", "slight")
		: Urgency < 0.8f ? LOCTEXT("NeedStrong", "strong") : LOCTEXT("NeedUrgent", "urgent")));
}

#undef LOCTEXT_NAMESPACE
