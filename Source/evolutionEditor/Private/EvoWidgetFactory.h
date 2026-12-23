// Evolution — makes the designer tree of one Widget Blueprint; its look comes from EvoGlass.h.

#pragma once

#include "CoreMinimal.h"
#include "EvoContentBuilder.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "UObject/Package.h"
#include "WidgetBlueprint.h"
#include "WidgetBlueprintFactory.h"

/** Builds one Widget Blueprint designer tree. */
class FEvoWidgetFactory
{
public:
	FEvoWidgetFactory(const FString& InPath, UClass* ParentClass)
		: Path(InPath)
	{
		if (FEvoContentBuilder::AssetExists(Path))
		{
			return;
		}
		UWidgetBlueprintFactory* Factory = NewObject<UWidgetBlueprintFactory>();
		Factory->ParentClass = ParentClass;
		Factory->BlueprintType = BPTYPE_Normal;
		UPackage* Package = CreatePackage(*Path);
		Blueprint = Cast<UWidgetBlueprint>(Factory->FactoryCreateNew(UWidgetBlueprint::StaticClass(), Package, *FEvoContentBuilder::AssetName(Path), RF_Public | RF_Standalone | RF_Transactional, nullptr, GWarn));
		if (Blueprint)
		{
			Tree = Blueprint->WidgetTree;
			if (UWidget* OldRoot = Tree->RootWidget)
			{
				Tree->RemoveWidget(OldRoot);
				Tree->RootWidget = nullptr;
			}
		}
	}

	bool IsNew() const { return Blueprint != nullptr; }

	template <typename T>
	T* Make(const TCHAR* Name = nullptr)
	{
		const FName WidgetName = Name ? FName(Name) : MakeUniqueObjectName(Tree, T::StaticClass());
		T* Widget = Tree->ConstructWidget<T>(T::StaticClass(), WidgetName);
		Blueprint->OnVariableAdded(Widget->GetFName());
		return Widget;
	}

	UUserWidget* Child(UClass* WidgetClass, const TCHAR* Name)
	{
		UUserWidget* Widget = Tree->ConstructWidget<UUserWidget>(WidgetClass, FName(Name));
		Blueprint->OnVariableAdded(Widget->GetFName());
		return Widget;
	}

	USizeBox* Size(UWidget* Content, float Width, float Height, const TCHAR* Name = nullptr)
	{
		USizeBox* Box = Make<USizeBox>(Name);
		if (Width > 0.f) { Box->SetWidthOverride(Width); }
		if (Height > 0.f) { Box->SetHeightOverride(Height); }
		if (Content) { Box->AddChild(Content); }
		return Box;
	}

	static UVerticalBoxSlot* AddV(UVerticalBox* Box, UWidget* Widget, FMargin Padding = FMargin(0.f), EHorizontalAlignment HAlign = HAlign_Fill, bool bFill = false)
	{
		UVerticalBoxSlot* BoxSlot = Box->AddChildToVerticalBox(Widget);
		BoxSlot->SetPadding(Padding);
		BoxSlot->SetHorizontalAlignment(HAlign);
		if (bFill)
		{
			BoxSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		}
		return BoxSlot;
	}

	static UHorizontalBoxSlot* AddH(UHorizontalBox* Box, UWidget* Widget, FMargin Padding = FMargin(0.f), bool bFill = false, EVerticalAlignment VAlign = VAlign_Center)
	{
		UHorizontalBoxSlot* BoxSlot = Box->AddChildToHorizontalBox(Widget);
		BoxSlot->SetPadding(Padding);
		BoxSlot->SetVerticalAlignment(VAlign);
		if (bFill)
		{
			BoxSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		}
		return BoxSlot;
	}

	static UCanvasPanelSlot* AddCanvas(UCanvasPanel* Canvas, UWidget* Widget, const FAnchors& Anchors, const FVector2D& Alignment, const FMargin& Offsets, bool bAutoSize)
	{
		UCanvasPanelSlot* CanvasSlot = Canvas->AddChildToCanvas(Widget);
		CanvasSlot->SetAnchors(Anchors);
		CanvasSlot->SetAlignment(Alignment);
		CanvasSlot->SetOffsets(Offsets);
		CanvasSlot->SetAutoSize(bAutoSize);
		return CanvasSlot;
	}

	void SetRoot(UWidget* Root)
	{
		Tree->RootWidget = Root;
	}

	UClass* Finish(TFunctionRef<void(UObject* Defaults)> SetDefaults)
	{
		FKismetEditorUtilities::CompileBlueprint(Blueprint);
		SetDefaults(Blueprint->GeneratedClass->GetDefaultObject());
		if (Blueprint->Status == BS_Error)
		{
			UE_LOG(LogTemp, Error, TEXT("Evolution builder: widget %s failed to compile"), *Path);
		}
		// A piece the class asks for and the tree does not have: the game would stop on the first one it touches. Said here, where the tree is written.
		for (TFieldIterator<FObjectPropertyBase> It(Blueprint->ParentClass); It; ++It)
		{
			if (It->HasMetaData(TEXT("BindWidget")) && !It->HasMetaData(TEXT("OptionalWidget")) && It->PropertyClass->IsChildOf(UWidget::StaticClass()) && !Tree->FindWidget(It->GetFName()))
			{
				UE_LOG(LogTemp, Error, TEXT("Evolution builder: widget %s has no %s"), *Path, *It->GetName());
				++FEvoContentBuilder::Missing;
			}
		}
		FEvoContentBuilder::SaveAsset(Blueprint);
		return Blueprint->GeneratedClass;
	}

	UClass* Finish()
	{
		return Finish([](UObject*) {});
	}

	UWidgetBlueprint* Blueprint = nullptr;
	UWidgetTree* Tree = nullptr;

private:
	FString Path;
};
