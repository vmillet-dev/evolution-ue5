// Evolution — the collection: a case per species, the animals remembered, the firsts of the planet.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoBookViewWidget.h"
#include "UI/EvoCollectionTell.h"
#include "EvoCollectionViewWidget.generated.h"

class UButton;
class UEvoAimWidget;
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
	/** Species, Hero, First (a case, a row or a disc by its place), Turn (-1, 1). */
	virtual void RunAction(FName Command, int32 Value) override;
	/** Between the cases and the bottom of the screen. */
	virtual FVector2D GetBannerPlace() const override { return FVector2D(40., 984.); }
	virtual bool ReadTip(const FVector2D& ScreenPoint, FEvoTip& OutTip, FGeometry& OutAnchor) const override;

	/** A species, or a first still to come. */
	struct FCase { int32 Species = INDEX_NONE; int32 First = INDEX_NONE; };
	const TArray<FCase>& GetCases() const { return Cases; }
	const TArray<int32>& GetSpeciesHere() const { return SpeciesHere; }
	const TArray<FEvoHero>& GetHeroes() const { return Heroes; }
	const TArray<FEvoFirstSeen>& GetFirsts() const { return Firsts; }
	int32 GetNumPages() const { return FMath::Max(1, FMath::DivideAndRoundUp(SpeciesHere.Num(), 2 * Columns)); }

	static constexpr int32 MaxCases = 14;
	static constexpr int32 MaxHeroes = 6;
	static constexpr int32 MaxFirsts = 28;

protected:
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& Geometry, float InDeltaTime) override;
	virtual void Refresh() override;

	UFUNCTION() void HandleCase(int32 Place) { RunAction(TEXT("Species"), Place); }
	UFUNCTION() void HandleHero(int32 Place) { RunAction(TEXT("Hero"), Place); }
	UFUNCTION() void HandleFirst(int32 Place) { RunAction(TEXT("First"), Place); }
	UFUNCTION() void HandleBefore() { RunAction(TEXT("Turn"), -1); }
	UFUNCTION() void HandleAfter() { RunAction(TEXT("Turn"), 1); }

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> Pager;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> PageText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> BeforeButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> AfterButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> FirstsNumber;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> NextText;
	/** Dashed rims of the firsts still to come. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoAimWidget> Rims;

private:
	void ShowCases(const UEvoSimulationSubsystem& Simulation);
	void ShowHeroes(const UEvoSimulationSubsystem& Simulation);
	void ShowFirsts(const UEvoSimulationSubsystem& Simulation);
	void PlaceCases();

	TArray<int32> SpeciesHere;
	TArray<FCase> Cases;
	TArray<FEvoHero> Heroes;
	TArray<FEvoFirstSeen> Firsts;
	int32 Columns = 5;
	int32 Turned = 0;
	int64 Game = 0;
	float LastWidth = 0.f;
};
