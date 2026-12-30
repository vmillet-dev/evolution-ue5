// Evolution — the book of the planet: research, chronicle, collection, the planet itself.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoPageWidget.h"
#include "EvoBookWidget.generated.h"

class UEvoBookViewWidget;
class UEvoChronicleViewWidget;
class UEvoCollectionViewWidget;
class UEvoPlanetViewWidget;
class UEvoResearchViewWidget;
class UEvoTabRow;
class UPanelWidget;
class UTextBlock;

UENUM()
enum class EEvoBookPage : uint8
{
	Research,
	Chronicle,
	/** Those who live here, those who are gone, the firsts of the planet. */
	Collection,
	/** The game itself: its name, its goals, the games played on this planet. */
	Planet
};

/**
 * Four tabs under one bar, one view shown at a time (UEvoBookViewWidget). Each view keeps what it was looking at: coming back from the page of a species,
 * the book opens where it was left.
 */
UCLASS(Abstract)
class EVOLUTION_API UEvoBookWidget : public UEvoPageWidget
{
	GENERATED_BODY()

public:
	/** Entry: node index or event Id, depending on the tab (INDEX_NONE: what it was looking at). */
	void Show(EEvoBookPage InPage, int32 Entry = INDEX_NONE);
	EEvoBookPage GetPage() const { return Page; }
	/** What the open tab is looking at. */
	int32 GetEntry() const;
	UEvoBookViewWidget* GetView() const;
	UEvoResearchViewWidget* GetResearch() const { return ResearchView; }
	UEvoChronicleViewWidget* GetChronicle() const { return ChronicleView; }
	UEvoCollectionViewWidget* GetCollection() const { return CollectionView; }
	UEvoPlanetViewWidget* GetPlanetView() const { return PlanetView; }
	/** The planet itself is shown behind the page: the camera steps back (UEvoHUDWidget). */
	bool ShowsPlanet() const { return IsOpen() && Page == EEvoBookPage::Planet; }

	virtual int32 GetSubject() const override { return static_cast<int32>(Page); }
	virtual void ShowSubject(int32 Subject) override { Show(static_cast<EEvoBookPage>(FMath::Clamp(Subject, 0, 3))); }
	virtual FText GetPageName() const override;
	virtual bool GoBack() override;
	virtual bool ReadWholeView(float& OutAltitude, float& OutLift) const override;
	virtual float GetBannerLeft() const override;
	virtual float GetBannerTop() const override;
	virtual bool ReadTip(const FVector2D& ScreenPoint, FEvoTip& OutTip, FGeometry& OutAnchor) const override;

	/** Order of a button of the open tab, by name (checks). */
	void RunAction(FName Command, int32 Value);
	/** Everything the open tab says (checks). */
	FString GetDetailText() const { return Read(); }

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void Refresh() override;
	virtual void OnClosed() override;

	/** The tabs stand in the order of EEvoBookPage. */
	UFUNCTION() void HandleTab(int32 Index) { Show(EEvoBookPage(Index)); }

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> SummaryText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoResearchViewWidget> ResearchView;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoChronicleViewWidget> ChronicleView;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoCollectionViewWidget> CollectionView;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoPlanetViewWidget> PlanetView;
	/** Night behind the other tabs. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> Cover;

private:
	EEvoBookPage Page = EEvoBookPage::Research;
	bool bEntered = false;

	// ---- The rows it writes in (UI/Kit/EvoRows.h)
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UPanelWidget> TabBar;
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoTabRow>> TabRows;
};
