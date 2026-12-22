// Evolution — a page of the interface.

#include "UI/EvoPageWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"

void UEvoPageWidget::NativeConstruct()
{
	if (CloseButton) { CloseButton->OnClicked.AddUniqueDynamic(this, &ThisClass::Close); }
	if (!bOpen) { SetVisibility(ESlateVisibility::Collapsed); }
	Super::NativeConstruct();
}

void UEvoPageWidget::Open()
{
	const bool bFirst = !bOpen;
	bOpen = true;
	if (bFirst) { OnOpened(); }
	RefreshNow();
	Appear(true);
	if (bFirst) { OnChanged.Broadcast(); }
}

void UEvoPageWidget::Close()
{
	if (!bOpen) { return; }
	bOpen = false;
	OnClosed();
	Appear(false);
	OnChanged.Broadcast();
}

void UEvoPageWidget::SetShown(UWidget* Widget, bool bShown)
{
	if (Widget) { Widget->SetVisibility(!bShown ? ESlateVisibility::Collapsed : Widget->IsA<UButton>() ? ESlateVisibility::Visible : Widget->IsA<UPanelWidget>() || Widget->IsA<UUserWidget>() ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::HitTestInvisible); }
}

FString UEvoPageWidget::Read() const
{
	FString Out;
	auto IsShown = [](const UWidget* Widget)
	{
		for (; Widget; Widget = Widget->GetParent()) { if (Widget->GetVisibility() == ESlateVisibility::Collapsed || Widget->GetVisibility() == ESlateVisibility::Hidden) { return false; } }
		return true;
	};
	TFunction<void(const UUserWidget*)> Walk = [&](const UUserWidget* Page)
	{
		if (!Page || !Page->WidgetTree) { return; }
		Page->WidgetTree->ForEachWidget([&](UWidget* Widget)
		{
			if (const UTextBlock* Text = Cast<UTextBlock>(Widget)) { if (IsShown(Text) && !Text->GetText().IsEmpty()) { Out += Text->GetText().ToString() + TEXT("\n"); } }
			else if (const UUserWidget* Inside = Cast<UUserWidget>(Widget)) { if (IsShown(Inside)) { Walk(Inside); } }
		});
	};
	Walk(this);
	return Out;
}
