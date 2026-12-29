// Evolution — the line of the bottom: species alive, energy, families of tools, lenses.

#pragma once

#include "CoreMinimal.h"
#include "Powers/EvoShelf.h"
#include "UI/EvoUserWidget.h"
#include "UI/Kit/EvoButton.h"
#include "EvoBottomLineWidget.generated.h"

class UButton;
class UEvoSpeciesStripWidget;
class UImage;
class UTextBlock;
class UTexture2D;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FEvoShelfEvent, EEvoShelf, Shelf);

/** A pictogram over its word: opens a shelf, and turns to ivory while it is open. */
UCLASS(Abstract)
class EVOLUTION_API UEvoShelfButtonWidget : public UEvoUserWidget
{
	GENERATED_BODY()

public:
	void SetOpen(bool bInOpen);
	bool IsOpen() const { return bOpen; }

	/** What it opens, its sign and its word: set on each instance in the Widget Blueprint of the line. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shelf") EEvoShelf Shelf = EEvoShelf::None;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shelf") TObjectPtr<UTexture2D> Picture;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shelf") FText Word;

	UPROPERTY(BlueprintAssignable, Category = "Evolution|UI")
	FEvoShelfEvent OnPressed;

protected:
	virtual void NativePreConstruct() override;
	virtual void NativeConstruct() override;
	UFUNCTION() void HandleClicked() { OnPressed.Broadcast(Shelf); }
	void Paint();

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoButton> Button;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> Sign;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> Label;

private:
	bool bOpen = false;
};

/** Always the same size and the same places, whatever is open. */
UCLASS(Abstract)
class EVOLUTION_API UEvoBottomLineWidget : public UEvoUserWidget
{
	GENERATED_BODY()

public:
	/** bLens: a map is laid over the planet, whoever asked for it: the lenses are lit too. */
	void SetOpen(EEvoShelf Shelf, bool bLens = false);
	UEvoSpeciesStripWidget* GetSpecies() const { return Species; }
	const TArray<UEvoShelfButtonWidget*>& GetButtons() const { return Buttons; }

	UPROPERTY(BlueprintAssignable, Category = "Evolution|UI")
	FEvoShelfEvent OnPressed;

	virtual bool ReadTip(const FVector2D& ScreenPoint, FEvoTip& OutTip, FGeometry& OutAnchor) const override;

protected:
	virtual void NativeConstruct() override;
	virtual void Refresh() override;
	UFUNCTION() void HandlePressed(EEvoShelf Shelf) { OnPressed.Broadcast(Shelf); }

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoSpeciesStripWidget> Species;
	/** Hidden, its place kept, when the level does not count the energy. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> EnergyPart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> EnergyText;
	/** Energy and families, in the middle of the line. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> Middle;

private:
	/** Shelf buttons of the line, wherever the Widget Blueprint puts them. */
	TArray<UEvoShelfButtonWidget*> Buttons;
};
