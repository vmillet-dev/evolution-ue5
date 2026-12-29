// Evolution — a new planet, before its first day.

#include "UI/EvoNewWorldPageWidget.h"
#include "UI/EvoFigure.h"
#include "UI/EvoGameTell.h"
#include "UI/EvoGlobeDisc.h"
#include "UI/EvoIdButton.h"
#include "UI/EvoNames.h"
#include "UI/EvoPlaceReading.h"
#include "UI/EvoTell.h"
#include "UI/EvoTrack.h"
#include "UI/EvoUIStyle.h"
#include "Core/EvoGameInstance.h"
#include "Core/EvoGameMode.h"
#include "Core/EvoOptions.h"
#include "Core/EvoOrbitCameraPawn.h"
#include "Core/EvoPhotoSubsystem.h"
#include "Core/EvoSettings.h"
#include "Creatures/EvoPortraitSubsystem.h"
#include "Creatures/EvoSpeciesArchetype.h"
#include "Ecology/EvoFoodResource.h"
#include "Objectives/EvoLevelDefinition.h"
#include "Planet/EvoGlobePainter.h"
#include "Planet/EvoPlanet.h"
#include "Planet/EvoPlanetPreview.h"
#include "Save/EvoSaveSubsystem.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/EditableTextBox.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformApplicationMisc.h"

#define LOCTEXT_NAMESPACE "EvoNewWorld"

namespace EvoNewWorld
{
	/** Between two changes of the planet while a slider moves, and how long the hand rests before the first animals look at it (seconds). */
	constexpr double Every = 0.03, Rest = 0.15;
	constexpr float TileWidth = 206.f;
	/** Positions are kept in hundredths: what is written in a code gives the same planet, to the last bit. */
	static float Notch(float Value) { return FMath::RoundToFloat(FMath::Clamp(Value, 0.f, 1.f) * 100.f) / 100.f; }
}

void UEvoNewWorldPageWidget::NativeConstruct()
{
	for (int32 I = 0; I < MaxTiles; ++I) { if (auto* One = Named<UEvoIdButton>(TEXT("Tile"), I)) { One->Id = I; One->OnPicked.AddUniqueDynamic(this, &ThisClass::HandleTile); } }
	TilesBack->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleTilesBack);
	TilesNext->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleTilesNext);
	WaterTrack->OnMoved.AddUniqueDynamic(this, &ThisClass::HandleWater);
	WarmthTrack->OnMoved.AddUniqueDynamic(this, &ThisClass::HandleWarmth);
	ReliefTrack->OnMoved.AddUniqueDynamic(this, &ThisClass::HandleRelief);
	RandomButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleRandom);
	ShareButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleShare);
	CopyButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleCopy);
	CodeBox->OnTextCommitted.AddUniqueDynamic(this, &ThisClass::HandleCode);
	LifeBack->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleLife);
	LifeNext->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleLife);
	FreeButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleFree);
	DeleteButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleDelete);
	StartButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleStart);
	const FVector2f Stops[] = { FVector2f(0.f, 0.82f), FVector2f(0.45f, 0.5f), FVector2f(1.f, 0.f) };
	if (!ShadeTexture) { ShadeTexture = MakeFade(UEvoUIStyle::Get().Night, Stops); }
	FSlateBrush Brush = Shade->GetBrush();
	Brush.SetResourceObject(ShadeTexture);
	Shade->SetBrush(Brush);
	if (!GlowTexture) { GlowTexture = MakeGlow(UEvoUIStyle::Get().Glacier, 0.95f, 0.f); }
	Brush = Glow->GetBrush();
	Brush.SetResourceObject(GlowTexture);
	Glow->SetBrush(Brush);
	Super::NativeConstruct();
}

// ------------------------------------------------------------------------------------------------ What can be chosen

void UEvoNewWorldPageWidget::Gather()
{
	Choices.Reset();
	Level = UEvoProjectSettings::Get().DefaultLevel.LoadSynchronous();
	const UEvoSaveSubsystem* Saves = GetGameInstance()->GetSubsystem<UEvoSaveSubsystem>();
	if (!Level || !Saves) { return; }
	for (const FEvoStartWorld& World : Level->Starts) { Choices.Add({ World.Id, FEvoModelInfo(), World.Name, World.Brief }); }
	if (Level->Starts.IsEmpty()) { Choices.Add({ NAME_None, FEvoModelInfo(), Level->Title, FText::GetEmpty() }); }
	for (const FEvoModelInfo& One : Saves->ListModels()) { Choices.Add({ One.World, One, LOCTEXT("YourModel", "Your model"), FText::FromString(One.Name) }); }
	for (const FEvoWorldChoice& One : Choices) { if (!Maps.Contains(One.GetKey())) { ToPaint.AddUnique(One.GetKey()); } }
}

