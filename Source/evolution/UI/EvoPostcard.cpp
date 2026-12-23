// Evolution — the postcard made of a photograph.

#include "UI/EvoPostcard.h"
#include "UI/EvoPageWidget.h"
#include "UI/EvoUIStyle.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Slate/WidgetRenderer.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

FLinearColor EvoPostcard::NightColour() { return FLinearColor::FromSRGBColor(FColor(6, 16, 19)); }

UTexture2D* EvoPostcard::MakeNight()
{
	const FVector2f Stops[] = { { 0.f, 0.f }, { 0.52f, 0.f }, { 1.f, 0.82f } };
	return UEvoPageWidget::MakeFade(NightColour(), Stops);
}

bool EvoPostcard::Print(const TArray<FColor>& Picture, int32 Width, int32 Height, const FText& InTitle, const FText& InLine, TArray<FColor>& Out)
{
	if (Picture.Num() != Width * Height || Width < 16 || Height < 16) { return false; }
	UTexture2D* Front = UTexture2D::CreateTransient(Width, Height, PF_B8G8R8A8);
	if (!Front) { return false; }
	Front->SRGB = true;
	Front->NeverStream = true;
	void* Data = Front->GetPlatformData()->Mips[0].BulkData.Lock(LOCK_READ_WRITE);
	FMemory::Memcpy(Data, Picture.GetData(), Picture.Num() * sizeof(FColor));
	Front->GetPlatformData()->Mips[0].BulkData.Unlock();
	Front->UpdateResource();
	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	FSlateBrush Whole, Night;
	Whole.SetResourceObject(Front);
	Whole.ImageSize = FVector2D(Width, Height);
	Night.SetResourceObject(MakeNight());
	// On a square picture, the name keeps to its width.
	const float Side = Margin * Height, Room = Width - 2.f * Side;
	const TSharedRef<SWidget> Card = SNew(SOverlay)
		+ SOverlay::Slot()[SNew(SImage).Image(&Whole)]
		+ SOverlay::Slot()[SNew(SImage).Image(&Night)]
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(Side, Side)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[SNew(SBox).MaxDesiredWidth(Room)[SNew(STextBlock).Text(InTitle).Font(Style.MakeFont(Title * Height)).ColorAndOpacity(Style.Ivory).AutoWrapText(true).LineHeightPercentage(0.9f)]]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, Between * Height, 0.f, 0.f)[SNew(SBox).MaxDesiredWidth(Room)[SNew(STextBlock).Text(InLine).Font(Style.MakeFont(Line * Height)).ColorAndOpacity(Style.Ivory).AutoWrapText(true)]]
		];
	// Slate writes the colours of a picture itself, as on the screen; the target must not turn them a second time (the one the renderer makes does).
	UTextureRenderTarget2D* Target = NewObject<UTextureRenderTarget2D>(GetTransientPackage());
	Target->ClearColor = FLinearColor::Black;
	Target->InitCustomFormat(Width, Height, PF_B8G8R8A8, true);
	Target->UpdateResourceImmediate(true);
	FWidgetRenderer Renderer(true);
	Renderer.DrawWidget(Target, Card, FVector2D(Width, Height), 0.f, false);
	FTextureRenderTargetResource* Resource = Target->GameThread_GetRenderTargetResource();
	FReadSurfaceDataFlags Flags(RCM_UNorm);
	Flags.SetLinearToGamma(false);
	if (!Resource || !Resource->ReadPixels(Out, Flags) || Out.Num() != Width * Height) { return false; }
	for (FColor& One : Out) { One.A = 255; }
	return true;
}
