// Evolution — the challenges: a poster each, what it asks, the record to beat.

#pragma once

#include "CoreMinimal.h"
#include "Save/EvoRecords.h"
#include "UI/EvoPageWidget.h"
#include "UI/Kit/EvoButton.h"
#include "EvoChallengesPageWidget.generated.h"

class UEvoFactRow;
class UEvoGlobeDisc;
class UEvoLevelDefinition;
class UEvoPlanetPreview;
class UButton;
class UImage;
class UPanelWidget;
class UTextBlock;
class UTexture2D;

/** One of them. Everything it says comes from its asset, its records and the planets kept. */
UCLASS(Abstract)
class EVOLUTION_API UEvoChallengeCardWidget : public UEvoUserWidget
{
	GENERATED_BODY()

public:
	static constexpr int32 MaxFacts = 3;

	void Show(UEvoLevelDefinition* InLevel, UTexture2D* InGlobe);
	UEvoLevelDefinition* GetLevel() const { return Level; }
	/** The planet where it is being played (0: none), and its last moment. */
	uint32 GetPlanet() const { return Planet; }
	int32 GetMoment() const { return Moment; }
	bool ShowsRules() const { return bRules; }
	void SetRules(bool bShown) { bRules = bShown; RefreshNow(); }

	/** The card of that challenge wants to start: from its first day, or where it was left. */
	TFunction<void(UEvoChallengeCardWidget&, bool)> OnGo;

protected:
	virtual void DeclareLayout(FEvoLayoutReader& Layout) override;
	virtual void NativeConstruct() override;
	virtual void Refresh() override;

	UFUNCTION() void HandleGo() { if (OnGo) { OnGo(*this, Planet != 0); } }
	UFUNCTION() void HandleAgain() { if (OnGo) { OnGo(*this, false); } }
	UFUNCTION() void HandleRules() { SetRules(!bRules); }

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> Poster;
	/** Without a poster: its planet. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoGlobeDisc> PosterGlobe;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> TitleText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> BriefText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoButton> GoButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> GoText;
	/** Beside "Resume": the same from its first day. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> AgainButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> RecordText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> RulesButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> RulesClose;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> RulesPart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> RulesBody;

private:
	UPROPERTY(Transient) TObjectPtr<UEvoLevelDefinition> Level;
	UPROPERTY(Transient) TObjectPtr<UTexture2D> Globe;
	uint32 Planet = 0;
	int32 Moment = 0;
	bool bRules = false;

	// ---- The rows it writes in (UI/Kit/EvoRows.h)
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UPanelWidget> RootCanvas;
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoFactRow>> FactRows;
};

/** As many as fit side by side; the others with the arrows (a challenge is a level listed in the project settings). */
UCLASS(Abstract)
class EVOLUTION_API UEvoChallengesPageWidget : public UEvoPageWidget
{
	GENERATED_BODY()

public:
	/** Brings that one on the screen: name of its asset. */
	bool Choose(const FString& Key);
	/** The places side by side, in the order of the designer. */
	const TArray<TObjectPtr<UEvoChallengeCardWidget>>& GetCards() const { return Cards; }
	int32 GetNumShown() const;
	/** Why nothing happened. */
	void Say(const FText& Text) { Said = Text; RefreshNow(); }
	/** Their planets are painted. */
	bool IsSettled() const;

	virtual bool GoBack() override;

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& Geometry, float InDeltaTime) override;
	virtual void Refresh() override;
	virtual void OnOpened() override;

	UFUNCTION() void HandleBefore() { Scroll(-1); }
	UFUNCTION() void HandleAfter() { Scroll(1); }

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> BeforeButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> AfterButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> SaidText;

private:
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoChallengeCardWidget>> Cards;
	void Scroll(int32 By);
	void Go(UEvoChallengeCardWidget& Card, bool bResume);

	UPROPERTY(Transient) TArray<TObjectPtr<UEvoLevelDefinition>> Levels;
	/** Painted one after the other: posters of those without a picture, and what is seen on the way there. */
	UPROPERTY(Transient) TArray<TObjectPtr<UTexture2D>> Globes;
	UPROPERTY(Transient) TObjectPtr<UEvoPlanetPreview> Painter;
	int32 Painting = INDEX_NONE;
	int32 First = 0;
	FText Said;
};