const FEvoPlanetGenParams& UEvoNewWorldPageWidget::GetParams() const
{
	const FEvoWorldChoice* One = GetChosen();
	const FEvoStartWorld* World = One && Level ? Level->FindStart(One->World) : nullptr;
	static const FEvoPlanetGenParams None;
	return World ? World->Planet : Level ? Level->Planet : None;
}

void UEvoNewWorldPageWidget::OnOpened()
{
	bLeaving = bShare = bAskDelete = bTurning = bBegin = false;
	bLife = true;
	bFree = false;
	Said = Refusal = FText::GetEmpty();
	FirstTile = 0;
	Longitude = 0.f;
	Latitude = 14.f;
	SetShown(SkyPart, !bRealPlanet);
	States.Reset();
	for (const FString& Key : Changed) { Maps.Remove(Key); }
	Changed.Reset();
	Gather();
	Pick(0);
}

void UEvoNewWorldPageWidget::OnClosed()
{
	bDirty = bTurning = bBegin = false;
	if (AEvoMenuGameMode* Mode = GetWorld()->GetAuthGameMode<AEvoMenuGameMode>()) { Mode->ShowLeft(); }
}

bool UEvoNewWorldPageWidget::GoBack()
{
	if (!bAskDelete && !bShare) { return bLeaving; }
	if (bAskDelete) { bAskDelete = false; } else { bShare = false; }
	RefreshNow();
	return true;
}

void UEvoNewWorldPageWidget::Pick(int32 Index)
{
	if (!Choices.IsValidIndex(Index)) { return; }
	Chosen = Index;
	const FEvoWorldChoice& One = Choices[Index];
	Model = FEvoPlanetModel();
	if (One.IsModel()) { GetGameInstance()->GetSubsystem<UEvoSaveSubsystem>()->LoadModel(One.Model.Slot, Model); }
	const FState* Was = States.Find(One.GetKey());
	Seed = Was ? Was->Seed : One.IsModel() ? One.Model.Seed : Level->Seed;
	Sliders = Was ? Was->Sliders : FEvoPlanetSliders::Read(GetParams());
	bAskDelete = false;
	Said = Refusal = FText::GetEmpty();
	const int32 Shown = GetNumShown();
	FirstTile = FMath::Clamp(FirstTile, FMath::Max(0, Index - Shown + 1), Index);
	Touch();
}

bool UEvoNewWorldPageWidget::Choose(const FString& Key)
{
	const int32 Index = Choices.IndexOfByPredicate([&Key](const FEvoWorldChoice& C) { return C.GetKey().Contains(Key); });
	if (Index == INDEX_NONE) { return false; }
	Pick(Index);
	return true;
}

void UEvoNewWorldPageWidget::Touch()
{
	if (const FEvoWorldChoice* One = GetChosen()) { States.Add(One->GetKey(), { Seed, Sliders }); }
	bDirty = true;
	bLifeRead = bBegin = false;
	ChangedAt = FPlatformTime::Seconds();
	RefreshNow();
}

void UEvoNewWorldPageWidget::Move(float Water, float Warmth, float Relief)
{
	const FEvoWorldChoice* One = GetChosen();
	if (!One || One->IsModel()) { return; }
	// Put back where it stood, a slider gives the world its own numbers again.
	const FEvoPlanetSliders Own = FEvoPlanetSliders::Read(GetParams());
	auto Put = [](float& Slider, float To, float Before) { if (To >= 0.f) { Slider = FMath::Abs(To - Before) < 0.012f ? Before : EvoNewWorld::Notch(To); } };
	Put(Sliders.Water, Water, Own.Water);
	Put(Sliders.Warmth, Warmth, Own.Warmth);
	Put(Sliders.Relief, Relief, Own.Relief);
	Said = FText::GetEmpty();
	Touch();
}

void UEvoNewWorldPageWidget::SetSeed(int32 InSeed)
{
	if (!GetChosen() || GetChosen()->IsModel() || InSeed <= 0) { return; }
	Seed = InSeed;
	Touch();
}

void UEvoNewWorldPageWidget::SetLife(bool bInLife) { bLife = bInLife; RefreshNow(); }
void UEvoNewWorldPageWidget::SetFree(bool bInFree) { bFree = bInFree; RefreshNow(); }

bool UEvoNewWorldPageWidget::HasLand() const { return LandCells != 0; }

FEvoGameSetup UEvoNewWorldPageWidget::GetSetup() const
{
	FEvoGameSetup Out;
	const FEvoWorldChoice* One = GetChosen();
	if (!One) { return Out; }
	Out.Seed = Seed;
	Out.World = One->World;
	Out.bWithLife = bLife && HasLand();
	Out.bFreeEvolution = bFree;
	if (!One->IsModel())
	{
		Out.bOwnPlanet = Sliders.Apply(GetParams(), Out.Planet);
		if (!Out.bOwnPlanet) { Out.Planet = FEvoPlanetGenParams(); }
	}
	return Out;
}

