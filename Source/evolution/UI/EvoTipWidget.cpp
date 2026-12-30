// Evolution — card of explanation.

#include "UI/EvoTipWidget.h"
#include "UI/Kit/EvoLayout.h"
#include "UI/Kit/EvoRows.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"

void UEvoTipWidget::DeclareLayout(FEvoLayoutReader& Layout)
{
	Layout.Rows(GET_MEMBER_NAME_CHECKED(ThisClass, KeyPart), 2, KeyRows);
}

void UEvoTipWidget::NativeConstruct()
{
	SetVisibility(ESlateVisibility::Collapsed);
	Super::NativeConstruct();
}

void UEvoTipWidget::Leave()
{
	Since = 0.;
	Appear(false);
}

void UEvoTipWidget::Follow(const FEvoTip& Tip, const FGeometry& Anchor, const FVector2D& Thing, const FGeometry& Screen)
{
	const double Now = FPlatformTime::Seconds();
	if (Since == 0. || (Thing != LastThing && !HasAppeared())) { Since = Now; }
	LastThing = Thing;
	if (Now - Since < Delay) { return; }
	Explain(Tip);
	Appear(true);
	// Above a piece of the lower half, under one of the upper half, and never cut by an edge.
	const FVector2D A = Screen.AbsoluteToLocal(Anchor.GetAbsolutePosition()), B = Screen.AbsoluteToLocal(Anchor.LocalToAbsolute(Anchor.GetLocalSize())), Size = Screen.GetLocalSize();
	const bool bAbove = (A.Y + B.Y) * 0.5 > Size.Y * 0.5;
	const double Half = GetDesiredSize().X * 0.5 + 16.;
	if (UCanvasPanelSlot* Frame = Cast<UCanvasPanelSlot>(Slot))
	{
		Frame->SetAlignment(FVector2D(0.5, bAbove ? 1. : 0.));
		Frame->SetPosition(FVector2D(FMath::Clamp((A.X + B.X) * 0.5, Half, FMath::Max(Half, Size.X - Half)), bAbove ? A.Y - 14. : B.Y + 14.));
	}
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
