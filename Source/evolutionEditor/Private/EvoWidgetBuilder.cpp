// Evolution — Widget Blueprints: designer trees bound by name to the C++ widget classes.

#include "EvoContentBuilder.h"
#include "EvoBuilderUtils.h"
#include "EvoWidgetFactory.h"

#include "UI/EvoHUDWidget.h"
#include "UI/EvoBookWidget.h"
#include "UI/EvoNewGameWidget.h"
#include "Components/Spacer.h"
#include "Engine/Texture2D.h"
#include "UI/EvoMainMenuWidget.h"

#include "WidgetBlueprint.h"
#include "WidgetBlueprintFactory.h"
#include "Blueprint/WidgetTree.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/Border.h"
#include "Components/BorderSlot.h"
#include "Components/SizeBox.h"
#include "Components/SizeBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/Image.h"
#include "Components/ProgressBar.h"
#include "Components/ScrollBox.h"
#include "Components/EditableTextBox.h"
#include "Components/CheckBox.h"
#include "Components/WrapBox.h"
#include "Components/WrapBoxSlot.h"
#include "UI/EvoChoiceButtonWidget.h"
#include "Engine/Font.h"
#include "UObject/Package.h"

#define LOCTEXT_NAMESPACE "EvoWidgets"

/** Dark text field, like the name of the species. */
static void StyleField(UEditableTextBox* Field, int32 Size)
{
	using namespace EvoStyle;
	FEditableTextBoxStyle Style = Field->GetWidgetStyle();
	Style.BackgroundImageNormal = Rounded(FLinearColor(0.f, 0.f, 0.f, 0.45f), 8.f);
	Style.BackgroundImageHovered = Rounded(FLinearColor(0.f, 0.f, 0.f, 0.55f), 8.f, Accent * FLinearColor(1, 1, 1, 0.4f), 1.f);
	Style.BackgroundImageFocused = Rounded(FLinearColor(0.f, 0.f, 0.f, 0.65f), 8.f, Accent, 1.f);
	Style.BackgroundImageReadOnly = Style.BackgroundImageNormal;
	Style.TextStyle.SetFont(Font(Size, true));
	Style.TextStyle.SetColorAndOpacity(FSlateColor(TextMain));
	Style.ForegroundColor = FSlateColor(TextMain);
	Style.FocusedForegroundColor = FSlateColor(FLinearColor::White);
	Style.Padding = FMargin(8.f, 4.f);
	Field->SetWidgetStyle(Style);
	Field->SetJustification(ETextJustify::Center);
}

