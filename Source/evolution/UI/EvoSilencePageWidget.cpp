// Evolution — nothing lives any more.

#include "UI/EvoSilencePageWidget.h"
#include "UI/EvoHUDWidget.h"
#include "UI/EvoIdButton.h"
#include "UI/EvoPlanetsPageWidget.h"
#include "UI/EvoPortraitDisc.h"
#include "Narrative/EvoTell.h"
#include "UI/EvoUIStyle.h"
#include "Core/EvoOptions.h"
#include "Planet/EvoOrbitCameraPawn.h"
#include "Game/EvoPlayerController.h"
#include "Simulation/EvoSpeciesArchetype.h"
#include "Objectives/EvoObjectiveSubsystem.h"
#include "Powers/EvoPowerAction.h"
#include "Powers/EvoPowerDefinition.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Save/EvoPlanetSubsystem.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "Rendering/DrawElements.h"

#define LOCTEXT_NAMESPACE "EvoEnd"

void UEvoSilencePageWidget::NativeConstruct()
{
	const FVector2f Stops[] = { { 0.f, 0.f }, { 0.55f, 0.96f }, { 1.f, 0.96f } };
	if (!ShadeTexture) { ShadeTexture = MakeFade(FLinearColor::FromSRGBColor(FColor(6, 16, 19)), Stops); }
	FSlateBrush Brush = Shade->GetBrush();
	Brush.SetResourceObject(ShadeTexture);
	Shade->SetBrush(Brush);
	for (int32 I = 0; I < MaxDoors; ++I) { if (UEvoIdButton* Door = Named<UEvoIdButton>(TEXT("Door"), I)) { Door->Id = I; Door->OnPicked.AddUniqueDynamic(this, &ThisClass::HandleDoor); } }
	Super::NativeConstruct();
}

FText UEvoSilencePageWidget::GetPageName() const { return LOCTEXT("PageName", "The silence"); }

bool UEvoSilencePageWidget::IsDue()
{
	const UEvoSimulation* Simulation = GetSimulation();
	if (!Simulation || !EvoEndTell::IsSilent(*Simulation)) { Forget(); return false; }
	// A challenge says first how it ended.
	const UEvoObjectiveSubsystem* Goals = GetObjectives();
	if (bTold || (Goals && Goals->IsChallenge() && Simulation->GetSetup().Outcome == EEvoGameOutcome::Running)) { return false; }
	const double Now = FPlatformTime::Seconds();
	if (Since < 0.) { Since = Now; }
	return Now - Since > Delay;
}

int32 UEvoSilencePageWidget::FindLife() const
{
	const UEvoPowerSubsystem* Powers = GetPowers();
	if (!Powers) { return INDEX_NONE; }
	return Powers->GetAvailablePowers().IndexOfByPredicate([Powers](const UEvoPowerDefinition* Power)
	{
		const UEvoAction_IntroduceSpecies* Brings = Power ? Power->FindAction<UEvoAction_IntroduceSpecies>() : nullptr;
		return Brings && Brings->Archetype && Brings->Archetype->Diet == EEvoDiet::Herbivore && !Powers->IsToolLocked(Power);
	});
}

void UEvoSilencePageWidget::Present()
{
	UEvoSimulation* Simulation = GetSimulation();
	const AEvoPlayerController* Player = GetEvoController();
	if (!Simulation || !Player || !EvoEndTell::IsSilent(*Simulation)) { return; }
	bTold = true;
	Since = FPlatformTime::Seconds();
	Fall = EvoEndTell::Read(*Simulation);
	Steps = EvoEndTell::Steps(*Simulation, Fall);
	const FEvoMomentCard* Before = EvoEndTell::FindBefore(this, *Simulation, Fall);
	Moment = Before ? Before->Number : INDEX_NONE;
	Doors.Reset();
	if (Before) { Doors.Add(EDoor::Back); }
	if (FindLife() != INDEX_NONE) { Doors.Add(EDoor::Sow); }
	Doors.Add(EDoor::Restart);
	SetText(RefusalText, FText::GetEmpty());
	GetClock()->SetTimeSpeed(EEvoTimeSpeed::Paused);
	if (AEvoOrbitCameraPawn* Camera = Player->GetCameraPawn()) { Camera->SetFrozenLook(true, UEvoOptions::Values().bCalm ? 0.f : FadeSeconds); }
	Open();
}

