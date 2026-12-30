// Evolution — base widget.

#include "UI/EvoUserWidget.h"
#include "UI/EvoUIStyle.h"
#include "UI/Kit/EvoLayout.h"
#include "UI/Kit/EvoRow.h"
#include "UI/Kit/EvoStyled.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Objectives/EvoObjectiveSubsystem.h"
#include "Narrative/EvoJournalSubsystem.h"
#include "Planet/EvoOrbitCameraPawn.h"
#include "Planet/EvoPlanet.h"
#include "Planet/EvoSelectionComponent.h"
#include "Powers/EvoToolComponent.h"
#include "UI/EvoScreensComponent.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "Components/Button.h"
#include "Blueprint/WidgetTree.h"
#include "Core/EvoOptions.h"
#include "Framework/Application/SlateApplication.h"

void UEvoUserWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	FEvoLayoutReader Reader(*WidgetTree);
	DeclareLayout(Reader);
}

#if WITH_EDITOR
void UEvoUserWidget::ValidateCompiledWidgetTree(const UWidgetTree& Layout, IWidgetCompilerLog& CompileLog) const
{
	Super::ValidateCompiledWidgetTree(Layout, CompileLog);
	// Asked of the class default: a reader that checks hands nothing over.
	FEvoLayoutReader Reader(Layout, CompileLog);
	GetClass()->GetDefaultObject<UEvoUserWidget>()->DeclareLayout(Reader);
}
#endif

void UEvoUserWidget::NativeConstruct()
{
	Super::NativeConstruct();
	Restyle();
	RefreshTimer = 0.f;
	Refresh();
	OnRefreshed();
}

void UEvoUserWidget::Restyle()
{
	const FEvoOptionValues& Values = UEvoOptions::Values();
	const uint8 Now = (Values.bLargeText ? 1 : 0) | (Values.bContrast ? 2 : 0);
	if (Now == DressedFor || !WidgetTree) { return; }
	DressedFor = Now;
	WidgetTree->ForEachWidget([](UWidget* Widget)
	{
		if (IEvoStyled* Piece = Cast<IEvoStyled>(Widget)) { Piece->ApplyStyle(); }
		else if (UEvoRow* Row = Cast<UEvoRow>(Widget)) { Row->Restyle(); }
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
	if (RefreshTimer <= 0.f && !bFollowsParent) { RefreshNow(); }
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

bool UEvoUserWidget::Answers(const UWidget* Piece, const FVector2D& ScreenPoint)
{
	const ESlateVisibility How = Piece->GetVisibility();
	if ((How != ESlateVisibility::Visible && How != ESlateVisibility::SelfHitTestInvisible) || Piece->GetRenderOpacity() <= 0.f) { return false; }
	const UEvoUserWidget* Panel = Cast<UEvoUserWidget>(Piece);
	return Panel ? Panel->CoversPoint(ScreenPoint) : Piece->GetCachedGeometry().IsUnderLocation(ScreenPoint);
}

bool UEvoUserWidget::CoversAny(const FVector2D& ScreenPoint) const
{
	const UPanelWidget* Canvas = Cast<UPanelWidget>(GetRootWidget());
	for (int32 I = 0; Canvas && I < Canvas->GetChildrenCount(); ++I) { if (Answers(Canvas->GetChildAt(I), ScreenPoint)) { return true; } }
	return false;
}

bool UEvoUserWidget::ReadAnyTip(const FVector2D& ScreenPoint, FEvoTip& OutTip, FGeometry& OutAnchor) const
{
	const UPanelWidget* Canvas = Cast<UPanelWidget>(GetRootWidget());
	for (int32 I = Canvas ? Canvas->GetChildrenCount() - 1 : -1; I >= 0; --I)
	{
		const UEvoUserWidget* Piece = Cast<UEvoUserWidget>(Canvas->GetChildAt(I));
		if (Piece && Piece->IsVisible() && Piece->ReadTip(ScreenPoint, OutTip, OutAnchor)) { return true; }
	}
	return false;
}

FBox2D UEvoUserWidget::RectOf(const UWidget* Piece) const
{
	const FGeometry &Place = Piece->GetCachedGeometry(), &Whole = GetCachedGeometry();
	return Piece->IsVisible() ? FBox2D(Whole.AbsoluteToLocal(Place.GetAbsolutePosition()), Whole.AbsoluteToLocal(Place.LocalToAbsolute(Place.GetLocalSize()))) : FBox2D(ForceInit);
}

bool UEvoUserWidget::CoversPoint(const FVector2D& ScreenPoint) const
{
	return GetCachedGeometry().IsUnderLocation(ScreenPoint);
}

void UEvoUserWidget::RefreshNow()
{
	static bool bInside = false;
	const bool bOutermost = !bInside;
	{
		TGuardValue<bool> Inside(bInside, true);
		RefreshTimer = RefreshInterval;
		Restyle();
		Refresh();
		OnRefreshed();
	}
	// While the interface is being drawn, what has just been shown is painted in this very frame: it needs a size first, or its words are written at a scale of zero.
	if (bOutermost && FSlateApplication::IsInitialized() && FSlateApplication::Get().IsTicking()) { ForceLayoutPrepass(); }
}

UEvoSimulationSubsystem* UEvoUserWidget::GetClock() const
{
	return UEvoSimulationSubsystem::Get(this);
}

UEvoSimulation* UEvoUserWidget::GetSimulation() const
{
	return UEvoSimulation::Get(this);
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

AEvoPlanet* UEvoUserWidget::GetPlanet() const
{
	if (!CachedPlanet.IsValid())
	{
		CachedPlanet = AEvoPlanet::Find(this);
	}
	return CachedPlanet.Get();
}

AEvoOrbitCameraPawn* UEvoUserWidget::GetCamera() const
{
	return GetOwningPlayerPawn<AEvoOrbitCameraPawn>();
}

UEvoSelectionComponent* UEvoUserWidget::GetSelection() const
{
	const APlayerController* Player = GetOwningPlayer();
	return Player ? Player->FindComponentByClass<UEvoSelectionComponent>() : nullptr;
}

UEvoToolComponent* UEvoUserWidget::GetTools() const
{
	const APlayerController* Player = GetOwningPlayer();
	return Player ? Player->FindComponentByClass<UEvoToolComponent>() : nullptr;
}

UEvoScreensComponent* UEvoUserWidget::GetScreens() const
{
	const APlayerController* Player = GetOwningPlayer();
	return Player ? Player->FindComponentByClass<UEvoScreensComponent>() : nullptr;
}

UEvoHUDWidget* UEvoUserWidget::GetHUD() const
{
	const UEvoScreensComponent* Screens = GetScreens();
	return Screens ? Screens->GetHUD() : nullptr;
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
