// Evolution — the thread of the news, on the right: a few cards, and one line under them.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoUserWidget.h"
#include "EvoNewsThreadWidget.generated.h"

class UButton;
class UEvoPortraitDisc;
class UImage;
class UTextBlock;
struct FEvoNews;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FEvoNewsPicked, int32, NewsId);

/** One news: who, what, one more line. A click leads to the place. */
UCLASS(Abstract)
class EVOLUTION_API UEvoNewsCardWidget : public UEvoUserWidget
{
	GENERATED_BODY()

public:
	/** Null: this place of the thread is free. */
	void Tell(const FEvoNews* News);
	int32 GetNews() const { return NewsId; }

	UPROPERTY(BlueprintAssignable, Category = "Evolution|UI")
	FEvoNewsPicked OnPicked;

protected:
	virtual void NativeConstruct() override;
	UFUNCTION() void HandleClicked() { OnPicked.Broadcast(NewsId); }

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> Button;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoPortraitDisc> Portrait;
	/** Without a species. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> SignPart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> Sign;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> TitleText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> LineText;
	/** There is somewhere to go. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> Chevron;

private:
	int32 NewsId = INDEX_NONE;
};

/**
 * What happened over the last minutes, the newest first (UEvoNewsSubsystem). Under the cards a line for what is minor, or how many were born over the last
 * minute. The HUD hides it behind a dialog, and while a tool speaks of the whole planet at the same place: its cards wait.
 */
UCLASS(Abstract)
class EVOLUTION_API UEvoNewsThreadWidget : public UEvoUserWidget
{
	GENERATED_BODY()

public:
	/**
	 * Room: pixels down to the piece below. Only the cards that fit stand there, the newest first; the others wait behind. Folded: the player has something
	 * in hand and needs the place, a line says how many news wait.
	 */
	void Show(bool bShown, bool bInFolded, float Room);
	bool IsFolded() const { return bFolded; }
	const TArray<TObjectPtr<UEvoNewsCardWidget>>& GetCards() const { return Cards; }
	FText GetLine() const;
	/** Of its cards, as the designer made them: known before the first one is shown. */
	double GetWidth() const;

	virtual bool CoversPoint(const FVector2D& ScreenPoint) const override;
	virtual bool ReadTip(const FVector2D& ScreenPoint, FEvoTip& OutTip, FGeometry& OutAnchor) const override;

	/** A card or the line clicked. */
	UPROPERTY(BlueprintAssignable, Category = "Evolution|UI")
	FEvoNewsPicked OnPicked;
	/** What the line stands for when it is not a news of its own. */
	static constexpr int32 Births = -1;
	static constexpr int32 Folded = -2;

protected:
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& Geometry, float InDeltaTime) override;
	virtual void Refresh() override;
	UFUNCTION() void HandleCard(int32 NewsId) { OnPicked.Broadcast(NewsId); }
	UFUNCTION() void HandleLine() { OnPicked.Broadcast(LineNews); }

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> LinePart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> LineButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> LineText;

private:
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoNewsCardWidget>> Cards;
	float Height = 0.f;
	bool bFolded = false;
	int32 LineNews = INDEX_NONE;
	int32 Serial = INDEX_NONE;
};