void UEvoSilencePageWidget::OnClosed()
{
	const AEvoPlayerController* Player = GetEvoController();
	if (AEvoOrbitCameraPawn* Camera = Player ? Player->GetCameraPawn() : nullptr) { Camera->SetFrozenLook(false, UEvoOptions::Values().bCalm ? 0.f : 0.6f); }
}

void UEvoSilencePageWidget::HandleDoor(int32 Id)
{
	AEvoPlayerController* Player = GetEvoController();
	const UEvoPlanetSubsystem* Planets = UEvoPlanetSubsystem::Get(this);
	if (!Doors.IsValidIndex(Id) || !Player || !Planets) { return; }
	TWeakObjectPtr<ThisClass> Self(this);
	auto Refused = [Self](const FText& Why) { if (Self.IsValid()) { SetText(Self->RefusalText, Why); } };
	switch (Doors[Id])
	{
	case EDoor::Back:
		if (Planets->GetCurrent())
		{
			FEvoWayBack Way;
			Way.Planet = Planets->GetCurrent()->Id;
			Way.Moment = Moment;
			Player->GoTo(Way, Refused);
		}
		break;
	case EDoor::Sow:
	{
		UEvoPowerSubsystem* Powers = GetPowers();
		const int32 Tool = FindLife();
		if (!Powers || Tool == INDEX_NONE) { return; }
		// The door must open: what is missing to bring a first herd is given.
		const float Missing = Powers->GetCost(Powers->GetAvailablePowers()[Tool]) - Powers->GetEnergy();
		if (Powers->UsesDivineEnergy() && Missing > 0.f) { Powers->AddEnergy(Missing); }
		Player->GetHUDWidget()->OpenShelf(EEvoShelf::Animals);
		Player->SelectPower(Tool);
		break;
	}
	case EDoor::Restart: if (!Player->RestartPlanet()) { Refused(Planets->GetRefusal()); } break;
	}
}

// ------------------------------------------------------------------------------------------------ What is said

void UEvoSilencePageWidget::Refresh()
{
	const UEvoSimulation* Simulation = GetSimulation();
	if (!IsOpen() || !Simulation || !Fall.IsValid()) { return; }
	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	SetText(FarewellText, EvoEndTell::Farewell(*Simulation, Fall));
	for (int32 I = 0; I < MaxSteps && I < Steps.Num(); ++I)
	{
		const FEvoFallStep& Step = Steps[I];
		SetText(Named<UTextBlock>(TEXT("StepTitle"), I), Step.Title);
		SetText(Named<UTextBlock>(TEXT("StepLine"), I), Step.Line);
		UImage* Sign = Named<UImage>(TEXT("StepSign"), I);
		UEvoPortraitDisc* Portrait = Named<UEvoPortraitDisc>(TEXT("StepPortrait"), I);
		const bool bPortrait = !Step.Sign && Step.SpeciesId != INDEX_NONE;
		SetShown(Sign, !bPortrait);
		SetShown(Portrait, bPortrait);
		if (bPortrait && Portrait) { Portrait->ShowSpecies(Step.SpeciesId); Portrait->SetGone(true); }
		else if (Sign) { Sign->SetBrushFromTexture(Step.Sign); Sign->SetDesiredSizeOverride(FVector2D(38.)); }
	}
	const UEvoPlanetSubsystem* Planets = UEvoPlanetSubsystem::Get(this);
	const FEvoPlanetEntry* Here = Planets ? Planets->GetCurrent() : nullptr;
	const FEvoMomentCard* Before = Here ? Here->Moments.FindByPredicate([this](const FEvoMomentCard& Card) { return Card.Number == Moment; }) : nullptr;
	for (int32 I = 0; I < MaxDoors; ++I)
	{
		SetShown(Named<UWidget>(TEXT("DoorSize"), I), Doors.IsValidIndex(I));
		if (!Doors.IsValidIndex(I)) { continue; }
		FText Title, Line;
		FName Sign;
		switch (Doors[I])
		{
		case EDoor::Back:
			Title = Before ? EvoEndTell::BackTo(*Simulation, Before->Seconds, Fall.Cell) : FText::GetEmpty();
			Line = Before ? FText::Format(LOCTEXT("BackLine", "{0} animals lived there, and you know the rest"), FText::AsNumber(Before->Individuals)) : FText::GetEmpty();
			Sign = TEXT("Hourglass");
			break;
		case EDoor::Sow:
			Title = LOCTEXT("Sow", "Sow a new life");
			Line = LOCTEXT("SowLine", "The planet keeps its history, others go on with it");
			Sign = TEXT("Life");
			break;
		default:
			Title = LOCTEXT("Restart", "Start again here");
			Line = LOCTEXT("RestartLine", "Same world, first day");
			Sign = TEXT("Globe");
			break;
		}
		SetText(Named<UTextBlock>(TEXT("DoorTitle"), I), Title);
		SetText(Named<UTextBlock>(TEXT("DoorLine"), I), Line);
		if (UImage* Picture = Named<UImage>(TEXT("DoorSign"), I)) { Picture->SetBrushFromTexture(Style.FindSign(Sign)); Picture->SetDesiredSizeOverride(FVector2D(44.)); }
	}
	SetShown(RefusalText, !RefusalText->GetText().IsEmpty());
}

