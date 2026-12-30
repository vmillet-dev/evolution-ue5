// Evolution — one setting of a tool.

#include "UI/EvoSettingWidget.h"
#include "UI/Kit/EvoStyled.h"
#include "UI/EvoPickWidget.h"
#include "UI/EvoTrack.h"
#include "UI/EvoUIStyle.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"

#define LOCTEXT_NAMESPACE "EvoTray"

void UEvoSettingWidget::NativeConstruct()
{
	Track->OnMoved.AddUniqueDynamic(this, &ThisClass::HandleMoved);
	NameButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleName);
	Super::NativeConstruct();
}

void UEvoSettingWidget::Show(int32 InIndex, const FEvoToolSetting& InSetting, float Width)
{
	Index = InIndex;
	Setting = InSetting;
	Frame->SetWidthOverride(Width > 0.f ? Width : Setting.Width);
	const bool bTiles = !Setting.Choices.IsEmpty();
	SliderPart->SetVisibility(bTiles ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
	TileBox->SetVisibility(bTiles ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	if (bTiles)
	{
		while (TileBox->GetChildrenCount() > Setting.Choices.Num()) { TileBox->RemoveChildAt(TileBox->GetChildrenCount() - 1); }
		for (int32 I = 0; I < Setting.Choices.Num(); ++I)
		{
			auto* Pick = Cast<UEvoPickWidget>(TileBox->GetChildAt(I));
			if (!Pick)
			{
				if (!PickClass) { return; }
				Pick = CreateWidget<UEvoPickWidget>(this, PickClass);
				Pick->OnPicked.AddUniqueDynamic(this, &ThisClass::HandlePicked);
				UHorizontalBoxSlot* Place = TileBox->AddChildToHorizontalBox(Pick);
				Place->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
				Place->SetVerticalAlignment(VAlign_Center);
			}
			const TObjectPtr<UTexture2D>* Picture = Pictures.Find(Setting.Choices[I].Id);
			Pick->Setup(I, Setting.Choices[I].Name, Picture ? Picture->Get() : nullptr);
			Pick->SetChosen(I == FMath::RoundToInt(Setting.Value));
		}
		return;
	}
	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	const float Range = FMath::Max(Setting.Max - Setting.Min, KINDA_SMALL_NUMBER);
	SetText(NameText, Setting.Name);
	SetText(ReadingText, Setting.Reading);
	EvoKit::SetTone(NameText, Setting.bOff ? EEvoTone::Quiet : EEvoTone::Ivory);
	NameButton->SetVisibility(Setting.bOptional ? ESlateVisibility::Visible : ESlateVisibility::HitTestInvisible);
	Track->SetScale(Style.GetScale(Setting.Scale));
	Track->SetOrigin(Setting.Neutral > Setting.Min ? (Setting.Neutral - Setting.Min) / Range : 0.f);
	Track->SetValue((Setting.Value - Setting.Min) / Range);
	Track->SetRenderOpacity(Setting.bOff ? 0.4f : 1.f);
}

void UEvoSettingWidget::HandleMoved(float Place)
{
	const float Wanted = Setting.Snap(Setting.Min + Place * (Setting.Max - Setting.Min));
	if (!FMath::IsNearlyEqual(Wanted, Setting.Value, KINDA_SMALL_NUMBER) || Setting.bOff) { OnChanged.Broadcast(Index, Wanted); }
	// The handle stands on the steps, wherever the mouse is.
	Show(Index, Setting, Frame->GetWidthOverride());
}

void UEvoSettingWidget::HandlePicked(int32 Choice)
{
	if (Choice != FMath::RoundToInt(Setting.Value)) { OnChanged.Broadcast(Index, static_cast<float>(Choice)); }
}

bool UEvoSettingWidget::ReadTip(const FVector2D& ScreenPoint, FEvoTip& OutTip, FGeometry& OutAnchor) const
{
	if (!Setting.bOptional || !IsUnder(NameButton, ScreenPoint)) { return false; }
	OutAnchor = GetCachedGeometry();
	OutTip.Title = Setting.Name;
	OutTip.Body = Setting.bOff ? LOCTEXT("TakeSetting", "Left as it is. Click its name, or move the handle, to set it.") : LOCTEXT("LeaveSetting", "Click its name to leave it as it is.");
	return true;
}

#undef LOCTEXT_NAMESPACE
