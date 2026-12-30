// Evolution — the pages over the world: which one is open, and the way back from one to the other.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoPageWidget.h"
#include "EvoPagesWidget.generated.h"

class UCanvasPanel;

/**
 * One page at a time. A page is made the first time it is needed, then kept until the player leaves the planet: the game starts without building screens nobody
 * has asked for. A new page only has to be named in Classes.
 */
UCLASS(Abstract)
class EVOLUTION_API UEvoPagesWidget : public UEvoUserWidget
{
	GENERATED_BODY()

public:
	/** The page of that class, made now if nobody needed it before. Null: Classes does not name it, and the log says so. */
	template <typename T> T* Make() { return Cast<T>(MakePage(T::StaticClass())); }
	/** Null: nobody needed it yet. */
	template <typename T> T* Find() const { return Cast<T>(FindPage(T::StaticClass())); }
	/** Null: the world is alone on the screen. */
	UEvoPageWidget* GetOpen() const;
	bool Holds(const UEvoPageWidget* Page) const { return Made.Contains(Page); }

	/** Puts a page on the screen; the one that led to it is kept on the way back. False: there is no such page, the screen stays as it is. */
	bool Open(UEvoPageWidget* Page, int32 Subject);
	/** Closes the page and forgets the way back: the world again. */
	void CloseAll();
	/** One step back: something in the page, the page that led to it, or the world. False: no page was open. bWholePage: even if something in it could close first. */
	bool StepBack(bool bWholePage);
	/** Name of the page before, or the planet. */
	FText GetBackName() const;
	bool HasWayBack() const { return !Trail.IsEmpty(); }

	/** A page is about to take the screen: what else is open gives way. */
	FSimpleDelegate OnOpening;
	/** A page opened or closed. */
	FSimpleDelegate OnChanged;

	virtual bool CoversPoint(const FVector2D& ScreenPoint) const override;
	virtual bool ReadTip(const FVector2D& ScreenPoint, FEvoTip& OutTip, FGeometry& OutAnchor) const override;

protected:
#if WITH_EDITOR
	virtual void ValidateCompiledDefaults(class IWidgetCompilerLog& CompileLog) const override;
#endif
	/** Every page the player can meet over the world. */
	UPROPERTY(EditDefaultsOnly, Category = "Pages") TArray<TSubclassOf<UEvoPageWidget>> Classes;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UCanvasPanel> Screen;

private:
	UEvoPageWidget* FindPage(const UClass* Class) const;
	UEvoPageWidget* MakePage(const UClass* Class);
	UFUNCTION() void HandleChanged() { OnChanged.ExecuteIfBound(); }

	UPROPERTY(Transient) TArray<TObjectPtr<UEvoPageWidget>> Made;
	/** The pages that led to the one open, the first one first. */
	struct FStep { TWeakObjectPtr<UEvoPageWidget> Page; int32 Subject = INDEX_NONE; /** Its piece that had the keys. */ TWeakPtr<SWidget> Focus; };
	TArray<FStep> Trail;
};
