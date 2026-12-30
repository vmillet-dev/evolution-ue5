// Evolution — from one world to another.

#include "UI/EvoJourneySubsystem.h"
#include "UI/EvoPlanetsPageWidget.h"
#include "UI/EvoScreensComponent.h"
#include "Core/EvoSettings.h"
#include "Save/EvoPlanetSubsystem.h"
#include "Save/EvoSaveGame.h"
#include "Save/EvoSaveSubsystem.h"
#include "Simulation/EvoLevelDefinition.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"

#define LOCTEXT_NAMESPACE "EvoLoading"

namespace EvoJourneyPrivate
{
	/** Over every other screen. */
	constexpr int32 ScreenLayer = 200;
}

UEvoJourneySubsystem* UEvoJourneySubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	const UGameInstance* Game = World ? World->GetGameInstance() : nullptr;
	return Game ? Game->GetSubsystem<UEvoJourneySubsystem>() : nullptr;
}

UEvoPlanetSubsystem* UEvoJourneySubsystem::GetPlanets() const
{
	return GetGameInstance()->GetSubsystem<UEvoPlanetSubsystem>();
}

void UEvoJourneySubsystem::OpenMap(const FSoftObjectPath& Map)
{
	if (Map.IsValid())
	{
		// Leaving from the pause menu: the pause of the engine does not follow into the next map.
		UGameplayStatics::SetGamePaused(this, false);
		UGameplayStatics::OpenLevel(this, FName(*Map.GetLongPackageName()));
	}
}

void UEvoJourneySubsystem::OpenPlanetMap()
{
	OpenMap(UEvoProjectSettings::Get().PlanetMap);
}

// ------------------------------------------------------------------------------------------------ At once

bool UEvoJourneySubsystem::PrepareNew(UEvoLevelDefinition* Level, const FEvoGameSetup& Setup, const FString& ModelSlot)
{
	FEvoGameSetup Chosen = Setup;
	FEvoPlanetModel Model;
	if (!ModelSlot.IsEmpty() && !GetGameInstance()->GetSubsystem<UEvoSaveSubsystem>()->LoadModel(ModelSlot, Model, &Chosen.ModelName))
	{
		// Never another planet in place of the one asked for.
		Refusal = LOCTEXT("ModelLost", "This model of planet can no longer be read.");
		return false;
	}
	PendingLevel = Level;
	PendingSetup = MoveTemp(Chosen);
	PendingModel = MoveTemp(Model);
	PendingSave = nullptr;
	Pending = FBaggage();
	return true;
}

bool UEvoJourneySubsystem::StartGame(UEvoLevelDefinition* Level, const FEvoGameSetup& Setup, const FString& ModelSlot)
{
	if (!PrepareNew(Level, Setup, ModelSlot))
	{
		return false;
	}
	OpenPlanetMap();
	return true;
}

bool UEvoJourneySubsystem::ContinueGame()
{
	UEvoPlanetSubsystem* Planets = GetPlanets();
	const FEvoPlanetEntry* Last = Planets->GetLast();
	if (!Last)
	{
		return false;
	}
	EEvoReadResult Result = EEvoReadResult::Missing;
	Pending = { Last->Id, Last->GetNewest()->Number, 0 };
	PendingSave = Planets->Open(Pending.Planet, Pending.Moment, Result);
	Refusal = UEvoPlanetSubsystem::Describe(Result);
	if (!PendingSave)
	{
		return false;
	}
	PendingLevel = nullptr;
	OpenPlanetMap();
	return true;
}

void UEvoJourneySubsystem::ReturnToMenu()
{
	OpenMap(UEvoProjectSettings::Get().MainMenuMap);
}

void UEvoJourneySubsystem::ReturnToChallenges()
{
	bChallenges = true;
	ReturnToMenu();
}

bool UEvoJourneySubsystem::TakeChallenges()
{
	const bool bOut = bChallenges;
	bChallenges = false;
	return bOut;
}

// ------------------------------------------------------------------------------------------------ From the game being played

void UEvoJourneySubsystem::ClosePause(const UWorld* World)
{
	if (UEvoScreensComponent* Screens = UEvoScreensComponent::Get(World))
	{
		Screens->ClosePause();
	}
}

bool UEvoJourneySubsystem::LeaveForMenu()
{
	if (!GetPlanets()->KeepNow(GetWorld(), EEvoMomentKind::Left))
	{
		return false;
	}
	ClosePause(GetWorld());
	ReturnToMenu();
	return true;
}