FString UEvoNewWorldPageWidget::GetCode() const
{
	const FEvoWorldChoice* One = GetChosen();
	if (!One || One->IsModel()) { return FString(); }
	FString Out = FString::Printf(TEXT("%s-%d"), *One->World.ToString(), Seed), Moved;
	const FEvoPlanetSliders Own = FEvoPlanetSliders::Read(GetParams());
	auto Add = [&Moved](TCHAR Letter, float Slider, float Before) { if (FMath::Abs(Slider - Before) > 1e-4f) { Moved += FString::Printf(TEXT("%c%d"), Letter, FMath::RoundToInt32(Slider * 100.f)); } };
	Add(TEXT('w'), Sliders.Water, Own.Water);
	Add(TEXT('h'), Sliders.Warmth, Own.Warmth);
	Add(TEXT('r'), Sliders.Relief, Own.Relief);
	return Moved.IsEmpty() ? Out : Out + TEXT("-") + Moved;
}

bool UEvoNewWorldPageWidget::ReadCode(const FString& Code)
{
	TArray<FString> Parts;
	Code.TrimStartAndEnd().ParseIntoArray(Parts, TEXT("-"));
	for (FString& Part : Parts) { Part.TrimStartAndEndInline(); }
	auto IsNumber = [](const FString& Text) { return Text.Len() > 0 && Text.Len() < 10 && !Text.GetCharArray().ContainsByPredicate([](TCHAR C) { return C != 0 && !FChar::IsDigit(C); }); };
	if (Parts.Num() == 1 && IsNumber(Parts[0]) && FCString::Atoi(*Parts[0]) > 0 && GetChosen() && !GetChosen()->IsModel()) { SetSeed(FCString::Atoi(*Parts[0])); return true; }
	const int32 World = Parts.IsEmpty() ? INDEX_NONE : Choices.IndexOfByPredicate([&Parts](const FEvoWorldChoice& C) { return !C.IsModel() && C.World.ToString().Equals(Parts[0], ESearchCase::IgnoreCase); });
	if (World == INDEX_NONE || Parts.Num() < 2 || Parts.Num() > 3 || !IsNumber(Parts[1]) || FCString::Atoi(*Parts[1]) <= 0) { return false; }
	float Moved[3] = { -1.f, -1.f, -1.f };
	if (Parts.IsValidIndex(2))
	{
		// "w57r40": a letter, then its position in hundredths.
		const FString Text = Parts[2].ToLower();
		for (int32 I = 0; I < Text.Len();)
		{
			const int32 Which = Text[I] == TEXT('w') ? 0 : Text[I] == TEXT('h') ? 1 : Text[I] == TEXT('r') ? 2 : INDEX_NONE;
			FString Digits;
			for (++I; I < Text.Len() && FChar::IsDigit(Text[I]); ++I) { Digits += Text[I]; }
			if (Which == INDEX_NONE || Digits.IsEmpty() || Digits.Len() > 3 || FCString::Atoi(*Digits) > 100) { return false; }
			Moved[Which] = FCString::Atoi(*Digits) / 100.f;
		}
	}
	Pick(World);
	Seed = FCString::Atoi(*Parts[1]);
	Sliders = FEvoPlanetSliders::Read(GetParams());
	Move(Moved[0], Moved[1], Moved[2]);
	return true;
}

// ------------------------------------------------------------------------------------------------ The planet itself

void UEvoNewWorldPageWidget::ShowPlanet()
{
	const FEvoWorldChoice* One = GetChosen();
	AEvoMenuGameMode* Mode = GetWorld()->GetAuthGameMode<AEvoMenuGameMode>();
	bDirty = false;
	ShownAt = FPlatformTime::Seconds();
	if (!One || !Mode) { return; }
	if (bRealPlanet)
	{
		ShapeMs = Mode->ShowMade(Level, GetSetup(), Model);
		++Shaped;
		CountLand();
	}
	else
	{
		// Shaped at the next frame if the painter is free, then painted elsewhere: the last one asked for wins.
		if (!Preview) { Preview = NewObject<UEvoPlanetPreview>(this); }
		Preview->Ask(Level, GetSetup(), &Model);
	}
	// The small one follows it.
	ToPaint.Remove(One->GetKey());
	ToPaint.Insert(One->GetKey(), 0);
}

const UEvoSimulationSubsystem* UEvoNewWorldPageWidget::GetShown() const { return bRealPlanet ? GetSimulation() : Preview ? Preview->GetShown() : nullptr; }

