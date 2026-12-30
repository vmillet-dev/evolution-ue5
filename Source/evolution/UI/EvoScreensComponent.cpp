// Evolution — the screens of a game.

#include "UI/EvoScreensComponent.h"
#include "UI/EvoHUDWidget.h"
#include "UI/EvoPauseMenuWidget.h"
#include "Core/EvoOptions.h"
#include "Narrative/EvoJournalSubsystem.h"
#include "Planet/EvoOrbitCameraPawn.h"
#include "Planet/EvoPhotoSubsystem.h"
#include "Planet/EvoSelectionComponent.h"
#include "Powers/EvoToolComponent.h"
#include "Save/EvoPlanetSubsystem.h"
#include "Simulation/EvoLevelDefinition.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

namespace EvoScreensPrivate
{
	/** Order on the screen: the pause over the interface, the journeys over both (UEvoJourneySubsystem). */
	constexpr int32 HudLayer = 0;
	constexpr int32 PauseLayer = 10;
}

UEvoScreensComponent* UEvoScreensComponent::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	const APlayerController* Player = World ? World->GetFirstPlayerController() : nullptr;
	return Player ? Player->FindComponentByClass<UEvoScreensComponent>() : nullptr;
}

void UEvoScreensComponent::Open(TSubclassOf<UEvoHUDWidget> HUDClass, TSubclassOf<UEvoPauseMenuWidget> InPauseClass)
{
	PauseClass = InPauseClass;
	HUD = HUDClass ? CreateWidget<UEvoHUDWidget>(GetOwner<APlayerController>(), HUDClass) : nullptr;
	if (HUD)
	{
		HUD->AddToViewport(EvoScreensPrivate::HudLayer);
	}
	if (UEvoJournalSubsystem* Journal = UEvoJournalSubsystem::Get(this))
	{
		Journal->OnEntryAdded.AddUniqueDynamic(this, &ThisClass::HandleJournalEntry);
	}
}

bool UEvoScreensComponent::BlocksMouse() const
{
	return IsPaused() || (HUD && HUD->BlocksPlanetInput());
}

bool UEvoScreensComponent::CoversWorld() const
{
	return IsPaused() || (HUD && HUD->IsPageOpen());
}

void UEvoScreensComponent::HandleJournalEntry(const FEvoJournalEntry& Entry)
{
	const UEvoSimulation* Simulation = UEvoSimulation::Get(this);
	const bool bBackground = Simulation && Simulation->GetLevel() && Simulation->GetLevel()->bIsBackgroundLevel;
	if (bBackground || !Entry.bMajor)
	{
		return;
	}
	FEvoEvent Event;
	if (Simulation && Simulation->GetEvent(Entry.EventId, Event) && Event.Type == EEvoEventType::Speciation)
	{
		// The scene, then the meeting: the page takes the camera there, slows time down and stops it if it must.
		if (UEvoSelectionComponent* Selection = UEvoSelectionComponent::Get(this))
		{
			Selection->SetInspectedSpecies(Entry.SpeciesId);
		}
		if (HUD)
		{
			HUD->ShowBirth(Entry.SpeciesId, Entry.Cell);
		}
		return;
	}
	if (UEvoSimulationSubsystem* Clock = UEvoOptions::Values().bStopTime ? UEvoSimulationSubsystem::Get(this) : nullptr)
	{
		Clock->SetTimeSpeed(EEvoTimeSpeed::Paused);
	}
}

// ------------------------------------------------------------------------------------------------ Pause

bool UEvoScreensComponent::IsPaused() const
{
	return Pause && Pause->IsInViewport();
}

void UEvoScreensComponent::TogglePause()
{
	if (IsPaused())
	{
		ClosePause();
	}
	else
	{
		OpenPause(EEvoPauseQuestion::None);
	}
}

void UEvoScreensComponent::OpenPause(EEvoPauseQuestion Question)
{
	if (!Pause && PauseClass)
	{
		Pause = CreateWidget<UEvoPauseMenuWidget>(GetOwner<APlayerController>(), PauseClass);
	}
	if (!Pause)
	{
		return;
	}
	// A stroke in progress ends here. Then the pause of the engine stops everything at once: simulation, animals, water, clouds, particles,
	// camera and sound. Only the Cancel action still answers (UInputAction::bTriggerWhenPaused). The speed of the planet is left as it is.
	if (UEvoToolComponent* Tools = UEvoToolComponent::Get(this))
	{
		Tools->Release();
	}
	if (!Pause->IsInViewport())
	{
		Pause->AddToViewport(EvoScreensPrivate::PauseLayer);
	}
	Pause->Open(Question);
	if (HUD)
	{
		HUD->SetVisibility(ESlateVisibility::Hidden);
	}
	UGameplayStatics::SetGamePaused(this, true);

	// The world as it is seen now, before it loses its colours: whoever comes back to this moment finds it again on the way.
	UEvoPhotoSubsystem* Photos = UEvoPhotoSubsystem::Get(this);
	const TWeakObjectPtr<UEvoScreensComponent> Self = this;
	const bool bAsked = Photos && Photos->TakeNow([Self](int32 Width, int32 Height, const TArray<FColor>& Pixels)
	{
		if (!Self.IsValid())
		{
			return;
		}
		if (UEvoPlanetSubsystem* Planets = UEvoPlanetSubsystem::Get(Self.Get()))
		{
			Planets->SetPicture(Self.Get(), Width, Height, Pixels);
		}
		Self->ShowColours(false);
	});
	if (!bAsked)
	{
		ShowColours(false);
	}
}

void UEvoScreensComponent::OpenPlanets(uint32 Planet)
{
	OpenPause(EEvoPauseQuestion::None);
	if (Pause)
	{
		Pause->ShowPlanets(Planet);
	}
}

void UEvoScreensComponent::GoBackInPause()
{
	if (Pause && !Pause->GoBack())
	{
		ClosePause();
	}
}

void UEvoScreensComponent::ShowColours(bool bShown)
{
	APlayerController* Player = GetOwner<APlayerController>();
	if (!IsPaused() || !Player)
	{
		return;
	}
	if (AEvoOrbitCameraPawn* Camera = Cast<AEvoOrbitCameraPawn>(Player->GetPawn()))
	{
		Camera->SetFrozenLook(!bShown);
	}
	// The camera is no longer read once the engine is paused: once more, for its colours.
	if (Player->PlayerCameraManager)
	{
		Player->PlayerCameraManager->UpdateCamera(0.f);
	}
}

void UEvoScreensComponent::ClosePause()
{
	if (Pause)
	{
		Pause->RemoveFromParent();
		UEvoScreenWidget::FreeFocus();
	}
	if (HUD)
	{
		HUD->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	}
	const APlayerController* Player = GetOwner<APlayerController>();
	if (AEvoOrbitCameraPawn* Camera = Player ? Cast<AEvoOrbitCameraPawn>(Player->GetPawn()) : nullptr)
	{
		Camera->SetFrozenLook(false);
	}
	UGameplayStatics::SetGamePaused(this, false);
}

// ------------------------------------------------------------------------------------------------ Answers

void UEvoScreensComponent::Say(const FText& Text, float Seconds)
{
	Said = Text;
	SaidUntil = GetWorld()->GetTimeSeconds() + Seconds;
}

FText UEvoScreensComponent::GetSaid() const
{
	return GetWorld()->GetTimeSeconds() < SaidUntil ? Said : FText::GetEmpty();
}
