// Evolution — the rows of the pages.

#include "UI/Kit/EvoRow.h"
#include "Core/EvoInputSettings.h"
#include "Core/EvoOptionChoices.h"
#include "Engine/Texture2D.h"
#include "UI/Kit/EvoRows.h"
#include "UI/EvoFigure.h"
#include "UI/EvoGlobeDisc.h"
#include "UI/EvoPortraitDisc.h"
#include "UI/EvoTrack.h"
#include "UI/EvoYearCardWidget.h"
#include "UI/Kit/EvoIdButton.h"
#include "UI/Kit/EvoPane.h"
#include "UI/Kit/EvoText.h"
#include "Components/Image.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Editor/WidgetCompilerLog.h"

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

// ------------------------------------------------------------------------------------------------ Options

#if WITH_EDITOR
TArray<FName> UEvoOptionRow::GetOptionNames()
{
	TArray<FName> Out;
	Algo::Transform(EvoOptionChoices::GetAll(), Out, &FEvoOptionChoice::Name);
	return Out;
}

void UEvoOptionRow::ValidateCompiledDefaults(IWidgetCompilerLog& CompileLog) const
{
	Super::ValidateCompiledDefaults(CompileLog);
	if (HasAnyFlags(RF_ClassDefaultObject))
	{
		// The layout of the row itself stands for no option.
		return;
	}
	const FEvoOptionChoice* Choice = EvoOptionChoices::Find(Option);
	if (!Choice)
	{
		CompileLog.Error(FText::Format(INVTEXT("{0}: Option is \"{1}\", which changes nothing. Give it one of the names of EvoOptionChoices."), FText::FromString(GetName()), FText::FromName(Option)));
	}
	else if (!Choice->ListWords && Choice->NumAnswers != NumAnswers())
	{
		CompileLog.Error(FText::Format(INVTEXT("{0}: Answers has {1} of them and the option {2} takes {3}. None at all makes a switch, which takes two."), FText::FromString(GetName()), NumAnswers(), FText::FromName(Option), Choice->NumAnswers));
	}
}
#endif

