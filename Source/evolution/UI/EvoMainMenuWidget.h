// Evolution — main menu.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoUserWidget.h"
#include "EvoMainMenuWidget.generated.h"

class UButton;
class UTextBlock;

UCLASS(Abstract)
class EVOLUTION_API UEvoMainMenuWidget : public UEvoUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeConstruct() override;
	virtual void Refresh() override;

	UFUNCTION() void HandleNewGame();
	UFUNCTION() void HandleContinue();
	UFUNCTION() void HandlePlanets();
	UFUNCTION() void HandlePageChanged();
	UFUNCTION() void HandleLanguage();
	UFUNCTION() void HandleQuit();

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> NewGameButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> ContinueButton;
	/** What the saved game is: level, minutes, living. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> ContinueInfo;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> PlanetsButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<class UEvoPlanetsPageWidget> PlanetsPage;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> MenuFrame;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<class UEvoNewGameWidget> NewGame;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> LanguageButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> LanguageText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> QuitButton;
};
