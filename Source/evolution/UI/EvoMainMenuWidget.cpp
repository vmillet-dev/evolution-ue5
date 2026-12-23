// Evolution — main menu.

#include "UI/EvoMainMenuWidget.h"
#include "Core/EvoGameInstance.h"
#include "Objectives/EvoLevelDefinition.h"
#include "Save/EvoPlanetSubsystem.h"
#include "UI/EvoNewGameWidget.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"

#define LOCTEXT_NAMESPACE "EvoUI"

void UEvoMainMenuWidget::NativeConstruct()
{
	NewGameButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleNewGame);
	ContinueButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleContinue);
	LanguageButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleLanguage);
	QuitButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleQuit);
	NewGame->OnClosed.BindWeakLambda(this, [this]() { MenuFrame->SetVisibility(ESlateVisibility::SelfHitTestInvisible); });
	Super::NativeConstruct();
}

void UEvoMainMenuWidget::Refresh()
{
	const UGameInstance* GameInstance = GetGameInstance();
	const UEvoPlanetSubsystem* Planets = GameInstance ? GameInstance->GetSubsystem<UEvoPlanetSubsystem>() : nullptr;
	const FEvoPlanetEntry* Planet = Planets ? Planets->GetLast() : nullptr;
	const FEvoMomentCard* Last = Planet ? Planet->GetNewest() : nullptr;
	ContinueButton->SetIsEnabled(Last != nullptr);
	if (Last)
	{
		SetText(ContinueInfo, FText::Format(LOCTEXT("ContinueInfo", "{0} · {1} min · {2} {2}|plural(one=species,other=species), {3} animals"), Planets->GetName(*Planet), FMath::RoundToInt(Last->Seconds / 60.f), Last->Species, FText::AsNumber(Last->Individuals)));
	}
	ContinueInfo->SetVisibility(Last ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);

	const UEvoGameInstance* EvoInstance = Cast<UEvoGameInstance>(GameInstance);
	const bool bFrench = EvoInstance && EvoInstance->GetLanguage() == TEXT("fr");
	SetText(LanguageText, bFrench ? FText::FromString(TEXT("Langue : Fran\u00E7ais")) : FText::FromString(TEXT("Language: English")));
}

void UEvoMainMenuWidget::HandleNewGame()
{
	MenuFrame->SetVisibility(ESlateVisibility::Collapsed);
	NewGame->Open();
}

void UEvoMainMenuWidget::HandleContinue()
{
	if (UEvoGameInstance* GameInstance = Cast<UEvoGameInstance>(GetGameInstance()))
	{
		GameInstance->ContinueGame();
	}
}

void UEvoMainMenuWidget::HandleLanguage()
{
	if (UEvoGameInstance* GameInstance = Cast<UEvoGameInstance>(GetGameInstance()))
	{
		GameInstance->SetLanguage(GameInstance->GetLanguage() == TEXT("fr") ? TEXT("en") : TEXT("fr"));
	}
	Refresh();
}

void UEvoMainMenuWidget::HandleQuit()
{
	if (UEvoGameInstance* GameInstance = Cast<UEvoGameInstance>(GetGameInstance()))
	{
		GameInstance->QuitGame();
	}
}

#undef LOCTEXT_NAMESPACE
