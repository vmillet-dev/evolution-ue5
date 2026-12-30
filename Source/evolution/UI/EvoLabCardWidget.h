// Evolution — card of the experimental zone: once placed, what the player wants to know, and the conditions that answer it.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoUserWidget.h"
#include "EvoLabCardWidget.generated.h"

class UButton;
class UEvoAction_ExperimentZone;
class UEvoPickWidget;
class UEvoSettingWidget;
class UTextBlock;
class UWrapBox;

UCLASS(Abstract)
class EVOLUTION_API UEvoLabCardWidget : public UEvoUserWidget
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Laboratory")
	TSubclassOf<UEvoPickWidget> QuestionClass;

	const TArray<TObjectPtr<UEvoPickWidget>>& GetQuestions() const { return Questions; }

protected:
	virtual void NativeConstruct() override;
	virtual void Refresh() override;

	UFUNCTION() void HandleQuestion(int32 Index);
	UFUNCTION() void HandleChanged(int32 Index, float Value);
	UFUNCTION() void HandleRun();
	UFUNCTION() void HandleCompare();
	UEvoAction_ExperimentZone* GetZone() const;

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> InsideText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWrapBox> QuestionBox;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> RunButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> RunText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> RunPrice;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> RunCost;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> CompareButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> CompareText;

private:
	/** Species to compare inside and outside the zone: the most numerous one in it. */
	int32 Subject = INDEX_NONE;
	/** The player prefers to set each condition ("My own way"), even when they fall on a question. */
	bool bOwnWay = false;
	/** World whose first zone has opened on the first question. */
	int32 OpenedWorld = INDEX_NONE;
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoPickWidget>> Questions;
	/** The settings of the Widget Blueprint, in the order of the designer: that of UEvoAction_ExperimentZone::GetSettings. */
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoSettingWidget>> Conditions;
};