void FEvoContentBuilder::BuildWidgets()
{
	using namespace EvoStyle;
	using F = FEvoWidgetFactory;
	const TCHAR* Folder = TEXT("/Game/UI/Widgets/");
	auto PathOf = [Folder](const TCHAR* Name) { return FString(Folder) + Name; };
	auto ClassOf = [this, &PathOf](const TCHAR* Name) { return LoadBlueprintClass(PathOf(Name)); };

	// The widgets read the style asset and its font; the pieces of the refreshed interface come first, the HUD is made of them.
	BuildStyle();
	BuildOutside();
	BuildGlass();

	// ---------------------------------------------------------------- Choice button (heatmap list)
	{
		F W(PathOf(TEXT("WBP_ChoiceButton")), UEvoChoiceButtonWidget::StaticClass());
		if (W.IsNew())
		{
			W.SetRoot(W.TextButton(TEXT("Button"), LOCTEXT("ChoiceSample", "Map"), 11, EvoStyle::ButtonBackground, TEXT("Label")));
			W.Finish();
		}
	}

	BuildPages();
	BuildBook();
	BuildHud();

	// ---------------------------------------------------------------- New game: planet, life, seed, model or challenge
	{
		F W(PathOf(TEXT("WBP_NewGame")), UEvoNewGameWidget::StaticClass());
		if (W.IsNew())
		{
			UBorder* Panel = W.Panel(TEXT("Panel"), FMargin(26.f, 20.f), FLinearColor(0.009f, 0.032f, 0.035f, 0.985f), 18.f);
			auto* Box = W.Make<UVerticalBox>();
			F::AddV(Box, W.Text(nullptr, LOCTEXT("NewGameTitle", "New game"), 24, TextMain, true), FMargin(0, 0, 0, 10));
			auto* Columns = W.Make<UHorizontalBox>();
			F::AddH(Columns, W.Size(W.Make<UScrollBox>(TEXT("ChoiceList")), 310.f, 430.f), FMargin(0, 0, 18, 0), false, VAlign_Top);
			auto* Side = W.Make<UVerticalBox>();
			F::AddV(Side, W.Text(TEXT("Heading"), FText::GetEmpty(), 19, Accent, true, ETextJustify::Left, 600.f), FMargin(0, 0, 0, 6));
			auto* Scroll = W.Make<UScrollBox>(TEXT("DescriptionScroll"));
			Scroll->AddChild(W.Text(TEXT("Description"), FText::GetEmpty(), 13, TextMain, false, ETextJustify::Left, 590.f));
			F::AddV(Side, Scroll, FMargin(0.f), HAlign_Fill, true);
			auto* Options = W.Make<UVerticalBox>(TEXT("Options"));
			auto Check = [&W, Options](const TCHAR* Name, const TCHAR* TextName, const FText& Label)
			{
				auto* Row = W.Make<UHorizontalBox>();
				F::AddH(Row, W.Make<UCheckBox>(Name), FMargin(0, 0, 8, 0));
				F::AddH(Row, W.Text(TextName, Label, 13, TextMain, false, ETextJustify::Left, 560.f), FMargin(0.f), true);
				F::AddV(Options, Row, FMargin(0, 3));
			};
			Check(TEXT("LifeCheck"), TEXT("LifeText"), LOCTEXT("WithLifeLabel", "With the first herbivores"));
			Check(TEXT("FreeCheck"), nullptr, LOCTEXT("FreeLabel", "Free evolution: no research tree, everything open"));
			auto* SeedRow = W.Make<UHorizontalBox>();
			F::AddH(SeedRow, W.Text(nullptr, LOCTEXT("SeedLabel", "Seed of the planet"), 13, TextMain), FMargin(0, 0, 8, 0));
			UEditableTextBox* SeedBox = W.Make<UEditableTextBox>(TEXT("SeedBox"));
			StyleField(SeedBox, 14);
			F::AddH(SeedRow, W.Size(SeedBox, 130.f, 30.f), FMargin(0, 0, 8, 0));
			F::AddH(SeedRow, W.TextButton(TEXT("RandomButton"), LOCTEXT("RandomSeed", "Another planet"), 12));
			F::AddV(Options, SeedRow, FMargin(0, 5));
			F::AddV(Side, Options, FMargin(0, 8, 0, 0));
			F::AddH(Columns, W.Size(Side, 620.f, 430.f), FMargin(0.f), true, VAlign_Top);
			F::AddV(Box, Columns);
			auto* Bottom = W.Make<UHorizontalBox>();
			F::AddH(Bottom, W.Size(W.TextButton(TEXT("BackButton"), LOCTEXT("BackToMenu", "Back"), 15), 130.f, 44.f), FMargin(0, 0, 10, 0));
			F::AddH(Bottom, W.Size(W.TextButton(TEXT("DeleteButton"), LOCTEXT("DeleteModelLabel", "Delete this model"), 13, ButtonBackground, TEXT("DeleteText")), 240.f, 44.f), FMargin(0.f));
			F::AddH(Bottom, W.Make<USpacer>(), FMargin(0.f), true);
			F::AddH(Bottom, W.Size(W.TextButton(TEXT("StartButton"), LOCTEXT("StartLabel", "Start"), 16, ButtonAccent, TEXT("StartText")), 330.f, 44.f));
			F::AddV(Box, Bottom, FMargin(0, 14, 0, 0));
			Panel->SetContent(Box);
			W.SetRoot(W.Size(Panel, 1030.f, 0.f));
			W.Finish();
		}
	}

	BuildMenus();

}

#undef LOCTEXT_NAMESPACE
