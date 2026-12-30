// Evolution — the collection: a case per species, the animals remembered, the firsts of the planet.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoBookViewWidget.h"
#include "UI/EvoCollectionTell.h"
#include "EvoCollectionViewWidget.generated.h"

class UEvoAimWidget;
class UEvoAlbumViewWidget;
class UEvoCaseRow;
class UEvoFirstRow;
class UEvoPortraitRow;
class UEvoTabRow;
class UButton;
class UPanelWidget;
class UTextBlock;

/**
 * Each species, living or gone, stands in a case of its own. A case left empty gives the pictogram and the hint of a first that has not come yet: never a
 * silhouette, nobody knows what the next body will be. On the right the animals remembered, the best of the whole planet, and the firsts, come or to come.
 */
UCLASS(Abstract)
class EVOLUTION_API UEvoCollectionViewWidget : public UEvoBookViewWidget
{
	GENERATED_BODY()

public:
	/** Page of cases. */
	virtual int32 GetEntry() const override { return Turned; }
	virtual void ShowEntry(int32 Entry) override { Turned = FMath::Max(Entry, 0); }
	virtual void OnEntered() override;
	virtual FText GetSummary() const override;
	/** The album, or one of its photographs in large (its number), asked for from elsewhere. */
	void ShowPhotos(int32 Number);
	bool ShowsPhotos() const { return bPhotos; }
	UEvoAlbumViewWidget* GetAlbum() const { return AlbumView; }
	virtual bool GoBack() override;
	virtual void OnLeft() override;
	/** Species, Hero, First (a case, a row or a disc by its place), Turn (-1, 1), Where (0: this planet, 1: all of them, 2: the photographs; those have orders of their own). */
	virtual void RunAction(FName Command, int32 Value) override;
	/** Between the cases and the choice of the planets. */
	virtual FVector2D GetBannerPlace() const override { return FVector2D(40., 944.); }
	virtual bool ReadTip(const FVector2D& ScreenPoint, FEvoTip& OutTip, FGeometry& OutAnchor) const override;

	/** A species, a first still to come, or a species of another planet. */
	struct FCase { int32 Species = INDEX_NONE; int32 First = INDEX_NONE; int32 Elsewhere = INDEX_NONE; };
	/** One of the species of a planet that is not on the screen, as it was last kept. */
	struct FElsewhere { uint32 Planet = 0; int32 Number = 0; int32 Animal = 0; FText Place; };
	const TArray<FElsewhere>& GetElsewhere() const { return Elsewhere; }
	bool ShowsAll() const { return bAll; }
	const TArray<uint32>& GetPlanetRows() const { return PlanetRows; }
	/** Firsts seen here, or on any of the planets. */
	bool HasSeen(int32 First) const { return Firsts[First].HasCome() || (bAll && SeenElsewhere.Contains(First)); }
	const TArray<FCase>& GetCases() const { return Cases; }
	const TArray<int32>& GetSpeciesHere() const { return SpeciesHere; }
	const TArray<FEvoHero>& GetHeroes() const { return Heroes; }
	const TArray<FEvoFirstSeen>& GetFirsts() const { return Firsts; }
	int32 GetNumPages() const { return FMath::Max(1, FMath::DivideAndRoundUp(SpeciesHere.Num() + Elsewhere.Num(), 2 * Columns)); }

	static constexpr int32 MaxCases = 14;
	static constexpr int32 MaxHeroes = 6;
	static constexpr int32 MaxFirsts = 28;

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& Geometry, float InDeltaTime) override;
	virtual void Refresh() override;

	UFUNCTION() void HandleCase(int32 Place) { RunAction(TEXT("Species"), Place); }
	UFUNCTION() void HandleHero(int32 Place) { RunAction(TEXT("Hero"), Place); }
	UFUNCTION() void HandleFirst(int32 Place) { RunAction(TEXT("First"), Place); }
	UFUNCTION() void HandleBefore() { RunAction(TEXT("Turn"), -1); }
	UFUNCTION() void HandleAfter() { RunAction(TEXT("Turn"), 1); }
	/** This planet, all of them, the photographs. */
	UFUNCTION() void HandleWhere(int32 Index) { RunAction(TEXT("Where"), Index); }

	/** Cases, heroes and firsts; or the photographs. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UPanelWidget> CasesPart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoAlbumViewWidget> AlbumView;
	/** The choice between the three: a photograph in large takes its place. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UPanelWidget> WherePart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> Pager;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> PageText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> BeforeButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> AfterButton;
	/** "The heroes", or "My planets" with a globe each (PlanetBox, PlanetGlobe, HeroName, HeroLine). */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> SideTitle;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> FirstsNumber;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> NextText;
	/** Dashed rims of the firsts still to come. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoAimWidget> Rims;

private:
	void ShowCases(const UEvoSimulation& Simulation);
	void ShowHeroes(const UEvoSimulation& Simulation);
	void ShowPlanets();
	void ReadElsewhere();
	void ShowFirsts(const UEvoSimulation& Simulation);
	void PlaceCases();

	TArray<int32> SpeciesHere;
	TArray<FElsewhere> Elsewhere;
	/** Firsts (their places) seen on another planet, and where. */
	TMap<int32, FText> SeenElsewhere;
	/** Planets of the panel. */
	TArray<uint32> PlanetRows;
	bool bAll = false;
	bool bPhotos = false;
	TArray<FCase> Cases;
	TArray<FEvoHero> Heroes;
	TArray<FEvoFirstSeen> Firsts;
	int32 Columns = 5;
	int32 Turned = 0;
	int64 Game = 0;
	float LastWidth = 0.f;

	// ---- The rows it writes in (UI/Kit/EvoRows.h)
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoCaseRow>> CaseRows;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UPanelWidget> SidePart;
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoPortraitRow>> HeroRows;
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoFirstRow>> FirstRows;
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoTabRow>> WhereRows;
};
