// Evolution — on the way to another world.

#include "UI/EvoLoadingWidget.h"
#include "UI/EvoFaceSubsystem.h"
#include "UI/EvoFigure.h"
#include "UI/EvoGlobeDisc.h"
#include "UI/EvoJourneySubsystem.h"
#include "UI/EvoPageWidget.h"
#include "UI/EvoTrack.h"
#include "UI/EvoUIStyle.h"
#include "Planet/EvoOrbitCameraPawn.h"
#include "Planet/EvoPlanet.h"
#include "Save/EvoPlanetSubsystem.h"
#include "Simulation/EvoSimulation.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"

void UEvoLoadingWidget::NativeConstruct()
{
	Super::NativeConstruct();
}

void UEvoLoadingWidget::Leave(const FEvoJourney& Where, TFunction<void(const FText&)> Failed)
{
	OnFailed = MoveTemp(Failed);
	bReads = true;
	if (UEvoPlanetSubsystem* Planets = UEvoPlanetSubsystem::Get(this))
	{
		Planets->Read(Where.Planet, Where.Moment);
	}
	Cover(Where);
}

void UEvoLoadingWidget::LeaveFor(const FEvoJourney& Where)
{
	bReads = false;
	Cover(Where);
}

void UEvoLoadingWidget::Cover(const FEvoJourney& Where)
{
	Journey = Where;
	Step = EStep::Covering;
	Since = FPlatformTime::Seconds();
	Share = 0.f;
	SetRenderOpacity(0.f);
	SetVisibility(ESlateVisibility::Visible);
	Dress();
}

void UEvoLoadingWidget::Arrive(const FEvoJourney& From)
{
	Journey = From;
	Step = EStep::Arriving;
	Since = FPlatformTime::Seconds();
	Frames = 0;
	Share = 1.f;
	bCovers = true;
	SetRenderOpacity(1.f);
	// It shows, it does not stop: a click made before the picture has gone is for the world.
	SetVisibility(ESlateVisibility::HitTestInvisible);
	Dress();
}

