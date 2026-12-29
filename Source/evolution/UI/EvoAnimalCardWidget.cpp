// Evolution — card of an animal.

#include "UI/EvoAnimalCardWidget.h"
#include "UI/EvoHUDWidget.h"
#include "Narrative/EvoNames.h"
#include "UI/EvoPortraitDisc.h"
#include "Narrative/EvoTell.h"
#include "UI/EvoTrack.h"
#include "UI/EvoUIStyle.h"
#include "Game/EvoPlayerController.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"

#define LOCTEXT_NAMESPACE "EvoFind"

void UEvoAnimalCardWidget::NativeConstruct()
{
	auto Named = [this](const TCHAR* Name, int32 Index) { return GetWidgetFromName(*FString::Printf(TEXT("%s%d"), Name, Index)); };
	for (int32 I = 0; I < MaxNeeds; ++I)
	{
		NeedNames[I] = Cast<UTextBlock>(Named(TEXT("Need"), I));
		NeedGauges[I] = Cast<UEvoTrack>(Named(TEXT("NeedGauge"), I));
		NeedWords[I] = Cast<UTextBlock>(Named(TEXT("NeedWord"), I));
	}
	for (int32 I = 0; I < MaxKin; ++I)
	{
		KinButtons[I] = Cast<UButton>(Named(TEXT("Kin"), I));
		KinPortraits[I] = Cast<UEvoPortraitDisc>(Named(TEXT("KinPortrait"), I));
	}
	if (KinButtons[0]) { KinButtons[0]->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleKin0); }
	if (KinButtons[1]) { KinButtons[1]->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleKin1); }
	if (KinButtons[2]) { KinButtons[2]->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleKin2); }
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

FText UEvoAnimalCardWidget::GetWho() const { return NameText->GetText(); }

void UEvoAnimalCardWidget::Refresh()
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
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
		if (!NeedNames[I] || !NeedGauges[I] || !NeedWords[I]) { continue; }
		const FEvoNeed* Need = Told.IsValidIndex(I) ? Told[I] : nullptr;
		SetText(NeedNames[I], Need ? Need->Label : FText::GetEmpty());
		SetText(NeedWords[I], Need ? EvoTell::Urgency(Need->Urgency) : FText::GetEmpty());
		const bool bUrgent = Need && Need->Urgency >= 0.8f;
		NeedGauges[I]->SetValue(Need ? Need->Urgency : 0.f);
		NeedGauges[I]->SetFill(bUrgent ? Style.Ember : Style.Ivory);
		NeedWords[I]->SetColorAndOpacity(FSlateColor(bUrgent ? Style.Ember : Style.Quiet));
	}

	SetText(KinText, EvoTell::Kin(*Simulation, *C, Kin));
	for (int32 I = 0; I < MaxKin; ++I)
	{
		if (!KinButtons[I] || !KinPortraits[I]) { continue; }
		KinButtons[I]->SetVisibility(Kin.IsValidIndex(I) ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		if (Kin.IsValidIndex(I)) { KinPortraits[I]->ShowCreature(Kin[I]); }
	}
}

void UEvoAnimalCardWidget::Meet(int32 Index)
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
