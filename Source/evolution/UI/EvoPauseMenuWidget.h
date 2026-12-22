// Evolution — the pause (Escape): everything is frozen, the menu stands on the left.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoUserWidget.h"
#include "EvoPauseMenuWidget.generated.h"

class UButton;
class UTextBlock;

/** What must be confirmed: another world would take the place of the one on the screen. */
UENUM()
enum class EEvoPauseQuestion : uint8
{
	None,
	Restart,
	LastSave,
	WorldBefore
};

/**
 * Over the world, grey and blurred like a photograph. Leaving keeps the world first; what replaces it is asked for, with words that only promise what is
 * true. The engine is paused meanwhile (AEvoPlayerController::TogglePauseMenu).
 */
UCLASS(Abstract)
class EVOLUTION_API UEvoPauseMenuWidget : public UEvoUserWidget
{
	GENERATED_BODY()

public:
	/** On the menu, or straight on a question asked elsewhere (the book): leaving it closes everything then. */
	void Open(EEvoPauseQuestion Question = EEvoPauseQuestion::None);
	/** Escape: leaves the question for the menu. False: there is nothing to go back to, the menu closes. */
	bool GoBack();
	EEvoPauseQuestion GetQuestion() const { return Question; }

protected:
	virtual void NativeConstruct() override;
	virtual void Refresh() override;

	UFUNCTION() void HandleResume();
	UFUNCTION() void HandleSave();
	UFUNCTION() void HandleLoad() { Ask(EEvoPauseQuestion::LastSave); }
	UFUNCTION() void HandleBefore() { Ask(EEvoPauseQuestion::WorldBefore); }
	UFUNCTION() void HandleRestart() { Ask(EEvoPauseQuestion::Restart); }
	UFUNCTION() void HandleObserve();
	UFUNCTION() void HandleAutoPause();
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
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> LoadPart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> LoadButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> LoadValue;
	/** Back to the world kept before the last transformation of the planet, or the last restart (hidden without one). */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> BeforePart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> BeforeButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> BeforeValue;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> RestartButton;
	/** Closes the menu and leaves the world alone on screen. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> ObserveButton;
	/** Until there is a page for the options (TextSizeButton answers in the base class). */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> TextSizeValue;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> AutoPauseButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> AutoPauseValue;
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
};
