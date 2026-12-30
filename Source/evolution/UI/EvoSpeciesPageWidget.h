// Evolution — page of a species: who they are, how many along time, what weighs on them, what they eat, how they changed.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoPageWidget.h"
#include "UI/EvoSpeciesTell.h"
#include "EvoSpeciesPageWidget.generated.h"

class UEvoChangeRow;
class UEvoFactRow;
class UEvoFigure;
class UEvoGaugeRow;
class UEvoPortraitRow;
class UEvoWeightRow;
class UEditableTextBox;
class UPanelWidget;
class UTextBlock;
class USizeBox;

/**
 * The species in large on the left with its name, which the player can change; on the right its number along time with the strong moments planted on
 * it, then what decides of its life, in words. "Show the numbers" gives everything that is measured: comfort, deaths by cause, journeys, gifts, genes
 * (with the curve of one of them), remarkable animals. The words come from EvoSpeciesTell.
 */
UCLASS(Abstract)
class EVOLUTION_API UEvoSpeciesPageWidget : public UEvoPageWidget
{
	GENERATED_BODY()

public:
	void Show(int32 SpeciesId);
	int32 GetSpecies() const { return Species; }
	virtual int32 GetSubject() const override { return Species; }
	virtual void ShowSubject(int32 Subject) override { Show(Subject); }
	virtual FText GetPageName() const override;
	virtual bool GoBack() override;

	void SetNumbers(bool bShown);
	bool HasNumbers() const { return bNumbers; }
	/** Remarkable animals on the page, by the number of the animal. */
	const TArray<int32>& GetHeroes() const { return Heroes; }

protected:
	virtual void DeclareLayout(FEvoLayoutReader& Layout) override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& Geometry, float InDeltaTime) override;
	virtual void Refresh() override;

	UFUNCTION() void HandleNumbers() { SetNumbers(!bNumbers); }
	UFUNCTION() void HandleFind();
	UFUNCTION() void HandleLineage();
	UFUNCTION() void HandleCompare();
	UFUNCTION() void HandleRename();
	UFUNCTION() void HandleNamed(const FText& Text, ETextCommit::Type Method);
	UFUNCTION() void HandleMoment(int32 EventId);
	UFUNCTION() void HandleGene();
	UFUNCTION() void HandleHero(int32 CreatureId);

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoFigure> Figure;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<USizeBox> LeftColumn;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<USizeBox> OrderColumn;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<USizeBox> NameFrame;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> HeroPart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> NameRow;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> NameText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> RenameButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEditableTextBox> NameBox;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> OriginText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> TitleText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> FindButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> LineageButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> CompareButton;

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> AliveText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> AliveWord;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> DeltaText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoTimeline> History;

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UPanelWidget> WordPart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> WeightNone;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> MealNone;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> ChangeNone;

	/** Everything that is measured, in place of the words. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> NumberPart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> GeneNames;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> GeneBefore;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> GeneNow;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> GeneSpread;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> GeneFollowed;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> FollowedHead;
	/** The gene drawn over the number of the species: the next one at each click. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> GeneButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> GeneText;

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> NumbersButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> NumbersMark;

private:
	static constexpr int32 MaxWeights = 3;
	static constexpr int32 MaxMeals = 3;
	static constexpr int32 MaxChanges = 3;
	static constexpr int32 MaxHeroes = 6;

	void ReadHistory(const FEvoSpecies& S);
	void ReadWords(const FEvoSpecies& S);
	void ReadNumbers(const FEvoSpecies& S);
	void SetFact(int32 Index, const TArray<FText>& Said);
	void StopNaming();

	int32 Species = INDEX_NONE;
	/** Kept from one page to the next, for the whole session. */
	static bool bNumbers;
	int32 CurveGene = 0;
	/** Read again once a second: what needs every animal of the species. */
	double Clock = 0.;
	float LastWidth = 0.f;
	/** The name is being typed. */
	bool bNaming = false;
	TArray<int32> Heroes;

	// ---- The rows it writes in (UI/Kit/EvoRows.h)
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoWeightRow>> WeightRows;
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoGaugeRow>> MealRows;
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoChangeRow>> ChangeRows;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UPanelWidget> FactPart;
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoFactRow>> FactRows;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UPanelWidget> HeroList;
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoPortraitRow>> HeroRows;
};
