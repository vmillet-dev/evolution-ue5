// Evolution — a page of the interface.

#include "UI/EvoPageWidget.h"
#include "UI/EvoFigure.h"
#include "UI/EvoHUDWidget.h"
#include "UI/EvoUIStyle.h"
#include "Core/EvoPlayerController.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"

void UEvoPageWidget::NativeConstruct()
{
	if (CloseButton) { CloseButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleClose); }
	if (BackButton) { BackButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleBack); }
	if (!bOpen) { SetVisibility(ESlateVisibility::Collapsed); }
	Super::NativeConstruct();
}

void UEvoPageWidget::Open()
{
	const bool bFirst = !bOpen;
	bOpen = true;
	if (bFirst) { OnOpened(); }
	if (const AEvoPlayerController* Controller = GetEvoController(); BackText && Controller && Controller->GetHUDWidget()) { SetText(BackText, Controller->GetHUDWidget()->GetBackName()); }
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

void UEvoPageWidget::HandleClose()
{
	// In the game the HUD also forgets the way back; the menus have none.
	const AEvoPlayerController* Controller = GetEvoController();
	if (Controller && Controller->GetHUDWidget()) { Controller->GetHUDWidget()->ClosePages(); }
	Close();
}

void UEvoPageWidget::HandleBack()
{
	const AEvoPlayerController* Controller = GetEvoController();
	if (!Controller || !Controller->GetHUDWidget()) { Close(); return; }
	Controller->GetHUDWidget()->CloseDialog();
}

void UEvoPageWidget::PlaceFigure(UEvoFigure& Figure, float Room, float MaxRoom, float Ground, float Top)
{
	const FIntPoint Shape = UEvoUIStyle::Get().Portrait.LargeResolution;
	const float Wide = FMath::Min(Room, MaxRoom) * 1.02f, Tall = Wide * Shape.Y / FMath::Max(Shape.X, 1);
	Figure.SetDesiredSizeOverride(FVector2D(Wide, Tall));
	if (auto* Frame = Cast<UCanvasPanelSlot>(Figure.Slot)) { Frame->SetPosition(FVector2D(FMath::Min(Room, MaxRoom) * 0.5f, FMath::Max(Top, Ground - Tall))); }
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
