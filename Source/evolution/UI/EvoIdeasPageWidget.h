// Evolution — a milestone is reached: three ideas for this planet, today.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoPageWidget.h"
#include "UI/EvoResearchTell.h"
#include "EvoIdeasPageWidget.generated.h"

class UEvoIdeaRow;
class UBorder;
class UButton;
class UPanelWidget;
class UTextBlock;
class UTexture2D;

/**
 * The nodes that would serve the most here now (EvoResearchTell::GetIdeas), each with what it brings, why, and its price; the picture is a real place or a
 * real animal behind the reason, photographed while the page hides the world. The whole tree is one click away, and the choice can wait. Never opens by itself.
 */
UCLASS(Abstract)
class EVOLUTION_API UEvoIdeasPageWidget : public UEvoPageWidget
{
	GENERATED_BODY()

public:
	virtual void ShowSubject(int32 Subject) override;
	virtual FText GetPageName() const override;
	virtual bool HoldsNews() const override { return true; }

	/** Nodes shown, from left to right (INDEX_NONE: an empty place). */
	const TArray<int32>& GetIdeas() const { return Shown; }
	bool HasPicture(int32 Card) const { return Pictures.IsValidIndex(Card) && Pictures[Card]; }
	/** Another world: its ideas and their pictures are its own. */
	void Forget();
	/** The world still hides behind the night: its camera is taking the pictures. */
	bool IsTaking() const { return Waiting > 0; }

	/** How close the camera stands to a place (fraction of the radius of the planet), and to an animal (times its length). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ideas", meta = (ClampMin = "0.05")) float PlaceAltitude = 0.24f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ideas", meta = (ClampMin = "1")) float AnimalLengths = 5.f;

protected:
	virtual void DeclareLayout(FEvoLayoutReader& Layout) override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& Geometry, float InDeltaTime) override;
	virtual void Refresh() override;
	virtual void OnClosed() override;

	UFUNCTION() void HandleOpen(int32 Node);
	UFUNCTION() void HandleTree();
	UFUNCTION() void HandleLater();

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UBorder> Cover;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> TitleText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> SubtitleText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> TreeButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> LaterButton;

private:
	void TakePictures();
	void ReceivePicture(int32 Card, int32 Ticket, UTexture2D* Picture);

	FEvoReasonReader Reader;
	/** The milestone the ideas are for: they stay the same while its choice waits. */
	FName For;
	int32 Choices = 0;
	TArray<int32> Shown;
	TArray<TArray<FEvoReasonReading>> Why;
	UPROPERTY(Transient) TArray<TObjectPtr<UTexture2D>> Pictures;
	int32 Waiting = 0;
	int32 Round = 0;

	// ---- The rows it writes in (UI/Kit/EvoRows.h)
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UPanelWidget> CardPart;
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoIdeaRow>> CardRows;
};
