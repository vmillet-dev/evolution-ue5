// Evolution — sheet of an animal: its life, its body, its family, the places that suit it.

#pragma once

#include "CoreMinimal.h"
#include "Genetics/EvoGenome.h"
#include "Simulation/EvoCreatureTypes.h"
#include "UI/EvoPageWidget.h"
#include "EvoAnimalPageWidget.generated.h"

class UEvoAimWidget;
class UEvoAssetRow;
class UEvoFactRow;
class UEvoFactorRow;
class UEvoFigure;
class UEvoGaugeRow;
class UEvoPictureRow;
class UEvoPortraitDisc;
class UEvoPortraitRow;
class UEvoTabRow;
class UEvoTimeline;
class UEvoTrack;
class UImage;
class UPanelWidget;
class USizeBox;
class UTextBlock;
struct FEvoCreature;
struct FEvoSpecies;

UENUM()
enum class EEvoAnimalTab : uint8
{
	Life,
	Body,
	Family,
	Place
};

/**
 * Opened from the card of an animal, or from the portrait of a relative. The sentence first; a box adds the numbers to each tab, down to every gene.
 * An animal that died keeps its sheet: the records tell its dates and its family, and its body only when it was remarkable enough to be kept. A body
 * is never made up: without one, the grey portrait of its species stands there.
 */
UCLASS(Abstract)
class EVOLUTION_API UEvoAnimalPageWidget : public UEvoPageWidget
{
	GENERATED_BODY()

public:
	void Show(int32 CreatureId);
	int32 GetCreature() const { return Creature; }
	void ShowTab(EEvoAnimalTab InTab);
	virtual int32 GetSubject() const override { return Creature; }
	virtual void ShowSubject(int32 Subject) override { Show(Subject); }
	virtual FText GetPageName() const override;
	EEvoAnimalTab GetTab() const { return Tab; }
	void SetNumbers(bool bShown);
	bool HasNumbers() const { return bNumbers; }
	/** Relatives shown by the family tab, in order. */
	const TArray<int32>& GetRelatives() const { return Relatives; }
	/** Its photographs on the first tab, by number. */
	const TArray<int32>& GetShots() const { return Shots; }

	/** The portrait of an animal, living or not: its own body when it is known, the grey one of its species otherwise. */
	static void ShowPortrait(UEvoPortraitDisc& Disc, const UWidget& Context, int32 CreatureId);
	/** The body of an animal kept by the records of its species. False: nothing was kept. */
	static bool FindKeptBody(const FEvoSpecies& Species, int32 CreatureId, FEvoGenome& Out);

