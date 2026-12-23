// Evolution — makes the designer tree of one Widget Blueprint: shared by the old look (EvoStyle, here) and the refreshed one (EvoGlass.h).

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
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Font.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "UObject/Package.h"
#include "WidgetBlueprint.h"
#include "WidgetBlueprintFactory.h"

/** Colours of the screens that keep their former look until their own lot (book, lineage, menus). */
namespace EvoStyle
{
	static const FLinearColor PanelBackground(0.009f, 0.035f, 0.040f, 0.95f);
	static const FLinearColor PanelOutline(0.43f, 0.88f, 0.68f, 0.34f);
	static const FLinearColor Accent(0.37f, 0.95f, 0.70f, 1.f);
	static const FLinearColor Gold(1.f, 0.78f, 0.35f, 1.f);
	static const FLinearColor TextMain(1.f, 0.976f, 0.89f, 1.f);
	static const FLinearColor TextDim(0.70f, 0.83f, 0.79f, 1.f);
	static const FLinearColor ButtonBackground(0.038f, 0.115f, 0.12f, 1.f);
	static const FLinearColor ButtonAccent(0.022f, 0.183f, 0.147f, 1.f);

	static FSlateBrush Rounded(const FLinearColor& Color, float Radius, const FLinearColor& Outline = FLinearColor::Transparent, float OutlineWidth = 0.f)
	{
		FSlateBrush Brush;
		Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
		Brush.TintColor = FSlateColor(Color);
		Brush.OutlineSettings.CornerRadii = FVector4(Radius, Radius, Radius, Radius);
		Brush.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;
		Brush.OutlineSettings.Color = FSlateColor(Outline);
		Brush.OutlineSettings.Width = OutlineWidth;
		return Brush;
	}

	static FSlateFontInfo Font(int32 Size, bool bBold)
	{
		UFont* Roboto = LoadObject<UFont>(nullptr, TEXT("/Engine/EngineFonts/Roboto.Roboto"));
		return FSlateFontInfo(Roboto, Size, bBold ? FName(TEXT("Bold")) : FName(TEXT("Regular")));
	}
}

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

	UBorder* Panel(const TCHAR* Name = nullptr, FMargin Padding = FMargin(16.f, 12.f), const FLinearColor& Background = EvoStyle::PanelBackground, float Radius = 14.f, const FLinearColor& Outline = EvoStyle::PanelOutline)
	{
		UBorder* Border = Make<UBorder>(Name);
		Border->SetBrush(EvoStyle::Rounded(Background, Radius, Outline, Outline.A > 0.f ? 1.f : 0.f));
		Border->SetPadding(Padding);
		return Border;
	}

	UTextBlock* Text(const TCHAR* Name, const FText& Value, int32 Size, const FLinearColor& Color, bool bBold = false, ETextJustify::Type Justify = ETextJustify::Left, float WrapAt = 0.f)
	{
		UTextBlock* Block = Make<UTextBlock>(Name);
		Block->SetText(Value);
		Block->SetFont(EvoStyle::Font(Size, bBold));
		Block->SetColorAndOpacity(FSlateColor(Color));
		Block->SetShadowOffset(FVector2D(1.f, 1.f));
		Block->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.26f));
		Block->SetJustification(Justify);
		if (WrapAt > 0.f)
		{
			Block->SetAutoWrapText(true);
			Block->SetWrappingPolicy(ETextWrappingPolicy::AllowPerCharacterWrapping);
			Block->SetWrapTextAt(WrapAt);
		}
		Block->SetVisibility(ESlateVisibility::HitTestInvisible);
		return Block;
	}

	UButton* Button(const TCHAR* Name, const FLinearColor& Background = EvoStyle::ButtonBackground, float Radius = 10.f, FMargin Padding = FMargin(9.f, 5.f))
	{
		UButton* NewButton = Make<UButton>(Name);
		FButtonStyle Style;
		Style.Normal = EvoStyle::Rounded(FLinearColor::White, Radius, FLinearColor(1.f, 1.f, 1.f, 0.08f), 1.f);
		Style.Hovered = EvoStyle::Rounded(FLinearColor(1.5f, 1.5f, 1.5f, 1.f), Radius, FLinearColor(0.35f, 0.85f, 0.75f, 0.6f), 1.f);
		Style.Pressed = EvoStyle::Rounded(FLinearColor(0.75f, 0.75f, 0.75f, 1.f), Radius, FLinearColor(0.35f, 0.85f, 0.75f, 0.9f), 1.f);
		Style.Disabled = EvoStyle::Rounded(FLinearColor(0.5f, 0.5f, 0.5f, 0.5f), Radius);
		Style.NormalPadding = Padding;
		Style.PressedPadding = FMargin(Padding.Left, Padding.Top + 1.f, Padding.Right, Padding.Bottom - 1.f);
		Style.NormalForeground = FSlateColor(EvoStyle::TextMain);
		Style.HoveredForeground = FSlateColor(FLinearColor::White);
		Style.PressedForeground = FSlateColor(EvoStyle::TextMain);
		Style.DisabledForeground = FSlateColor(EvoStyle::TextDim);
		NewButton->SetStyle(Style);
		NewButton->SetBackgroundColor(Background);
		return NewButton;
	}

	UButton* TextButton(const TCHAR* Name, const FText& Label, int32 Size = 14, const FLinearColor& Background = EvoStyle::ButtonBackground, const TCHAR* TextName = nullptr, bool bBold = true)
	{
		UButton* NewButton = Button(Name, Background);
		UTextBlock* Label_ = Text(TextName, Label, Size, EvoStyle::TextMain, bBold, ETextJustify::Center);
		if (UButtonSlot* ButtonSlot = Cast<UButtonSlot>(NewButton->AddChild(Label_)))
		{
			ButtonSlot->SetHorizontalAlignment(HAlign_Center);
			ButtonSlot->SetVerticalAlignment(VAlign_Center);
		}
		return NewButton;
	}

	UProgressBar* Bar(const TCHAR* Name, const FLinearColor& Fill)
	{
		UProgressBar* NewBar = Make<UProgressBar>(Name);
		FProgressBarStyle Style;
		Style.BackgroundImage = EvoStyle::Rounded(FLinearColor(0.f, 0.f, 0.f, 0.45f), 5.f);
		Style.FillImage = EvoStyle::Rounded(FLinearColor::White, 5.f);
		Style.MarqueeImage = EvoStyle::Rounded(FLinearColor::White, 5.f);
		NewBar->SetWidgetStyle(Style);
		NewBar->SetFillColorAndOpacity(Fill);
		NewBar->SetPercent(0.5f);
		return NewBar;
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
