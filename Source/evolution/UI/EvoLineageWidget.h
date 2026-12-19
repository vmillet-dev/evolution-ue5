// Evolution — interactive species tree and ancestral forms.
#pragma once

#include "CoreMinimal.h"
#include "UI/EvoUserWidget.h"
#include "Genetics/EvoGenome.h"
#include "EvoLineageWidget.generated.h"

class UButton;
class UTextBlock;
class UScrollBox;
class UEvoChoiceButtonWidget;

UCLASS(Abstract)
class EVOLUTION_API UEvoLineageWidget : public UEvoUserWidget
{
	GENERATED_BODY()

public:
	void Show(int32 SpeciesId, bool bDiscovery);
	UFUNCTION() void CloseGallery();

protected:
	virtual void NativeConstruct() override;
	virtual void Refresh() override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Cull,
		FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override;

	UPROPERTY(EditAnywhere, Category = "Tree") TSubclassOf<UEvoChoiceButtonWidget> NodeClass;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UScrollBox> TreeList;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> Heading;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> Reason;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> LeftLabel;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> MiddleLabel;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> RightLabel;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> Portraits;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> Traits;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> LeftValues;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> MiddleValues;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> RightValues;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> CloseButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> PinButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> OriginButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> OlderButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> NewerButton;

private:
	UFUNCTION() void SelectNode(int32 Id);
	UFUNCTION() void Pin();
	UFUNCTION() void Origin();
	UFUNCTION() void Older();
	UFUNCTION() void Newer();
	void BuildTree();
	int32 Subject = INDEX_NONE;
	int32 Reference = INDEX_NONE;
	int32 FormIndex = INDEX_NONE;
	bool bDiscovery = false;
	FEvoGenome Forms[3];
};
