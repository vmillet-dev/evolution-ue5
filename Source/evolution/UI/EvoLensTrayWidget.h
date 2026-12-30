// Evolution — the maps of the world as lenses: four families on the tray of the tools, one tile per map.

#pragma once

#include "CoreMinimal.h"
#include "Planet/EvoLensSet.h"
#include "UI/EvoUserWidget.h"
#include "EvoLensTrayWidget.generated.h"

class UButton;
class UEvoPickWidget;
class UHorizontalBox;
class UTextBlock;

/** Same place and same size as the tray of the tools. Browsing the families changes nothing on the planet: only a tile does. */
UCLASS(Abstract)
class EVOLUTION_API UEvoLensTrayWidget : public UEvoUserWidget
{
	GENERATED_BODY()

public:
	void Show(bool bShown);
	EEvoLensFamily GetFamily() const { return Family; }
	void ShowFamily(EEvoLensFamily InFamily);
	/** Tiles of the family shown; their index is the one of the map. */
	const TArray<UEvoPickWidget*>& GetTiles() const { return Tiles; }

	virtual bool ReadTip(const FVector2D& ScreenPoint, FEvoTip& OutTip, FGeometry& OutAnchor) const override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tray") TSubclassOf<UEvoPickWidget> TileClass;
	/** Room of the tiles, widest and narrowest tile. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tray") float TileRoom = 872.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tray") float WideTile = 132.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tray") float NarrowTile = 72.f;

protected:
	virtual void NativeConstruct() override;
	virtual void Refresh() override;
	UFUNCTION() void HandlePrevious() { ShowFamily(static_cast<EEvoLensFamily>((static_cast<int32>(Family) + 3) % 4)); }
	UFUNCTION() void HandleNext() { ShowFamily(static_cast<EEvoLensFamily>((static_cast<int32>(Family) + 1) % 4)); }
	UFUNCTION() void HandlePicked(int32 Map);

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> PreviousButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> NextButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> FamilyText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> MapKeyText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UHorizontalBox> TileBox;

private:
	EEvoLensFamily Family = EEvoLensFamily::Land;
	/** Map shown at the last refresh: one chosen elsewhere (key H, a tool) opens its family. */
	int32 LastMap = INDEX_NONE;
	TArray<FEvoLens> Lenses;
	TArray<UEvoPickWidget*> Tiles;
};