void UEvoNewWorldPageWidget::CountLand()
{
	LandCells = 0;
	if (const UEvoSimulationSubsystem* World = GetShown()) { for (const float Altitude : World->GetAltitudes()) { LandCells += Altitude > 0.f; } }
	RefreshNow();
}

void UEvoNewWorldPageWidget::SetReal(bool bReal)
{
	if (bReal == bRealPlanet) { return; }
	bRealPlanet = bReal;
	SetShown(SkyPart, !bRealPlanet);
	if (AEvoMenuGameMode* Mode = bReal ? nullptr : GetWorld()->GetAuthGameMode<AEvoMenuGameMode>()) { Mode->ShowLeft(); }
	Touch();
}

void UEvoNewWorldPageWidget::PaintTiles()
{
	const UEvoSimulationSubsystem* World = GetSimulation();
	TActorIterator<AEvoPlanet> Planet(GetWorld());
	if (!World || !Planet) { return; }
	if (!Painter) { Painter = NewObject<UEvoPlanetPreview>(this); Painter->SetSmall(); }
	if (Painter->Update(*Planet) && !Painting.IsEmpty())
	{
		Maps.Add(Painting, Painter->GetMap());
		Painting.Reset();
		RefreshNow();
	}
	if (!Painting.IsEmpty() || ToPaint.IsEmpty()) { return; }
	Painting = ToPaint[0];
	ToPaint.RemoveAt(0);
	const FEvoWorldChoice* One = Choices.FindByPredicate([this](const FEvoWorldChoice& C) { return C.GetKey() == Painting; });
	if (!One) { Painting.Reset(); return; }
	Painter->UseMap(Maps.FindRef(Painting));
	if (One == GetChosen()) { Changed.Add(Painting); Painter->Ask(Level, GetSetup(), &Model); return; }
	FEvoGameSetup Setup;
	Setup.World = One->World;
	Setup.Seed = One->IsModel() ? One->Model.Seed : Level->Seed;
	if (const FState* Was = One->IsModel() ? nullptr : States.Find(Painting))
	{
		// Left before its small one was painted.
		const FEvoStartWorld* Start = Level->FindStart(One->World);
		Setup.Seed = Was->Seed;
		Setup.bOwnPlanet = Was->Sliders.Apply(Start ? Start->Planet : Level->Planet, Setup.Planet);
	}
	FEvoPlanetModel Shape;
	if (One->IsModel()) { GetGameInstance()->GetSubsystem<UEvoSaveSubsystem>()->LoadModel(One->Model.Slot, Shape); }
	Painter->Ask(Level, Setup, &Shape);
}

void UEvoNewWorldPageWidget::ReadLife()
{
	const UEvoSimulationSubsystem* World = GetShown();
	bLifeRead = true;
	GoodShare = -1.f;
	Likes = Fears = FText::GetEmpty();
	if (!World || !Level || Level->InitialSpecies.IsEmpty() || LandCells <= 0) { return; }
	const FEvoSpeciesSpawn& First = Level->InitialSpecies[0];
	FEvoCreature One;
	One.Archetype = uint8(FMath::Max(0, World->FindArchetype(First.Archetype)));
	One.Genome = First.Genome;
	One.Phenotype = World->ComputePhenotype(First.Genome, One.Archetype);
	One.Diet = First.Archetype ? First.Archetype->Diet : EEvoDiet::Herbivore;
	// What feeds them here: what is within their reach, and what they get out of it. Where they would find what they need, and on which side the others fail.
	TArray<float> Values, Meals;
	for (int32 F = 0; F < World->GetNumFoods(); ++F) { Values.Add(World->GetFoodValue(One.Phenotype, One.Archetype, F)); }
	Meals.SetNumZeroed(Values.Num());
	const int32 Heat = World->FindFactor(TEXT("Temperature"));
	int32 Good = 0, Cold = 0, Hot = 0;
	const TConstArrayView<float> Altitudes = World->GetAltitudes();
	for (int32 Cell = 0; Cell < Altitudes.Num(); ++Cell)
	{
		if (Altitudes[Cell] <= 0.f) { continue; }
		Good += EvoPlace::CouldLive(*World, One, Cell);
		for (int32 F = 0; F < Meals.Num(); ++F)
		{
			const UEvoFoodResource* Food = World->GetFood(F);
			if (Food && Values[F] > 0.f && World->CanOccupy(One, Cell, uint8(Food->Layer))) { Meals[F] += Values[F] * World->GetFoodAmount(F, Cell); }
		}
		if (Heat == INDEX_NONE) { continue; }
		const float Degrees = World->GetCellInfo(Cell).Temperature;
		Cold += Degrees < One.Phenotype.Tolerance[Heat].Low;
		Hot += Degrees > One.Phenotype.Tolerance[Heat].High;
	}
	GoodShare = float(Good) / LandCells;
	int32 Best = 0;
	for (int32 F = 1; F < Meals.Num(); ++F) { if (Meals[F] > Meals[Best]) { Best = F; } }
	if (Meals.IsValidIndex(Best) && Meals[Best] > 0.f) { Likes = FText::Format(LOCTEXT("Eats", "eat {0}"), EvoTell::Some(*World->GetFood(Best))); }
	Fears = Hot > Cold ? LOCTEXT("FearHeat", "fear the heat") : LOCTEXT("FearCold", "fear the frost");
}

