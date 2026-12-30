// Evolution — the options: one window, the same from the main menu and from the pause.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoPageWidget.h"
#include "EvoOptionsPageWidget.generated.h"

class UEvoKeyRow;
class UEvoOptionRow;
class UEvoPortraitDisc;
class UEvoTabRow;
class UEvoTrack;
class UButton;
class UImage;
class UPanelWidget;
class UTextBlock;
class UTexture2D;

/**
 * Four tabs in plain words, seven settings at most each. Nothing to confirm: a choice is applied and written at once (UEvoOptions), and it is seen: the picture shows the
 * quality chosen, the sample grows with the text. "As at the start" gives one tab its first values again.
 */
UCLASS(Abstract)
class EVOLUTION_API UEvoOptionsPageWidget : public UEvoPageWidget
{
	GENERATED_BODY()

public:
	enum ETab : int32 { Image, Keys, Game, Reading, NumTabs };
	/** Species shown for their colours. */
	static constexpr int32 NumSwatches = 4;

	virtual bool GoBack() override;

	void ShowTab(int32 InTab);
	int32 GetTab() const { return Tab; }
	/** As a click on the choice Index of that option (a switch: 1 is on). False: there is no such option. */
	bool Choose(FName Option, int32 Index);
	/** The choice shown now (INDEX_NONE: no such option). */
	int32 GetChoice(FName Option) const;
	/** Every line of the Widget Blueprint, whatever its tab. */
	const TArray<TObjectPtr<UEvoOptionRow>>& GetOptions() const { return OptionRows; }
	/** The same without the page (checks, measures): the choice is applied and written. */
	static bool Set(const UObject* WorldContext, FName Option, int32 Index);

	/** Waits for a key for this action (UEvoInputSettings). */
	void Listen(FName Action);
	FName GetListening() const { return Listening; }
	/** A key pressed while it waits: given to the action, or refused with a reason. */
	void Hear(const FKey& Key);
	/** The picture shows the world as it is drawn now. */
	bool HasPreview() const { return PreviewTexture != nullptr && PreviewAt <= 0.; }

	static TArray<FName> GetSigns() { return { TEXT("Screen"), TEXT("Keyboard"), TEXT("Gamepad"), TEXT("Reading") }; }

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& Geometry, float InDeltaTime) override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
	virtual void Refresh() override;
	virtual void OnOpened() override;
	virtual void OnClosed() override;
	virtual UWidget* GetFirstFocus() const override;

	UFUNCTION() void HandleTab(int32 Index) { ShowTab(Index); }
	UFUNCTION() void HandleAnswer(FName Option, int32 Index) { Choose(Option, Index); }
	UFUNCTION() void HandleKey(int32 Index);
	UFUNCTION() void HandleReset();
	UFUNCTION() void HandlePalette();
	UFUNCTION() void HandleTurning(float Value);
	UFUNCTION() void HandleZooming(float Value);

	/** Image: the world at the quality chosen, and how fast it is drawn. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> Preview;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> FramesText;
	/** Keys: the pace of the mouse. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoTrack> TurningTrack;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> TurningWord;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoTrack> ZoomingTrack;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> ZoomingWord;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> SaidText;
	/** Reading: an animal of the world, written as in the game. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoPortraitDisc> SampleDisc;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> SampleName;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> SampleLine;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> PaletteButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> PaletteNote;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> ResetButton;

private:
	/** The options of the tab open. */
	TArray<TObjectPtr<UEvoOptionRow>> GetTabOptions() const;
	void AskPreview(float Wait);
	/** Behind the pause the world is a grey photograph: with its colours while this tab is open. */
	void ShowColours(bool bShown) const;
	void EndListening();

	int32 Tab = Image;
	/** What was refused, exchanged or done; empty, the page says how to use itself. */
	FText Said;
	FName Listening;
	/** When to take the picture again (0: it is up to date). */
	double PreviewAt = 0.;
	UPROPERTY(Transient) TObjectPtr<UTexture2D> PreviewTexture;
	/** Frames of the last second. */
	int32 Frames = 0;
	double FramesSince = 0.;
	float FramesNow = 0.f;

	// ---- The rows it writes in (UI/Kit/EvoRows.h)
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UPanelWidget> TabPart;
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoTabRow>> TabRows;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UPanelWidget> KeyPart;
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoKeyRow>> KeyRows;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UPanelWidget> PageArea;
	/** One panel per tab, in their order. */
	UPROPERTY(Transient) TArray<TObjectPtr<UPanelWidget>> Pages;
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoOptionRow>> OptionRows;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UPanelWidget> SwatchPart;
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoPortraitDisc>> Swatches;
};
