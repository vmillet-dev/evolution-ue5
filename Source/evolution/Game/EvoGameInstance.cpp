// Evolution — game instance.

#include "Game/EvoGameInstance.h"
#include "Core/EvoOptions.h"
#include "Core/EvoProfile.h"
#include "Core/EvoSettings.h"
#include "Save/EvoPlanetSubsystem.h"
#include "Save/EvoSaveGame.h"
#include "Save/EvoSaveSubsystem.h"
#include "Simulation/EvoLevelDefinition.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Kismet/KismetInternationalizationLibrary.h"
#include "Internationalization/Internationalization.h"
#include "Internationalization/Culture.h"
#include "UI/EvoPlanetsPageWidget.h"
#include "UI/EvoUIStyle.h"
#include "Misc/App.h"
#include "Styling/StarshipCoreStyle.h"

void UEvoGameInstance::Init()
{
	Super::Init();
	for (UObject* Asset : UEvoProjectSettings::Get().LoadDefaults()) { DefaultAssets.Add(Asset); }
	UEvoOptions::Get().Start();
	// The ring belongs to the whole application: the editor keeps its own.
	if (!GIsEditor) { FStarshipCoreStyle::SetFocusBrush(new FSlateBrush(UEvoUIStyle::Get().MakeFocusRing())); }
}

void UEvoGameInstance::OpenPlanetMap()
{
	const FSoftObjectPath& MapPath = UEvoProjectSettings::Get().PlanetMap;
	if (MapPath.IsValid())
	{
		// Leaving from the pause menu: the pause of the engine does not follow into the next map.
		UGameplayStatics::SetGamePaused(this, false);
		UGameplayStatics::OpenLevel(this, FName(*MapPath.GetLongPackageName()));
	}
}

void UEvoGameInstance::StartNewGame(UEvoLevelDefinition* Level)
{
	StartGame(Level, FEvoGameSetup());
}

bool UEvoGameInstance::PrepareNew(UEvoLevelDefinition* Level, const FEvoGameSetup& Setup, const FString& ModelSlot)
{
	FEvoGameSetup Chosen = Setup;
	FEvoPlanetModel Model;
	if (!ModelSlot.IsEmpty() && !GetSubsystem<UEvoSaveSubsystem>()->LoadModel(ModelSlot, Model, &Chosen.ModelName))
	{
		// Never another planet in place of the one asked for.
		Refusal = NSLOCTEXT("EvoLoading", "ModelLost", "This model of planet can no longer be read.");
		return false;
	}
	PendingLevel = Level;
	PendingSetup = MoveTemp(Chosen);
	PendingModel = MoveTemp(Model);
	PendingSave = nullptr;
	return true;
}

bool UEvoGameInstance::StartGame(UEvoLevelDefinition* Level, const FEvoGameSetup& Setup, const FString& ModelSlot)
{
	if (!PrepareNew(Level, Setup, ModelSlot)) { return false; }
	OpenPlanetMap();
	return true;
}

bool UEvoGameInstance::ContinueGame()
{
	UEvoPlanetSubsystem* Planets = GetSubsystem<UEvoPlanetSubsystem>();
	const FEvoPlanetEntry* Last = Planets ? Planets->GetLast() : nullptr;
	return Last && ContinueFrom(Last->Id, Last->GetNewest()->Number);
}

bool UEvoGameInstance::Prepare(uint32 Planet, int32 Moment)
{
	UEvoPlanetSubsystem* Planets = GetSubsystem<UEvoPlanetSubsystem>();
	EEvoReadResult Result = EEvoReadResult::Missing;
	PendingSave = Planets ? Planets->Open(Planet, Moment, Result) : nullptr;
	Refusal = UEvoPlanetSubsystem::Describe(Result);
	PendingPlanet = Planet;
	PendingMoment = Moment;
	return PendingSave != nullptr;
}

bool UEvoGameInstance::GoToPrepared()
{
	if (!PendingSave && PendingHome == 0) { return false; }
	if (PendingSave) { PendingLevel = nullptr; }
	OpenPlanetMap();
	return true;
}

