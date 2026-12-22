// Evolution — one setting of a tool: its name, its value in words, and a slider; or a row of tiles.

#pragma once

#include "CoreMinimal.h"
#include "Powers/EvoPowerAction.h"
#include "UI/EvoUserWidget.h"
#include "EvoSettingWidget.generated.h"

class UButton;
class UEvoPickWidget;
class UEvoTrack;
class UHorizontalBox;
class USizeBox;
class UTextBlock;
class UTexture2D;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FEvoSettingEvent, int32, Index, float, Value);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FEvoSettingToggled, int32, Index);

UCLASS(Abstract)
class EVOLUTION_API UEvoSettingWidget : public UEvoUserWidget
{
	GENERATED_BODY()

public:
	/** Shows a setting at that width (0: the width it asks for). Called at each refresh: nothing is rebuilt while the setting keeps its kind. */
	void Show(int32 InIndex, const FEvoToolSetting& InSetting, float Width = 0.f);
	const FEvoToolSetting& GetSetting() const { return Setting; }
	/** Checks: as the player would, with the mouse. */
	void MoveTo(float Value) { OnChanged.Broadcast(Index, Setting.Snap(Value)); }

	/** The player moved the handle, or chose a tile. */
	UPROPERTY(BlueprintAssignable, Category = "Evolution|UI")
	FEvoSettingEvent OnChanged;

	/** The player clicked the name of a setting that can be left alone. */
	UPROPERTY(BlueprintAssignable, Category = "Evolution|UI")
	FEvoSettingToggled OnToggled;

	virtual bool ReadTip(const FVector2D& ScreenPoint, FEvoTip& OutTip, FGeometry& OutAnchor) const override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Setting")
	TSubclassOf<UEvoPickWidget> PickClass;

	/** Pictograms of the tiles, by the Id of their choice. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Setting")
	TMap<FName, TObjectPtr<UTexture2D>> Pictures;

protected:
	virtual void NativeConstruct() override;
	UFUNCTION() void HandleMoved(float Place);
	UFUNCTION() void HandlePicked(int32 Choice);
	UFUNCTION() void HandleName() { if (Setting.bOptional) { OnToggled.Broadcast(Index); } }

	UPROPERTY(meta = (BindWidget)) TObjectPtr<USizeBox> Frame;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> SliderPart;
	/** Name and value: a click leaves an optional setting alone, or takes it back. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> NameButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> NameText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> ReadingText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoTrack> Track;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UHorizontalBox> TileBox;

private:
	int32 Index = INDEX_NONE;
	FEvoToolSetting Setting;
};
