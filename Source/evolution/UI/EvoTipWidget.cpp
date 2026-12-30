// Evolution — card of explanation.

#include "UI/EvoTipWidget.h"
#include "UI/Kit/EvoRows.h"
#include "Components/TextBlock.h"

void UEvoTipWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	EvoRows::Collect(KeyPart, 2, KeyRows);
}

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
	for (int32 I = 0; I < KeyRows.Num(); ++I)
	{
		SetShown(KeyRows[I], Tip.Keys.IsValidIndex(I));
		if (Tip.Keys.IsValidIndex(I)) { SetText(KeyRows[I]->Text, Tip.Keys[I]); }
	}
}
