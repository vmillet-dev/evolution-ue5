// Evolution — what a gesture is about to touch, on a card beside the zone aimed at: before and after, who lives there, what may follow.

#pragma once

#include "CoreMinimal.h"
#include "Simulation/EvoWorldEditTypes.h"
#include "UI/EvoUserWidget.h"
#include "EvoStakesCardWidget.generated.h"

class UEvoPortraitDisc;
class UEvoTrack;
class UTextBlock;

/** Never answers the mouse. The words come from the stakes (UEvoPowerAction::DescribeStakes): facts, never a promise. */
UCLASS(Abstract)
class EVOLUTION_API UEvoStakesCardWidget : public UEvoUserWidget
{
	GENERATED_BODY()

public:
	/** Warning: said last, in ember ("click again to confirm"). Shown at a glance while the player aims: three species at most. */
	void Tell(const FEvoStakes& Stakes, const FText& Warning);

protected:
	virtual void NativeConstruct() override;

	/** Headline: a few words, or the first value before and after. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> TitleText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> KindText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> ValuePart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> BeforeText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> ArrowSign;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> AfterText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> CellsText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoTrack> Scale;
	/** The other values that change, then the facts, one line each. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> ChangesText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> FactsText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> OthersText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> PossiblePart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> PossibleText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> WarningText;

private:
	static constexpr int32 MaxGroups = 3;
	/** Rows of the species: "Group0", "Portrait0", "GroupText0"... */
	UPROPERTY(Transient) TObjectPtr<UWidget> Rows[MaxGroups];
	UPROPERTY(Transient) TObjectPtr<UEvoPortraitDisc> Portraits[MaxGroups];
	UPROPERTY(Transient) TObjectPtr<UTextBlock> Names[MaxGroups];
};
