// Evolution — a page of the interface: the whole screen, over the world out of focus.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoUserWidget.h"
#include "EvoPageWidget.generated.h"

class UButton;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FEvoPageChanged);

/**
 * Base of the sheets, of the book, of the great moments. While one is open the two edges of the HUD give it the screen and the planet does not
 * answer (UEvoHUDWidget). Time goes on behind: a sheet tells what is happening now.
 */
UCLASS(Abstract)
class EVOLUTION_API UEvoPageWidget : public UEvoUserWidget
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
	/** Announcements wait until it is closed: it is one itself. */
	virtual bool HoldsNews() const { return false; }

	/** A colour whose strength changes from top to bottom (X: place from 0 to 1, Y: strength), to stretch over a picture. bAcross: from left to right. */
	static class UTexture2D* MakeFade(const FLinearColor& Colour, TConstArrayView<FVector2f> Stops, bool bAcross = false);
	/** A soft light: this strength in the middle, that one at the edge of the disc and beyond. */
	static class UTexture2D* MakeGlow(const FLinearColor& Colour, float Middle, float Edge);
	/** The opposite, over the whole screen: nothing in the middle of an ellipse, this strength at its edge and beyond (centre and half axes in shares of the screen). */
	static class UTexture2D* MakeVeil(const FLinearColor& Colour, const FVector2f& Centre, const FVector2f& Half, float Strength);

	/** Escape, before the page itself closes: true when something in it was closed instead. */
	virtual bool GoBack() { return false; }

	/** Everything the page says, for the checks: the texts on screen, in the order of the tree. */
	FString Read() const;

	/** Opened or closed. */
	UPROPERTY(BlueprintAssignable, Category = "Page")
	FEvoPageChanged OnChanged;

protected:
	virtual void NativeConstruct() override;
	/** In the menus nobody else hears Escape. */
	virtual FReply NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
	bool IsInMenu() const { return GetEvoController() == nullptr; }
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
};
