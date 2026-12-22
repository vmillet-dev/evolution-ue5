// Evolution — the large announcement: a first, a species gone, a goal reached.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoUserWidget.h"
#include "EvoBannerWidget.generated.h"

class UButton;
class UEvoPortraitDisc;
class UImage;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UTextBlock;
class UTexture;
struct FEvoNews;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FEvoBannerAnswer, int32, NewsId);

/**
 * At the top of the screen, in front of everything, one at a time (UEvoNewsSubsystem): the animal in 3D, what happened, the way to the place and to the
 * chronicle. In front of a dialog it shrinks to a strip that lets the mouse through.
 */
UCLASS(Abstract)
class EVOLUTION_API UEvoBannerWidget : public UEvoUserWidget
{
	GENERATED_BODY()

public:
	/** The announcement of the moment (null: none): the one before fades out first. */
	void Tell(const FEvoNews* News, bool bInCompact);
	int32 GetNews() const { return NewsId; }
	bool IsCompact() const { return bCompact; }

	virtual bool CoversPoint(const FVector2D& ScreenPoint) const override;

	UPROPERTY(BlueprintAssignable, Category = "Evolution|UI") FEvoBannerAnswer OnGo;
	UPROPERTY(BlueprintAssignable, Category = "Evolution|UI") FEvoBannerAnswer OnWhy;
	UPROPERTY(BlueprintAssignable, Category = "Evolution|UI") FEvoBannerAnswer OnClosed;

protected:
	virtual void NativeConstruct() override;
	virtual void Refresh() override;
	UFUNCTION() void HandleGo() { OnGo.Broadcast(NewsId); }
	UFUNCTION() void HandleWhy() { OnWhy.Broadcast(NewsId); }
	UFUNCTION() void HandleClose() { OnClosed.Broadcast(NewsId); }

	/** Blueprint hook (play a sound, an animation...). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Evolution|UI")
	void OnBannerShown(const FText& Title, const FText& Subtitle);

	/** The large form, and the strip in front of a dialog. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> Whole;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> Strip;

	/** The whole body of a species, or a pictogram. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> Figure;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> SignPart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> Sign;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> KickerText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> TitleText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> SubtitleText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> Answers;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> GoPart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> GoButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> WhyPart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> WhyButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> CloseButton;

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoPortraitDisc> StripPortrait;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> StripSign;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> StripKicker;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> StripTitle;

	/** M_UIAnimal. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Banner")
	TObjectPtr<UMaterialInterface> FigureMaterial;

	/** Pixels of the title, smaller when it does not fit on a line, and the width of the words. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Banner") float TitleSize = 42.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Banner") float LongTitleSize = 32.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Banner") float WordsWidth = 506.f;

private:
	int32 NewsId = INDEX_NONE;
	int32 Serial = INDEX_NONE;
	int32 SpeciesId = INDEX_NONE;
	/** The animal photographed in place of the typical one of its species. */
	int32 CreatureId = INDEX_NONE;
	bool bCompact = false;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Body;
	UPROPERTY(Transient) TObjectPtr<UTexture> Picture;
};
