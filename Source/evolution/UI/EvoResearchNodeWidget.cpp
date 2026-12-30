// Evolution — a node of the research tree.

#include "UI/EvoResearchNodeWidget.h"
#include "UI/Kit/EvoStyled.h"
#include "UI/EvoPortraitDisc.h"
#include "UI/EvoUIStyle.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"

void UEvoResearchNodeWidget::NativeConstruct()
{
	Press->OnPicked.AddUniqueDynamic(this, &ThisClass::HandlePicked);
	FollowParent();
	Super::NativeConstruct();
}

void UEvoResearchNodeWidget::Setup(int32 InNode, const FText& Name, UTexture2D* Sign, bool bInHorizon)
{
	Node = Press->Id = InNode;
	bHorizon = bInHorizon;
	bDressed = false;
	SetText(NameText, Name);
	SignImage->SetBrushFromTexture(Sign);
	Room->SetWidthOverride(bHorizon ? 40.f : 86.f);
	Room->SetHeightOverride(bHorizon ? 34.f : 86.f);
	const float Side = bHorizon ? 32.f : 38.f;
	SignImage->SetDesiredSizeOverride(FVector2D(Side));
	SignImage->SetRenderOpacity(Sign ? 1.f : 0.f);
}

void UEvoResearchNodeWidget::SetLook(EEvoNodeState InState, bool bInChosen, int32 InCarrier)
{
	// Asked for at each refresh: a picture is kept only while someone wants it. The pictogram stands until it comes.
	if (!bHorizon && InCarrier != INDEX_NONE) { Portrait->ShowCreature(InCarrier); }
	const bool bPortrait = !bHorizon && InCarrier != INDEX_NONE && Portrait->IsShown();
	if (bDressed && State == InState && bChosen == bInChosen && Carrier == InCarrier && bPictured == bPortrait) { return; }
	bPictured = bPortrait;
	bDressed = true;
	State = InState;
	bChosen = bInChosen;
	Carrier = InCarrier;
	const UEvoUIStyle& S = UEvoUIStyle::Get();
	const bool bOpen = State == EEvoNodeState::Open;
	auto Show = [](UWidget* Widget, bool bShown) { Widget->SetVisibility(bShown ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed); };
	Show(Disc, !bHorizon);
	Show(Halo, !bHorizon && bChosen);
	Show(Portrait, bPortrait);
	Show(SignImage, !bPortrait);
	if (!bHorizon)
	{
		// Open: ivory. Possible: its dotted rim is drawn by the page. Later: hardly there.
		Disc->SetBrush(UEvoUIStyle::MakeBox(bOpen ? S.Ivory : S.Night.CopyWithNewOpacity(1.f), 36.f, bChosen ? S.Glacier : bOpen ? S.Ivory : State == EEvoNodeState::Possible ? FLinearColor::Transparent : UEvoUIStyle::WithAlpha(S.Ivory, 0.25f), bChosen ? 3.f : 1.5f));
		Disc->SetDesiredSizeOverride(FVector2D(72.f));
		Halo->SetBrush(UEvoUIStyle::MakeBox(UEvoUIStyle::WithAlpha(S.Glacier, 0.16f), 43.f));
		Halo->SetDesiredSizeOverride(FVector2D(86.f));
		Portrait->SetChosen(bChosen);
	}
	const EEvoTone Ink = bOpen ? (bHorizon ? EEvoTone::Ivory : EEvoTone::Night) : !bHorizon && (State == EEvoNodeState::Possible || bChosen) ? EEvoTone::Ivory : EEvoTone::Quiet;
	EvoKit::SetTone(SignImage, Ink, Ink == EEvoTone::Quiet ? 0.75f : 1.f);
	const bool bStrong = bOpen || bChosen;
	EvoKit::SetTone(NameText, bStrong ? EEvoTone::Ivory : EEvoTone::Quiet);
	FSlateFontInfo Font = NameText->GetFont();
	Font.TypefaceFontName = bStrong ? TEXT("Medium") : TEXT("Regular");
	NameText->SetFont(Font);
}
