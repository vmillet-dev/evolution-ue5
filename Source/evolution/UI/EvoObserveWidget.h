// Evolution — watching without the interface, and keeping a picture of it.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoUserWidget.h"
#include "EvoObserveWidget.generated.h"

class UButton;
class UEvoTrack;
class UImage;
class UTextBlock;
class UTexture2D;

/** Shape of the photograph. */
UENUM(BlueprintType)
enum class EEvoFraming : uint8
{
	/** All that is on the screen. */
	Free,
	/** Sixteen by nine. */
	Wide,
	Square
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FEvoObserveEvent);

/**
 * Nothing stays on the screen: after three seconds without the mouse the controls leave, and come back when it moves. The player turns the planet as usual, chooses a shape, an hour and whether
 * time goes on, then takes a picture, without any of this on it. The game prints a postcard of it, a name and a place, and the album keeps both.
 * The hour is that of the light on the screen only: the living go on with theirs, and it comes back when one leaves.
 */
UCLASS(Abstract)
class EVOLUTION_API UEvoObserveWidget : public UEvoUserWidget
{
	GENERATED_BODY()

public:
	/** bAgain: after a look at the album, with the same light. */
	void Enter(bool bAgain = false);
	void Leave();
	bool IsOn() const { return bOn; }

	UFUNCTION() void Shoot();
	void SetFraming(EEvoFraming InFraming);
	/** Of the place in the middle of the screen, 0 to 24. Below 0: the hour it really is. */
	void SetHour(float InHour);
	/** The one shown, chosen or not. */
	float GetHour() const;

	/** What the picture takes of the screen, in its own pixels. */
	FBox2D GetFrameBox(const FVector2D& Size) const;
	/** Who the picture is of: the animal chosen, otherwise the one closest to the middle (INDEX_NONE: a landscape). */
	int32 GetSubject() const { return Subject; }
	FText GetTitle() const { return Title; }
	FText GetLine() const { return Line; }

	/** The mouse has moved, or something was asked: the controls are there for a while. */
	void Wake();
	bool IsAsleep() const { return bAsleep; }
	/** Tells where the mouse is, and whether it is turning the planet. */
	void Watch(const TOptional<FVector2D>& Mouse, bool bTurning);

	/** Its controls only. */
	virtual bool CoversPoint(const FVector2D& ScreenPoint) const override;

	/** "In the early morning", "at night": after a name; "morning": beside the slider. */
	static FText SayHour(float Hour, bool bShort);
	/** Pictograms it asks for by name (EvoStyleBuilder). */
	static TArray<FName> GetSigns() { return { TEXT("Play"), TEXT("Pause") }; }

	/** Number of the last photograph kept, or of none; why it was refused. */
	int32 GetLastPhoto() const { return LastPhoto; }
	bool IsShooting() const { return bShooting; }
	const FText& GetSaid() const { return Said; }

	/** Back to the game; to the photographs. */
	UPROPERTY(BlueprintAssignable, Category = "Observe") FEvoObserveEvent OnLeave;
	UPROPERTY(BlueprintAssignable, Category = "Observe") FEvoObserveEvent OnAlbum;

	/** Seconds without the mouse before the controls leave. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Observe", meta = (ClampMin = "0.5")) float SleepAfter = 3.f;

protected:
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& Geometry, float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override;
	virtual void Refresh() override;

	UFUNCTION() void HandleFree() { SetFraming(EEvoFraming::Free); }
	UFUNCTION() void HandleWide() { SetFraming(EEvoFraming::Wide); }
	UFUNCTION() void HandleSquare() { SetFraming(EEvoFraming::Square); }
	UFUNCTION() void HandleLight(float Value) { SetHour(24.f * Value); }
	UFUNCTION() void HandleTime();
	UFUNCTION() void HandleLeave() { OnLeave.Broadcast(); }
	UFUNCTION() void HandleAlbum() { OnAlbum.Broadcast(); }

	/** Everything that leaves together. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> Controls;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> Caption;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> TitleText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> LineText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> FramePart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> LightPart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> FreeButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> WideButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> SquareButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> FreeText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> WideText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> SquareText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> FreeMark;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> WideMark;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> SquareMark;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> ShootButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> LightText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoTrack> LightTrack;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> TimeButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> TimeSign;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> LeaveButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> LeaveKeyText;
	/** What became of the last picture: a small view of it, and a sentence. */
	/** Night under the controls. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> Shade;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> KeptPart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> KeptPicture;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> KeptText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> AlbumButton;
	/** The light of the shutter. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> Flash;

private:
	void FindSubject();
	class AEvoSkyEnvironment* GetSky() const;
	/** Direction, from the centre of the planet, of the place in the middle of the screen. */
	FVector GetPlace() const;

	EEvoFraming Framing = EEvoFraming::Wide;
	bool bOn = false, bAsleep = false, bShooting = false;
	float Hour = -1.f;
	float HourBefore = -1.f;
	int32 Subject = INDEX_NONE;
	FText Title, Line, Said;
	int32 LastPhoto = 0;
	double Moved = 0., Lit = -1.e9, SaidAt = -1.e9;
	TOptional<FVector2D> LastMouse;
	/** The lens that was lit, put aside while one watches. */
	int32 LensBefore = 0;
	void SetWorldBare(bool bBare);
};