bool UEvoNewWorldPageWidget::IsShaped() const { return !bDirty && (bRealPlanet || (Preview && Preview->IsShaped() && Preview->GetNumShaped() == Shaped)); }

bool UEvoNewWorldPageWidget::IsSettled() const { return !bDirty && bLifeRead && ToPaint.IsEmpty() && Painting.IsEmpty() && (bRealPlanet || (Preview && Preview->IsSettled())); }

void UEvoNewWorldPageWidget::NativeTick(const FGeometry& Geometry, float InDeltaTime)
{
	Super::NativeTick(Geometry, InDeltaTime);
	if (!IsOpen()) { return; }
	const double Now = FPlatformTime::Seconds();
	const float Dt = FMath::Min(InDeltaTime, 0.05f);
	// Under a slider that moves, as often as the machine can: a change waits for what the last one cost.
	if (bDirty && !bLeaving && Now - ShownAt > FMath::Max(EvoNewWorld::Every, 0.004 * ShapeMs)) { ShowPlanet(); }
	if (!bRealPlanet && Preview)
	{
		TActorIterator<AEvoPlanet> Like(GetWorld());
		const bool bNew = Preview->Update(Like ? *Like : nullptr);
		if (bNew) { Globe->SetMap(Preview->GetMap()); }
		if (Preview->GetNumShaped() != Shaped) { Shaped = Preview->GetNumShaped(); ShapeMs = Preview->GetShapeMs(); CountLand(); }
		// It turns by itself, unless a hand has just turned it.
		if (!bTurning && Now - TurnedAt > 3. && !UEvoOptions::Values().bCalm) { Longitude += 1.8f * Dt; }
		Globe->SetView(Longitude, Latitude);
	}
	if (!bLifeRead && Now - ChangedAt > EvoNewWorld::Rest && IsShaped()) { ReadLife(); RefreshNow(); }
	if (bBegin && IsShaped()) { HandleStart(); }
	if (!LifeFigure->IsShown() && Now - AskedAt > 0.1) { AskedAt = Now; ShowFigure(); }
	PaintTiles();
	if (!bLeaving) { return; }
	// The panes leave, the planet stays: it is the one the game opens on.
	SetRenderOpacity(FMath::Max(0.f, GetRenderOpacity() - Dt / 0.25f));
}

// ------------------------------------------------------------------------------------------------ Gestures

int32 UEvoNewWorldPageWidget::GetNumShown() const
{
	const float Wide = float(GetCachedGeometry().GetLocalSize().X);
	if (Wide <= 0.f) { return MaxTiles; }
	// Beside the button that begins; the arrow, when it is needed, takes its room too.
	auto Fit = [Wide](float Arrow) { return FMath::Clamp(FMath::FloorToInt32((Wide - 48.f - 283.f - 48.f - 16.f - Arrow) / EvoNewWorld::TileWidth), 1, int32(MaxTiles)); };
	return Choices.Num() <= Fit(0.f) ? Fit(0.f) : Fit(40.f);
}

void UEvoNewWorldPageWidget::ScrollTiles(int32 By)
{
	const int32 Shown = GetNumShown();
	FirstTile = FMath::Clamp(FirstTile + By * FMath::Max(1, Shown - 1), 0, FMath::Max(0, Choices.Num() - Shown));
	RefreshNow();
}

void UEvoNewWorldPageWidget::HandleTile(int32 Index) { if (!bLeaving) { Pick(FirstTile + Index); } }

void UEvoNewWorldPageWidget::HandleRandom() { Said = FText::GetEmpty(); SetSeed(FMath::RandRange(1, 99999)); }

void UEvoNewWorldPageWidget::HandleShare() { bShare = !bShare; Said = FText::GetEmpty(); RefreshNow(); }

void UEvoNewWorldPageWidget::HandleCopy()
{
	const FString Code = GetCode();
	FPlatformApplicationMisc::ClipboardCopy(*Code);
	Said = LOCTEXT("Copied", "Copied. Whoever types it here gets this very planet.");
	RefreshNow();
}

void UEvoNewWorldPageWidget::HandleCode(const FText& Text, ETextCommit::Type Method)
{
	if (Method == ETextCommit::OnCleared || Text.ToString() == GetCode()) { RefreshNow(); return; }
	const bool bRead = ReadCode(Text.ToString());
	Said = bRead ? FText::GetEmpty() : LOCTEXT("BadCode", "No planet answers to that. A number, or what the game wrote.");
	RefreshNow();
	SetKeyboardFocus();
}

