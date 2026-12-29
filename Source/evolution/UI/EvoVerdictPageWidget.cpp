// Evolution — the end of a challenge.

#include "UI/EvoVerdictPageWidget.h"
#include "UI/EvoHUDWidget.h"
#include "UI/EvoIdButton.h"
#include "UI/EvoTrack.h"
#include "UI/EvoUIStyle.h"
#include "Game/EvoGameInstance.h"
#include "Core/EvoOptions.h"
#include "Planet/EvoOrbitCameraPawn.h"
#include "Game/EvoPlayerController.h"
#include "Save/EvoPlanetSubsystem.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "Rendering/DrawElements.h"

#define LOCTEXT_NAMESPACE "EvoEnd"

void UEvoVerdictPageWidget::NativeConstruct()
{
	MainButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleMain);
	OtherButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleOther);
	FreeButton->OnClicked.AddUniqueDynamic(this, &ThisClass::GoOn);
	for (int32 I = 0; I < MaxPoints; ++I) { if (UEvoIdButton* Press = Named<UEvoIdButton>(TEXT("Point"), I)) { Press->Id = I; Press->OnPicked.AddUniqueDynamic(this, &ThisClass::HandlePoint); } }
	const FVector2f Stops[] = { { 0.f, 0.94f }, { 0.28f, 0.86f }, { 0.62f, 0.f }, { 1.f, 0.f } };
	if (!ShadeTexture) { ShadeTexture = MakeFade(FLinearColor::FromSRGBColor(FColor(6, 16, 19)), Stops, true); }
	FSlateBrush Brush = Shade->GetBrush();
	Brush.SetResourceObject(ShadeTexture);
	Shade->SetBrush(Brush);
	Super::NativeConstruct();
}

FText UEvoVerdictPageWidget::GetPageName() const { return LOCTEXT("VerdictName", "The challenge"); }

void UEvoVerdictPageWidget::Present()
{
	const UEvoSimulation* Simulation = GetSimulation();
	if (!Simulation) { return; }
	Verdict = EvoEndTell::ReadVerdict(this, *Simulation);
	if (!Verdict.bValid) { return; }
	Witness = EvoEndTell::FindWitness(*Simulation);
	SetText(RefusalText, FText::GetEmpty());
	Stage();
}

void UEvoVerdictPageWidget::Stage()
{
	const AEvoPlayerController* Player = GetEvoController();
	UEvoSimulation* Simulation = GetSimulation();
	AEvoOrbitCameraPawn* Camera = Player ? Player->GetCameraPawn() : nullptr;
	if (!Verdict.bValid || !Camera || !Simulation) { return; }
	GetClock()->SetTimeSpeed(EEvoTimeSpeed::Paused);
	Since = FPlatformTime::Seconds();
	Scene.Width = 0.35f;
	Scene.Height = 0.48f;
	Scene.Stand = FVector2D(0.71, 0.38);
	Scene.Light = Verdict.bWon ? FEvoScene::ELight::Day : FEvoScene::ELight::Evening;
	const FEvoCreature* Alive = Simulation->FindCreature(Witness);
	if (!Alive || !Alive->bAlive) { Witness = EvoEndTell::FindWitness(*Simulation); }
	if (Witness != INDEX_NONE && !Scene.Look(*Player, Witness, true)) { Witness = INDEX_NONE; }
	Camera->SetFrozenLook(!Verdict.bWon, UEvoOptions::Values().bCalm ? 0.f : 1.4f, Evening);
	Open();
	RefreshNow();
}

void UEvoVerdictPageWidget::OnClosed()
{
	if (const AEvoPlayerController* Player = GetEvoController())
	{
		FEvoScene::End(*Player);
		if (AEvoOrbitCameraPawn* Camera = Player->GetCameraPawn()) { Camera->SetFrozenLook(false, UEvoOptions::Values().bCalm ? 0.f : 0.6f); }
	}
}

