// Evolution — main menu.

#include "UI/EvoMainMenuWidget.h"
#include "Core/EvoGameInstance.h"
#include "Core/EvoGameMode.h"
#include "Core/EvoSettings.h"
#include "Objectives/EvoLevelDefinition.h"
#include "Save/EvoPlanetSubsystem.h"
#include "UI/EvoChallengesPageWidget.h"
#include "UI/EvoNewWorldPageWidget.h"
#include "UI/EvoOptionsPageWidget.h"
#include "UI/EvoPlanetsPageWidget.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Engine/World.h"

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
		UEvoGameInstance* Game = GetGameInstance<UEvoGameInstance>();
		TWeakObjectPtr<UEvoMainMenuWidget> Self = this;
		TFunction<void(const FText&)> Failed = [Self](const FText& Why) { if (Self.IsValid()) { Self->PlanetsPage->Say(Why, true); } };
		// The planet of the menu is only a picture: there is nothing to keep of it.
		if (Game && Way.Moment == FEvoWayBack::FirstDay) { Game->TravelToFirstDay(Way.Planet, EEvoMomentKind::Auto, Failed); }
		else if (Game) { Game->TravelTo(Way.Planet, Way.Moment, EEvoMomentKind::Auto, Failed); }
	};
	NewWorldPage->OnChanged.AddUniqueDynamic(this, &ThisClass::HandlePageChanged);
	ChallengesPage->OnChanged.AddUniqueDynamic(this, &ThisClass::HandlePageChanged);
	for (UEvoPageWidget* Page : TArray<UEvoPageWidget*>{ NewWorldPage, ChallengesPage }) { Page->SetWayBack(LOCTEXT("MenuBack", "Menu")); }
	Super::NativeConstruct();
	if (UEvoGameInstance* Game = GetGameInstance<UEvoGameInstance>(); Game && Game->TakePosters()) { ChallengesPage->Open(); }
}

void UEvoMainMenuWidget::NativeTick(const FGeometry& Geometry, float InDeltaTime)
{
	Super::NativeTick(Geometry, InDeltaTime);
	// A click beside everything gives the keyboard to the planet, which does nothing with it: Escape would be lost.
	if (UEvoPageWidget* Page = GetPage(); Page && !HasKeyboardFocus() && !HasFocusedDescendants() && !Page->HasKeyboardFocus() && !Page->HasFocusedDescendants()) { Page->SetKeyboardFocus(); }
	const AEvoMenuGameMode* Mode = GetWorld()->GetAuthGameMode<AEvoMenuGameMode>();
	// The planet left comes back after another one was made: the night again, until it is dressed.
	if (VeilLeft <= 0.f && Mode && !Mode->IsDressed()) { VeilLeft = 1.f; Veil->SetRenderOpacity(1.f); Veil->SetVisibility(ESlateVisibility::HitTestInvisible); }
	if (VeilLeft <= 0.f || (Mode && !Mode->IsDressed())) { return; }
	VeilLeft = FMath::Max(0.f, VeilLeft - FMath::Min(InDeltaTime, 0.05f) / 0.9f);
	Veil->SetRenderOpacity(FMath::SmoothStep(0.f, 1.f, VeilLeft));
	if (VeilLeft <= 0.f) { Veil->SetVisibility(ESlateVisibility::Collapsed); }
}

void UEvoMainMenuWidget::Refresh()
{
	const UEvoGameInstance* Game = GetGameInstance<UEvoGameInstance>();
	const UEvoPlanetSubsystem* Planets = Game ? Game->GetSubsystem<UEvoPlanetSubsystem>() : nullptr;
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
	UEvoGameInstance* Game = GetGameInstance<UEvoGameInstance>();
	const UEvoPlanetSubsystem* Planets = Game ? Game->GetSubsystem<UEvoPlanetSubsystem>() : nullptr;
	const FEvoPlanetEntry* Last = Planets ? Planets->GetLast() : nullptr;
	if (!Last) { return; }
	TWeakObjectPtr<UEvoMainMenuWidget> Self = this;
	// It cannot be read: its other moments are there, with the reason.
	Game->TravelTo(Last->Id, Last->GetNewest()->Number, EEvoMomentKind::Auto, [Self](const FText& Why) { if (Self.IsValid()) { Self->HandlePlanets(); Self->PlanetsPage->Say(Why, true); } });
}

void UEvoMainMenuWidget::HandleNewGame() { NewWorldPage->Open(); }
void UEvoMainMenuWidget::HandleChallenges() { ChallengesPage->Open(); }

void UEvoMainMenuWidget::HandlePlanets() { PlanetsPage->Open(); }
UEvoPageWidget* UEvoMainMenuWidget::GetPage() const
{
	for (UEvoPageWidget* Page : TArray<UEvoPageWidget*>{ PlanetsPage, OptionsPage, NewWorldPage, ChallengesPage }) { if (Page->IsOpen()) { return Page; } }
	return nullptr;
}

void UEvoMainMenuWidget::HandlePageChanged()
{
	MenuFrame->SetVisibility(GetPage() ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
}

void UEvoMainMenuWidget::HandleOptions() { OptionsPage->Open(); }

void UEvoMainMenuWidget::HandleQuit() { if (UEvoGameInstance* Game = GetGameInstance<UEvoGameInstance>()) { Game->QuitGame(); } }

#undef LOCTEXT_NAMESPACE
