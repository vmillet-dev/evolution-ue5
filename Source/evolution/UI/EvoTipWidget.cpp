// Evolution — card of explanation.

#include "UI/EvoTipWidget.h"
#include "Components/TextBlock.h"

void UEvoTipWidget::NativeConstruct()
{
	SetVisibility(ESlateVisibility::Collapsed);
	Super::NativeConstruct();
}

FString UEvoTipWidget::GetTitle() const { return TitleText->GetText().ToString(); }

void UEvoTipWidget::Explain(const FEvoTip& Tip)
{
	auto Say = [](UTextBlock* Block, const FText& Text, bool bShown)
	{
		SetText(Block, Text);
		Block->SetVisibility(bShown && !Text.IsEmpty() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	};
	const bool bLong = !Tip.Body.IsEmpty();
	Say(TitleText, Tip.Title, bLong);
	Say(ShortText, Tip.Title, !bLong);
	Say(BodyText, Tip.Body, true);
	Say(NoteText, Tip.Note, true);
	Say(KeyText0, Tip.Keys.IsValidIndex(0) ? Tip.Keys[0] : FText::GetEmpty(), true);
	Say(KeyText1, Tip.Keys.IsValidIndex(1) ? Tip.Keys[1] : FText::GetEmpty(), true);
	KeyCap0->SetVisibility(Tip.Keys.IsValidIndex(0) ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	KeyCap1->SetVisibility(Tip.Keys.IsValidIndex(1) ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}
