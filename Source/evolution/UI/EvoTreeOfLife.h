// Evolution — the tree of life, lying in time: one branch for each species, as thick as they are many, cut where the last one died.

#pragma once

#include "CoreMinimal.h"
#include "Components/Widget.h"
#include "UI/EvoTimeline.h"
#include "EvoTreeOfLife.generated.h"

class SEvoTreeOfLife;

/** A species of the tree. A mother always comes before her daughters. */
struct FEvoBranch
{
	int32 SpeciesId = INDEX_NONE;
	/** Its mother, by her place in the list. */
	int32 Parent = INDEX_NONE;
	float Born = 0.f;
	/** Below 0: it lives. */
	float End = -1.f;
	/** Time, animals. */
	TArray<FVector2f> Number;
	int32 Alive = 0;
	FText Name;
	/** What set it apart from its mother, in two lines. */
	FText SplitTitle;
	FText SplitLine;
	/** How it ended. */
	FText EndLine;
	/** How much it shows (1: as usual). */
	float Shade = 1.f;
};

/**
 * Places of the branches. At each moment the living species share the height in equal parts, in an order fixed for ever; each birth and each end
 * share it again, and every branch glides to its place along the same curve over the same length. Two branches in order stay in order: none ever
 * crosses another, whatever their number.
 */
struct EVOLUTION_API FEvoTreeLayout
{
	/** Left end, where time stops on the right, and what a branch needs to reach a new place. */
	float X0 = 160.f, XN = 1330.f, W = 140.f, Top = 46.f, Height = 470.f;
	float From = 0.f, Now = 1.f;
	/** From top to bottom. */
	TArray<int32> Order;

	void Build(TConstArrayView<FEvoBranch> Branches);
	float ToX(float Time) const { return X0 + (XN - X0) * (Time - From) / FMath::Max(Now - From, 1.f); }
	float ToTime(float X) const { return FMath::Min(From + (X - X0) / FMath::Max(XN - X0, 1.f) * (Now - From), Now); }
	float GetRight() const { return XN + W; }
	float GetY(int32 Branch, float X) const;

private:
	struct FStep { float X, Delta; };
	/** Changes of place of each branch. */
	TArray<TArray<FStep>> Steps;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FEvoBranchPicked, int32, SpeciesId);

/** Draws the tree and answers the mouse. The portraits at both ends belong to the page, which asks where they go. */
UCLASS()
class EVOLUTION_API UEvoTreeOfLife : public UWidget
{
	GENERATED_BODY()

public:
	void SetTree(TArray<FEvoBranch>&& InBranches, TArray<FEvoTimeTick>&& InTicks, float InNow);
	/** The species whose way is lit, from the root of the lineage to it. */
	void SetChosen(int32 SpeciesId);
	int32 GetChosen() const { return Chosen; }
	const TArray<FEvoBranch>& GetBranches() const { return Branches; }
	const FEvoTreeLayout& GetLayout() const { return Layout; }

	/** Height of a species at the right end, or of the root at the left one (root: INDEX_NONE), in the pixels of the widget. Below 0: not there. */
	float GetPlace(int32 SpeciesId) const;
	/** The species under the mouse (its branch, or where it left its mother), and where. */
	int32 GetHot(FVector2D& OutPlace) const;
	/** What is written on the tree, for the checks: never over a branch, never over other words. */
	TArray<FSlateRect> GetWords() const;
	/** Triangles sent to the screen for the branches at the last frame (checks: a tree without them is a tree without branches). */
	int32 GetNumTriangles() const;

	UPROPERTY(BlueprintAssignable, Category = "Tree")
	FEvoBranchPicked OnPicked;

	/** Room kept on the right for the names of the living. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tree")
	float Right = 450.f;

	virtual void ReleaseSlateResources(bool bReleaseChildren) override;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	friend class SEvoTreeOfLife;
	void Changed();
	TArray<FEvoBranch> Branches;
	TArray<FEvoTimeTick> Ticks;
	FEvoTreeLayout Layout;
	float Now = 1.f;
	int32 Chosen = INDEX_NONE;
	TSharedPtr<SEvoTreeOfLife> Drawing;
};