void UEvoNewWorldPageWidget::HandleLife() { SetLife(!bLife); }
void UEvoNewWorldPageWidget::HandleFree() { SetFree(!bFree); }

void UEvoNewWorldPageWidget::HandleDelete()
{
	const FEvoWorldChoice* One = GetChosen();
	if (!One || !One->IsModel()) { return; }
	if (!bAskDelete) { bAskDelete = true; RefreshNow(); return; }
	GetGameInstance()->GetSubsystem<UEvoSaveSubsystem>()->DeleteModel(One->Model.Slot);
	Maps.Remove(One->GetKey());
	const int32 Was = Chosen;
	Gather();
	Pick(FMath::Clamp(Was, 0, FMath::Max(0, Choices.Num() - 1)));
}

void UEvoNewWorldPageWidget::StayHere(const FText& Why)
{
	bLeaving = false;
	Refusal = Why;
	SetRenderOpacity(1.f);
	if (AEvoMenuPlayerController* Player = GetWorld()->GetFirstPlayerController<AEvoMenuPlayerController>()) { Player->SetMaking(true); }
	RefreshNow();
}

void UEvoNewWorldPageWidget::HandleStart()
{
	UEvoGameInstance* Game = GetGameInstance<UEvoGameInstance>();
	const FEvoWorldChoice* One = GetChosen();
	if (!Game || !One || bLeaving) { return; }
	if (bDirty) { ShowPlanet(); }
	bBegin = !IsShaped();
	if (bBegin) { return; }
	bLeaving = true;
	const FEvoStartWorld* World = Level->FindStart(One->World);
	const FEvoGameSetup Setup = GetSetup();
	FEvoJourney Where;
	Where.Place = EvoNames::OfPlanet(Setup.Seed, Setup.World, One->IsModel() ? One->Model.Print : Setup.GetPrint());
	Where.Sentence = One->IsModel() ? FText::Format(LOCTEXT("ModelSentence", "The relief of “{0}”, and another life."), One->Brief) : World ? World->Description : Level->Description;
	const FString From = One->IsModel() ? One->Model.Slot : FString();
	TWeakObjectPtr<UEvoNewWorldPageWidget> Self = this;
	if (!bRealPlanet)
	{
		// Its painting shows the way, and the game opens on the side that was looked at.
		if (Preview) { Where.Globe = TStrongObjectPtr<UTexture2D>(Preview->GetMap()); }
		Where.View = FRotationMatrix::MakeFromXZ(FRotator(Latitude, Longitude, 0.f).Vector(), FVector::UpVector).ToQuat();
		Where.ViewAltitude = GetDefault<AEvoOrbitCameraPawn>()->StartAltitude;
		Game->TravelToNew(Level, Setup, From, Where, [Self](const FText& Why) { if (Self.IsValid()) { Self->StayHere(Why); } });
		return;
	}
	AEvoMenuPlayerController* Player = GetWorld()->GetFirstPlayerController<AEvoMenuPlayerController>();
	if (Player) { Player->SetMaking(true, true); }
	auto Go = [Self, Where, Setup, From](UTexture2D* Picture) mutable
	{
		UEvoGameInstance* Instance = Self.IsValid() ? Self->GetGameInstance<UEvoGameInstance>() : nullptr;
		if (!Instance) { return; }
		// The world opens on the very image that is left: same planet, same side, same height.
		const APlayerController* Controller = Self->GetWorld()->GetFirstPlayerController();
		if (const AEvoOrbitCameraPawn* Camera = Controller ? Cast<AEvoOrbitCameraPawn>(Controller->GetPawn()) : nullptr) { Where.View = Camera->GetPlace().Orientation; Where.ViewAltitude = Camera->GetPlace().Altitude; }
		Where.Picture = TStrongObjectPtr<UTexture2D>(Picture);
		Instance->TravelToNew(Self->Level, Setup, From, Where, [Self](const FText& Why) { if (Self.IsValid()) { Self->StayHere(Why); } });
	};
	FTimerHandle Timer;
	GetWorld()->GetTimerManager().SetTimer(Timer, FTimerDelegate::CreateWeakLambda(this, [this, Go]() mutable
	{
		UEvoPhotoSubsystem* Photos = UEvoPhotoSubsystem::Get(this);
		const bool bTaken = Photos && Photos->TakeNow([Go](int32 Width, int32 Height, const TArray<FColor>& Pixels) mutable
		{
			TArray<FColor> Solid = Pixels;
			for (FColor& C : Solid) { C.A = 255; }
			Go(Solid.Num() == Width * Height ? FEvoGlobePainter::MakeMap(Solid, Width, Height) : nullptr);
		});
		if (!bTaken) { Go(nullptr); }
	}), 0.45f, false);
}

