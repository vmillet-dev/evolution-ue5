// Evolution — two populations of a species face to face.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoPageWidget.h"
#include "UI/EvoCompareTell.h"
#include "EvoComparisonPageWidget.generated.h"

class UBorder;
class UEvoPortraitDisc;
class UImage;
class UTextBlock;
class UTexture2D;

/**
 * The two places stand face to face, photographed by the camera of the player while the page hides the world (UEvoPhotoSubsystem). Above, the result in
 * a sentence; below, one column of lines, the widest gap first, each bar leaning to the side it favours. With a single population the page offers the
 * experiment that makes two of them: the twin colonies.
 */
UCLASS(Abstract)
class EVOLUTION_API UEvoComparisonPageWidget : public UEvoPageWidget
{
	GENERATED_BODY()

public:
	void Show(int32 SpeciesId);
	int32 GetSpecies() const { return Species; }
	virtual int32 GetSubject() const override { return Species; }
	virtual void ShowSubject(int32 Subject) override { Show(Subject); }
	virtual FText GetPageName() const override;
	virtual bool GoBack() override;
	/** In the middle, between the two places. */
	virtual float GetBannerLeft() const override { return 10000.f; }
	virtual float GetBannerTop() const override;

	const FEvoGapReading& GetReading() const { return Reading; }
	/** There is something to compare (otherwise the page offers the experiment). */
	bool IsReady() const { return bReady; }
	bool IsUnfolded() const { return bUnfolded; }
	int32 GetNumShown() const { return NumShown; }
	/** The photograph of a place has come. */
	bool HasPicture(int32 Side) const { return Seen[Side & 1] == EPicture::There; }
	/** The place each letter leads to. */
	int32 GetPlace(int32 Side) const { return Places[Side & 1]; }

	UFUNCTION() void HandleFold();
	UFUNCTION() void HandleKeep();
	UFUNCTION() void HandleSettle();

	virtual bool ReadTip(const FVector2D& ScreenPoint, FEvoTip& OutTip, FGeometry& OutAnchor) const override;

	/** How close the camera stands for the two pictures (fraction of the radius of the planet), when there is nobody to look at. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Comparison", meta = (ClampMin = "0.05"))
	float PictureAltitude = 0.1f;

	/** Otherwise, how many times the length of the animal: large or small, it takes the same place. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Comparison", meta = (ClampMin = "1"))
	float PictureLengths = 5.5f;

	/** How low its feet stand on the picture (0: top, 1: bottom): the lines of the page hide the lower half. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Comparison", meta = (ClampMin = "0", ClampMax = "1"))
	float PictureStand = 0.45f;

protected:
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& Geometry, float InDeltaTime) override;
	virtual void Refresh() override;
	virtual void OnClosed() override;

	UFUNCTION() void HandleSeeA() { See(0); }
	UFUNCTION() void HandleSeeB() { See(1); }

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UBorder> Cover;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> PictureA;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> PictureB;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> Shade;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoPortraitDisc> Portrait;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> HeadlineText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> StoryText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> ReadyPart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> EmptyPart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> SinceText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> FoldButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> FoldText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> SeeAButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> SeeBButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> KeepButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> KeepText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> SettleButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> SettleNote;

private:
	enum class EPicture : uint8 { None, Asked, There };
	static constexpr int32 MaxLines = 28;
	static constexpr int32 MostShown = 6;

	void ReadPair();
	/** What the experiment would need, or why it cannot be done here. */
	void ReadOffer();
	int32 FindTool() const;
	void TakePictures();
	void ReceivePicture(int32 Side, int32 Ticket, UTexture2D* Picture);
	void See(int32 Side);

	int32 Species = INDEX_NONE;
	FEvoGapReading Reading;
	bool bReady = false;
	bool bUnfolded = false;
	int32 NumShown = 0;
	double Clock = 0.;
	/** What the button has already written in the chronicle. */
	FString Kept;
	int32 Places[2] = { INDEX_NONE, INDEX_NONE };
	/** The land (or the site) each picture shows. */
	int32 Shown[2] = { INDEX_NONE, INDEX_NONE };
	EPicture Seen[2] = { EPicture::None, EPicture::None };
	/** A picture asked for by an earlier opening is thrown away. */
	int32 Round = 0;
};
