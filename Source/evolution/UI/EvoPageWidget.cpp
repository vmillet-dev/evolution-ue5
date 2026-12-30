// Evolution — a page of the interface.

#include "UI/EvoPageWidget.h"
#include "UI/EvoFigure.h"
#include "UI/EvoHUDWidget.h"
#include "UI/EvoPagesWidget.h"
#include "UI/EvoUIStyle.h"
#include "Game/EvoPlayerController.h"
#include "Core/EvoInputSettings.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "Framework/Application/SlateApplication.h"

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
	if (bFirst) { ForgetFocus(); OnOpened(); }
	if (const AEvoPlayerController* Controller = GetEvoController(); BackText && Controller && Controller->GetHUDWidget()) { SetText(BackText, Controller->GetHUDWidget()->GetPages()->GetBackName()); }
	RefreshNow();
	Appear(true);
	if (bFirst && GetMenu()) { TakeFocus(); }
	if (bFirst) { OnChanged.Broadcast(); }
}

void UEvoPageWidget::SetWayBack(const FText& Name) { if (BackText) { SetText(BackText, Name); } }

FReply UEvoPageWidget::NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	// In the game, the player controller hears it for everyone (IA_Cancel).
	if (bOpen && IsInMenu() && FSlateApplication::Get().GetNavigationActionFromKey(Event) == EUINavigationAction::Back)
	{
		if (!GoBack()) { Close(); }
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(Geometry, Event);
}

FReply UEvoPageWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	// Space stops time over the world, even when a button has the keys and would take it for a press.
	static const FName Button(TEXT("SButton"));
	const UEvoInputSettings* Keys = UEvoInputSettings::Get(this);
	AEvoPlayerController* Player = GetEvoController();
	const TSharedPtr<SWidget> Piece = FSlateApplication::Get().GetUserFocusedWidget(Event.GetUserIndex());
	if (Player && !GetMenu() && Keys && Event.GetKey() == Keys->GetKey(TEXT("TogglePause")) && Piece && Piece->GetType() == Button)
	{
		if (!Event.IsRepeat()) { Player->ToggleTime(); }
		return FReply::Handled();
	}
	return Super::NativeOnPreviewKeyDown(Geometry, Event);
}

void UEvoPageWidget::Close()
{
	if (!bOpen) { return; }
	const bool bKeys = HasFocusInside(), bWalking = EvoKit::IsWalking();
	bOpen = false;
	OnClosed();
	Appear(false);
	OnChanged.Broadcast();
	if (!bKeys) { return; }
	if (UEvoScreenWidget* Menu = GetMenu()) { Menu->TakeFocus(bWalking); } else { FreeFocus(); }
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
	UEvoHUDWidget* Hud = Controller ? Controller->GetHUDWidget() : nullptr;
	// A page of the pause is not one of the HUD's, which would look for it among its own and close nothing, or the book behind.
	if (!Hud || !Hud->GetPages()->Holds(this)) { Close(); return; }
	Hud->CloseDialog(true);
}

void UEvoPageWidget::PlaceFigure(UEvoFigure& Figure, float Room, float MaxRoom, float Ground, float Top)
{
	const FIntPoint Shape = UEvoUIStyle::Get().Portrait.LargeResolution;
	const float Wide = FMath::Min(Room, MaxRoom) * 1.02f, Tall = Wide * Shape.Y / FMath::Max(Shape.X, 1);
	Figure.SetDesiredSizeOverride(FVector2D(Wide, Tall));
	if (auto* Frame = Cast<UCanvasPanelSlot>(Figure.Slot)) { Frame->SetPosition(FVector2D(FMath::Min(Room, MaxRoom) * 0.5f, FMath::Max(Top, Ground - Tall))); }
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

