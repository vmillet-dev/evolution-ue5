// Evolution — one tab of the book of the planet.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoUserWidget.h"
#include "EvoBookViewWidget.generated.h"

/**
 * What a tab of the book must answer. The book (UEvoBookWidget) shows one view at a time and refreshes it itself: a page is whole as soon as it is asked for.
 */
UCLASS(Abstract)
class EVOLUTION_API UEvoBookViewWidget : public UEvoUserWidget
{
	GENERATED_BODY()

public:
	/** What it is looking at: node of the tree, event of the chronicle... (INDEX_NONE: nothing in particular). */
	virtual int32 GetEntry() const { return INDEX_NONE; }
	virtual void ShowEntry(int32 Entry) {}
	/** The book opens on it, or leaves it. */
	virtual void OnEntered() {}
	virtual void OnLeft() {}
	/** Escape: something of its own closes first. */
	virtual bool GoBack() { return false; }
	/** Said at the top right of the book. */
	virtual FText GetSummary() const { return FText::GetEmpty(); }
	/** Where an announcement may pass: from the left (beyond the screen: in the middle), and from the top. */
	virtual FVector2D GetBannerPlace() const { return FVector2D(10000., 104.); }
	/** Orders of its buttons, by name (also for the checks). */
	virtual void RunAction(FName Command, int32 Value) {}
};
