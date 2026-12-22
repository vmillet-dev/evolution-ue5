// Evolution — animals out of sight.

#include "UI/EvoEdgeCardWidget.h"
#include "UI/EvoPortraitDisc.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"

#define LOCTEXT_NAMESPACE "EvoFind"

void UEvoEdgeCardWidget::NativeConstruct()
{
	Button->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleClicked);
	SetVisibility(ESlateVisibility::Collapsed);
	Super::NativeConstruct();
}

void UEvoEdgeCardWidget::Tell(int32 SpeciesId, int32 Count, bool bBehind, bool bLeft)
{
	if (Count > 0)
	{
		Portrait->ShowSpecies(SpeciesId);
		SetText(CountText, FText::AsNumber(Count));
		SetText(WhereText, bBehind ? LOCTEXT("OtherSide", "on the other side") : LOCTEXT("OutOfSight", "out of sight"));
		LeftSign->SetVisibility(bLeft ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		RightSign->SetVisibility(bLeft ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
	Appear(Count > 0);
}

#undef LOCTEXT_NAMESPACE
