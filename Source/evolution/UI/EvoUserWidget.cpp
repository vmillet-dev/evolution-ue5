// Evolution — base widget.

#include "UI/EvoUserWidget.h"
#include "UI/EvoUIStyle.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Objectives/EvoObjectiveSubsystem.h"
#include "Narrative/EvoJournalSubsystem.h"
#include "Core/EvoPlayerController.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "Components/Button.h"
#include "Components/EditableTextBox.h"
#include "Blueprint/WidgetTree.h"
#include "Core/EvoGameInstance.h"

void UEvoUserWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (auto* SizeButton = Cast<UButton>(GetWidgetFromName(TEXT("TextSizeButton"))))
	{
		SizeButton->OnClicked.AddUniqueDynamic(this, &ThisClass::ToggleTextSize);
	}
	RefreshTextSize();
	RefreshTimer = 0.f;
	Refresh();
	OnRefreshed();
}

void UEvoUserWidget::ToggleTextSize()
{
	if (auto* Game = Cast<UEvoGameInstance>(GetGameInstance()))
	{
		Game->bLargeText = !Game->bLargeText;
		Game->SaveConfig();
		RefreshTextSize();
	}
}

void UEvoUserWidget::RefreshTextSize()
{
	const auto* Game = Cast<UEvoGameInstance>(GetGameInstance());
	if (!Game || bEnlarged == Game->bLargeText || !WidgetTree) { return; }
	bEnlarged = Game->bLargeText;
	// Each WBP owns its own tree, including dynamically added journal and map entries.
	const int32 Delta = bEnlarged ? 2 : -2;
	WidgetTree->ForEachWidget([Delta](UWidget* Widget)
	{
		if (auto* Text = Cast<UTextBlock>(Widget))
		{
			auto Font = Text->GetFont();
			Font.Size += Delta;
			Text->SetFont(Font);
		}
		else if (auto* Field = Cast<UEditableTextBox>(Widget))
		{
			auto Style = Field->GetWidgetStyle();
			Style.TextStyle.Font.Size += Delta;
			Field->SetWidgetStyle(Style);
		}
	});
}

void UEvoUserWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (bFading)
	{
		const float Target = bAppeared ? 1.f : 0.f;
		SetRenderOpacity(FMath::FInterpConstantTo(GetRenderOpacity(), Target, InDeltaTime, 1.f / FMath::Max(UEvoUIStyle::Get().Fade, 0.01f)));
		bFading = GetRenderOpacity() != Target;
		if (!bFading && !bAppeared) { SetVisibility(ESlateVisibility::Collapsed); }
	}
	RefreshTimer -= InDeltaTime;
	if (RefreshTimer <= 0.f && !bFollowsParent)
	{
		RefreshTimer = RefreshInterval;
		RefreshTextSize();
		Refresh();
		OnRefreshed();
	}
}

void UEvoUserWidget::Appear(bool bShown)
{
	if (bShown == bAppeared && (bShown || GetVisibility() == ESlateVisibility::Collapsed)) { return; }
	if (bShown && GetVisibility() == ESlateVisibility::Collapsed)
	{
		SetRenderOpacity(0.f);
		SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	}
	bAppeared = bShown;
	bFading = true;
}

bool UEvoUserWidget::IsUnder(const UWidget* Widget, const FVector2D& ScreenPoint)
{
	return Widget && Widget->IsVisible() && Widget->GetCachedGeometry().IsUnderLocation(ScreenPoint);
}

bool UEvoUserWidget::CoversPoint(const FVector2D& ScreenPoint) const
{
	return GetCachedGeometry().IsUnderLocation(ScreenPoint);
}

void UEvoUserWidget::RefreshNow()
{
	RefreshTimer = RefreshInterval;
	RefreshTextSize();
	Refresh();
	OnRefreshed();
}

UEvoSimulationSubsystem* UEvoUserWidget::GetSimulation() const
{
	return UEvoSimulationSubsystem::Get(this);
}

UEvoPowerSubsystem* UEvoUserWidget::GetPowers() const
{
	return UEvoPowerSubsystem::Get(this);
}

UEvoObjectiveSubsystem* UEvoUserWidget::GetObjectives() const
{
	return UEvoObjectiveSubsystem::Get(this);
}

UEvoJournalSubsystem* UEvoUserWidget::GetJournal() const
{
	return UEvoJournalSubsystem::Get(this);
}

AEvoPlayerController* UEvoUserWidget::GetEvoController() const
{
	return Cast<AEvoPlayerController>(GetOwningPlayer());
}

void UEvoUserWidget::SetShown(UWidget* Widget, bool bShown)
{
	if (Widget) { Widget->SetVisibility(!bShown ? ESlateVisibility::Collapsed : Widget->IsA<UButton>() ? ESlateVisibility::Visible : Widget->IsA<UPanelWidget>() || Widget->IsA<UUserWidget>() ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::HitTestInvisible); }
}

void UEvoUserWidget::SetText(UTextBlock* Block, const FText& Text)
{
	if (Block && !Block->GetText().EqualTo(Text))
	{
		Block->SetText(Text);
	}
}
