// Evolution — main menu.

#include "UI/EvoMainMenuWidget.h"
#include "Core/EvoGameInstance.h"
#include "Core/EvoGameMode.h"
#include "Core/EvoSettings.h"
#include "Objectives/EvoLevelDefinition.h"
#include "Save/EvoPlanetSubsystem.h"
#include "UI/EvoNewGameWidget.h"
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
	LanguageButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleLanguage);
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
	NewGame->OnClosed.BindWeakLambda(this, [this]() { MenuFrame->SetVisibility(ESlateVisibility::SelfHitTestInvisible); });
	Super::NativeConstruct();
}

void UEvoMainMenuWidget::NativeTick(const FGeometry& Geometry, float InDeltaTime)
{
	Super::NativeTick(Geometry, InDeltaTime);
	const AEvoMenuGameMode* Mode = GetWorld()->GetAuthGameMode<AEvoMenuGameMode>();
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
	SetText(LanguageText, Game && Game->GetLanguage() == TEXT("fr") ? FText::AsCultureInvariant(TEXT("Fran\u00E7ais")) : FText::AsCultureInvariant(TEXT("English")));
	SetText(TextSizeValue, Game && Game->bLargeText ? LOCTEXT("Large", "large") : LOCTEXT("NormalSize", "normal"));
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

void UEvoMainMenuWidget::HandleNewGame()
{
	MenuFrame->SetVisibility(ESlateVisibility::Collapsed);
	NewGame->Open();
}

void UEvoMainMenuWidget::HandleChallenges()
{
	HandleNewGame();
	const TArray<TSoftObjectPtr<UEvoLevelDefinition>>& All = UEvoProjectSettings::Get().Challenges;
	if (!All.IsEmpty()) { NewGame->Choose(All[0].GetAssetName()); }
}

void UEvoMainMenuWidget::HandlePlanets() { PlanetsPage->Open(); }
void UEvoMainMenuWidget::HandlePageChanged() { MenuFrame->SetVisibility(PlanetsPage->IsOpen() ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible); }

void UEvoMainMenuWidget::HandleLanguage()
{
	if (UEvoGameInstance* Game = GetGameInstance<UEvoGameInstance>()) { Game->SetLanguage(Game->GetLanguage() == TEXT("fr") ? TEXT("en") : TEXT("fr")); }
	Refresh();
}

void UEvoMainMenuWidget::HandleQuit() { if (UEvoGameInstance* Game = GetGameInstance<UEvoGameInstance>()) { Game->QuitGame(); } }

#undef LOCTEXT_NAMESPACE