// ------------------------------------------------------------------------------------------------ Journeys

UEvoLoadingWidget* UEvoGameInstance::MakeScreen(APlayerController* Player)
{
	if (!Player || !FApp::CanEverRender()) { return nullptr; }
	UClass* Class = UEvoProjectSettings::Get().LoadingClass.LoadSynchronous();
	if (!Class) { return nullptr; }
	Screen = CreateWidget<UEvoLoadingWidget>(Player, Class);
	if (Screen) { Screen->AddToViewport(200); }
	return Screen;
}

bool UEvoGameInstance::IsTravelling() const { return Screen && Screen->IsInViewport(); }

FEvoJourney UEvoGameInstance::JourneyTo(uint32 Planet, int32 Moment) const
{
	FEvoJourney Out;
	const UEvoPlanetSubsystem* Planets = GetSubsystem<UEvoPlanetSubsystem>();
	const FEvoPlanetEntry* Entry = Planets ? Planets->Find(Planet) : nullptr;
	const FEvoMomentCard* Card = Entry ? Entry->FindMoment(Moment) : nullptr;
	Out.Planet = Planet;
	Out.Moment = Moment;
	if (Card) { Out.Place = FText::Format(NSLOCTEXT("EvoLoading", "Place", "{0}, year {1}"), UEvoPlanetsPageWidget::NameOf(*Planets, *Entry), Card->Year); }
	return Out;
}

void UEvoGameInstance::TravelTo(uint32 Planet, int32 Moment, EEvoMomentKind Keep, TFunction<void(const FText&)> Failed)
{
	Travel(Planet, Moment, Keep, false, MoveTemp(Failed));
}

void UEvoGameInstance::Travel(uint32 Planet, int32 Moment, EEvoMomentKind Keep, bool bToFirstDay, TFunction<void(const FText&)> Failed)
{
	if (IsTravelling()) { return; }
	// Known before anything starts: whoever holds the world that was read asks for it.
	KeepAs = Keep;
	bFirstDay = bToFirstDay;
	const FEvoJourney Where = JourneyTo(Planet, Moment);
	if (UEvoLoadingWidget* Way = MakeScreen(GetFirstLocalPlayerController())) { Way->Leave(Where, MoveTemp(Failed)); return; }
	// Nothing to draw on: the same steps, at once.
	EEvoReadResult Result = EEvoReadResult::Missing;
	UEvoSaveGame* Read = GetSubsystem<UEvoPlanetSubsystem>()->Open(Planet, Moment, Result);
	FText Why;
	if (Hold(Read, Result, Where, Why)) { GoToPrepared(); } else { Failed(Why); }
}

void UEvoGameInstance::TravelToFirstDay(uint32 Planet, EEvoMomentKind Keep, TFunction<void(const FText&)> Failed)
{
	const UEvoPlanetSubsystem* Planets = GetSubsystem<UEvoPlanetSubsystem>();
	const FEvoPlanetEntry* Entry = Planets ? Planets->Find(Planet) : nullptr;
	if (!Entry || !Entry->GetNewest() || IsTravelling()) { return; }
	// Its last moment knows the relief it was shaped from.
	Travel(Planet, Entry->GetNewest()->Number, Keep, true, MoveTemp(Failed));
}

void UEvoGameInstance::TravelToNew(UEvoLevelDefinition* Level, const FEvoGameSetup& Setup, const FString& ModelSlot, const FEvoJourney& Where, TFunction<void(const FText&)> Failed)
{
	if (IsTravelling()) { return; }
	if (!PrepareNew(Level, Setup, ModelSlot)) { Failed(Refusal); return; }
	if (UEvoLoadingWidget* Way = MakeScreen(GetFirstLocalPlayerController())) { Way->LeaveFor(Where, [this]() { OpenPlanetMap(); }); return; }
	OpenPlanetMap();
}