FReply UEvoNewWorldPageWidget::NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	// Beside the panes: the planet turns under the hand.
	if (!IsOpen() || bLeaving) { return Super::NativeOnMouseButtonDown(Geometry, Event); }
	bTurning = true;
	TurnFrom = Event.GetScreenSpacePosition();
	return FReply::Handled().CaptureMouse(TakeWidget());
}

FReply UEvoNewWorldPageWidget::NativeOnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (!bTurning) { return Super::NativeOnMouseButtonUp(Geometry, Event); }
	bTurning = false;
	TurnedAt = FPlatformTime::Seconds();
	return FReply::Handled().ReleaseMouseCapture();
}

FReply UEvoNewWorldPageWidget::NativeOnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (!bTurning) { return Super::NativeOnMouseMove(Geometry, Event); }
	const FVector2D To = Event.GetScreenSpacePosition();
	if (!bRealPlanet)
	{
		// The ground in the middle stays under the hand.
		const FVector2D Moved = Geometry.AbsoluteToLocal(To) - Geometry.AbsoluteToLocal(TurnFrom);
		const float Degrees = FMath::RadiansToDegrees(2.f / FMath::Max(Globe->Diameter, 1.f));
		Longitude += Degrees * float(Moved.X);
		Latitude = FMath::Clamp(Latitude + Degrees * float(Moved.Y), -75.f, 75.f);
		TurnFrom = To;
		return FReply::Handled();
	}
	const APlayerController* Player = GetOwningPlayer();
	AEvoOrbitCameraPawn* Camera = Player ? Cast<AEvoOrbitCameraPawn>(Player->GetPawn()) : nullptr;
	const double Tall = FMath::Max(1., Geometry.GetAbsoluteSize().Y);
	if (Camera) { Camera->Slide((To - TurnFrom) / Tall * 0.55); }
	TurnFrom = To;
	return FReply::Handled();
}

// ------------------------------------------------------------------------------------------------ What is shown

bool UEvoNewWorldPageWidget::HasLife() const { return bLife && HasLand() && Level && !Level->InitialSpecies.IsEmpty(); }

void UEvoNewWorldPageWidget::ShowFigure()
{
	const UEvoSimulationSubsystem* World = GetSimulation();
	if (!World || !HasLife()) { LifeFigure->ShowNothing(); return; }
	const FEvoSpeciesSpawn& First = Level->InitialSpecies[0];
	LifeFigure->ShowForm(FEvoForm(uint8(FMath::Max(0, World->FindArchetype(First.Archetype))), First.Genome));
}

