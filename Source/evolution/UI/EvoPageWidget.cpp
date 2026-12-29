// Evolution — a page of the interface.

#include "UI/EvoPageWidget.h"
#include "UI/EvoFigure.h"
#include "UI/EvoHUDWidget.h"
#include "UI/EvoUIStyle.h"
#include "Game/EvoPlayerController.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"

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
	if (IsInMenu()) { SetIsFocusable(true); SetKeyboardFocus(); }
	if (bFirst) { OnChanged.Broadcast(); }
}

void UEvoPageWidget::SetWayBack(const FText& Name) { if (BackText) { SetText(BackText, Name); } }

FReply UEvoPageWidget::NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	if (bOpen && IsInMenu() && Event.GetKey() == EKeys::Escape)
	{
		if (!GoBack()) { Close(); }
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(Geometry, Event);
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
	UEvoHUDWidget* Hud = Controller ? Controller->GetHUDWidget() : nullptr;
	// A page of the pause is not one of the HUD's, which would look for it among its own and close nothing, or the book behind.
	if (!Hud || !Hud->GetPages().Contains(this)) { Close(); return; }
	Hud->CloseDialog(true);
}

void UEvoPageWidget::PlaceFigure(UEvoFigure& Figure, float Room, float MaxRoom, float Ground, float Top)
{
	const FIntPoint Shape = UEvoUIStyle::Get().Portrait.LargeResolution;
	const float Wide = FMath::Min(Room, MaxRoom) * 1.02f, Tall = Wide * Shape.Y / FMath::Max(Shape.X, 1);
	Figure.SetDesiredSizeOverride(FVector2D(Wide, Tall));
	if (auto* Frame = Cast<UCanvasPanelSlot>(Figure.Slot)) { Frame->SetPosition(FVector2D(FMath::Min(Room, MaxRoom) * 0.5f, FMath::Max(Top, Ground - Tall))); }
}

UTexture2D* UEvoPageWidget::MakeFade(const FLinearColor& Colour, TConstArrayView<FVector2f> Stops, bool bAcross)
{
	constexpr int32 Tall = 256;
	UTexture2D* Out = UTexture2D::CreateTransient(bAcross ? Tall : 1, bAcross ? 1 : Tall, PF_B8G8R8A8);
	if (!Out || Stops.IsEmpty()) { return Out; }
	Out->SRGB = true;
	Out->Filter = TF_Bilinear;
	Out->AddressX = Out->AddressY = TA_Clamp;
	Out->NeverStream = true;
	FColor* Pixels = static_cast<FColor*>(Out->GetPlatformData()->Mips[0].BulkData.Lock(LOCK_READ_WRITE));
	for (int32 Y = 0; Y < Tall; ++Y)
	{
		const float At = (Y + 0.5f) / Tall;
		int32 Next = 0;
		while (Next < Stops.Num() && Stops[Next].X < At) { ++Next; }
		const FVector2f& To = Stops[FMath::Min(Next, Stops.Num() - 1)], &From = Stops[FMath::Max(Next - 1, 0)];
		const float Strength = To.X > From.X ? FMath::Lerp(From.Y, To.Y, (At - From.X) / (To.X - From.X)) : To.Y;
		Pixels[Y] = Colour.CopyWithNewOpacity(FMath::Clamp(Strength, 0.f, 1.f)).ToFColor(true);
	}
	Out->GetPlatformData()->Mips[0].BulkData.Unlock();
	Out->UpdateResource();
	return Out;
}

UTexture2D* UEvoPageWidget::MakeGlow(const FLinearColor& Colour, float Middle, float Edge)
{
	constexpr int32 Side = 128;
	UTexture2D* Out = UTexture2D::CreateTransient(Side, Side, PF_B8G8R8A8);
	if (!Out) { return Out; }
	Out->SRGB = true;
	Out->Filter = TF_Bilinear;
	Out->AddressX = Out->AddressY = TA_Clamp;
	Out->NeverStream = true;
	FColor* Pixels = static_cast<FColor*>(Out->GetPlatformData()->Mips[0].BulkData.Lock(LOCK_READ_WRITE));
	for (int32 Y = 0; Y < Side; ++Y)
	{
		for (int32 X = 0; X < Side; ++X)
		{
			const float Far = FMath::Min(FVector2f((X + 0.5f) * 2.f / Side - 1.f, (Y + 0.5f) * 2.f / Side - 1.f).Size(), 1.f);
			Pixels[Y * Side + X] = Colour.CopyWithNewOpacity(FMath::Clamp(FMath::Lerp(Edge, Middle, FMath::SmoothStep(0.f, 1.f, 1.f - Far)), 0.f, 1.f)).ToFColor(true);
		}
	}
	Out->GetPlatformData()->Mips[0].BulkData.Unlock();
	Out->UpdateResource();
	return Out;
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

UTexture2D* UEvoPageWidget::MakeVeil(const FLinearColor& Colour, const FVector2f& Centre, const FVector2f& Half, float Strength)
{
	constexpr int32 Wide = 320, Tall = 180;
	UTexture2D* Out = UTexture2D::CreateTransient(Wide, Tall, PF_B8G8R8A8);
	if (!Out) { return Out; }
	Out->SRGB = true;
	Out->Filter = TF_Bilinear;
	Out->AddressX = Out->AddressY = TA_Clamp;
	Out->NeverStream = true;
	FColor* Pixels = static_cast<FColor*>(Out->GetPlatformData()->Mips[0].BulkData.Lock(LOCK_READ_WRITE));
	for (int32 Y = 0; Y < Tall; ++Y)
	{
		for (int32 X = 0; X < Wide; ++X)
		{
			const FVector2f Far = (FVector2f((X + 0.5f) / Wide, (Y + 0.5f) / Tall) - Centre) / Half;
			Pixels[Y * Wide + X] = Colour.CopyWithNewOpacity(Strength * FMath::SmoothStep(0.5f, 1.f, Far.Size())).ToFColor(true);
		}
	}
	Out->GetPlatformData()->Mips[0].BulkData.Unlock();
	Out->UpdateResource();
	return Out;
}
