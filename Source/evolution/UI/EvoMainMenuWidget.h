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
	UFUNCTION() void HandleLanguage();
	UFUNCTION() void HandleQuit();

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> NewGameButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> ContinueButton;
	/** What the saved game is: level, minutes, living. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> ContinueInfo;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> MenuFrame;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<class UEvoNewGameWidget> NewGame;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> LanguageButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> LanguageText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> QuitButton;
};

/** In-game pause menu (Escape). */
UCLASS(Abstract)
class EVOLUTION_API UEvoPauseMenuWidget : public UEvoUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeConstruct() override;
	virtual void Refresh() override;

	UFUNCTION() void HandleResume();
	UFUNCTION() void HandleSave();
	UFUNCTION() void HandleLoad();
	UFUNCTION() void HandleRestart();
	UFUNCTION() void HandleBefore();
	UFUNCTION() void HandleMainMenu();
	UFUNCTION() void HandleAutoPause(bool bIsChecked);

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> ResumeButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> SaveButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> LoadButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> RestartButton;
	/** Back to the world kept before the last transformation of the planet (hidden without one). */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> BeforeButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> MainMenuButton;
	/** Closes the menu and leaves the world alone on screen. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> ObserveButton;
	UFUNCTION() void HandleObserve();
	UPROPERTY(meta = (BindWidget)) TObjectPtr<class UCheckBox> AutoPauseCheck;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> StatusText;
	/** Keeps the relief, the sea and the settings of this planet to start other lives on it. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> ModelButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<class UEditableTextBox> ModelName;
	UFUNCTION() void HandleModel();
};
