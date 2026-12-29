// Evolution — the rows of the pages.

#include "UI/Kit/EvoRow.h"
#include "UI/Kit/EvoRows.h"
#include "UI/EvoFigure.h"
#include "UI/EvoGlobeDisc.h"
#include "UI/EvoPortraitDisc.h"
#include "UI/EvoTrack.h"
#include "UI/EvoYearCardWidget.h"
#include "UI/Kit/EvoIdButton.h"
#include "UI/Kit/EvoText.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"

void EvoRows::SayShort(const UWidget* Panel, const UClass* Class, int32 Found, int32 Expected)
{
	const UUserWidget* Page = Panel ? Panel->GetTypedOuter<UUserWidget>() : nullptr;
	UE_LOG(LogEvolution, Error, TEXT("%s: %d pieces %s under %s, %d expected"), Page ? *Page->GetClass()->GetName() : TEXT("?"), Found, *Class->GetName(), Panel ? *Panel->GetName() : TEXT("no panel"), Expected);
}

void UEvoRow::NativePreConstruct()
{
	Super::NativePreConstruct();
	Dress();
}

void UEvoRow::Restyle()
{
	if (WidgetTree) { WidgetTree->ForEachWidget([](UWidget* Widget) { if (IEvoStyled* Piece = Cast<IEvoStyled>(Widget)) { Piece->ApplyStyle(); } }); }
	Dress();
}

void UEvoTabRow::Dress()
{
	if (Text && !Label.IsEmpty()) { Text->SetText(Label); }
	if (Sign && Icon) { Sign->SetBrushResourceObject(Icon); }
}

void UEvoTabRow::SetChosen(bool bChosen)
{
	const EEvoTone Tone = bChosen ? EEvoTone::Ivory : EEvoTone::Quiet;
	EvoKit::SetTone(Text, Tone);
	EvoKit::SetTone(Sign, Tone);
	Mark->SetVisibility(bChosen ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
}

void UEvoChoiceRow::Dress()
{
	if (Text && !Label.IsEmpty()) { Text->SetText(Label); }
}

void UEvoChoiceRow::SetChosen(bool bChosen)
{
	Button->SetLook(bChosen ? EEvoButtonLook::Solid : EEvoButtonLook::Quiet);
	EvoKit::SetTone(Text, bChosen ? EEvoTone::Night : EEvoTone::Quiet);
}

void UEvoPortraitRow::Dress()
{
	if (Diameter > 0.f && Portrait)
	{
		Portrait->Diameter = Diameter;
		Portrait->SynchronizeProperties();
		if (Room) { Room->SetWidthOverride(Diameter); Room->SetHeightOverride(Diameter); }
	}
	if (UEvoText* Name = NamePixels > 0.f ? Cast<UEvoText>(NameText) : nullptr)
	{
		Name->Size = EEvoTextSize::Own;
		Name->Pixels = NamePixels;
		Name->ApplyStyle();
	}
}

void UEvoFactRow::Dress()
{
	if (Text && !Label.IsEmpty()) { Text->SetText(Label); }
}