bool UEvoJourneySubsystem::Restart()
{
	AGameModeBase* Mode = GetWorld()->GetAuthGameMode();
	if (!Mode || !GetPlanets()->KeepNow(GetWorld(), EEvoMomentKind::BeforeRestart))
	{
		return false;
	}
	ClosePause(GetWorld());
	Mode->ResetLevel();
	return true;
}

void UEvoJourneySubsystem::GoTo(const FEvoWayBack& Way, TFunction<void(const FText&)> Failed)
{
	if (Way.Moment == FEvoWayBack::Now)
	{
		ClosePause(GetWorld());
		return;
	}
	const FEvoPlanetEntry* Current = GetPlanets()->GetCurrent();
	const bool bHere = Current && Current->Id == Way.Planet;
	const EEvoMomentKind Keep = bHere ? EEvoMomentKind::BeforeReturn : EEvoMomentKind::Left;
	if (Way.Moment != FEvoWayBack::FirstDay)
	{
		TravelTo(Way.Planet, Way.Moment, Keep, MoveTemp(Failed));
	}
	else if (!bHere)
	{
		TravelToFirstDay(Way.Planet, Keep, MoveTemp(Failed));
	}
	else if (!Restart())
	{
		Failed(GetPlanets()->GetRefusal());
	}
}

// ------------------------------------------------------------------------------------------------ Behind a screen

UEvoLoadingWidget* UEvoJourneySubsystem::MakeScreen(APlayerController* Player)
{
	UClass* Class = Player && FApp::CanEverRender() ? UEvoProjectSettings::Get().LoadingClass.LoadSynchronous() : nullptr;
	if (!Class)
	{
		return nullptr;
	}
	Screen = CreateWidget<UEvoLoadingWidget>(Player, Class);
	if (Screen)
	{
		Screen->AddToViewport(EvoJourneyPrivate::ScreenLayer);
	}
	return Screen;
}

bool UEvoJourneySubsystem::IsTravelling() const
{
	return Screen && Screen->IsInViewport();
}

bool UEvoJourneySubsystem::IsCovering() const
{
	return IsTravelling() && Screen->IsCovering();
}

FEvoJourney UEvoJourneySubsystem::Describe(uint32 Planet, int32 Moment) const
{
	FEvoJourney Out;
	const UEvoPlanetSubsystem* Planets = GetPlanets();
	const FEvoPlanetEntry* Entry = Planets->Find(Planet);
	const FEvoMomentCard* Card = Entry ? Entry->FindMoment(Moment) : nullptr;
	Out.Planet = Planet;
	Out.Moment = Moment;
	if (Card)
	{
		Out.Place = FText::Format(LOCTEXT("Place", "{0}, year {1}"), UEvoPlanetsPageWidget::NameOf(*Planets, *Entry), Card->Year);
	}
	return Out;
}

void UEvoJourneySubsystem::TravelTo(uint32 Planet, int32 Moment, EEvoMomentKind Keep, TFunction<void(const FText&)> Failed)
{
	Travel(Planet, Moment, Keep, false, MoveTemp(Failed));
}

void UEvoJourneySubsystem::TravelToFirstDay(uint32 Planet, EEvoMomentKind Keep, TFunction<void(const FText&)> Failed)
{
	const FEvoPlanetEntry* Entry = GetPlanets()->Find(Planet);
	if (Entry && Entry->GetNewest())
	{
		// Its last moment knows the relief it was shaped from.
		Travel(Planet, Entry->GetNewest()->Number, Keep, true, MoveTemp(Failed));
	}
}

void UEvoJourneySubsystem::Travel(uint32 Planet, int32 Moment, EEvoMomentKind Keep, bool bToFirstDay, TFunction<void(const FText&)> Failed)
{
	if (IsTravelling())
	{
		return;
	}
	// Known before anything starts: whoever holds the world that was read asks for it.
	KeepAs = Keep;
	bFirstDay = bToFirstDay;
	const FEvoJourney Where = Describe(Planet, Moment);
	if (UEvoLoadingWidget* Way = MakeScreen(GetGameInstance()->GetFirstLocalPlayerController()))
	{
		Way->Leave(Where, MoveTemp(Failed));
		return;
	}
	// Nothing to draw on: the same steps, at once.
	EEvoReadResult Result = EEvoReadResult::Missing;
	UEvoSaveGame* Read = GetPlanets()->Open(Planet, Moment, Result);
	FText Why;
	if (Hold(Read, Result, Where, Why))
	{
		OpenPlanetMap();
	}
	else
	{
		Failed(Why);
	}
}

