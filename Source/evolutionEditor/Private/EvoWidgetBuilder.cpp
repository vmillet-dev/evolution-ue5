// Evolution — Widget Blueprints: designer trees bound by name to the C++ widget classes.

#include "EvoContentBuilder.h"
#include "EvoBuilderUtils.h"
#include "EvoWidgetFactory.h"

#include "UI/EvoHUDWidget.h"
#include "UI/EvoLineageWidget.h"
#include "UI/EvoBookWidget.h"
#include "UI/EvoNeedWidget.h"
#include "UI/EvoNewGameWidget.h"
#include "Components/Spacer.h"
#include "Engine/Texture2D.h"
#include "UI/EvoPowerBarWidget.h"
#include "UI/EvoPowerButtonWidget.h"
#include "UI/EvoJournalWidget.h"
#include "UI/EvoGeneBarWidget.h"
#include "UI/EvoGraphWidget.h"
#include "UI/EvoHeatmapPanelWidget.h"
#include "UI/EvoBannerWidget.h"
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
#include "Components/Slider.h"
#include "UI/EvoSliderWidget.h"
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
	BuildGlass();

	// ---------------------------------------------------------------- Power button
	{
		F W(PathOf(TEXT("WBP_PowerButton")), UEvoPowerButtonWidget::StaticClass());
		if (W.IsNew())
		{
			UOverlay* Overlay = W.Make<UOverlay>(TEXT("Root"));
			UBorder* Frame = W.Panel(TEXT("SelectionFrame"), FMargin(0.f), FLinearColor::White, 14.f, FLinearColor::Transparent);
			Frame->SetBrushColor(FLinearColor(1.f, 1.f, 1.f, 0.f));
			Frame->SetVisibility(ESlateVisibility::HitTestInvisible);
			UOverlaySlot* FrameSlot = Overlay->AddChildToOverlay(Frame);
			FrameSlot->SetHorizontalAlignment(HAlign_Fill);
			FrameSlot->SetVerticalAlignment(VAlign_Fill);

			UButton* Button = W.Button(TEXT("Button"), ButtonBackground, 12.f, FMargin(2.f));
			UImage* Icon = W.Make<UImage>(TEXT("Icon"));
			Icon->SetVisibility(ESlateVisibility::HitTestInvisible);
			auto* Contents = W.Make<UVerticalBox>();
			F::AddV(Contents, W.Size(Icon, 32, 32), FMargin(0, 7, 0, 2), HAlign_Center);
			auto* Caption = W.Text(TEXT("NameText"), FText::GetEmpty(), 11, TextMain, true, ETextJustify::Center);
			F::AddV(Contents, W.Size(Caption, 0, 42));
			UButtonSlot* IconSlot = Cast<UButtonSlot>(Button->AddChild(Contents));
			IconSlot->SetHorizontalAlignment(HAlign_Fill);
			IconSlot->SetVerticalAlignment(VAlign_Center);
			UOverlaySlot* ButtonSlot = Overlay->AddChildToOverlay(Button);
			ButtonSlot->SetPadding(FMargin(3.f));
			ButtonSlot->SetHorizontalAlignment(HAlign_Fill);
			ButtonSlot->SetVerticalAlignment(VAlign_Fill);

			UOverlaySlot* HotkeySlot = Overlay->AddChildToOverlay(W.Text(TEXT("HotkeyText"), FText::AsCultureInvariant(TEXT("1")), 11, TextDim, true));
			HotkeySlot->SetPadding(FMargin(6.f, 3.f, 0.f, 0.f));
			HotkeySlot->SetHorizontalAlignment(HAlign_Left);
			HotkeySlot->SetVerticalAlignment(VAlign_Top);

			UOverlaySlot* CostSlot = Overlay->AddChildToOverlay(W.Text(TEXT("CostText"), FText::AsCultureInvariant(TEXT("5")), 11, Gold, true));
			CostSlot->SetPadding(FMargin(0.f, 3.f, 6.f, 0.f));
			CostSlot->SetHorizontalAlignment(HAlign_Right);
			CostSlot->SetVerticalAlignment(VAlign_Top);

			W.SetRoot(W.Size(Overlay, 92.f, 98.f));
			W.Finish();
		}
	}

	// ---------------------------------------------------------------- Journal entry
	{
		F W(PathOf(TEXT("WBP_JournalEntry")), UEvoJournalEntryWidget::StaticClass());
		if (W.IsNew())
		{
			UHorizontalBox* Row = W.Make<UHorizontalBox>(TEXT("Row"));
			UBorder* Marker = W.Panel(TEXT("CategoryMarker"), FMargin(0.f), FLinearColor::White, 2.f, FLinearColor::Transparent);
			F::AddH(Row, W.Size(Marker, 4.f, 0.f), FMargin(0.f, 8.f), false, VAlign_Fill);

			UVerticalBox* Texts = W.Make<UVerticalBox>(TEXT("Texts"));
			F::AddV(Texts, W.Text(TEXT("TimeText"), FText::AsCultureInvariant(TEXT("00:00")), 11, Accent, true), FMargin(0,0,0,4));
			F::AddV(Texts, W.Text(TEXT("MessageText"), LOCTEXT("EntrySample", "Something happened."), 13, TextMain, false, ETextJustify::Left, 236.f));
			F::AddH(Row, Texts, FMargin(12.f, 8.f, 6.f, 8.f), true, VAlign_Top);

			UButton* Go = W.TextButton(TEXT("GoButton"), LOCTEXT("Go", "Go"), 11);
			F::AddH(Row, Go, FMargin(0.f), false, VAlign_Center);
			W.SetRoot(Row);
			W.Finish();
		}
	}

	// ---------------------------------------------------------------- Gene bar
	{
		F W(PathOf(TEXT("WBP_GeneBar")), UEvoGeneBarWidget::StaticClass());
		if (W.IsNew())
		{
			UVerticalBox* Box = W.Make<UVerticalBox>(TEXT("Root"));
			UHorizontalBox* Header = W.Make<UHorizontalBox>(TEXT("Header"));
			F::AddH(Header, W.Text(TEXT("NameText"), LOCTEXT("GeneSample", "Gene"), 11, TextMain, false, ETextJustify::Left, 108), FMargin(0.f), true);
			F::AddH(Header, W.Text(TEXT("ValueText"), FText::AsCultureInvariant(TEXT("50%")), 12, TextDim, true));
			F::AddV(Box, Header);
			F::AddV(Box, W.Size(W.Bar(TEXT("Bar"), Accent), 0.f, 8.f), FMargin(0.f, 2.f, 0.f, 0.f));
			// Fixed width: the inspector lays the bars out in two columns.
			W.SetRoot(W.Size(Box, 158.f, 0.f));
			W.Finish();
		}
	}

	// ---------------------------------------------------------------- Graph
	{
		F W(PathOf(TEXT("WBP_Graph")), UEvoGraphWidget::StaticClass());
		if (W.IsNew())
		{
			UBorder* Background = W.Panel(TEXT("Background"), FMargin(0.f), FLinearColor(0.f, 0.f, 0.f, 0.35f), 8.f, FLinearColor(1.f, 1.f, 1.f, 0.06f));
			W.SetRoot(W.Size(Background, 0.f, 110.f));
			W.Finish();
		}
	}

	// ---------------------------------------------------------------- Labelled slider (tool settings)
	{
		F W(PathOf(TEXT("WBP_Slider")), UEvoSliderWidget::StaticClass());
		if (W.IsNew())
		{
			UVerticalBox* Box = W.Make<UVerticalBox>(TEXT("Content"));
			F::AddV(Box, W.Text(TEXT("Label"), LOCTEXT("SliderSample", "Size 2 cells"), 11, TextMain, true, ETextJustify::Center));
			USlider* Slider = W.Make<USlider>(TEXT("Slider"));
			Slider->SetSliderBarColor(FLinearColor(0.16f, 0.36f, 0.33f));
			Slider->SetSliderHandleColor(Accent);
			F::AddV(Box, W.Size(Slider, 0.f, 20.f));
			W.SetRoot(W.Size(Box, 138.f, 0.f));
			W.Finish();
		}
	}

	// ---------------------------------------------------------------- Power bar
	{
		F W(PathOf(TEXT("WBP_PowerBar")), UEvoPowerBarWidget::StaticClass());
		if (W.IsNew())
		{
			UBorder* Panel = W.Panel(TEXT("Panel"), FMargin(16.f, 10.f, 16.f, 12.f));
			UVerticalBox* Box = W.Make<UVerticalBox>(TEXT("Content"));
			auto* Row = W.Make<UHorizontalBox>();
			auto* Content = W.Make<UVerticalBox>(TEXT("ToolContent"));
			auto* Intro = W.Make<UHorizontalBox>();
			auto* ActionName = W.Text(TEXT("InfoTitleText"), FText::GetEmpty(), 14, Gold, true, ETextJustify::Left, 326);
			ActionName->SetAutoWrapText(false);
			F::AddH(Intro, ActionName, FMargin(0,0,18,0));
			F::AddH(Intro, W.Text(TEXT("InfoText"), FText::GetEmpty(), 12, TextDim, false, ETextJustify::Left, 666), FMargin(0), true);
			F::AddV(Content, Intro);
			F::AddV(Content, W.Text(TEXT("GestureText"), FText::GetEmpty(), 12, Accent, true, ETextJustify::Center, 1000), FMargin(0,4,0,8));
			F::AddV(Content, W.Make<UHorizontalBox>(TEXT("Families")), FMargin(0,0,0,6), HAlign_Center);
			auto* Workspace = W.Make<UWrapBox>();
			Workspace->SetExplicitWrapSize(true);
			Workspace->SetWrapSize(1040);
			Workspace->SetHorizontalAlignment(HAlign_Center);
			auto* Tools = W.Make<UWrapBox>(TEXT("PowerBox"));
			Tools->SetExplicitWrapSize(true);
			Tools->SetWrapSize(1040);
			Workspace->AddChildToWrapBox(Tools);
			auto* Settings = W.Make<UWrapBox>(TEXT("SettingsBox"));
			Settings->SetExplicitWrapSize(true);
			Settings->SetWrapSize(1034);
			Settings->SetHorizontalAlignment(HAlign_Center);
			auto* SettingsSlot = Workspace->AddChildToWrapBox(Settings);
			SettingsSlot->SetVerticalAlignment(VAlign_Center);
			F::AddV(Content, Workspace, FMargin(0,0,0,8), HAlign_Center);
			F::AddV(Box, W.Size(Content, 1038, 0));
			auto* ToolRow = W.Make<UHorizontalBox>(TEXT("ToolRow"));
			F::AddH(ToolRow, W.Make<UHorizontalBox>(TEXT("Pages")));
			F::AddH(ToolRow, W.TextButton(TEXT("PinButton"), LOCTEXT("PinTool", "Pin tool"), 11, ButtonBackground, TEXT("PinText")), FMargin(18,0,4,0));
			F::AddH(ToolRow, W.TextButton(TEXT("UndoButton"), LOCTEXT("UndoHint", "Undo · Ctrl+Z"), 11, ButtonBackground, TEXT("UndoText")), FMargin(4,0,4,0));
			F::AddH(ToolRow, W.TextButton(TEXT("RedoButton"), LOCTEXT("RedoHint", "Redo"), 11), FMargin(4,0,16,0));
			F::AddH(Row, ToolRow);
			F::AddV(Box, Row, FMargin(0), HAlign_Center);
			Panel->SetContent(Box);
			W.SetRoot(Panel);
			UClass* ButtonClass = ClassOf(TEXT("WBP_PowerButton"));
			W.Finish([ButtonClass](UObject* Defaults) { EvoBuilder::SetObject(Defaults, TEXT("PowerButtonClass"), ButtonClass); });
		}
	}

	// ---------------------------------------------------------------- Journal
	{
		F W(PathOf(TEXT("WBP_Journal")), UEvoJournalWidget::StaticClass());
		if (W.IsNew())
		{
			UBorder* Panel = W.Panel(TEXT("Panel"), FMargin(12.f, 10.f));
			UVerticalBox* Box = W.Make<UVerticalBox>(TEXT("Content"));
			UButton* Toggle = W.TextButton(TEXT("ToggleButton"), LOCTEXT("JournalToggle", "JOURNAL  -"), 12, FLinearColor(0.f, 0.f, 0.f, 0.f), TEXT("ToggleText"));
			auto* Header = W.Make<UHorizontalBox>();
			F::AddH(Header, Toggle);
			F::AddH(Header, W.TextButton(TEXT("FilterButton"), LOCTEXT("FilterSample", "Discoveries & meals"), 11, ButtonBackground, TEXT("FilterText")), FMargin(6,0));
			F::AddV(Box, Header, FMargin(0,0,0,6));
			UBorder* Body = W.Panel(TEXT("Body"), FMargin(0.f), FLinearColor::Transparent, 0.f, FLinearColor::Transparent);
			Body->SetContent(W.Make<UScrollBox>(TEXT("EntryList")));
			F::AddV(Box, Body, FMargin(0.f), HAlign_Fill, true);
			Panel->SetContent(Box);
			W.SetRoot(Panel);
			UClass* EntryClass = ClassOf(TEXT("WBP_JournalEntry"));
			W.Finish([EntryClass](UObject* Defaults) { EvoBuilder::SetObject(Defaults, TEXT("EntryClass"), EntryClass); });
		}
	}

	// ---------------------------------------------------------------- Choice button (heatmap list)
	{
		F W(PathOf(TEXT("WBP_ChoiceButton")), UEvoChoiceButtonWidget::StaticClass());
		if (W.IsNew())
		{
			W.SetRoot(W.TextButton(TEXT("Button"), LOCTEXT("ChoiceSample", "Map"), 11, EvoStyle::ButtonBackground, TEXT("Label")));
			W.Finish();
		}
	}

	// ---------------------------------------------------------------- Heatmap panel
	{
		F W(PathOf(TEXT("WBP_HeatmapPanel")), UEvoHeatmapPanelWidget::StaticClass());
		if (W.IsNew())
		{
			UBorder* Panel = W.Panel(TEXT("Panel"));
			UVerticalBox* Box = W.Make<UVerticalBox>(TEXT("Content"));
			auto* Title = W.Make<UHorizontalBox>();
			F::AddH(Title, W.Text(TEXT("ActiveMap"), FText::GetEmpty(), 15, Accent, true, ETextJustify::Left, 300), FMargin(0), true);
			F::AddH(Title, W.Text(nullptr, FText::AsCultureInvariant(TEXT("H ›")), 12, TextDim, true));
			F::AddV(Box, Title);
			auto* MapGroups = W.Make<UWrapBox>(TEXT("MapGroups"));
			MapGroups->SetInnerSlotPadding(FVector2D(6,4));
			F::AddV(Box, MapGroups, FMargin(0,10,0,4));
			// One button per heatmap, created at runtime from the simulation (factors are data).
			UWrapBox* ModeList = W.Make<UWrapBox>(TEXT("ModeList"));
			ModeList->SetInnerSlotPadding(FVector2D(4.f, 4.f));
			F::AddV(Box, ModeList, FMargin(0.f, 6.f));
			F::AddV(Box, W.Text(TEXT("LegendText"), FText::GetEmpty(), 11, TextDim, false, ETextJustify::Left, 345.f), FMargin(0.f, 2.f));
			Panel->SetContent(Box);
			W.SetRoot(W.Size(Panel, 380.f, 0.f));
			UClass* ModeButtonClass = ClassOf(TEXT("WBP_ChoiceButton"));
			W.Finish([ModeButtonClass](UObject* Defaults) { EvoBuilder::SetObject(Defaults, TEXT("ModeButtonClass"), ModeButtonClass); });
		}
	}

	// ---------------------------------------------------------------- Banner
	{
		F W(PathOf(TEXT("WBP_Banner")), UEvoBannerWidget::StaticClass());
		if (W.IsNew())
		{
			UBorder* Panel = W.Panel(TEXT("Panel"), FMargin(28.f, 12.f), FLinearColor(0.03f, 0.04f, 0.07f, 0.88f), 16.f, Gold * FLinearColor(1, 1, 1, 0.6f));
			UVerticalBox* Box = W.Make<UVerticalBox>(TEXT("Content"));
			F::AddV(Box, W.Text(TEXT("TitleText"), LOCTEXT("BannerSample", "Event"), 24, Gold, true, ETextJustify::Center), FMargin(0.f), HAlign_Center);
			UTextBlock* Subtitle = W.Text(TEXT("SubtitleText"), FText::GetEmpty(), 15, TextMain, false, ETextJustify::Center, 560.f);
			// Wrapped at its own width only: following the last one shown, a long message after a short one made a narrow column.
			Subtitle->SetAutoWrapText(false);
			F::AddV(Box, Subtitle, FMargin(0.f, 4.f, 0.f, 0.f), HAlign_Center);
			Panel->SetContent(Box);
			W.SetRoot(Panel);
			W.Finish();
		}
	}

	{
		F W(PathOf(TEXT("WBP_Lineage")), UEvoLineageWidget::StaticClass());
		if (W.IsNew())
		{
			UBorder* Panel = W.Panel(TEXT("Frame"), FMargin(20.f), FLinearColor(0.009f, 0.032f, 0.035f, 0.985f));
			auto* Box = W.Make<UVerticalBox>();
			auto* Header = W.Make<UHorizontalBox>();
			F::AddH(Header, W.Text(TEXT("Heading"), FText::GetEmpty(), 19, Accent, true, ETextJustify::Left, 740), FMargin(0.f), true);
			F::AddH(Header, W.TextButton(TEXT("CloseButton"), LOCTEXT("CloseGallery", "Close"), 12));
			F::AddV(Box, Header);
			F::AddV(Box, W.Text(TEXT("Reason"), FText::GetEmpty(), 13, TextMain, false, ETextJustify::Left, 730.f), FMargin(0, 7, 0, 14));

			auto* Row = W.Make<UHorizontalBox>();
			auto* Tree = W.Make<UVerticalBox>();
			F::AddV(Tree, W.Text(nullptr, LOCTEXT("Tree", "SPECIES TREE"), 11, Gold, true));
			F::AddV(Tree, W.Size(W.Make<UScrollBox>(TEXT("TreeList")), 224.f, 126.f), FMargin(0, 4));
			F::AddH(Row, W.Size(Tree, 232.f, 0.f));
			auto* Gallery = W.Make<UVerticalBox>();
			auto* Labels = W.Make<UHorizontalBox>();
			for (const TCHAR* Name : { TEXT("LeftLabel"), TEXT("MiddleLabel"), TEXT("RightLabel") })
			{
				F::AddH(Labels, W.Text(Name, FText::GetEmpty(), 11, TextMain, true, ETextJustify::Center, 213.f), FMargin(0), true);
			}
			F::AddV(Gallery, Labels);
			F::AddV(Gallery, W.Size(W.Panel(TEXT("Portraits"), FMargin(0), FLinearColor(0.04f, 0.075f, 0.1f)), 0.f, 122.f), FMargin(0, 6));
			F::AddH(Row, Gallery, FMargin(0.f), true);
			F::AddV(Box, Row);
			auto* Controls = W.Make<UHorizontalBox>();
			F::AddH(Controls, W.TextButton(TEXT("PinButton"), LOCTEXT("Pin", "Pin as reference"), 11), FMargin(3), true);
			F::AddH(Controls, W.TextButton(TEXT("OriginButton"), LOCTEXT("Origin", "First ancestor"), 11), FMargin(3), true);
			F::AddH(Controls, W.TextButton(TEXT("OlderButton"), LOCTEXT("Older", "< Older form"), 11), FMargin(3), true);
			F::AddH(Controls, W.TextButton(TEXT("NewerButton"), LOCTEXT("Newer", "Newer form >"), 11), FMargin(3), true);
			F::AddV(Box, Controls, FMargin(0, 4, 0, 10));

			auto* Table = W.Make<UHorizontalBox>();
			F::AddH(Table, W.Size(W.Text(TEXT("Traits"), FText::GetEmpty(), 12, TextDim), 232.f, 0.f));
			for (const TCHAR* Name : { TEXT("LeftValues"), TEXT("MiddleValues"), TEXT("RightValues") })
			{
				F::AddH(Table, W.Text(Name, FText::GetEmpty(), 12, Accent, false, ETextJustify::Center), FMargin(0), true);
			}
			auto* Scroll = W.Make<UScrollBox>();
			Scroll->AddChild(Table);
			F::AddV(Box, W.Size(Scroll, 0, 158));
			Panel->SetContent(Box);
			W.SetRoot(W.Size(Panel, 940.f, 0.f));
			W.Finish();
		}
	}

	// ---------------------------------------------------------------- Need of an animal (life sheet)
	{
		F W(PathOf(TEXT("WBP_Need")), UEvoNeedWidget::StaticClass());
		if (W.IsNew())
		{
			auto* Row = W.Make<UHorizontalBox>();
			F::AddH(Row, W.Size(W.Make<UImage>(TEXT("Icon")), 22.f, 22.f), FMargin(0, 0, 6, 0));
			auto* Stack = W.Make<UVerticalBox>();
			F::AddV(Stack, W.Text(TEXT("Label"), LOCTEXT("NeedSample", "Hunger: slight"), 11, TextMain, true));
			F::AddV(Stack, W.Size(W.Bar(TEXT("Gauge"), Accent), 0.f, 6.f), FMargin(0, 2, 0, 0));
			F::AddH(Row, Stack, FMargin(0.f), true);
			W.SetRoot(W.Size(Row, 152.f, 0.f));
			W.Finish([this](UObject* Defaults)
			{
				TMap<FName, TObjectPtr<UTexture2D>> Icons;
				for (const TPair<const TCHAR*, const TCHAR*>& Pair : { TPair<const TCHAR*, const TCHAR*>(TEXT("Hunger"), TEXT("Seed")), { TEXT("Cold"), TEXT("Cold") }, { TEXT("Heat"), TEXT("Heat") }, { TEXT("Thirst"), TEXT("Water") },
					{ TEXT("Air"), TEXT("Raise") }, { TEXT("Stress"), TEXT("Drought") }, { TEXT("Fear"), TEXT("Predator") }, { TEXT("Fever"), TEXT("Epidemic") }, { TEXT("Wound"), TEXT("Life") } })
				{
					Icons.Add(Pair.Key, LoadAsset<UTexture2D>(FString(TEXT("/Game/UI/Icons/T_Icon_")) + Pair.Value));
				}
				if (FMapProperty* Property = FindFProperty<FMapProperty>(Defaults->GetClass(), TEXT("Icons")))
				{
					*Property->ContainerPtrToValuePtr<TMap<FName, TObjectPtr<UTexture2D>>>(Defaults) = Icons;
				}
			});
		}
	}

	// ---------------------------------------------------------------- Book of the planet (research, chronicle, codex, life sheet)
	{
		F W(PathOf(TEXT("WBP_Book")), UEvoBookWidget::StaticClass());
		if (W.IsNew())
		{
			UBorder* Panel = W.Panel(TEXT("Panel"), FMargin(20.f, 14.f), FLinearColor(0.009f, 0.032f, 0.035f, 0.985f), 16.f);
			auto* Box = W.Make<UVerticalBox>();
			auto* Head = W.Make<UHorizontalBox>();
			F::AddH(Head, W.Make<UHorizontalBox>(TEXT("Tabs")), FMargin(0.f), true);
			F::AddH(Head, W.TextButton(TEXT("CloseButton"), LOCTEXT("CloseResults", "Close"), 12));
			F::AddV(Box, Head);
			F::AddV(Box, W.Text(TEXT("Heading"), FText::GetEmpty(), 18, TextMain, true, ETextJustify::Left, 1000.f), FMargin(0, 8, 0, 0));
			F::AddV(Box, W.Text(TEXT("Summary"), FText::GetEmpty(), 12, TextDim, false, ETextJustify::Left, 1000.f), FMargin(0, 2, 0, 8));
			auto* Columns = W.Make<UHorizontalBox>();
			// A window on the tree: UEvoBookWidget gives TreeCanvas the size of the whole tree and moves it (wheel, drag).
			USizeBox* TreeFrame = W.Make<USizeBox>(TEXT("TreeFrame"));
			TreeFrame->SetWidthOverride(632.f);
			TreeFrame->SetHeightOverride(560.f);
			TreeFrame->SetClipping(EWidgetClipping::ClipToBounds);
			auto* TreeWindow = W.Make<UCanvasPanel>();
			F::AddCanvas(TreeWindow, W.Make<UCanvasPanel>(TEXT("TreeCanvas")), FAnchors(0.f, 0.f), FVector2D(0.f, 0.f), FMargin(0.f, 0.f, 632.f, 560.f), false);
			TreeFrame->AddChild(TreeWindow);
			F::AddH(Columns, TreeFrame, FMargin(0, 0, 14, 0), false, VAlign_Top);
			USizeBox* ListFrame = W.Make<USizeBox>(TEXT("ListFrame"));
			ListFrame->SetWidthOverride(300.f);
			ListFrame->SetHeightOverride(560.f);
			ListFrame->AddChild(W.Make<UScrollBox>(TEXT("EntryList")));
			F::AddH(Columns, ListFrame, FMargin(0, 0, 14, 0), false, VAlign_Top);
			auto* Side = W.Make<UVerticalBox>();
			auto* NameRow = W.Make<UHorizontalBox>(TEXT("NameFrame"));
			F::AddH(NameRow, W.Text(nullptr, LOCTEXT("SpeciesNameLabel", "Name of the species"), 12, TextDim), FMargin(0, 0, 10, 0));
			UEditableTextBox* NameBox = W.Make<UEditableTextBox>(TEXT("NameBox"));
			StyleField(NameBox, 14);
			NameBox->SetToolTipText(LOCTEXT("RenameTip", "Click to rename the species"));
			F::AddH(NameRow, NameBox, FMargin(0.f), true);
			F::AddV(Side, NameRow, FMargin(0, 0, 0, 8));
			USizeBox* PortraitFrame = W.Make<USizeBox>(TEXT("PortraitFrame"));
			PortraitFrame->SetHeightOverride(128.f);
			PortraitFrame->AddChild(W.Panel(TEXT("PortraitBack"), FMargin(0), FLinearColor(0.04f, 0.075f, 0.1f), 10.f));
			F::AddV(Side, PortraitFrame, FMargin(0, 0, 0, 8));
			F::AddV(Side, W.Make<UWrapBox>(TEXT("NeedBox")), FMargin(0, 0, 0, 4));
			auto* Details = W.Make<UScrollBox>(TEXT("DetailScroll"));
			Details->AddChild(W.Make<UVerticalBox>(TEXT("DetailBox")));
			auto* Genes = W.Make<UVerticalBox>(TEXT("GenePart"));
			F::AddV(Genes, W.Text(nullptr, LOCTEXT("GeneHistory", "Genes & history"), 13, Accent, true), FMargin(0, 12, 0, 4));
			auto* CurveHead = W.Make<UHorizontalBox>();
			F::AddH(CurveHead, W.Text(TEXT("GeneLegend"), LOCTEXT("GraphLegendSample", "Population"), 12, TextDim, false, ETextJustify::Left, 480.f), FMargin(0.f), true);
			F::AddH(CurveHead, W.TextButton(TEXT("GeneButton"), LOCTEXT("GraphGene", "Gene >"), 11));
			F::AddV(Genes, CurveHead, FMargin(0, 0, 0, 4));
			F::AddV(Genes, W.Child(ClassOf(TEXT("WBP_Graph")), TEXT("Graph")));
			UWrapBox* GeneBox = W.Make<UWrapBox>(TEXT("GeneBox"));
			GeneBox->SetInnerSlotPadding(FVector2D(12.f, 6.f));
			F::AddV(Genes, GeneBox, FMargin(0, 10, 0, 6));
			Details->AddChild(Genes);
			F::AddV(Side, Details, FMargin(0.f), HAlign_Fill, true);
			F::AddV(Side, W.Make<UWrapBox>(TEXT("ActionBox")), FMargin(0, 6, 0, 0));
			F::AddH(Columns, W.Size(Side, 0.f, 560.f), FMargin(0.f), true, VAlign_Top);
			F::AddV(Box, Columns);
			UTextBlock* Sample = W.Text(TEXT("Sample"), FText::GetEmpty(), 12, TextMain);
			Sample->SetVisibility(ESlateVisibility::Collapsed);
			F::AddV(Box, Sample);
			UTextBlock* SampleTitle = W.Text(TEXT("SampleTitle"), FText::GetEmpty(), 13, Accent, true);
			SampleTitle->SetVisibility(ESlateVisibility::Collapsed);
			F::AddV(Box, SampleTitle);
			Panel->SetContent(Box);
			W.SetRoot(W.Size(Panel, 1040.f, 0.f));
			UClass* GeneBarClass = ClassOf(TEXT("WBP_GeneBar"));
			W.Finish([GeneBarClass](UObject* Defaults) { EvoBuilder::SetObject(Defaults, TEXT("GeneBarClass"), GeneBarClass); });
		}
	}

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

	// ---------------------------------------------------------------- Main menu
	{
		F W(PathOf(TEXT("WBP_MainMenu")), UEvoMainMenuWidget::StaticClass());
		if (W.IsNew())
		{
			UCanvasPanel* Canvas = W.Make<UCanvasPanel>(TEXT("RootCanvas"));
			UVerticalBox* Column = W.Make<UVerticalBox>(TEXT("Column"));
			F::AddV(Column, W.Text(TEXT("TitleText"), FText::AsCultureInvariant(TEXT("EVOLUTION")), 58, TextMain, true));
			F::AddV(Column, W.Text(TEXT("SubtitleText"), LOCTEXT("Subtitle", "A gardener god on a living planet"), 18, Accent, false, ETextJustify::Left, 420), FMargin(0.f, 2.f, 0.f, 32.f));

			auto MenuButton = [&W, Column](const TCHAR* Name, const FText& Label, const FLinearColor& Background, const TCHAR* TextName = nullptr)
			{
				UButton* Button = W.TextButton(Name, Label, 20, Background, TextName);
				F::AddV(Column, W.Size(Button, 420.f, 60.f), FMargin(0.f, 0.f, 0.f, 12.f), HAlign_Left);
			};
			MenuButton(TEXT("NewGameButton"), LOCTEXT("NewGame", "New game"), ButtonAccent);
			MenuButton(TEXT("ContinueButton"), LOCTEXT("ResumeGame", "Resume the game"), ButtonBackground);
			F::AddV(Column, W.Text(TEXT("ContinueInfo"), FText::GetEmpty(), 13, TextDim, false, ETextJustify::Left, 416), FMargin(4.f, -6.f, 0.f, 12.f));
			MenuButton(TEXT("LanguageButton"), LOCTEXT("Language", "Language"), ButtonBackground, TEXT("LanguageText"));
			MenuButton(TEXT("TextSizeButton"), LOCTEXT("TextSize", "Text ±"), ButtonBackground);
			MenuButton(TEXT("QuitButton"), LOCTEXT("Quit", "Quit"), ButtonBackground);
			F::AddV(Column, W.Text(TEXT("FooterText"), LOCTEXT("Footer6", "Right-drag to rotate the planet in game"), 13, TextDim, false, ETextJustify::Left, 416), FMargin(0,14,0,0));
			auto* Menu = W.Panel(TEXT("MenuFrame"), FMargin(38,34), PanelBackground, 24);
			Menu->SetContent(Column);
			F::AddCanvas(Canvas, Menu, FAnchors(0.f, 0.5f), FVector2D(0.f, 0.5f), FMargin(112.f, 0.f, 0.f, 0.f), true);
			auto* Setup = W.Child(ClassOf(TEXT("WBP_NewGame")), TEXT("NewGame"));
			EvoBuilder::SetObject(Setup, TEXT("EntryClass"), ClassOf(TEXT("WBP_ChoiceButton")));
			F::AddCanvas(Canvas, Setup, FAnchors(0.5f, 0.5f), FVector2D(0.5f, 0.5f), FMargin(0.f), true);
			W.SetRoot(Canvas);
			W.Finish();
		}
	}

	// ---------------------------------------------------------------- Pause menu
	{
		F W(PathOf(TEXT("WBP_PauseMenu")), UEvoPauseMenuWidget::StaticClass());
		if (W.IsNew())
		{
			UCanvasPanel* Canvas = W.Make<UCanvasPanel>(TEXT("RootCanvas"));
			UBorder* Dim = W.Panel(TEXT("Dim"), FMargin(0.f), FLinearColor(0.f, 0.f, 0.f, 0.5f), 0.f, FLinearColor::Transparent);
			F::AddCanvas(Canvas, Dim, FAnchors(0.f, 0.f, 1.f, 1.f), FVector2D(0.f, 0.f), FMargin(0.f), false);

			UBorder* Panel = W.Panel(TEXT("Panel"), FMargin(32.f, 24.f));
			UVerticalBox* Box = W.Make<UVerticalBox>(TEXT("Content"));
			F::AddV(Box, W.Text(nullptr, LOCTEXT("PauseTitle", "PAUSE"), 28, TextMain, true, ETextJustify::Center), FMargin(0.f, 0.f, 0.f, 16.f), HAlign_Center);
			auto MenuButton = [&W, Box](const TCHAR* Name, const FText& Label, const FLinearColor& Background)
			{
				F::AddV(Box, W.Size(W.TextButton(Name, Label, 16, Background), 420.f, 50.f), FMargin(0.f, 0.f, 0.f, 8.f), HAlign_Center);
			};
			MenuButton(TEXT("ResumeButton"), LOCTEXT("Resume", "Resume"), ButtonAccent);
			MenuButton(TEXT("SaveButton"), LOCTEXT("Save", "Save"), ButtonBackground);
			MenuButton(TEXT("LoadButton"), LOCTEXT("Load", "Load last save"), ButtonBackground);
			MenuButton(TEXT("BeforeButton"), LOCTEXT("BeforeChange", "Before the transformation"), ButtonBackground);
			MenuButton(TEXT("RestartButton"), LOCTEXT("RestartPlanet", "Same planet, from the start"), ButtonBackground);
			MenuButton(TEXT("ObserveButton"), LOCTEXT("ObserveMenu", "Hide the interface (P)"), ButtonBackground);
			auto* ModelRow = W.Make<UHorizontalBox>();
			UEditableTextBox* ModelBox = W.Make<UEditableTextBox>(TEXT("ModelName"));
			StyleField(ModelBox, 13);
			F::AddH(ModelRow, W.Size(ModelBox, 196.f, 44.f), FMargin(0, 0, 8, 0));
			F::AddH(ModelRow, W.Size(W.TextButton(TEXT("ModelButton"), LOCTEXT("KeepModelShort", "Keep as a model"), 13), 216.f, 44.f));
			F::AddV(Box, ModelRow, FMargin(0.f, 0.f, 0.f, 8.f), HAlign_Center);
			MenuButton(TEXT("TextSizeButton"), LOCTEXT("TextSize", "Text ±"), ButtonBackground);
			MenuButton(TEXT("MainMenuButton"), LOCTEXT("MainMenu", "Main menu"), ButtonBackground);

			UHorizontalBox* Option = W.Make<UHorizontalBox>(TEXT("OptionRow"));
			F::AddH(Option, W.Make<UCheckBox>(TEXT("AutoPauseCheck")), FMargin(0.f, 0.f, 8.f, 0.f));
			F::AddH(Option, W.Text(nullptr, LOCTEXT("AutoPause", "Pause on major events"), 13, TextMain));
			F::AddV(Box, Option, FMargin(0.f, 8.f), HAlign_Center);
			F::AddV(Box, W.Text(TEXT("StatusText"), FText::GetEmpty(), 13, Gold, true, ETextJustify::Center), FMargin(0.f, 4.f, 0.f, 0.f), HAlign_Center);
			Panel->SetContent(Box);
			F::AddCanvas(Canvas, Panel, FAnchors(0.5f, 0.5f), FVector2D(0.5f, 0.5f), FMargin(0.f), true);
			W.SetRoot(Canvas);
			W.Finish();
		}
	}
}

#undef LOCTEXT_NAMESPACE
