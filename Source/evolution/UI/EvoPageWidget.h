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

	/** Escape, before the page itself closes: true when something in it was closed instead. */
	virtual bool GoBack() { return false; }

	/** Everything the page says, for the checks: the texts on screen, in the order of the tree. */
	FString Read() const;

	/** Opened or closed. */
	UPROPERTY(BlueprintAssignable, Category = "Page")
	FEvoPageChanged OnChanged;

protected:
	virtual void NativeConstruct() override;
	virtual void OnOpened() {}
	virtual void OnClosed() {}

	/** Widget of the tree called Name followed by a number ("Need0"). */
	template <typename T> T* Named(const TCHAR* Name, int32 Index) const { return Cast<T>(GetWidgetFromName(*FString::Printf(TEXT("%s%d"), Name, Index))); }
	template <typename T> T* Named(const TCHAR* Name) const { return Cast<T>(GetWidgetFromName(Name)); }
	static void SetShown(UWidget* Widget, bool bShown);

	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UButton> CloseButton;

private:
	bool bOpen = false;
};
