// Evolution — the end of a challenge: a scene, a number, a sentence.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoEndTell.h"
#include "UI/EvoPageWidget.h"
#include "UI/EvoScene.h"
#include "EvoVerdictPageWidget.generated.h"

class UEvoStepRow;
class UEvoTrack;
class UButton;
class UImage;
class UPanelWidget;
class UTextBlock;

/**
 * Won or lost, the same page: in full daylight, or in the evening with its colours almost gone. Behind it one of the animals of this very planet; on it the only number that counts, that of the
 * last day, then the way there, with the moment when it turned and a link to see it again. Trying again is one click away, going on freely as well.
 */
UCLASS(Abstract)
class EVOLUTION_API UEvoVerdictPageWidget : public UEvoPageWidget
{
	GENERATED_BODY()

public:
	static constexpr int32 MaxPoints = 4;

	/** The challenge has just been decided. */
	void Present();
	/** Going on freely: the page leaves, time starts again. */
	UFUNCTION() void GoOn();
	/** What the turning point was, in the chronicle. */
	UFUNCTION() void SeeTurning();

	const FEvoVerdict& GetVerdict() const { return Verdict; }
	int32 GetWitness() const { return Witness; }
	/** Nobody lives any more: the whole planet stands behind the page. */
	bool ShowsPlanet() const { return Witness == INDEX_NONE; }

	/** Back from the chronicle: the same verdict. */
	virtual void ShowSubject(int32 Subject) override { Stage(); }
	virtual FText GetPageName() const override;
	virtual bool HoldsNews() const override { return true; }
	virtual bool ReadWholeView(float& OutAltitude, float& OutLift) const override { OutAltitude = WholeAltitude; OutLift = WholeLift; return ShowsPlanet(); }

	/** The planet behind the page, when no animal bears witness (AEvoOrbitCameraPawn::SetWholeView). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Verdict", meta = (ClampMin = "0.5")) float WholeAltitude = 2.5f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Verdict") float WholeLift = 0.3f;
	virtual bool GoBack() override { GoOn(); return true; }

	/** What is left of the colours of a defeat (0: all of them, 1: none). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Verdict", meta = (ClampMin = "0", ClampMax = "1")) float Evening = 0.62f;

protected:
	virtual void DeclareLayout(FEvoLayoutReader& Layout) override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& Geometry, float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override;
	virtual void Refresh() override;
	virtual void OnClosed() override;

	UFUNCTION() void HandleMain();
	UFUNCTION() void HandleOther();
	UFUNCTION() void HandlePoint(int32 Id);

	/** Night from the left, for the words, and over all of it when it is lost. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> Shade;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> Dusk;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> KickerText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> TitleText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> WonPart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> WonNumber;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> WonCounted;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> WonNeeded;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> LostPart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> LostNumber;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoTrack> LostTrack;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> LostNeed;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> StoryText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> RecordText;
	/** "Go on freely" or "Try again"; "Another challenge" or "See the turning point again". */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> MainButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> MainText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> OtherButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> OtherText;
	/** Lost: going on freely stays one click away. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> FreePart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> FreeButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> RefusalText;

private:
	/** The camera, the light and the colours behind the page. */
	void Stage();

	FEvoVerdict Verdict;
	FEvoScene Scene;
	int32 Witness = INDEX_NONE;
	double Since = 0.;

	// ---- The rows it writes in (UI/Kit/EvoRows.h)
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UPanelWidget> PointPart;
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoStepRow>> PointRows;
};
