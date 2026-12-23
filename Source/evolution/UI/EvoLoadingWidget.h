// Evolution — on the way to another world.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoUserWidget.h"
#include "Engine/Texture2D.h"
#include "UObject/StrongObjectPtr.h"
#include "EvoLoadingWidget.generated.h"

class UEvoFigure;
class UEvoGlobeDisc;
class UImage;
class UTextBlock;
struct FEvoFaceForm;

/** What the screen says on the way: the same on both sides of the journey. */
struct FEvoJourney
{
	uint32 Planet = 0;
	int32 Moment = 0;
	FText Place;
	FText Sentence;
	/** Where the camera stood when it was left (altitude 0: not known). */
	FQuat View = FQuat::Identity;
	float ViewAltitude = 0.f;
	/** The screen as it is left, when it is already the place where one goes (a planet just made). */
	TStrongObjectPtr<UTexture2D> Picture;
	/** Or its planet, painted, when nobody has ever been there. */
	TStrongObjectPtr<UTexture2D> Globe;
};

/**
 * Covers the screen in the world that is left, while the other one is read by another thread; then, on the other side, stays until that world is dressed, and fades.
 * Shows the planet as the player left it, or its globe and one of its animals, and a sentence of its history.
 */
UCLASS(Abstract)
class EVOLUTION_API UEvoLoadingWidget : public UEvoUserWidget
{
	GENERATED_BODY()

public:
	/** Reads that moment and goes there. Failed: nothing has moved, the screen is given back. */
	void Leave(const FEvoJourney& Where, TFunction<void(const FText&)> Failed);
	/** Somewhere made on the spot (a new planet): covered, then Go is called. */
	void LeaveFor(const FEvoJourney& Where, TFunction<void()> Go);
	/** The other side. */
	void Arrive(const FEvoJourney& From);

	/** Share of the line that is full, from 0 to 1 (checks). */
	float GetShare() const { return Share; }
	bool IsCovering() const { return bCovers; }
	bool ShowsPicture() const { return bPictured; }

	/** Checks: the screen covers, and waits there before it changes worlds. */
	static inline bool bHold = false;

protected:
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& Geometry, float InDeltaTime) override;

	/** The world as it was left, over the whole screen; without it, the globe and an animal. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> PicturePart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> Picture;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> GlobePart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoGlobeDisc> Globe;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoFigure> Figure;
	/** Night rising from the bottom, for the words. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> Shade;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> PlaceText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> SentenceText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<class UEvoTrack> Line;

	/** Real seconds the other world takes to dress before it is shown, and to appear. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loading") float Dressing = 0.45f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loading") float Reveal = 0.5f;

private:
	enum class EStep : uint8 { Idle, Covering, Reading, Going, Arriving, Revealing, GivingBack };
	void Dress();
	EStep Step = EStep::Idle;
	FEvoJourney Journey;
	TFunction<void(const FText&)> OnFailed;
	TFunction<void()> OnCovered;
	UPROPERTY(Transient) TObjectPtr<UTexture2D> ShadeTexture;
	double Since = 0.;
	int32 Frames = 0;
	float Share = 0.f;
	float Longitude = 0.f;
	bool bCovers = false, bPictured = false;
};
