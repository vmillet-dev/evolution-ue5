// Evolution — "Your planet": the world itself seen from afar, its name, the goals, the games played on it.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoBookViewWidget.h"
#include "UI/EvoGameTell.h"
#include "EvoPlanetViewWidget.generated.h"

class UEvoFactRow;
class UEvoGaugeRow;
class UEvoSignRow;
class UEvoStepRow;
class UButton;
class UImage;
class UPanelWidget;
class USizeBox;
class UTextBlock;

/**
 * Nothing stands between the player and the planet: the camera steps back (UEvoHUDWidget) and the page is laid around it. On the left what is asked of the
 * player, on the right the games played on this very planet, with the path of the one chosen; below, its name, its seed, and how to keep it or start again.
 */
UCLASS(Abstract)
class EVOLUTION_API UEvoPlanetViewWidget : public UEvoBookViewWidget
{
	GENERATED_BODY()

public:
	/** The game whose path is shown: 0 is the one being played. */
	virtual int32 GetEntry() const override { return Chosen; }
	virtual void ShowEntry(int32 Entry) override { Chosen = FMath::Max(Entry, 0); }
	virtual void OnEntered() override;
	virtual void OnLeft() override;
	virtual bool GoBack() override;
	/** Restart, Model, Game (its place in the list), Rules (0, 1). */
	virtual void RunAction(FName Command, int32 Value) override;
	virtual bool ReadTip(const FVector2D& ScreenPoint, FEvoTip& OutTip, FGeometry& OutAnchor) const override;

	const TArray<FEvoGoalLine>& GetGoals() const { return Goals; }
	const TArray<FEvoGameLine>& GetGames() const { return Games; }
	const FText& GetAnswer() const { return Answer; }

	/** How far the camera stands, and how much it lifts the planet to leave room for its name (UEvoHUDWidget). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Planet") float WholeAltitude = 3.7f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Planet") float WholeLift = 0.05f;

	static constexpr int32 MaxGoals = 8;
	static constexpr int32 MaxGames = 5;
	static constexpr int32 MaxSigns = 16;
	static constexpr int32 MaxNumbers = 4;

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& Geometry, float InDeltaTime) override;
	virtual void Refresh() override;

	UFUNCTION() void HandleGame(int32 Place) { RunAction(TEXT("Game"), Place); RefreshNow(); }
	UFUNCTION() void HandleModel() { RunAction(TEXT("Model"), 0); RefreshNow(); }
	UFUNCTION() void HandleRestart() { RunAction(TEXT("Restart"), 0); }
	UFUNCTION() void HandleRules() { RunAction(TEXT("Rules"), bRules ? 0 : 1); RefreshNow(); }

	/** Night around the planet, nothing over it. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> Veil;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> Ground;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> KickerText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> NameText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<USizeBox> NameFrame;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<USizeBox> CountFrame;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> SeedText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> AnswerText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> ModelButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> RestartButton;

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> GoalPart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> OutcomeTitle;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> OutcomeText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> LeftText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> RulesButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> RulesWord;

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UPanelWidget> GamesBox;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> RulesBox;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> RulesText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> PathTitle;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> PathNote;

private:
	void ShowGoals(const UEvoSimulation& Simulation);
	void ShowGames(const UEvoSimulation& Simulation);
	void HoldLight(bool bHold);

	TArray<FEvoGoalLine> Goals;
	TArray<FEvoGameLine> Games;
	int32 Chosen = 0;
	bool bRules = false;
	/** On the screen, until it is left: a page that fades out still ticks. */
	bool bHere = false;
	bool bLight = false;
	/** What the last order did. */
	FText Answer;
	float LastWidth = 0.f;

	// ---- The rows it writes in (UI/Kit/EvoRows.h)
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UPanelWidget> GoalList;
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoStepRow>> GoalRows;
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoGaugeRow>> GameRows;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UPanelWidget> CountPart;
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoFactRow>> CountRows;
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoFactRow>> NumberRows;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UPanelWidget> Path;
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoSignRow>> PathRows;
};
