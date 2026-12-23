// Evolution — Widget Blueprints: designer trees bound by name to the C++ widget classes.

#include "EvoContentBuilder.h"
#include "EvoBuilderUtils.h"
#include "EvoWidgetFactory.h"

#include "UI/EvoHUDWidget.h"
#include "UI/EvoBookWidget.h"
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
	BuildPages();
	BuildBook();
	BuildMoments();
	BuildHud();
	BuildMenus();
}

#undef LOCTEXT_NAMESPACE