	static constexpr int32 MaxRelatives = 16;

protected:
	virtual void DeclareLayout(FEvoLayoutReader& Layout) override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& Geometry, float InDeltaTime) override;
	virtual void Refresh() override;

	UFUNCTION() void HandleFollow();
	UFUNCTION() void HandleSpecies();
	UFUNCTION() void HandleNumbers() { SetNumbers(!bNumbers); }
	UFUNCTION() void HandleTab(int32 Index) { ShowTab(EEvoAnimalTab(Index)); }
	UFUNCTION() void HandleKin(int32 CreatureId) { Show(CreatureId); }
	UFUNCTION() void HandleShot(int32 Number);
	UFUNCTION() void HandleOthers() { ++KinGroup; RefreshNow(); }

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoFigure> Figure;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<USizeBox> LeftColumn;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> NameText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> KindText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> RankText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> FollowButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> FollowText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> SpeciesButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> NumbersButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> NumbersMark;

	// ---- Its life
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> WantText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> WhyText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UPanelWidget> NeedPart;
	/** "All the rest is fine", with its sign, then what is fine; or what else it feels. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> FineTitle;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> FineText;
	/** Those close to it now (or those it leaves); in their place, its photographs when the player has taken some. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> AroundPart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> AroundTitle;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UPanelWidget> ShotsPart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UPanelWidget> NearPart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> NearNone;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoTimeline> LifeLine;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoPortraitDisc> TodayDisc;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> LifeNumbers;

	// ---- Its body
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UPanelWidget> BodyPart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> CompareTitle;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> AssetNone;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UPanelWidget> OriginBars;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> OriginCount;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> OriginNone;
	/** Every gene, in place of the rest, when the numbers are shown. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> GenePart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> BodyNumbers;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> GeneNames;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> GeneValues;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> GeneMeans;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> GeneFrom;

	// ---- Its family
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoAimWidget> FamilyLinks;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> FamilyText;
	/** Those who have no place in the tree: shown in turn. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> OthersButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> OthersText;

	// ---- The places
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UPanelWidget> PlacePart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> LandHelp;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> FoodNone;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> FoodMore;

	/** In place of a tab that needs the body when nobody kept it. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> LostText;

private:
	static constexpr int32 MaxNeeds = 3;
	static constexpr int32 MaxNear = 5;
	static constexpr int32 MaxShots = 3;
	static constexpr int32 MaxSkills = 5;
	static constexpr int32 MaxAssets = 3;
	static constexpr int32 MaxFactors = 3;
	static constexpr int32 MaxLands = 6;
	static constexpr int32 MaxFoods = 3;

	/** Who is read: a living animal, or what is left of it. */
	struct FSubject
	{
		const FEvoCreature* Living = nullptr;
		int32 Record = INDEX_NONE;
		int32 SpeciesId = INDEX_NONE;
		int32 Archetype = 0;
		bool bBody = false;
		FEvoGenome Genome;
		FEvoPhenotype Phenotype;
		int32 Cell = INDEX_NONE;
	};
	bool ReadSubject(FSubject& Out) const;
	void ReadLife(const FSubject& One);
	void ReadBody(const FSubject& One);
	void ReadGenes(const FSubject& One);
	void ReadFamily(const FSubject& One);
	void ReadPlaces(const FSubject& One);
	/** A few cells of the planet at each frame: which lands would feed it. */
	void CountLands();
	void ApplyTab();
	/** Everything about another animal than the one kept in the caches. */
	void Forget();

	int32 Creature = INDEX_NONE;
	EEvoAnimalTab Tab = EEvoAnimalTab::Life;
	/** Kept from one sheet to the next, for the whole session. */
	static bool bNumbers;

	/** Measured once a second: the skills of its species. */
	struct FSkill { FText Name; float Own = 0.f, Mean = 0.f, Most = 0.f; int32 Rank = 0; };
	TArray<FSkill> Skills;
	int32 Compared = 0;
	double SkillClock = 0.;
	bool bBodyRead = false;

	/** Share of the cells of each biome where it would live, in the layer its body does best in, counted along the frames. */
	struct FLand { int32 Cells = 0, Good = 0; float Balance = 0.f; };
	TArray<FLand> Lands;
	int32 NextCell = 0;
	FEvoCreature CountedBody;
	bool bCounting = false;

	/** Shown by the family tab, by number of button, and the near ones of the first tab. */
	TArray<int32> Relatives, Near;
	TArray<int32> Shots;
	/** Which of the relatives without a place are shown in the tree now. */
	int32 KinGroup = 0;
	float LastWidth = 0.f;

	// ---- The rows it writes in (UI/Kit/EvoRows.h)
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UPanelWidget> TabBar;
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoTabRow>> TabRows;
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoGaugeRow>> NeedRows;
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoPictureRow>> ShotRows;
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoPortraitRow>> NearRows;
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoGaugeRow>> SkillRows;
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoAssetRow>> AssetRows;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UPanelWidget> OriginWords;
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoFactRow>> OriginRows;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UPanelWidget> FamilyPart;
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoPortraitRow>> KinRows;
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoFactorRow>> FactorRows;
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoGaugeRow>> LandRows;
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoFactRow>> FoodRows;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UPanelWidget> TabArea;
	UPROPERTY(Transient) TArray<TObjectPtr<UPanelWidget>> Tabs;
	UPROPERTY(Transient) TArray<TObjectPtr<UPanelWidget>> OriginSlices;
};