bool UEvoGameInstance::HoldRead(const FEvoJourney& Where, FText& OutWhy)
{
	EEvoReadResult Result = EEvoReadResult::Missing;
	UEvoSaveGame* Read = GetSubsystem<UEvoPlanetSubsystem>()->TakeRead(Result);
	return Hold(Read, Result, Where, OutWhy);
}

bool UEvoGameInstance::Hold(UEvoSaveGame* Read, EEvoReadResult Result, const FEvoJourney& Where, FText& OutWhy)
{
	UEvoPlanetSubsystem* Planets = GetSubsystem<UEvoPlanetSubsystem>();
	const FEvoPlanetEntry* Entry = Planets->Find(Where.Planet);
	PendingSave = Read;
	OutWhy = UEvoPlanetSubsystem::Describe(Result);
	UEvoLevelDefinition* Level = Entry && bFirstDay ? Cast<UEvoLevelDefinition>(Entry->Level.TryLoad()) : nullptr;
	// From its first day, a planet made without a model needs nothing of what was kept.
	const bool bAnyway = Level && Entry->Setup.ModelPrint == 0;
	if (!Read && !bAnyway) { return false; }
	auto Refuse = [this, Planets, &OutWhy]() { PendingSave = nullptr; OutWhy = Planets->GetRefusal(); return false; };
	const FEvoGameSetup Setup = Entry ? Entry->Setup : FEvoGameSetup();
	if (KeepAs != EEvoMomentKind::Auto && Planets->CanKeep(GetWorld()) && !Planets->KeepNow(GetWorld(), KeepAs)) { return Refuse(); }
	if (Level)
	{
		PendingLevel = Level;
		PendingSetup = Setup;
		PendingModel = Read ? Read->Simulation.StartModel : FEvoPlanetModel();
		PendingHome = Where.Planet;
		PendingSave = nullptr;
		return true;
	}
	PendingPlanet = Where.Planet;
	PendingMoment = Where.Moment;
	return true;
}

void UEvoGameInstance::Arrive(APlayerController* Player)
{
	Screen = nullptr;
	if (!Journey.IsSet()) { return; }
	const FEvoJourney From = Journey.GetValue();
	Journey.Reset();
	if (UEvoLoadingWidget* Way = MakeScreen(Player)) { Way->Arrive(From); }
}

void UEvoGameInstance::ReturnToMainMenu()
{
	const FSoftObjectPath& MapPath = UEvoProjectSettings::Get().MainMenuMap;
	if (MapPath.IsValid())
	{
		UGameplayStatics::SetGamePaused(this, false);
		UGameplayStatics::OpenLevel(this, FName(*MapPath.GetLongPackageName()));
	}
}

void UEvoGameInstance::QuitGame()
{
	UKismetSystemLibrary::QuitGame(this, GetFirstLocalPlayerController(), EQuitPreference::Quit, false);
}

void UEvoGameInstance::SetLanguage(const FString& Culture)
{
	// Written down for the player only: a test changes the language of its own game.
	UKismetInternationalizationLibrary::SetCurrentCulture(Culture, FEvoProfile::IsPlayer());
}

FString UEvoGameInstance::GetLanguage() const
{
	return FInternationalization::Get().GetCurrentCulture()->GetTwoLetterISOLanguageName();
}

UEvoSaveGame* UEvoGameInstance::ConsumePendingSave(uint32& OutPlanet, int32& OutMoment)
{
	UEvoSaveGame* Result = PendingSave;
	PendingSave = nullptr;
	OutPlanet = PendingPlanet;
	OutMoment = PendingMoment;
	return Result;
}

UEvoLevelDefinition* UEvoGameInstance::ConsumePendingLevel(FEvoGameSetup& OutSetup, FEvoPlanetModel& OutModel)
{
	UEvoLevelDefinition* Result = PendingLevel;
	PendingLevel = nullptr;
	OutSetup = PendingSetup;
	OutModel = MoveTemp(PendingModel);
	PendingSetup = FEvoGameSetup();
	PendingModel = FEvoPlanetModel();
	return Result;
}
