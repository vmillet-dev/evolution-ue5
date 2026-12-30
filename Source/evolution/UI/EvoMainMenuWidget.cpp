// Evolution — main menu.

#include "UI/EvoMainMenuWidget.h"
#include "UI/EvoJourneySubsystem.h"
#include "UI/EvoMenuBackdrop.h"
#include "Core/EvoSettings.h"
#include "Simulation/EvoLevelDefinition.h"
#include "Save/EvoPlanetSubsystem.h"
#include "UI/EvoChallengesPageWidget.h"
#include "UI/EvoNewWorldPageWidget.h"
#include "UI/EvoOptionsPageWidget.h"
#include "UI/EvoPlanetsPageWidget.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Engine/World.h"
#include "Kismet/KismetSystemLibrary.h"

#define LOCTEXT_NAMESPACE "EvoMenu"

void UEvoMainMenuWidget::NativeConstruct()
{
	ResumeButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleResume);
	FirstButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleNewGame);
	NewGameButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleNewGame);
	ChallengesButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleChallenges);
	PlanetsButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandlePlanets);
	OptionsButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleOptions);
	OptionsPage->OnChanged.AddUniqueDynamic(this, &ThisClass::HandlePageChanged);
	QuitButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleQuit);
	PlanetsPage->SetWayBack(LOCTEXT("MenuBack", "Menu"));
	PlanetsPage->OnChanged.AddUniqueDynamic(this, &ThisClass::HandlePageChanged);
	PlanetsPage->OnGo = [this](const FEvoWayBack& Way)
	{
		UEvoJourneySubsystem* Journeys = UEvoJourneySubsystem::Get(this);
		TWeakObjectPtr<UEvoMainMenuWidget> Self = this;
		TFunction<void(const FText&)> Failed = [Self](const FText& Why) { if (Self.IsValid()) { Self->PlanetsPage->Say(Why, true); } };
		// The planet of the menu is only a picture: there is nothing to keep of it.
		if (Journeys && Way.Moment == FEvoWayBack::FirstDay)
		{
			Journeys->TravelToFirstDay(Way.Planet, EEvoMomentKind::Auto, Failed);
		}
		else if (Journeys)
		{
			Journeys->TravelTo(Way.Planet, Way.Moment, EEvoMomentKind::Auto, Failed);
		}
	};
	NewWorldPage->OnChanged.AddUniqueDynamic(this, &ThisClass::HandlePageChanged);
	ChallengesPage->OnChanged.AddUniqueDynamic(this, &ThisClass::HandlePageChanged);
	for (UEvoPageWidget* Page : TArray<UEvoPageWidget*>{ NewWorldPage, ChallengesPage }) { Page->SetWayBack(LOCTEXT("MenuBack", "Menu")); }
	// A click beside everything stays here: the planet behind would keep the keys and do nothing with them.
	SetVisibility(ESlateVisibility::Visible);
	Super::NativeConstruct();
	if (UEvoJourneySubsystem* Journeys = UEvoJourneySubsystem::Get(this); Journeys && Journeys->TakeChallenges())
	{
		ChallengesPage->Open();
	}
}

