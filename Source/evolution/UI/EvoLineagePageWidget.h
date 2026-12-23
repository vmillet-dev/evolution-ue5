// Evolution — the tree of life, and three forms of a lineage at the same scale.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoPageWidget.h"
#include "UI/EvoTreeOfLife.h"
#include "Creatures/EvoPortraitSubsystem.h"
#include "EvoLineagePageWidget.generated.h"

class UEvoFigure;
class UEvoPortraitDisc;
class UTextBlock;

/** Which branches show. */
enum class EEvoTreeFilter : uint8 { All, Living, Gone };

/**
 * Above, the tree of one lineage lying in time (UEvoTreeOfLife): a click on a branch or on a name chooses a species, whose way from the root is lit.
 * Below, how it became what it is: the first of its lineage, a form on the way, itself, photographed at the same scale, with what changed between them.
 * Another species can take the place of the first form. "Show the numbers" gives every gene of the three.
 */
UCLASS(Abstract)
class EVOLUTION_API UEvoLineagePageWidget : public UEvoPageWidget
{
	GENERATED_BODY()

public:
	/** bBirth: it has just split from its mother, who stands on the left. */
	void Show(int32 SpeciesId, bool bBirth = false);
	int32 GetSpecies() const { return Species; }
	virtual int32 GetSubject() const override { return Species; }
	virtual void ShowSubject(int32 Subject) override { Show(Subject); }
	virtual FText GetPageName() const override;
	virtual bool GoBack() override;
	virtual float GetBannerLeft() const override { return 700.f; }

	void SetFilter(EEvoTreeFilter InFilter);
	void SetNumbers(bool bShown);
	bool HasNumbers() const { return bNumbers; }
	/** The next species picked in the tree takes the place of the first form; again: the first of the lineage comes back. */
	UFUNCTION() void HandleOther();
	const UEvoTreeOfLife* GetTree() const { return Tree; }
	int32 GetNumForms() const { return Forms.Num(); }
	int32 GetReference() const { return Reference; }

	virtual bool ReadTip(const FVector2D& ScreenPoint, FEvoTip& OutTip, FGeometry& OutAnchor) const override;

protected:
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& Geometry, float InDeltaTime) override;
	virtual void Refresh() override;

	UFUNCTION() void HandlePicked(int32 SpeciesId);
	UFUNCTION() void HandleRoot(int32 SpeciesId);
	UFUNCTION() void HandleFilter0() { SetFilter(EEvoTreeFilter::All); }
	UFUNCTION() void HandleFilter1() { SetFilter(EEvoTreeFilter::Living); }
	UFUNCTION() void HandleFilter2() { SetFilter(EEvoTreeFilter::Gone); }
	UFUNCTION() void HandleNumbers() { SetNumbers(!bNumbers); }
	UFUNCTION() void HandlePage();
	UFUNCTION() void HandleOlder() { Move(-1); }
	UFUNCTION() void HandleNewer() { Move(1); }

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> HeadingText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoTreeOfLife> Tree;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoPortraitDisc> RootPortrait;
	/** With a single species: what splits a herd. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> LonelyText;

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> StoryText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> StoryNote;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> OtherButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> OtherText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> PageButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> OlderButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> NewerButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> FormPart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> NumberPart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> NumbersButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> NumbersMark;

private:
	static constexpr int32 MaxRows = 18;
	static constexpr int32 MaxRoots = 8;

	struct FForm
	{
		FEvoForm Body;
		FText Date;
		float Time = 0.f;
		int32 Generation = 0;
	};
	void ReadTree();
	void ReadForms();
	/** Pictures are asked for again at each refresh: they come a few frames later, and are kept only while someone asks. */
	void ShowPictures();
	void PlaceNames();
	void Move(int32 Step);
	/** Forms kept from the root of the lineage to the species, the oldest first. */
	TArray<const struct FEvoAncestorForm*> ReadHistory(const struct FEvoSpecies& S) const;

	int32 Species = INDEX_NONE;
	/** The species in the place of the first form (INDEX_NONE: the first of the lineage). */
	int32 Reference = INDEX_NONE;
	/** The form in the middle, among those kept (INDEX_NONE: the one that tells the most). */
	int32 MiddleForm = INDEX_NONE;
	int32 NumKept = 0;
	bool bBirth = false;
	bool bPicking = false;
	EEvoTreeFilter Filter = EEvoTreeFilter::All;
	static bool bNumbers;
	TArray<FForm> Forms;
	/** Which form stands in each of the three places (INDEX_NONE: nobody), and the scale they share. */
	int32 Spots[3] = { INDEX_NONE, INDEX_NONE, INDEX_NONE };
	float Scale = 0.f;
	/** Living species of the tree with their name on the right. */
	TArray<int32> Rows;
	double TreeClock = 0., FormClock = 0.;
	float LastWidth = 0.f;
};
