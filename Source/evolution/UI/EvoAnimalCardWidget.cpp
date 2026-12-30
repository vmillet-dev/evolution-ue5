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
#include "Game/EvoPlayerController.h"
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
	const AEvoPlayerController* Controller = GetEvoController();
	const FEvoCreature* C = Simulation && Creature != INDEX_NONE ? Simulation->FindCreature(Creature) : nullptr;
	if (!C || !Controller) { return; }
	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	Portrait->ShowCreature(Creature);
	SetText(NameText, EvoNames::Of(Creature));
	SetText(WhoText, EvoTell::Who(*Simulation, *C));
	SetText(PlaceText, EvoTell::Place(*Simulation, C->Cell));
	SetText(WantText, EvoTell::Want(*Simulation, *C));
	SetText(FollowText, Controller->GetFollowedCreature() == Creature ? LOCTEXT("Unfollow", "Stop following") : LOCTEXT("Follow", "Follow"));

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
	AEvoPlayerController* Controller = GetEvoController();
	if (!Controller || !Kin.IsValidIndex(Index)) { return; }
	// The camera goes to it, and stays with it if it was staying with this one.
	const int32 Relative = Kin[Index];
	if (Controller->GetFollowedCreature() != INDEX_NONE) { Controller->FollowCreature(Relative); }
	else { Controller->VisitCreature(Relative); }
}

void UEvoAnimalCardWidget::HandleMore()
{
	const AEvoPlayerController* Controller = GetEvoController();
	if (Controller && Controller->GetHUDWidget()) { Controller->GetHUDWidget()->ShowAnimal(Creature); }
}

void UEvoAnimalCardWidget::HandleFollow()
{
	AEvoPlayerController* Controller = GetEvoController();
	if (!Controller) { return; }
	if (Controller->GetFollowedCreature() == Creature) { Controller->StopFollowing(); }
	else { Controller->FollowCreature(Creature); }
	RefreshNow();
}

#undef LOCTEXT_NAMESPACE