float UEvoSilencePageWidget::GetShown(float From, float Seconds) const
{
	const float Age = float(FPlatformTime::Seconds() - Since);
	return UEvoOptions::Values().bCalm ? 1.f : FMath::SmoothStep(0.f, 1.f, (Age - From) / Seconds);
}

void UEvoSilencePageWidget::NativeTick(const FGeometry& Geometry, float InDeltaTime)
{
	Super::NativeTick(Geometry, InDeltaTime);
	if (!IsOpen()) { return; }
	// One image after the other, then the doors: nobody waits more than three seconds.
	TitleText->SetRenderOpacity(GetShown(0.2f, 0.9f));
	FarewellText->SetRenderOpacity(GetShown(0.7f, 0.8f));
	for (int32 I = 0; I < MaxSteps; ++I) { if (UWidget* Step = Named<UWidget>(TEXT("Step"), I)) { Step->SetRenderOpacity(GetShown(1.1f + 0.5f * I, 0.5f)); } }
	const float Room = float(Geometry.GetLocalSize().X) - 220.f - 40.f * (MaxDoors - 1);
	for (int32 I = 0; I < MaxDoors; ++I)
	{
		USizeBox* Door = Named<USizeBox>(TEXT("DoorSize"), I);
		if (!Door) { continue; }
		Door->SetWidthOverride(FMath::Clamp(Room / MaxDoors, 300.f, 540.f));
		Door->SetRenderOpacity(GetShown(2.3f + 0.15f * I, 0.5f));
	}
}

int32 UEvoSilencePageWidget::NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const
{
	const int32 Top = Super::NativePaint(Args, Geometry, Cull, Out, Layer, Style, bParentEnabled);
	if (!IsOpen()) { return Top; }
	// A dotted way from one image to the next.
	for (int32 I = 0; I + 1 < MaxSteps; ++I)
	{
		const UWidget *From = Named<UWidget>(TEXT("StepDisc"), I), *To = Named<UWidget>(TEXT("StepDisc"), I + 1);
		if (!From || !To) { continue; }
		const FGeometry &A = From->GetCachedGeometry(), &B = To->GetCachedGeometry();
		const FVector2D Start = Geometry.AbsoluteToLocal(A.LocalToAbsolute(FVector2D(A.GetLocalSize().X, 0.5 * A.GetLocalSize().Y))), End = Geometry.AbsoluteToLocal(B.LocalToAbsolute(FVector2D(0., 0.5 * B.GetLocalSize().Y)));
		const double Reach = FMath::Lerp(Start.X + 22., End.X - 22., double(GetShown(1.35f + 0.5f * I, 0.5f)));
		const FLinearColor Ink = UEvoUIStyle::WithAlpha(UEvoUIStyle::Get().Quiet, GetRenderOpacity());
		for (double X = Start.X + 22.; X < Reach; X += 11.) { FSlateDrawElement::MakeLines(Out, Top + 1, Geometry.ToPaintGeometry(), { FVector2D(X, Start.Y), FVector2D(FMath::Min(X + 3., Reach), Start.Y) }, ESlateDrawEffect::None, Ink, true, 1.5f); }
	}
	return Top + 1;
}

#undef LOCTEXT_NAMESPACE
