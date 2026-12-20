// Evolution — species inspector (right side): genes, population curve, tolerated temperatures.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoUserWidget.h"
#include "Core/EvoTypes.h"
#include "EvoSpeciesInspectorWidget.generated.h"

class UTextBlock;
class UEditableTextBox;
class UButton;
class UPanelWidget;
class UEvoGeneBarWidget;
class UEvoGraphWidget;

/**
 * Readable genetics: every gene as a bar (mean, spread, followed individual), the population
 * curve with the evolution of a chosen gene, the comfort temperature range and the main cause
 * of death, so the player always understands why a species changes.
 */
UCLASS(Abstract)
class EVOLUTION_API UEvoSpeciesInspectorWidget : public UEvoUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeConstruct() override;
	virtual void Refresh() override;

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> LineageButton;
	UFUNCTION() void HandleLineage();
	/** Page of the species in the codex, and life sheet of the followed animal (or of one of them). */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> CodexButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> LifeButton;
	UFUNCTION() void HandleCodex();
	UFUNCTION() void HandleLife();
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UButton> CompareButton;
	UFUNCTION() void HandleCompare();
	UFUNCTION() void HandlePrevious();
	UFUNCTION() void HandleNext();
	UFUNCTION() void HandleNameCommitted(const FText& Text, ETextCommit::Type CommitMethod);
	UFUNCTION() void HandleGraphGene();

	UPROPERTY(meta=(BindWidget)) TObjectPtr<class UScrollBox> InspectorScroll;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UButton> NeedsButton;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UButton> BiologyButton;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UButton> GenesButton;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> PressureText;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> ComfortText;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> BiologyHeading;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> BiologyText;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> GeneHeading;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> NotesText;
	UFUNCTION() void ShowNeeds();
	UFUNCTION() void ShowBiology();
	UFUNCTION() void ShowGenes();

	void BuildGeneBars();
	void CycleSpecies(int32 Direction);

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEditableTextBox> NameBox;

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> SpeciesName;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> PreviousButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> NextButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> PopulationText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> DetailsText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> GlidingText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UPanelWidget> GeneList;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEvoGraphWidget> Graph;

	/** Cycles which gene is drawn over the population curve. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> GraphGeneButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> GraphLegendText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> FollowText;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inspector")
	TSubclassOf<UEvoGeneBarWidget> GeneBarClass;

private:
	UPROPERTY(Transient)
	TArray<TObjectPtr<UEvoGeneBarWidget>> GeneBars;

	int32 GraphGene = 3;
	int32 DisplayedSpecies = INDEX_NONE;
};