void UEvoVerdictPageWidget::GoOn()
{
	AEvoPlayerController* Player = GetEvoController();
	UEvoSimulation* Simulation = GetSimulation();
	if (!Player || !Simulation) { return; }
	Player->GetHUDWidget()->ClosePages();
	// The camera rises above the one it was looking at.
	if (AEvoOrbitCameraPawn* Camera = Player->GetCameraPawn()) { Camera->SetHeight(0.45f); }
	Player->StopFollowing();
	if (GetClock()->IsPaused() && Simulation->GetTotalPopulation() > 0) { GetClock()->TogglePause(); }
}

void UEvoVerdictPageWidget::SeeTurning()
{
	const AEvoPlayerController* Player = GetEvoController();
	if (Player && Verdict.Turning != INDEX_NONE) { Player->GetHUDWidget()->ShowBook(EEvoBookPage::Chronicle, Verdict.Turning); }
}

void UEvoVerdictPageWidget::HandlePoint(int32 Id) { if (Verdict.Points.IsValidIndex(Id) && Verdict.Points[Id].Kind == FEvoVerdictPoint::EKind::Turning) { SeeTurning(); } }

void UEvoVerdictPageWidget::HandleMain()
{
	AEvoPlayerController* Player = GetEvoController();
	if (Verdict.bWon) { GoOn(); }
	else if (Player && !Player->RestartPlanet()) { SetText(RefusalText, UEvoPlanetSubsystem::Get(this)->GetRefusal()); }
}

void UEvoVerdictPageWidget::HandleOther()
{
	if (!Verdict.bWon) { SeeTurning(); return; }
	// This planet is kept, then the posters are open on the wall of the menu.
	UEvoPlanetSubsystem* Planets = UEvoPlanetSubsystem::Get(this);
	UEvoGameInstance* Game = GetGameInstance<UEvoGameInstance>();
	if (!Planets || !Game) { return; }
	if (!Planets->KeepNow(this, EEvoMomentKind::Left)) { SetText(RefusalText, Planets->GetRefusal()); return; }
	Game->ReturnToChallenges();
}

void UEvoVerdictPageWidget::Refresh()
{
	if (!IsOpen() || !Verdict.bValid) { return; }
	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	const FLinearColor Tone = Verdict.bWon ? Style.Glacier : Style.Ember;
	SetShown(Dusk, !Verdict.bWon);
	SetText(KickerText, Verdict.Kicker);
	KickerText->SetColorAndOpacity(FSlateColor(Tone));
	SetText(TitleText, Verdict.Title);
	SetShown(WonPart, Verdict.bWon);
	SetShown(LostPart, !Verdict.bWon);
	const FText Have = FText::AsNumber(Verdict.Have);
	SetText(WonNumber, Have);
	SetText(WonCounted, Verdict.Counted);
	SetText(WonNeeded, Verdict.Needed);
	SetText(LostNumber, Have);
	SetText(LostNeed, FText::AsNumber(Verdict.Need));
	LostTrack->SetValue(FMath::Clamp(float(Verdict.Have) / FMath::Max(Verdict.Need, 1), 0.f, 1.f));
	SetText(StoryText, Verdict.Story);
	SetShown(StoryText, !Verdict.Story.IsEmpty());
	SetText(RecordText, Verdict.Record);
	SetShown(RecordText, !Verdict.Record.IsEmpty());
	SetText(MainText, Verdict.bWon ? LOCTEXT("GoOnFreely", "Go on freely") : LOCTEXT("TryAgain", "Try again"));
	SetText(OtherText, Verdict.bWon ? LOCTEXT("AnotherChallenge", "Another challenge") : LOCTEXT("SeeTurning", "See the turning point"));
	SetShown(OtherButton, Verdict.bWon || Verdict.Turning != INDEX_NONE);
	SetShown(FreePart, !Verdict.bWon);
	SetShown(RefusalText, !RefusalText->GetText().IsEmpty());
	for (int32 I = 0; I < MaxPoints; ++I)
	{
		const bool bThere = Verdict.Points.IsValidIndex(I);
		SetShown(Named<UWidget>(TEXT("PointPart"), I), bThere);
		if (!bThere) { continue; }
		const FEvoVerdictPoint& Point = Verdict.Points[I];
		const bool bTurn = Point.Kind == FEvoVerdictPoint::EKind::Turning;
		const FLinearColor Ink = bTurn ? Tone : Style.Ivory;
		if (UImage* Sign = Named<UImage>(TEXT("PointSign"), I)) { Sign->SetBrushFromTexture(Point.Sign); Sign->SetDesiredSizeOverride(FVector2D(25.)); Sign->SetColorAndOpacity(Ink); }
		if (UBorder* Disc = Named<UBorder>(TEXT("PointDisc"), I)) { Disc->SetBrush(UEvoUIStyle::MakeBox(Style.Night.CopyWithNewOpacity(1.f), 25.f, Ink, 1.5f)); }
		if (UTextBlock* Title = Named<UTextBlock>(TEXT("PointTitle"), I)) { SetText(Title, Point.Title); Title->SetColorAndOpacity(FSlateColor(Ink)); }
		SetText(Named<UTextBlock>(TEXT("PointLine"), I), Point.Line);
		// Only the turning point answers.
		if (UEvoIdButton* Press = Named<UEvoIdButton>(TEXT("Point"), I)) { Press->SetVisibility(bTurn ? ESlateVisibility::Visible : ESlateVisibility::HitTestInvisible); }
	}
}

