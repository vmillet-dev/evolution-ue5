// Evolution — the album: the photographs of the player, a part of the collection.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoUserWidget.h"
#include "EvoAlbumViewWidget.generated.h"

class UEvoAlbumSubsystem;
class UEvoPictureRow;
class UButton;
class UImage;
class UPanelWidget;
class UTextBlock;
struct FEvoPhotoCard;

/**
 * Small pictures of every planet, the last taken first; then one of them in large, as the postcard it is, with what can be done with it: meet the animal, open the folder, take it away.
 * Taking one away asks first, because nothing brings it back. The collection shows this part and refreshes it.
 */
UCLASS(Abstract)
class EVOLUTION_API UEvoAlbumViewWidget : public UEvoUserWidget
{
	GENERATED_BODY()

public:
	/** The whole album (0), or one photograph in large. bInDirect: asked for from elsewhere, one step back leads there again. */
	void Show(int32 Number, bool bInDirect = false);
	int32 GetShown() const { return Shown; }
	bool IsAsking() const { return bAsking; }
	/** One step back inside the album. False: the page itself has to go back. */
	bool GoBack();
	/** The page is left: for the sheet it led to it stays as it is, otherwise the album is found whole next time. */
	void OnLeft();
	FText GetSummary() const;
	/** Photo (its place on the page), Turn and Next (-1, 1), Close, Who, Folder, Delete, Keep, Erase, Watch. */
	void RunAction(FName Command, int32 Value);
	virtual bool ReadTip(const FVector2D& ScreenPoint, FEvoTip& OutTip, FGeometry& OutAnchor) const override;

	/** Those of this page, by number. */
	const TArray<int32>& GetListed() const { return Listed; }
	int32 GetNumPages() const;

	/** Is that animal still the one of this number here? A world taken back to an earlier day gives the same numbers to others. */
	static bool IsKnown(const UEvoSimulation& Simulation, const FEvoPhotoCard& Card);
	/** The last photographs of an animal of this world, in the order of its life. */
	static TArray<int32> FindOf(const UWidget& Context, int32 Creature, int32 Most);
	/** Fills a rectangle of that shape (width over height) with a picture: what is too much is left out, on both sides. */
	static void Fill(UImage& Image, class UTexture2D* Picture, float Shape);

	static constexpr int32 MaxThumbs = 24;

protected:
	virtual void DeclareLayout(FEvoLayoutReader& Layout) override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& Geometry, float InDeltaTime) override;
	virtual void Refresh() override;

	UFUNCTION() void HandlePhoto(int32 Place) { RunAction(TEXT("Photo"), Place); }
	UFUNCTION() void HandleListBefore() { RunAction(TEXT("Turn"), -1); }
	UFUNCTION() void HandleListAfter() { RunAction(TEXT("Turn"), 1); }
	UFUNCTION() void HandleBefore() { RunAction(TEXT("Next"), -1); }
	UFUNCTION() void HandleAfter() { RunAction(TEXT("Next"), 1); }
	UFUNCTION() void HandleClose() { RunAction(TEXT("Close"), 0); }
	UFUNCTION() void HandleWho() { RunAction(TEXT("Who"), 0); }
	UFUNCTION() void HandleFolder() { RunAction(TEXT("Folder"), 0); }
	UFUNCTION() void HandleDelete() { RunAction(TEXT("Delete"), 0); }
	UFUNCTION() void HandleKeep() { RunAction(TEXT("Keep"), 0); }
	UFUNCTION() void HandleErase() { RunAction(TEXT("Erase"), 0); }
	UFUNCTION() void HandleWatch() { RunAction(TEXT("Watch"), 0); }

	// ---- Nothing yet
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> EmptyPart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> WatchButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> WatchKeyText;

	// ---- All of them (PhotoBox, Photo, PhotoPlate, PhotoPicture, PhotoTitle, PhotoLine)
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UPanelWidget> ListPart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> ListPager;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> ListPage;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> ListBefore;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> ListAfter;

	// ---- One of them
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> LargePart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> LargeFrame;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> LargePicture;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> LargeNight;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> LargeWords;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> LargeTitle;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> LargeLine;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> LargeBefore;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> LargeAfter;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> LargeClose;
	/** "Kirune, on 23 December 2026". */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> WhereText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> ActionPart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> WhoPart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> WhoButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> WhoText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> FolderButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> DeleteButton;
	/** In place of the orders, before a photograph is taken away. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> QuestionPart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> QuestionText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> KeepButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> EraseButton;

private:
	/** Where its first order leads: its animal, its species, or the planet where it was taken. */
	enum class ELead : uint8 { None, Animal, Species, Planet };
	/** OutPlanet: the kept planet it was taken on, when that is where it leads. */
	ELead FindLead(const FEvoPhotoCard& Card, uint32& OutPlanet) const;
	void ShowList(UEvoAlbumSubsystem& Album);
	void ShowLarge(UEvoAlbumSubsystem& Album);
	void PlaceList();
	void PlaceLarge(const FEvoPhotoCard& Card);

	TArray<int32> Listed;
	int32 Shown = 0;
	int32 Turned = 0;
	bool bDirect = false;
	bool bAsking = false;
	bool bRefused = false;
	bool bLeading = false;
	int32 Columns = 5;
	int32 Rows = 3;
	FVector2D Room = FVector2D::ZeroVector;

	// ---- The rows it writes in (UI/Kit/EvoRows.h)
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoPictureRow>> PhotoRows;
};
