// Evolution — a screen that can be walked through without a mouse.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoUserWidget.h"
#include "UI/Kit/EvoStyled.h"
#include "EvoScreenWidget.generated.h"

/**
 * Base of the menus and of the pages. The arrows, Tab or a gamepad go from piece to piece (navigation of Slate), Return or the lower button of the gamepad presses, Escape or
 * its right button goes back. A screen opens on its Desired Focus Widget, otherwise on the first piece that can have the keys, and gives them back when it closes.
 * In the designer, Is Focusable says which buttons can have the keys: those of the menus and of the pages. Those of the HUD leave them to the planet.
 */
UCLASS(Abstract)
class EVOLUTION_API UEvoScreenWidget : public UEvoUserWidget
{
	GENERATED_BODY()

public:
	UEvoScreenWidget(const FObjectInitializer& Initializer);

	/** The keys go to this screen, or to the one open over it: to that piece, otherwise to the last one that had them, otherwise to the first. */
	void TakeFocus(bool bWalking = EvoKit::IsWalking(), const TWeakPtr<SWidget>& Piece = {});
	/** Are the keys in this screen? */
	bool HasFocusInside() const { return HasKeyboardFocus() || HasFocusedDescendants(); }
	const TWeakPtr<SWidget>& GetLastFocus() const { return LastFocus; }

	/** The keys go back to the planet: the shortcuts of the game. */
	static void FreeFocus();

	virtual FReply NativeOnFocusReceived(const FGeometry& Geometry, const FFocusEvent& Event) override;
	virtual void NativeOnFocusChanging(const FWeakWidgetPath& Before, const FWidgetPath& Now, const FFocusEvent& Event) override;

protected:
	virtual void NativeOnInitialized() override;
	virtual FReply NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

	/** The screen open over this one: it has the keys. */
	virtual UEvoScreenWidget* GetFront() const { return nullptr; }
	/** The piece it opens on, or a row that holds it. */
	virtual UWidget* GetFirstFocus() const { return GetDesiredFocusWidget(); }
	/** It opens again: where the player was the last time no longer matters. */
	void ForgetFocus() { LastFocus.Reset(); }

private:
	TSharedPtr<SWidget> FindFocus() const;
	/** In that piece, the first one that can have the keys, if it is on the screen. */
	TSharedPtr<SWidget> FindIn(const TSharedPtr<SWidget>& Piece) const;

	TWeakPtr<SWidget> LastFocus;
};
