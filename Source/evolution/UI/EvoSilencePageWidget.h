// Evolution — nothing lives any more: how it happened, and what can follow.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoEndTell.h"
#include "UI/EvoPageWidget.h"
#include "EvoSilencePageWidget.generated.h"

class UEvoDoorRow;
class UEvoStepRow;
class UImage;
class UPanelWidget;
class UTextBlock;

/**
 * A silence, not a defeat: the planet stands back and loses its colours, three images tell the fall from its first cause to the last animal, and there is always a door:
 * back to a moment kept before it, a new life on the same land, or the first day again. The first door that exists is the only light of the page.
 */
UCLASS(Abstract)
class EVOLUTION_API UEvoSilencePageWidget : public UEvoPageWidget
{
	GENERATED_BODY()

public:
	enum class EDoor : uint8 { Back, Sow, Restart };
	static constexpr int32 MaxDoors = 3;
	static constexpr int32 MaxSteps = 3;

	/** Nothing lives on this planet, nobody has told it yet, and the silence has lasted a moment. */
	bool IsDue();
	/** Told once for each silence; the button of the bottom line opens it again. */
	void Present();
	/** Another world. */
	void Forget() { bTold = false; Since = -1.; }

	const TArray<EDoor>& GetDoors() const { return Doors; }
	const FEvoFall& GetFall() const { return Fall; }
	/** The moment the first door leads to (INDEX_NONE: there is none). */
	int32 GetMoment() const { return Moment; }

	virtual void ShowSubject(int32 Subject) override { Present(); }
	virtual bool ReadWholeView(float& OutAltitude, float& OutLift) const override { OutAltitude = WholeAltitude; OutLift = WholeLift; return true; }
	virtual FText GetPageName() const override;
	virtual bool HoldsNews() const override { return true; }

	/** Real seconds of silence before the page. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Silence", meta = (ClampMin = "0")) float Delay = 1.6f;
	/** From how far the planet is seen, and how much it is raised (in radii). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Silence", meta = (ClampMin = "0.5")) float WholeAltitude = 2.5f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Silence") float WholeLift = 0.3f;
	/** Real seconds for the colours to go. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Silence", meta = (ClampMin = "0")) float FadeSeconds = 2.4f;

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& Geometry, float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override;
	virtual void Refresh() override;
	virtual void OnClosed() override;

	UFUNCTION() void HandleDoor(int32 Id);

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> Shade;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> TitleText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> FarewellText;
	/** Why a door did not open. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> RefusalText;

private:
	/** The tool that brings a herd of plant eaters, if the player may use it. */
	int32 FindLife() const;
	/** 0 to 1: how much of the image, or of the line that leads to it, has come. */
	float GetShown(float From, float Seconds) const;

	FEvoFall Fall;
	TArray<FEvoFallStep> Steps;
	TArray<EDoor> Doors;
	int32 Moment = INDEX_NONE;
	bool bTold = false;
	double Since = -1.;

	// ---- The rows it writes in (UI/Kit/EvoRows.h)
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UPanelWidget> RootCanvas;
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoStepRow>> StepRows;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UPanelWidget> DoorPart;
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoDoorRow>> DoorRows;
};