void UEvoNewWorldPageWidget::Refresh()
{
	if (!IsOpen() || !GetChosen() || !Level) { return; }
	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	const FEvoWorldChoice& One = *GetChosen();
	const bool bModel = One.IsModel();

	// ---- The planets below
	const int32 Shown = GetNumShown();
	FirstTile = FMath::Clamp(FirstTile, 0, FMath::Max(0, Choices.Num() - Shown));
	for (int32 I = 0; I < MaxTiles; ++I)
	{
		const int32 Index = FirstTile + I;
		const bool bThere = I < Shown && Choices.IsValidIndex(Index), bOn = Index == Chosen;
		SetShown(Named<UWidget>(TEXT("TileBox"), I), bThere);
		if (!bThere) { continue; }
		SetText(Named<UTextBlock>(TEXT("TileName"), I), Choices[Index].Name);
		SetText(Named<UTextBlock>(TEXT("TileBrief"), I), Choices[Index].Brief);
		if (UWidget* Lit = Named<UWidget>(TEXT("TileLit"), I)) { Lit->SetVisibility(bOn ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden); }
		if (UEvoGlobeDisc* Small = Named<UEvoGlobeDisc>(TEXT("TileGlobe"), I))
		{
			Small->SetMap(Maps.FindRef(Choices[Index].GetKey()));
			Small->SetRing(bOn ? 2.f : 1.f, bOn ? 5.f : 0.f, bOn ? Style.Ivory : Style.Line);
			Small->SetView(0.f, 14.f);
		}
	}
	SetShown(TilesBack, FirstTile > 0);
	SetShown(TilesNext, FirstTile + Shown < Choices.Num());

	// ---- On the left
	SetShown(ShapePart, !bModel);
	SetShown(ModelPart, bModel);
	if (!bModel)
	{
		WaterTrack->SetValue(Sliders.Water);
		WarmthTrack->SetValue(Sliders.Warmth);
		ReliefTrack->SetValue(Sliders.Relief);
		SetText(WaterWord, FEvoPlanetSliders::GetWaterWord(Sliders.Water));
		SetText(WarmthWord, FEvoPlanetSliders::GetWarmthWord(Sliders.Warmth));
		SetText(ReliefWord, FEvoPlanetSliders::GetReliefWord(Sliders.Relief));
		SetShown(SharePart, bShare);
		ShareSign->SetRenderTransformAngle(bShare ? 90.f : 0.f);
		if (!CodeBox->HasKeyboardFocus()) { CodeBox->SetText(FText::AsCultureInvariant(GetCode())); }
		SetText(CodeSaid, !Said.IsEmpty() ? Said : LOCTEXT("CodeHow", "Type another one to go there."));
	}
	else
	{
		const FText What = FText::Format(LOCTEXT("ModelFacts", "“{0}”, kept on {1}: {2} of land, in {3} {3}|plural(one=piece,other=pieces)."), One.Brief, FText::AsDate(One.Model.SavedAt, EDateTimeStyle::Short), FText::AsPercent(One.Model.LandShare), One.Model.Lands);
		SetText(ModelText, FText::Join(FText::AsCultureInvariant(TEXT("\n\n")), What, LOCTEXT("ModelKeeps", "Its relief, its sea and its settings come back. The plants grow again, and other lives begin.")));
		SetText(DeleteText, bAskDelete ? LOCTEXT("DeleteSure", "Delete for good?") : LOCTEXT("DeleteModel", "Delete this model"));
		DeleteText->SetColorAndOpacity(FSlateColor(bAskDelete ? Style.Ember : Style.Ivory));
	}

	// ---- The first inhabitants
	const bool bLand = HasLand(), bAlive = HasLife();
	const FEvoSpeciesSpawn* First = Level->InitialSpecies.IsEmpty() ? nullptr : &Level->InitialSpecies[0];
	ShowFigure();
	SetText(LifeName, bAlive ? LOCTEXT("Herbivores", "Herbivores") : LOCTEXT("Nobody", "Nobody"));
	SetText(LifeCount, bAlive ? FText::Format(LOCTEXT("Herd", "{0} animals, a single herd"), First->Count) : bLand ? LOCTEXT("EmptyLand", "an empty planet, to be shaped first") : LOCTEXT("NoLand", "no land to stand on yet"));
	LifeBack->SetIsEnabled(bLand);
	LifeNext->SetIsEnabled(bLand);
	// They keep their room while they are being read again.
	const bool bHard = GoodShare >= 0.f && GoodShare < 0.08f;
	LifeFacts->SetVisibility(!bAlive ? ESlateVisibility::Collapsed : Likes.IsEmpty() ? ESlateVisibility::Hidden : ESlateVisibility::HitTestInvisible);
	SetText(LikesText, Likes);
	SetText(FearsText, Fears);
	SetText(LifePlace, bHard ? LOCTEXT("PlaceNone", "almost nowhere to live here") : FText::Format(LOCTEXT("PlaceShare", "at ease on {0} of the land"), FText::AsPercent(FMath::RoundToFloat(FMath::Max(GoodShare, 0.f) * 20.f) / 20.f)));
	LifePlace->SetColorAndOpacity(FSlateColor(bHard ? Style.Ember : Style.Ivory));
	SetShown(LifeNote, !bAlive);
	SetText(LifeNote, LOCTEXT("LifeLater", "Animals can be released at any time."));
	FreeBox->SetBrush(UEvoUIStyle::MakeBox(bFree ? Style.Ivory : FLinearColor::Transparent, 3.f, UEvoUIStyle::WithAlpha(Style.Ivory, bFree ? 1.f : 0.45f), 1.5f));
	FreeSign->SetVisibility(bFree ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);

	// ---- And off we go
	SetText(StartText, bAlive ? LOCTEXT("GiveLife", "Give life") : LOCTEXT("MakeWorld", "Make this world"));
	const FEvoGameSetup Setup = GetSetup();
	FEvoGameRecord Same;
	Same.Level = Level->GetFName();
	Same.World = Setup.World;
	Same.Seed = Seed;
	Same.ModelPrint = bModel ? One.Model.Print : Setup.GetPrint();
	Same.bFreeEvolution = bFree;
	Same.bWithLife = Setup.bWithLife;
	const TArray<FEvoGameRecord> Records = GetGameInstance()->GetSubsystem<UEvoSaveSubsystem>()->GetRecords(Same);
	RecordText->SetColorAndOpacity(FSlateColor(Refusal.IsEmpty() ? Style.Quiet : Style.Ember));
	SetText(RecordText, !Refusal.IsEmpty() ? Refusal : Records.IsEmpty() ? FText::GetEmpty() : FText::Format(LOCTEXT("Best", "Your best here: {0} {0}|plural(one=species,other=species), {1} animals"), Records[0].BestSpecies, FText::AsNumber(Records[0].BestIndividuals)));
}

#undef LOCTEXT_NAMESPACE