void UEvoMainMenuWidget::NativeTick(const FGeometry& Geometry, float InDeltaTime)
{
	Super::NativeTick(Geometry, InDeltaTime);
	const IEvoMenuBackdrop* Backdrop = IEvoMenuBackdrop::Get(this);
	const bool bBare = Backdrop && !Backdrop->IsDressed();
	// The planet left comes back after another one was made: the night again, until it is dressed.
	if (VeilLeft <= 0.f && bBare)
	{
		VeilLeft = 1.f;
		Veil->SetRenderOpacity(1.f);
		Veil->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	if (VeilLeft <= 0.f || bBare)
	{
		return;
	}
	VeilLeft = FMath::Max(0.f, VeilLeft - FMath::Min(InDeltaTime, 0.05f) / 0.9f);
	Veil->SetRenderOpacity(FMath::SmoothStep(0.f, 1.f, VeilLeft));
	if (VeilLeft <= 0.f) { Veil->SetVisibility(ESlateVisibility::Collapsed); }
}

void UEvoMainMenuWidget::Refresh()
{
	const UEvoPlanetSubsystem* Planets = UEvoPlanetSubsystem::Get(this);
	const FEvoPlanetEntry* Planet = Planets ? Planets->GetLast() : nullptr;
	const FEvoMomentCard* Last = Planet ? Planet->GetNewest() : nullptr;
	SetShown(ResumePart, Last != nullptr);
	SetShown(FirstPart, Last == nullptr);
	SetShown(NewPart, Last != nullptr);
	if (Last)
	{
		const UEvoLevelDefinition* Level = Cast<UEvoLevelDefinition>(Planet->Level.TryLoad());
		const FText Name = UEvoPlanetsPageWidget::NameOf(*Planets, *Planet);
		SetText(ResumeLine, Level && Level->Challenge.bEnabled ? FText::Format(LOCTEXT("ResumeChallenge", "{0}, {1}"), Name, UEvoPlanetsPageWidget::AgeOf(*Planet))
			: FText::Format(LOCTEXT("ResumePlanet", "{0}, year {1}, {2} {2}|plural(one=species,other=species)"), Name, Last->Year, Last->Species));
	}
	const int32 Worlds = UEvoProjectSettings::Get().Challenges.Num(), Kept = Planets ? Planets->GetPlanets().Num() : 0;
	SetText(ChallengesValue, FText::Format(LOCTEXT("ChallengeWorlds", "{0} {0}|plural(one=world,other=worlds)"), Worlds));
	SetText(PlanetsValue, FText::Format(LOCTEXT("PlanetsKept", "{0} kept"), Kept));
	// With none kept, those taken away can still be put back.
	SetShown(PlanetsPart, Kept > 0 || (Planets && !Planets->GetPlanets(true).IsEmpty()));
}

void UEvoMainMenuWidget::HandleResume()
{
	UEvoJourneySubsystem* Journeys = UEvoJourneySubsystem::Get(this);
	const UEvoPlanetSubsystem* Planets = UEvoPlanetSubsystem::Get(this);
	const FEvoPlanetEntry* Last = Planets ? Planets->GetLast() : nullptr;
	if (!Journeys || !Last)
	{
		return;
	}
	TWeakObjectPtr<UEvoMainMenuWidget> Self = this;
	// It cannot be read: its other moments are there, with the reason.
	Journeys->TravelTo(Last->Id, Last->GetNewest()->Number, EEvoMomentKind::Auto, [Self](const FText& Why) { if (Self.IsValid()) { Self->HandlePlanets(); Self->PlanetsPage->Say(Why, true); } });
}

void UEvoMainMenuWidget::HandleNewGame() { NewWorldPage->Open(); }
void UEvoMainMenuWidget::HandleChallenges() { ChallengesPage->Open(); }

void UEvoMainMenuWidget::HandlePlanets() { PlanetsPage->Open(); }

UEvoPageWidget* UEvoMainMenuWidget::GetPage() const
{
	for (UEvoPageWidget* Page : TArray<UEvoPageWidget*>{ PlanetsPage, OptionsPage, NewWorldPage, ChallengesPage }) { if (Page->IsOpen()) { return Page; } }
	return nullptr;
}

UEvoScreenWidget* UEvoMainMenuWidget::GetFront() const { return GetPage(); }

void UEvoMainMenuWidget::HandlePageChanged()
{
	MenuFrame->SetVisibility(GetPage() ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
}

void UEvoMainMenuWidget::HandleOptions() { OptionsPage->Open(); }

void UEvoMainMenuWidget::HandleQuit() { UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false); }

#undef LOCTEXT_NAMESPACE
