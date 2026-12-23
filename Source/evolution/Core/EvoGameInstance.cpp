// Evolution — game instance.

#include "Core/EvoGameInstance.h"
#include "Core/EvoSettings.h"
#include "Save/EvoPlanetSubsystem.h"
#include "Save/EvoSaveGame.h"
#include "Save/EvoSaveSubsystem.h"
#include "Objectives/EvoLevelDefinition.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Kismet/KismetInternationalizationLibrary.h"
#include "Internationalization/Internationalization.h"
#include "Internationalization/Culture.h"
#include "UI/EvoPlanetsPageWidget.h"
#include "UI/EvoUIStyle.h"
#include "Misc/App.h"

void UEvoGameInstance::Init()
{
	Super::Init();
	UIStyle = &UEvoUIStyle::Get();
	if (FParse::Param(FCommandLine::Get(), TEXT("EvoLargeText"))) { bLargeText = true; }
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

void UEvoGameInstance::StartGame(UEvoLevelDefinition* Level, const FEvoGameSetup& Setup, const FString& ModelSlot)
{
	PendingLevel = Level;
	PendingSetup = Setup;
	PendingModel = FEvoPlanetModel();
	if (!ModelSlot.IsEmpty()) { GetSubsystem<UEvoSaveSubsystem>()->LoadModel(ModelSlot, PendingModel, &PendingSetup.ModelName); }
	PendingSave = nullptr;
	OpenPlanetMap();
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
	if (IsTravelling()) { return; }
	KeepAs = Keep;
	bFirstDay = false;
	if (UEvoLoadingWidget* Way = MakeScreen(GetFirstLocalPlayerController())) { Way->Leave(JourneyTo(Planet, Moment), MoveTemp(Failed)); return; }
	// Nothing to draw on.
	UEvoPlanetSubsystem* Planets = GetSubsystem<UEvoPlanetSubsystem>();
	if (!Prepare(Planet, Moment)) { Failed(Refusal); return; }
	if (KeepAs != EEvoMomentKind::Auto && !Planets->KeepNow(GetWorld(), KeepAs)) { DropPrepared(); Failed(Planets->GetRefusal()); return; }
	GoToPrepared();
}

void UEvoGameInstance::TravelToFirstDay(uint32 Planet, EEvoMomentKind Keep, TFunction<void(const FText&)> Failed)
{
	const UEvoPlanetSubsystem* Planets = GetSubsystem<UEvoPlanetSubsystem>();
	const FEvoPlanetEntry* Entry = Planets ? Planets->Find(Planet) : nullptr;
	if (!Entry || !Entry->GetNewest() || IsTravelling()) { return; }
	// Its last moment knows the relief it was shaped from.
	TravelTo(Planet, Entry->GetNewest()->Number, Keep, MoveTemp(Failed));
	bFirstDay = true;
}

void UEvoGameInstance::TravelToNew(UEvoLevelDefinition* Level, const FEvoGameSetup& Setup, const FString& ModelSlot, const FText& Place, const FText& Sentence)
{
	if (IsTravelling()) { return; }
	FEvoJourney Where;
	Where.Place = Place;
	Where.Sentence = Sentence;
	TWeakObjectPtr<UEvoLevelDefinition> Kept = Level;
	if (UEvoLoadingWidget* Way = MakeScreen(GetFirstLocalPlayerController())) { Way->LeaveFor(Where, [this, Kept, Setup, ModelSlot]() { StartGame(Kept.Get(), Setup, ModelSlot); }); return; }
	StartGame(Level, Setup, ModelSlot);
}

bool UEvoGameInstance::HoldRead(const FEvoJourney& Where, FText& OutWhy)
{
	UEvoPlanetSubsystem* Planets = GetSubsystem<UEvoPlanetSubsystem>();
	EEvoReadResult Result = EEvoReadResult::Missing;
	const FEvoPlanetEntry* Entry = Planets->Find(Where.Planet);
	UEvoSaveGame* Read = Planets->TakeRead(Result);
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
	UKismetInternationalizationLibrary::SetCurrentCulture(Culture, true);
}

FString UEvoGameInstance::GetLanguage() const
{
	return FInternationalization::Get().GetCurrentCulture()->GetTwoLetterISOLanguageName();
}

void UEvoGameInstance::SetAutoPause(bool bEnabled)
{
	bAutoPauseOnMajorEvents = bEnabled;
	SaveConfig();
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
