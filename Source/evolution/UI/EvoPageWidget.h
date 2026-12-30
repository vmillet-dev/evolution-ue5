// Evolution — a page of the interface: the whole screen, over the world out of focus.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoScreenWidget.h"
#include "EvoPageWidget.generated.h"

class UButton;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FEvoPageChanged);

/**
 * Base of the sheets, of the book, of the great moments. While one is open the two edges of the HUD give it the screen and the planet does not
 * answer (UEvoHUDWidget). Time goes on behind: a sheet tells what is happening now.
 */
UCLASS(Abstract)
class EVOLUTION_API UEvoPageWidget : public UEvoScreenWidget
{
	GENERATED_BODY()

public:
	void Open();
	UFUNCTION() void Close();
	bool IsOpen() const { return bOpen; }

	/** In a menu, nobody else knows it: "Menu", "Pause". */
	virtual void SetWayBack(const FText& Name);

	/** Who the page is about, and the page about someone (the HUD goes back from a page to the one before). */
	virtual int32 GetSubject() const { return INDEX_NONE; }
	virtual void ShowSubject(int32 Subject) { Open(); }
	/** Its name on the way back of the page it leads to. */
	virtual FText GetPageName() const { return FText::GetEmpty(); }

	/** Where an announcement may pass over the page: beside its way back. */
	virtual float GetBannerLeft() const { return BackButton ? 236.f : 24.f; }
	virtual float GetBannerTop() const { return 24.f; }
	/** The planet stands whole behind the page: how far the camera goes back, and how high the planet stands. */
	virtual bool ReadWholeView(float& OutAltitude, float& OutLift) const { return false; }
	/** Announcements wait until it is closed: it is one itself. */
	virtual bool HoldsNews() const { return false; }

	/** Escape, before the page itself closes: true when something in it was closed instead. */
	virtual bool GoBack() { return false; }

	/** Read in numbers rather than in words, by the pages that offer both: kept from one planet to the next (UEvoReadingHabits). */
	bool HasNumbers() const { return bNumbers; }

	/** Opened or closed. */
	UPROPERTY(BlueprintAssignable, Category = "Page")
	FEvoPageChanged OnChanged;

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	void KeepNumbers(bool bInNumbers);
	virtual FReply NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
	/** Before the game: no planet is played, nobody else hears Escape. */
	bool IsInMenu() const { return GetEvoController() == nullptr; }
	/** The menu it opens in: the main one, or the pause. Null: it stands over the world. */
	UEvoScreenWidget* GetMenu() const { return GetTypedOuter<UEvoScreenWidget>(); }
	virtual void OnOpened() {}
	virtual void OnClosed() {}

	/** Closes everything: back to the world. */
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UButton> CloseButton;
	/** One step back: the page before, or the planet. */
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UButton> BackButton;
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<class UTextBlock> BackText;

	/** What a panel anchored on the right leaves to the rest, in pixels of the page. */
	static float GetRoom(const FGeometry& Geometry, float Panel, float Margin) { return FMath::Max(260.f, float(Geometry.GetLocalSize().X) - Panel - Margin); }
	/** Stands an animal in the middle of that room, its feet at the same height whatever its size. */
	static void PlaceFigure(class UEvoFigure& Figure, float Room, float MaxRoom, float Ground, float Top);

private:
	UFUNCTION() void HandleClose();
	UFUNCTION() void HandleBack();
	bool bOpen = false;

protected:
	/** See HasNumbers. */
	bool bNumbers = false;
};
