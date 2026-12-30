// Evolution — the research of life: the whole tree on one screen, and the card of a node.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoBookViewWidget.h"
#include "UI/EvoResearchTell.h"
#include "EvoResearchViewWidget.generated.h"

class UEvoAimWidget;
class UEvoFactRow;
class UEvoFigure;
class UEvoGaugeRow;
class UEvoGrove;
class UEvoResearchNodeWidget;
class UButton;
class UCanvasPanel;
class UImage;
class UPanelWidget;
class UTextBlock;
class UVerticalBox;

/**
 * Every node at once: four limbs around a trunk, the discoveries on the horizon. A node says its own place, its sign and its reasons (FEvoResearchNode >
 * Display): one added to the asset finds its place without code. A click shows its card: what it brings, why it would serve here today, what it costs.
 * On a narrow screen the card only opens on demand, away from the node.
 */
UCLASS(Abstract)
class EVOLUTION_API UEvoResearchViewWidget : public UEvoBookViewWidget
{
	GENERATED_BODY()

public:
	virtual int32 GetEntry() const override { return Chosen; }
	virtual void ShowEntry(int32 Entry) override;
	virtual void OnEntered() override;
	virtual bool GoBack() override;
	virtual FText GetSummary() const override;
	/** On the left of the trunk, between the lowest row and the horizon. */
	virtual FVector2D GetBannerPlace() const override { return FVector2D(48., 830.); }
	virtual void RunAction(FName Command, int32 Value) override;
	virtual bool ReadTip(const FVector2D& ScreenPoint, FEvoTip& OutTip, FGeometry& OutAnchor) const override;

	const TArray<TObjectPtr<UEvoResearchNodeWidget>>& GetNodes() const { return Nodes; }
	const UEvoGrove* GetGrove() const { return Grove; }
	bool HasCard() const { return bCard; }

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& Geometry, float InDeltaTime) override;
	virtual void Refresh() override;

	UFUNCTION() void HandleNode(int32 Node);
	UFUNCTION() void HandleChoose();
	UFUNCTION() void HandleCloseCard();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Research")
	TSubclassOf<UEvoResearchNodeWidget> NodeClass;

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoGrove> Grove;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UCanvasPanel> NodeCanvas;
	/** Dotted rims of the nodes that can be chosen. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoAimWidget> Rims;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> HorizonText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> CardBox;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> NextBox;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoFigure> CardFigure;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> CardSign;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> CardName;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> CardBrief;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> WhyTitle;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> PriceRow;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> PriceText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> ChooseButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> ChooseText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> CardNote;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> CloseCard;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> NextTitle;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> NextNote;

private:
	struct FSpot { EEvoResearchLimb Limb = EEvoResearchLimb::Auto; FIntPoint Place = FIntPoint::ZeroValue; FVector2f Centre = FVector2f::ZeroVector; };
	/** Makes a widget per node, and gives each its place. */
	void MakeNodes();
	void Place(float Width);
	void WeaveFibres();
	void ReadNodes();
	void ReadCard();
	void ReadNext();
	bool IsNarrow() const { return LastWidth > 0.f && LastWidth < 1900.f; }
	const FEvoResearchNode* Find(int32 Index) const;
	int32 FindBest() const;

	UPROPERTY(Transient) TArray<TObjectPtr<UEvoResearchNodeWidget>> Nodes;
	TArray<FSpot> Spots;
	FEvoReasonReader Reader;
	TArray<FEvoReasonReading> Why;
	int32 Chosen = INDEX_NONE;
	/** The game it was chosen in: another planet starts afresh. */
	int64 Game = 0;
	/** Narrow screen: the card is open. */
	bool bCard = false;
	float LastWidth = 0.f;
	float NextHeight = 0.f;
	float CardHeight = 0.f;
	double Clock = 0.;
	/** The node just chosen: its fibre grows. */
	int32 Growing = INDEX_NONE;
	float Grown = 1.f;
	/** An animal that has what each open node made possible. */
	TMap<int32, int32> Carriers;
	uint32 Woven = 0;

	// ---- The rows it writes in (UI/Kit/EvoRows.h)
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UPanelWidget> CardWords;
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoFactRow>> WhyRows;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UPanelWidget> NextPart;
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoGaugeRow>> NextRows;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UPanelWidget> LimbPart;
	UPROPERTY(Transient) TArray<TObjectPtr<UTextBlock>> LimbTitles;
};
