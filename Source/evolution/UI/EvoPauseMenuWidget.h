// Evolution — the pause (Escape): everything is frozen, the menu stands on the left.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoScreenWidget.h"
#include "EvoPauseMenuWidget.generated.h"

class UButton;
class UTextBlock;

/** What must be confirmed: another world would take the place of the one on the screen. */
UENUM()
enum class EEvoPauseQuestion : uint8
{
	None,
	Restart,
	/** The disk refuses this world: leaving loses what was played since it was last kept. */
	LeaveAnyway
};

/**
 * Over the world, grey and blurred like a photograph. Leaving keeps the world first; what replaces it is asked for, with words that only promise what is
 * true. The engine is paused meanwhile (AEvoPlayerController::TogglePauseMenu).
 */
UCLASS(Abstract)
class EVOLUTION_API UEvoPauseMenuWidget : public UEvoScreenWidget
{
	GENERATED_BODY()

public:
	/** On the menu, or straight on a question asked elsewhere (the book): leaving it closes everything then. */
	void Open(EEvoPauseQuestion Question = EEvoPauseQuestion::None);
	/** Escape: leaves the question for the menu. False: there is nothing to go back to, the menu closes. */
	bool GoBack();
	EEvoPauseQuestion GetQuestion() const { return Question; }
	class UEvoPlanetsPageWidget* GetPlanetsPage() const { return PlanetsPage; }
	/** Asked for from elsewhere (the collection): its way back leads there. 0: the one being played. */
	void ShowPlanets(uint32 Planet);

protected:
	virtual void NativeConstruct() override;
	virtual void Refresh() override;
	virtual UEvoScreenWidget* GetFront() const override;
	virtual UWidget* GetFirstFocus() const override;

	UFUNCTION() void HandleResume();
	UFUNCTION() void HandleSave();
	UFUNCTION() void HandlePlanets();
	UFUNCTION() void HandleRestart() { Ask(EEvoPauseQuestion::Restart); }
	UFUNCTION() void HandleObserve();
	UFUNCTION() void HandleOptions();
	UFUNCTION() void HandleMainMenu();
	UFUNCTION() void HandleConfirm();
	UFUNCTION() void HandleStay();
	void Ask(EEvoPauseQuestion InQuestion);
	/** A short answer above the last save; a failure in ember. */
	void Say(const FText& Text, bool bFailed = false);

	// ---------------------------------------------------------------- The menu

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> Column;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> ResumeButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> SaveButton;
	/** Every planet kept, and the moments of this one. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> PlanetsButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> PlanetsValue;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<class UEvoPlanetsPageWidget> PlanetsPage;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> RestartButton;
	/** Closes the menu and leaves the world alone on screen. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> ObserveButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> ObserveKey;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> OptionsButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<class UEvoOptionsPageWidget> OptionsPage;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> MainMenuButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> StatusText;
	/** When the world was last kept, and that leaving keeps it. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> KeptText;

	// ---------------------------------------------------------------- The question

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> QuestionPart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> QuestionTitle;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> QuestionText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> StayButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> ConfirmButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> ConfirmText;

private:
	EEvoPauseQuestion Question = EEvoPauseQuestion::None;
	/** Asked from elsewhere: there is no menu behind it. */
	bool bAlone = false;
	/** The piece of the menu that led to the question. */
	TWeakPtr<SWidget> Asker;
};
