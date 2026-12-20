// Evolution — choices made before a game starts: planet, life, free evolution, seed, model or challenge.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoUserWidget.h"
#include "Save/EvoRecords.h"
#include "EvoNewGameWidget.generated.h"

class UButton;
class UCheckBox;
class UEditableTextBox;
class UEvoChoiceButtonWidget;
class UEvoLevelDefinition;
class UScrollBox;
class UTextBlock;

/**
 * Starting worlds of the default level, models shaped by the player, then challenges. What restricts a game is written here,
 * before the start: the tools it allows, what they cost, its goals and its limits.
 */
UCLASS(Abstract)
class EVOLUTION_API UEvoNewGameWidget : public UEvoUserWidget
{
	GENERATED_BODY()

public:
	DECLARE_DELEGATE(FOnClosed);
	FOnClosed OnClosed;

	void Open();
	/** Chooses the row of that name: world Id, slot of a model, or name of a challenge (tests, captures). */
	bool Choose(const FString& Key);
	FString GetDescription() const;
	UEvoLevelDefinition* GetLevel() const;
	FEvoGameSetup GetChosenSetup() const;
	/** In words: goals, limits, tools and costs of a level. */
	static FText DescribeRules(const UEvoLevelDefinition& Level);
	static FText DescribeRecord(const FEvoGameRecord& Record);

protected:
	virtual void NativeConstruct() override;
	virtual void Refresh() override;

	UFUNCTION() void HandleChoice(int32 Index);
	UFUNCTION() void HandleStart();
	UFUNCTION() void HandleBack();
	UFUNCTION() void HandleRandomSeed();
	UFUNCTION() void HandleDelete();
	UFUNCTION() void HandleOption(bool bChecked);
	UFUNCTION() void HandleSeed(const FText& Text, ETextCommit::Type Method);

	UPROPERTY(EditAnywhere, Category = "New game") TSubclassOf<UEvoChoiceButtonWidget> EntryClass;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UScrollBox> ChoiceList;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> Heading;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> Description;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> Options;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UCheckBox> LifeCheck;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> LifeText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UCheckBox> FreeCheck;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEditableTextBox> SeedBox;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> RandomButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> StartButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> StartText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> BackButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> DeleteButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> DeleteText;

private:
	enum class EKind : uint8 { World, Model, Challenge };
	struct FChoice
	{
		EKind Kind = EKind::World;
		FString Key;
		FText Label;
		FName World;
		FEvoModelInfo Model;
		TWeakObjectPtr<UEvoLevelDefinition> Level;
	};
	void Gather();
	void ShowSeed();
	const FChoice* Current() const { return Choices.IsValidIndex(Chosen) ? &Choices[Chosen] : nullptr; }
	bool HasLand() const;

	TArray<FChoice> Choices;
	int32 Chosen = 0;
	int32 Seed = 0;
	bool bConfirmDelete = false;
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoLevelDefinition>> Levels;
};
