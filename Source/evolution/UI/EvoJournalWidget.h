// Evolution — event journal (left side, collapsible) and its entries.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoUserWidget.h"
#include "Narrative/EvoJournalSubsystem.h"
#include "EvoJournalWidget.generated.h"

class UScrollBox;
class UButton;
class UTextBlock;
class UBorder;
class UWidget;

/** One line of the journal: time, coloured category, sentence and a "go" button. */
UCLASS(Abstract)
class EVOLUTION_API UEvoJournalEntryWidget : public UEvoUserWidget
{
	GENERATED_BODY()

public:
	void Setup(const FEvoJournalEntry& InEntry);

protected:
	virtual void NativeConstruct() override;

	UFUNCTION() void HandleGo();

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> TimeText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> MessageText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> GoButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UBorder> CategoryMarker;

	/** Colour per category (index = EEvoJournalCategory). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Style")
	TArray<FLinearColor> CategoryColors = {
		FLinearColor(0.55f, 0.65f, 0.75f), FLinearColor(0.35f, 0.85f, 0.75f), FLinearColor(0.70f, 0.60f, 1.00f),
		FLinearColor(1.00f, 0.40f, 0.35f), FLinearColor(1.00f, 0.78f, 0.35f), FLinearColor(0.45f, 0.75f, 1.00f) };

private:
	FEvoJournalEntry Entry;
};

/** "What is happening": generated sentences, newest at the bottom. */
UCLASS(Abstract)
class EVOLUTION_API UEvoJournalWidget : public UEvoUserWidget
{
	GENERATED_BODY()

public:
	bool IsExpanded() const { return bExpanded; }

protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	UFUNCTION() void HandleEntryAdded(const FEvoJournalEntry& Entry);
	UFUNCTION() void HandleToggle();
	UFUNCTION() void Filter();
	void Rebuild();
	bool bDiscoveries = false;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UButton> FilterButton;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> FilterText;

	void AddEntryWidget(const FEvoJournalEntry& Entry);

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UScrollBox> EntryList;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> ToggleButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> ToggleText;

	/** Collapsed when the journal is folded. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> Body;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Journal")
	TSubclassOf<UEvoJournalEntryWidget> EntryClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Journal")
	int32 MaxVisibleEntries = 40;

private:
	bool bExpanded = true;
};