void UEvoJourneySubsystem::TravelToNew(UEvoLevelDefinition* Level, const FEvoGameSetup& Setup, const FString& ModelSlot, const FEvoJourney& Where, TFunction<void(const FText&)> Failed)
{
	if (IsTravelling())
	{
		return;
	}
	if (!PrepareNew(Level, Setup, ModelSlot))
	{
		Failed(Refusal);
		return;
	}
	if (UEvoLoadingWidget* Way = MakeScreen(GetGameInstance()->GetFirstLocalPlayerController()))
	{
		Way->LeaveFor(Where);
		return;
	}
	OpenPlanetMap();
}

bool UEvoJourneySubsystem::HoldRead(const FEvoJourney& Where, FText& OutWhy)
{
	EEvoReadResult Result = EEvoReadResult::Missing;
	UEvoSaveGame* Read = GetPlanets()->TakeRead(Result);
	return Hold(Read, Result, Where, OutWhy);
}

bool UEvoJourneySubsystem::Hold(UEvoSaveGame* Read, EEvoReadResult Result, const FEvoJourney& Where, FText& OutWhy)
{
	UEvoPlanetSubsystem* Planets = GetPlanets();
	const FEvoPlanetEntry* Entry = Planets->Find(Where.Planet);
	// Held at once: what follows may collect the garbage.
	PendingSave = Read;
	// From its first day, a planet made without a model needs nothing of what was kept.
	UEvoLevelDefinition* FirstLevel = Entry && bFirstDay ? Cast<UEvoLevelDefinition>(Entry->Level.TryLoad()) : nullptr;
	const bool bNeedsNothing = FirstLevel && Entry->Setup.ModelPrint == 0;
	if (!Read && !bNeedsNothing)
	{
		OutWhy = UEvoPlanetSubsystem::Describe(Result);
		return false;
	}
	// Keeping the present world may move the entries: what is needed of this one is read before.
	const FEvoGameSetup Setup = Entry ? Entry->Setup : FEvoGameSetup();
	if (KeepAs != EEvoMomentKind::Auto && Planets->CanKeep(GetWorld()) && !Planets->KeepNow(GetWorld(), KeepAs))
	{
		PendingSave = nullptr;
		OutWhy = Planets->GetRefusal();
		return false;
	}
	if (FirstLevel)
	{
		PendingLevel = FirstLevel;
		PendingSetup = Setup;
		PendingModel = Read ? Read->Simulation.StartModel : FEvoPlanetModel();
		PendingSave = nullptr;
		Pending = { 0, 0, Where.Planet };
		return true;
	}
	PendingLevel = nullptr;
	Pending = { Where.Planet, Where.Moment, 0 };
	return true;
}

void UEvoJourneySubsystem::Go(const FEvoJourney& Where)
{
	Journey = Where;
	OpenPlanetMap();
}

void UEvoJourneySubsystem::Arrive(APlayerController* Player)
{
	Screen = nullptr;
	if (!Journey.IsSet())
	{
		return;
	}
	const FEvoJourney From = Journey.GetValue();
	Journey.Reset();
	if (UEvoLoadingWidget* Way = MakeScreen(Player))
	{
		Way->Arrive(From);
	}
}

// ------------------------------------------------------------------------------------------------ For the game mode

UEvoSaveGame* UEvoJourneySubsystem::TakeSave(uint32& OutPlanet, int32& OutMoment)
{
	UEvoSaveGame* Out = PendingSave;
	PendingSave = nullptr;
	OutPlanet = Pending.Planet;
	OutMoment = Pending.Moment;
	return Out;
}

UEvoLevelDefinition* UEvoJourneySubsystem::TakeLevel(FEvoGameSetup& OutSetup, FEvoPlanetModel& OutModel)
{
	UEvoLevelDefinition* Out = PendingLevel;
	PendingLevel = nullptr;
	OutSetup = PendingSetup;
	OutModel = MoveTemp(PendingModel);
	PendingSetup = FEvoGameSetup();
	PendingModel = FEvoPlanetModel();
	return Out;
}

uint32 UEvoJourneySubsystem::TakeHome()
{
	const uint32 Out = Pending.Home;
	Pending.Home = 0;
	return Out;
}

#undef LOCTEXT_NAMESPACE