void UEvoVerdictPageWidget::NativeTick(const FGeometry& Geometry, float InDeltaTime)
{
	Super::NativeTick(Geometry, InDeltaTime);
	if (!IsOpen()) { return; }
	const float Age = float(FPlatformTime::Seconds() - Since);
	if (const AEvoPlayerController* Player = Age < 1.5f && Witness != INDEX_NONE ? GetEvoController() : nullptr) { Scene.Look(*Player, Witness); }
	auto Come = [Age](float From, float Seconds) { return UEvoOptions::Values().bCalm ? 1.f : FMath::SmoothStep(0.f, 1.f, (Age - From) / Seconds); };
	KickerText->SetRenderOpacity(Come(0.3f, 0.5f));
	TitleText->SetRenderOpacity(Come(0.4f, 0.6f));
	for (UWidget* Part : { WonPart.Get(), LostPart.Get() }) { Part->SetRenderOpacity(Come(0.8f, 0.6f)); }
	for (UTextBlock* Text : { StoryText.Get(), RecordText.Get() }) { Text->SetRenderOpacity(Come(1.1f, 0.6f)); }
}

int32 UEvoVerdictPageWidget::NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const
{
	const int32 Top = Super::NativePaint(Args, Geometry, Cull, Out, Layer, Style, bParentEnabled);
	// The way from one moment to the next.
	for (int32 I = 0; IsOpen() && I + 1 < Verdict.Points.Num() && I + 1 < MaxPoints; ++I)
	{
		const UWidget *From = Named<UWidget>(TEXT("PointDisc"), I), *To = Named<UWidget>(TEXT("PointDisc"), I + 1);
		if (!From || !To) { continue; }
		const FGeometry &A = From->GetCachedGeometry(), &B = To->GetCachedGeometry();
		const FVector2D Start = Geometry.AbsoluteToLocal(A.LocalToAbsolute(FVector2D(A.GetLocalSize().X, 0.5 * A.GetLocalSize().Y))), End = Geometry.AbsoluteToLocal(B.LocalToAbsolute(FVector2D(0., 0.5 * B.GetLocalSize().Y)));
		FSlateDrawElement::MakeLines(Out, Top + 1, Geometry.ToPaintGeometry(), { Start, End }, ESlateDrawEffect::None, UEvoUIStyle::WithAlpha(UEvoUIStyle::Get().Ivory, 0.45f * GetRenderOpacity()), true, 2.f);
	}
	return Top + 1;
}

#undef LOCTEXT_NAMESPACE