void UEvoOptionRow::Dress()
{
	if (!TitleText || !AnswerBox || !SwitchButton) { return; }
	TitleText->SetText(Label);
	SetNote(Note);
	const FEvoOptionChoice* Choice = EvoOptionChoices::Find(Option);
	if (Choice && Choice->ListWords)
	{
		Answers = Choice->ListWords();
	}
	const bool bSwitch = Answers.IsEmpty();
	SwitchPart->SetVisibility(bSwitch ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	AnswerPart->SetVisibility(bSwitch ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
	SwitchButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleSwitch);
	if (AnswerRows.Num() != Answers.Num() && AnswerClass)
	{
		AnswerBox->ClearChildren();
		AnswerRows.Reset();
		for (int32 I = 0; I < Answers.Num(); ++I)
		{
			UEvoChoiceRow* Row = CreateWidget<UEvoChoiceRow>(this, AnswerClass);
			AnswerBox->AddChild(Row);
			AnswerRows.Add(Row);
			Row->Button->Id = I;
			Row->Button->OnPicked.AddUniqueDynamic(this, &ThisClass::HandleAnswer);
			Row->Divider->SetVisibility(I > 0 ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		}
	}
	for (int32 I = 0; I < AnswerRows.Num(); ++I) { AnswerRows[I]->Label = Answers[I]; AnswerRows[I]->Restyle(); }
	SetAnswer(Answer);
}

void UEvoOptionRow::SetNote(const FText& Text)
{
	if (!NoteText->GetText().EqualTo(Text)) { NoteText->SetText(Text); }
	NoteText->SetVisibility(Text.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
}

void UEvoOptionRow::SetAnswer(int32 Index)
{
	Answer = Index;
	for (int32 I = 0; I < AnswerRows.Num(); ++I) { AnswerRows[I]->SetChosen(I == Index); }
	const bool bOn = Index > 0;
	FEvoShape Track = Lane->Shape, Head = Knob->Shape;
	Track.Fill = Track.Outline = EEvoTone::Ivory;
	Track.FillOpacity = bOn ? 1.f : 0.f;
	Track.OutlineOpacity = bOn ? 1.f : 0.45f;
	Head.Fill = bOn ? EEvoTone::Night : EEvoTone::Ivory;
	Lane->SetShape(Track);
	Knob->SetShape(Head);
	Lane->SetHorizontalAlignment(bOn ? HAlign_Right : HAlign_Left);
}

// ------------------------------------------------------------------------------------------------ Pages of the animals and of the species

void UEvoWeightRow::SetLevel(int32 Level)
{
	for (int32 I = 0; I < Steps->GetChildrenCount(); ++I) { EvoKit::SetTone(Steps->GetChildAt(I), I >= Level ? EEvoTone::Track : Level == Steps->GetChildrenCount() ? EEvoTone::Ember : EEvoTone::Ivory); }
}

void UEvoTraitRow::SetColumn(int32 Form, const FText& Date, const FText& Values)
{
	TArray<TObjectPtr<USizeBox>> Boxes;
	EvoRows::Find(Columns, Boxes);
	TArray<TObjectPtr<UTextBlock>> Words;
	if (Boxes.IsValidIndex(Form)) { EvoRows::Find(Boxes[Form], Words); }
	if (Words.Num() < 2) { return; }
	if (!Words[0]->GetText().EqualTo(Date)) { Words[0]->SetText(Date); }
	if (!Words[1]->GetText().EqualTo(Values)) { Words[1]->SetText(Values); }
}

void UEvoTraitRow::SetColumnWidth(float Width)
{
	TArray<TObjectPtr<USizeBox>> Boxes;
	EvoRows::Find(Columns, Boxes);
	for (USizeBox* Box : Boxes) { Box->SetWidthOverride(Width); }
}

// ------------------------------------------------------------------------------------------------ Keys

#if WITH_EDITOR
void UEvoKeyRow::ValidateCompiledDefaults(IWidgetCompilerLog& CompileLog) const
{
	Super::ValidateCompiledDefaults(CompileLog);
	// The row by itself, before a page places it, stands for no key.
	if (!HasAnyFlags(RF_ClassDefaultObject) && !UEvoInputSettings::GetActionNames().Contains(Action))
	{
		CompileLog.Error(FText::Format(INVTEXT("{0}: Action is \"{1}\", which no key of the default mapping contexts does. Choose one of its list."), FText::FromString(GetName()), FText::FromName(Action)));
	}
}
#endif

void UEvoKeyRow::ShowKey(const FText& Key, bool bWaits)
{
	const FText Said = bWaits ? FText::AsCultureInvariant(TEXT("\u2026")) : Key;
	if (!KeyText->GetText().EqualTo(Said)) { KeyText->SetText(Said); }
	Button->SetLook(bWaits ? EEvoButtonLook::Waiting : EEvoButtonLook::Cap);
}

void UEvoKeyRow::Dress()
{
	if (!ModifierPart) { return; }
	ModifierPart->SetVisibility(Modifier.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	ModifierText->SetText(Modifier);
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
	if (Sign && SignTone != EEvoTone::Own) { EvoKit::SetTone(Sign, SignTone, SignOpacity); }
}

void UEvoDateRow::Dress() { SetArrows(true, true, true); }

void UEvoDateRow::SetArrows(bool bShown, bool bOlder, bool bNewer)
{
	if (!OlderPart || !NewerPart) { return; }
	for (UWidget* Part : { OlderPart.Get(), NewerPart.Get() }) { Part->SetVisibility(bArrows && bShown ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed); }
	OlderButton->SetIsEnabled(bOlder);
	NewerButton->SetIsEnabled(bNewer);
}

void UEvoBandRow::Dress()
{
	if (NameText) { NameText->SetText(Label); }
}

void UEvoDoorRow::Dress()
{
	if (!Button) { return; }
	Button->SetLook(bMain ? EEvoButtonLook::Solid : EEvoButtonLook::Line);
	EvoKit::SetTone(Sign, bMain ? EEvoTone::Night : EEvoTone::Ivory);
	EvoKit::SetTone(TitleText, bMain ? EEvoTone::Night : EEvoTone::Ivory);
	EvoKit::SetTone(LineText, bMain ? EEvoTone::Night : EEvoTone::Quiet, bMain ? 0.84f : 1.f);
}

void UEvoComparedRow::Dress()
{
	if (!LetterText) { return; }
	LetterText->SetText(Label);
	if (UOverlaySlot* Place = Cast<UOverlaySlot>(LetterPart->Slot)) { Place->SetHorizontalAlignment(bLetterOnTheRight ? HAlign_Right : HAlign_Left); }
}

void UEvoIdeaRow::Dress()
{
	if (!Frame) { return; }
	Frame->SetVisibility(bFeatured ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	OpenButton->SetLook(bFeatured ? EEvoButtonLook::Solid : EEvoButtonLook::Line);
	EvoKit::SetTone(OpenText, bFeatured ? EEvoTone::Night : EEvoTone::Ivory);
}