void UEvoLoadingWidget::Dress()
{
	UEvoFaceSubsystem* Faces = UEvoFaceSubsystem::Get(this);
	const TSharedPtr<const FEvoPlanetFace> Face = Faces && Journey.Planet != 0 ? Faces->GetFace(Journey.Planet, Journey.Moment) : nullptr;
	if (Face)
	{
		// One sentence among those it keeps, another one each time; the same on both sides.
		if (Journey.Sentence.IsEmpty() && !Face->Lines.IsEmpty()) { Journey.Sentence = Face->Lines[int32(GetTypeHash(FPlatformTime::Cycles64()) % uint32(Face->Lines.Num()))]; }
		if (Journey.ViewAltitude <= 0.f && Face->ViewAltitude > 0.f) { Journey.View = Face->View; Journey.ViewAltitude = Face->ViewAltitude; }
	}
	SetText(PlaceText, Journey.Place);
	SetText(SentenceText, Journey.Sentence);
	const bool bMaybe = Faces && Journey.Planet != 0 && Faces->HasPicture(Journey.Planet, Journey.Moment);
	UTexture2D* Seen = Journey.Picture.IsValid() ? Journey.Picture.Get() : bMaybe ? Faces->GetPicture(Journey.Planet, Journey.Moment) : nullptr;
	bPictured = Seen != nullptr;
	PicturePart->SetVisibility(Seen ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	// While the picture is on its way, the night alone: never the globe for a blink.
	GlobePart->SetVisibility(!Seen && !bMaybe && (Face || Journey.Planet == 0) ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	if (Seen)
	{
		if (Picture->GetBrush().GetResourceObject() != Seen)
		{
			FSlateBrush Brush = Picture->GetBrush();
			Brush.SetResourceObject(Seen);
			Brush.ImageSize = FVector2D(Seen->GetSizeX(), Seen->GetSizeY());
			Picture->SetBrush(Brush);
		}
	}
	else if (Journey.Globe.IsValid()) { Globe->SetMap(Journey.Globe.Get()); Figure->ShowNothing(); }
	else if (Faces && Face)
	{
		Globe->SetMap(Faces->GetGlobe(Journey.Planet, Journey.Moment));
		const TArray<FEvoFaceForm>& Animals = Faces->GetAnimals(Journey.Planet, Journey.Moment);
		if (!Animals.IsEmpty()) { Figure->ShowForm(Animals[0].Form); } else { Figure->ShowNothing(); }
	}
	Line->SetValue(Share);
}

void UEvoLoadingWidget::TurnToFirstHerd() const
{
	const UEvoSimulation* Simulation = UEvoSimulation::Get(this);
	const AEvoPlanet* Planet = AEvoPlanet::Find(this);
	const APlayerController* Player = GetOwningPlayer();
	AEvoOrbitCameraPawn* Camera = Player ? Cast<AEvoOrbitCameraPawn>(Player->GetPawn()) : nullptr;
	FVector Place;
	if (Camera && Planet && Simulation && !Simulation->GetCreatures().IsEmpty() && Planet->GetCreatureLocation(Simulation->GetCreatures()[0].Id, Place))
	{
		Camera->FocusOnLocation(Place);
	}
}

void UEvoLoadingWidget::NativeTick(const FGeometry& Geometry, float InDeltaTime)
{
	Super::NativeTick(Geometry, InDeltaTime);
	UEvoPlanetSubsystem* Planets = UEvoPlanetSubsystem::Get(this);
	UEvoJourneySubsystem* Journeys = UEvoJourneySubsystem::Get(this);
	if (Step == EStep::Idle || !Planets || !Journeys)
	{
		return;
	}
	const double Now = FPlatformTime::Seconds();
	const float Dt = FMath::Min(InDeltaTime, 0.05f), Fade = FMath::Max(UEvoUIStyle::Get().Fade, 0.05f);
	++Frames;
	Longitude += 5.f * Dt;
	Globe->SetView(Longitude, 14.f);
	const float Before = Share;
	switch (Step)
	{
	case EStep::Covering:
		SetRenderOpacity(FMath::Min(1.f, GetRenderOpacity() + Dt / Fade));
		if (GetRenderOpacity() >= 1.f) { bCovers = true; Step = EStep::Reading; Since = Now; }
		if (bReads)
		{
			Share = FMath::Max(Share, 0.75f * Planets->GetReadingShare());
		}
		break;
	case EStep::Reading:
	{
		if (!bReads)
		{
			Share = 0.9f;
			Step = EStep::Going;
			Frames = 0;
			break;
		}
		Share = FMath::Max(Share, 0.75f * Planets->GetReadingShare());
		if (Planets->GetReading() == EEvoReading::Reading) { break; }
		// The words and the picture first: a screen without them would only blink.
		UEvoFaceSubsystem* Faces = UEvoFaceSubsystem::Get(this);
		if (Faces && !Faces->IsReady(Journey.Planet, Journey.Moment) && Now - Since < 0.6) { break; }
		FText Why;
		if (!Journeys->HoldRead(Journey, Why))
		{
			Step = EStep::GivingBack;
			if (OnFailed) { OnFailed(Why); }
			break;
		}
		Step = EStep::Going;
		Share = 0.9f;
		Frames = 0;
		break;
	}
	case EStep::Going:
		// The line is drawn as it will stay while the engine changes worlds.
		if (Frames < 3) { break; }
		Step = EStep::Idle;
		Journeys->Go(Journey);
		return;
	case EStep::Arriving:
		if (Frames == 2 && Journey.ViewAltitude > 0.f)
		{
			const APlayerController* Player = GetOwningPlayer();
			if (AEvoOrbitCameraPawn* Camera = Player ? Cast<AEvoOrbitCameraPawn>(Player->GetPawn()) : nullptr)
			{
				AEvoOrbitCameraPawn::FPlace Place;
				Place.Orientation = Journey.View;
				Place.Altitude = Place.TargetAltitude = Journey.ViewAltitude;
				Camera->SetPlace(Place);
			}
		}
		if (Frames > 8 && Now - Since > Dressing)
		{
			Step = EStep::Revealing;
			bCovers = false;
			if (Journey.Planet == 0) { TurnToFirstHerd(); }
		}
		break;
	case EStep::Revealing:
	case EStep::GivingBack:
		bCovers = false;
		SetRenderOpacity(FMath::Max(0.f, GetRenderOpacity() - Dt / FMath::Max(Step == EStep::Revealing ? Reveal : Fade, 0.05f)));
		if (GetRenderOpacity() <= 0.f) { Step = EStep::Idle; RemoveFromParent(); return; }
		break;
	default: break;
	}
	Share = FMath::Max(Share, Before);
	Dress();
}
