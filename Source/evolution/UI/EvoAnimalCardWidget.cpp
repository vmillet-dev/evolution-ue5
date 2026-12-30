// Evolution — card of an animal.

#include "UI/EvoAnimalCardWidget.h"
#include "UI/Kit/EvoLayout.h"
#include "UI/Kit/EvoRows.h"
#include "UI/EvoHUDWidget.h"
#include "Narrative/EvoNames.h"
#include "UI/EvoPortraitDisc.h"
#include "Narrative/EvoTell.h"
#include "UI/EvoTrack.h"
#include "UI/EvoUIStyle.h"
#include "Planet/EvoSelectionComponent.h"
#include "Simulation/EvoSimulation.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"

#define LOCTEXT_NAMESPACE "EvoFind"

void UEvoAnimalCardWidget::DeclareLayout(FEvoLayoutReader& Layout)
{
	Layout.Rows(GET_MEMBER_NAME_CHECKED(ThisClass, NeedPart), 3, NeedRows);
	Layout.Rows(GET_MEMBER_NAME_CHECKED(ThisClass, KinPart), 3, KinRows);
}

void UEvoAnimalCardWidget::NativeConstruct()
{
	for (int32 I = 0; I < MaxKin; ++I)
	{
		KinRows[I]->Button->Id = I;
		KinRows[I]->Button->OnPicked.AddUniqueDynamic(this, &ThisClass::HandleKin);
	}
	MoreButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleMore);
	FollowButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleFollow);
	SetVisibility(ESlateVisibility::Collapsed);
	Super::NativeConstruct();
}

void UEvoAnimalCardWidget::Show(int32 CreatureId)
{
	if (CreatureId != INDEX_NONE && (CreatureId != Creature || !IsVisible()))
	{
		Creature = CreatureId;
		RefreshNow();
	}
	Appear(CreatureId != INDEX_NONE);
}


void UEvoAnimalCardWidget::Refresh()
{
	const UEvoSimulation* Simulation = GetSimulation();
	const UEvoSelectionComponent* Selection = GetSelection();
	const FEvoCreature* C = Simulation && Creature != INDEX_NONE ? Simulation->FindCreature(Creature) : nullptr;
	if (!C || !Selection)
	{
		return;
	}
	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	Portrait->ShowCreature(Creature);
	SetText(NameText, EvoNames::Of(Creature));
	SetText(WhoText, EvoTell::Who(*Simulation, *C));
	SetText(PlaceText, EvoTell::Place(*Simulation, C->Cell));
	SetText(WantText, EvoTell::Want(*Simulation, *C));
	SetText(FollowText, Selection->GetFollowedCreature() == Creature ? LOCTEXT("Unfollow", "Stop following") : LOCTEXT("Follow", "Follow"));

	// ---- Hunger and fear always, then what weighs the most of the rest (the cold when nothing does)
	const TArray<FEvoNeed> All = Simulation->GetNeeds(Creature);
	TArray<const FEvoNeed*> Told;
	for (const TCHAR* Id : { TEXT("Hunger"), TEXT("Fear") }) { if (const FEvoNeed* Need = All.FindByPredicate([Id](const FEvoNeed& N) { return N.Id == FName(Id); })) { Told.Add(Need); } }
	const FEvoNeed* Third = nullptr;
	for (const FEvoNeed& Need : All) { if (!Told.Contains(&Need) && (!Third || Need.Urgency > Third->Urgency)) { Third = &Need; } }
	if (Third) { Told.Add(Third); }
	for (int32 I = 0; I < MaxNeeds; ++I)
	{
		const UEvoGaugeRow& Row = *NeedRows[I];
		const FEvoNeed* Need = Told.IsValidIndex(I) ? Told[I] : nullptr;
		SetText(Row.NameText, Need ? Need->Label : FText::GetEmpty());
		SetText(Row.WordText, Need ? EvoTell::Urgency(Need->Urgency) : FText::GetEmpty());
		const bool bUrgent = Need && Need->Urgency >= 0.8f;
		Row.Track->SetValue(Need ? Need->Urgency : 0.f);
		Row.Track->SetFill(bUrgent ? Style.Ember : Style.Ivory);
		EvoKit::SetTone(Row.WordText, bUrgent ? EEvoTone::Ember : EEvoTone::Quiet);
	}

	SetText(KinText, EvoTell::Kin(*Simulation, *C, Kin));
	for (int32 I = 0; I < MaxKin; ++I)
	{
		SetShown(KinRows[I], Kin.IsValidIndex(I));
		if (Kin.IsValidIndex(I)) { KinRows[I]->Portrait->ShowCreature(Kin[I]); }
	}
}

void UEvoAnimalCardWidget::HandleKin(int32 Index)
{
	UEvoSelectionComponent* Selection = GetSelection();
	if (!Selection || !Kin.IsValidIndex(Index))
	{
		return;
	}
	// The camera goes to it, and stays with it if it was staying with this one.
	const int32 Relative = Kin[Index];
	if (Selection->GetFollowedCreature() != INDEX_NONE)
	{
		Selection->FollowCreature(Relative);
	}
	else
	{
		Selection->VisitCreature(Relative);
	}
}

void UEvoAnimalCardWidget::HandleMore()
{
	if (UEvoHUDWidget* Hud = GetHUD())
	{
		Hud->ShowAnimal(Creature);
	}
}

void UEvoAnimalCardWidget::HandleFollow()
{
	UEvoSelectionComponent* Selection = GetSelection();
	if (!Selection)
	{
		return;
	}
	if (Selection->GetFollowedCreature() == Creature)
	{
		Selection->StopFollowing();
	}
	else
	{
		Selection->FollowCreature(Creature);
	}
	RefreshNow();
}

#undef LOCTEXT_NAMESPACE
