// Evolution — base widget: access to the game subsystems and throttled refresh.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "EvoUserWidget.generated.h"

class UEvoSimulation;
class UEvoPowerSubsystem;
class UEvoObjectiveSubsystem;
class UEvoJournalSubsystem;
class UEvoSelectionComponent;
class UEvoToolComponent;
class UEvoScreensComponent;
class UEvoHUDWidget;
class AEvoPlanet;
class AEvoOrbitCameraPawn;
class FEvoLayoutReader;
class UTextBlock;

/** Card that explains a piece of the interface while the mouse rests on it (UEvoTipWidget). Without a body, only its title is shown, smaller. */
struct FEvoTip
{
	FText Title;
	/** Keys that do the same. */
	TArray<FText> Keys;
	FText Body;
	/** Last line: price, limit, what a click does. */
	FText Note;
};

/**
 * All HUD widgets derive from this class. The C++ side holds the logic and binds to named
 * widgets of the Widget Blueprint (BindWidget): the layout and style live in the WBP and can be
 * changed freely in the UMG designer, as long as the bound names are kept.
 */
UCLASS(Abstract)
class EVOLUTION_API UEvoUserWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Refreshes at once and starts the interval again: a parent reads several widgets at the same moment. */
	void RefreshNow();
	/** From now on only its parent refreshes it (RefreshNow): what they show together never differs, even for one frame. */
	void FollowParent() { bFollowsParent = true; }

	/** Fades the widget in or out (UEvoUIStyle::Fade). Hidden, it takes no place and does not answer. */
	void Appear(bool bShown);
	bool HasAppeared() const { return bAppeared; }

	/** Is this point of the screen on the widget? A click there is not for the planet. */
	virtual bool CoversPoint(const FVector2D& ScreenPoint) const;

	/** What to explain under this point of the screen, and the piece the card stands by. False: nothing. */
	virtual bool ReadTip(const FVector2D& ScreenPoint, FEvoTip& OutTip, FGeometry& OutAnchor) const { return false; }

	static bool IsUnder(const UWidget* Widget, const FVector2D& ScreenPoint);
	/** Does this piece stop a click there? A piece that is hidden, faded out or only drawn lets it through. */
	static bool Answers(const UWidget* Piece, const FVector2D& ScreenPoint);

protected:
	/** The pieces laid directly on the canvas of this widget: does one of them answer there, and what does the one in front say about itself? */
	bool CoversAny(const FVector2D& ScreenPoint) const;
	bool ReadAnyTip(const FVector2D& ScreenPoint, FEvoTip& OutTip, FGeometry& OutAnchor) const;
	/** Where a piece stands, in the pixels of this widget (invalid when it is hidden). */
	FBox2D RectOf(const UWidget* Piece) const;
	/** Shown in that way, or gone. */
	static void ShowAs(UWidget* Widget, bool bShown, ESlateVisibility How = ESlateVisibility::SelfHitTestInvisible) { Widget->SetVisibility(bShown ? How : ESlateVisibility::Collapsed); }

	/**
	 * What this widget counts on in its layout beyond its named pieces: the rows it writes in, the pieces it moves. Read when its Widget Blueprint is compiled,
	 * then once when the widget starts, before anything else.
	 */
	virtual void DeclareLayout(FEvoLayoutReader& Layout) {}
	virtual void NativeOnInitialized() override;
#if WITH_EDITOR
	virtual void ValidateCompiledWidgetTree(const UWidgetTree& Layout, class IWidgetCompilerLog& CompileLog) const override;
#endif
	virtual void NativeConstruct() override;
	/** The player wants larger letters or a stronger contrast, or no longer does: every piece of the tree asks the style again (UI/Kit). */
	void Restyle();
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** Called every RefreshInterval seconds and once on construction. */
	virtual void Refresh() {}

	/** Blueprint hook after each refresh. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Evolution|UI")
	void OnRefreshed();

	UFUNCTION(BlueprintPure, Category = "Evolution|UI")
	UEvoSimulation* GetSimulation() const;
	/** What makes its time go by: speed and pause (there whenever the simulation is). */
	class UEvoSimulationSubsystem* GetClock() const;

	UFUNCTION(BlueprintPure, Category = "Evolution|UI")
	UEvoPowerSubsystem* GetPowers() const;

	UFUNCTION(BlueprintPure, Category = "Evolution|UI")
	UEvoObjectiveSubsystem* GetObjectives() const;

	UFUNCTION(BlueprintPure, Category = "Evolution|UI")
	UEvoJournalSubsystem* GetJournal() const;

	/** The planet on the screen (null: none), and the camera around it. */
	AEvoPlanet* GetPlanet() const;
	AEvoOrbitCameraPawn* GetCamera() const;
	/** What the player looks at, what they hold, and the screens of their game. Null in the main menu: nobody plays there. */
	UEvoSelectionComponent* GetSelection() const;
	UEvoToolComponent* GetTools() const;
	UEvoScreensComponent* GetScreens() const;
	/** The interface over the planet (null in the main menu). */
	UEvoHUDWidget* GetHUD() const;

	static void SetText(UTextBlock* Block, const FText& Text);
	/** Collapsed or shown; shown, only a button answers the mouse. */
	static void SetShown(UWidget* Widget, bool bShown);

	/** Seconds between refreshes (0 = every frame). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Evolution|UI")
	float RefreshInterval = 0.2f;

private:
	mutable TWeakObjectPtr<AEvoPlanet> CachedPlanet;
	float RefreshTimer = 0.f;
	/** Reading options its pieces were last dressed for. */
	uint8 DressedFor = 0;
	bool bFollowsParent = false;
	bool bAppeared = false;
	bool bFading = false;
};
