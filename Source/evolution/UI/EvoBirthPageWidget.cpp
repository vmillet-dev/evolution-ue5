// Evolution — a species is born.

#include "UI/EvoBirthPageWidget.h"
#include "UI/EvoFigure.h"
#include "UI/EvoHUDWidget.h"
#include "UI/EvoNames.h"
#include "UI/EvoPortraitDisc.h"
#include "UI/EvoProjector.h"
#include "UI/EvoSpeciesTell.h"
#include "UI/EvoTell.h"
#include "UI/EvoTraitWords.h"
#include "UI/EvoUIStyle.h"
#include "Core/EvoOptions.h"
#include "Core/EvoPhotoSubsystem.h"
#include "Core/EvoOrbitCameraPawn.h"
#include "Core/EvoPlayerController.h"
#include "Creatures/EvoCreatureRendererComponent.h"
#include "Planet/EvoHexGrid.h"
#include "Planet/EvoPlanet.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Components/Button.h"
#include "Components/EditableTextBox.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"

#define LOCTEXT_NAMESPACE "EvoBirth"

void UEvoBirthPageWidget::NativeConstruct()
{
	MeetButton->OnClicked.AddUniqueDynamic(this, &ThisClass::Meet);
	AnotherButton->OnClicked.AddUniqueDynamic(this, &ThisClass::Suggest);
	AcceptButton->OnClicked.AddUniqueDynamic(this, &ThisClass::Accept);
	TreeButton->OnClicked.AddUniqueDynamic(this, &ThisClass::ShowTree);
	NameBox->OnTextCommitted.AddUniqueDynamic(this, &ThisClass::HandleName);
	const FVector2f Stops[] = { FVector2f(0.f, 0.f), FVector2f(0.5f, 0.7f), FVector2f(0.74f, 1.f), FVector2f(1.f, 1.f) };
	if (!ShadeTexture) { ShadeTexture = MakeFade(FLinearColor::FromSRGBColor(FColor(6, 13, 15)), Stops); }
	if (!LightTexture) { LightTexture = MakeGlow(UEvoUIStyle::Get().Glacier, 0.24f, 0.f); }
	for (const TPair<UImage*, UTexture2D*>& One : { TPair<UImage*, UTexture2D*>(Shade, ShadeTexture), TPair<UImage*, UTexture2D*>(Light, LightTexture) })
	{
		FSlateBrush Brush = One.Key->GetBrush();
		Brush.SetResourceObject(One.Value);
		One.Key->SetBrush(Brush);
	}
	Super::NativeConstruct();
}

FText UEvoBirthPageWidget::GetPageName() const { return LOCTEXT("PageName", "The birth"); }

const FEvoSpecies* UEvoBirthPageWidget::FindBorn() const { const UEvoSimulationSubsystem* Simulation = GetSimulation(); return Simulation ? Simulation->FindSpecies(Species) : nullptr; }

// ------------------------------------------------------------------------------------------------ One after the other

bool UEvoBirthPageWidget::Shows(int32 SpeciesId) const
{
	if (Species == SpeciesId && IsOpen()) { return true; }
	const AEvoPlayerController* Player = GetEvoController();
	const bool bStop = UEvoOptions::Values().bStopTime;
	if (IsOpen()) { return bStop && (Waiting.Num() < MaxWaiting || Waiting.ContainsByPredicate([SpeciesId](const FBirth& B) { return B.Species == SpeciesId; })); }
	return Player && Player->GetHUDWidget() && !Player->GetHUDWidget()->IsPageOpen() && (bStop || FPlatformTime::Seconds() - Ended > RestSeconds);
}

void UEvoBirthPageWidget::Present(int32 SpeciesId, int32 Cell)
{
	const FBirth Birth = { SpeciesId, Cell };
	const AEvoPlayerController* Player = GetEvoController();
	const bool bStop = UEvoOptions::Values().bStopTime;
	if (Shows(SpeciesId) && !IsOpen()) { Begin(Birth); return; }
	// Time goes on for this player: a birth that has no scene now has its card.
	if (!bStop || (IsOpen() && SpeciesId == Species) || Waiting.Num() >= MaxWaiting || Waiting.ContainsByPredicate([SpeciesId](const FBirth& B) { return B.Species == SpeciesId; })) { return; }
	Waiting.Add(Birth);
	// A page is read: time stops at once, the scene comes when it is closed.
	if (!IsOpen() && Player && Player->GetHUDWidget() && Player->GetHUDWidget()->IsPageOpen()) { Hold(); }
}

void UEvoBirthPageWidget::Hold()
{
	UEvoSimulationSubsystem* Simulation = GetSimulation();
	if (!Simulation || Simulation->IsPaused()) { return; }
	bHolds = true;
	Simulation->SetTimeSpeed(EEvoTimeSpeed::Paused);
}

void UEvoBirthPageWidget::Forget()
{
	Waiting.Reset();
	bHolds = bAway = false;
	Ended = -1.e9;
}

int32 UEvoBirthPageWidget::FindAnimal() const
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	const FEvoSpecies* Born = FindBorn();
	if (!Simulation || !Born) { return INDEX_NONE; }
	auto IsHidden = [](const FEvoCreature& C) { return C.Layer == static_cast<uint8>(EEvoHabitatLayer::Burrow); };
	const FEvoCreature* First = Simulation->FindCreature(Born->TypeSpecimen.CreatureId);
	if (First && First->bAlive && !IsHidden(*First)) { return First->Id; }
	const FEvoHexGrid& Grid = Simulation->GetGrid();
	const FVector3f There = Grid.IsValidCell(Place) ? Grid.GetCellCenter(Place) : FVector3f::ForwardVector;
	int32 Best = INDEX_NONE;
	float Close = -10.f;
	for (const FEvoCreature& C : Simulation->GetCreatures())
	{
		if (!C.bAlive || C.SpeciesId != Species) { continue; }
		// Under the ground, only when there is nobody else.
		const float Near = (Grid.GetCellCenter(C.Cell) | There) - (IsHidden(C) ? 4.f : 0.f);
		if (Near > Close) { Close = Near; Best = C.Id; }
	}
	return Best;
}

void UEvoBirthPageWidget::Begin(const FBirth& Birth)
{
	Species = Birth.Species;
	Place = Birth.Cell;
	Step = EStep::Scene;
	Since = FPlatformTime::Seconds();
	Draws = 0;
	RingsAt = FVector::ZeroVector;
	for (TArray<FVector>& Ring : Rings) { Ring.Reset(); }
	const FEvoSpecies* Born = FindBorn();
	AEvoPlayerController* Player = GetEvoController();
	UEvoSimulationSubsystem* Simulation = GetSimulation();
	AEvoOrbitCameraPawn* Camera = Player ? Player->GetCameraPawn() : nullptr;
	if (!Born || !Simulation || !Camera || !Player->GetPlanet()) { return; }
	Typed = Born->Name.ToString();
	if (Place == INDEX_NONE) { if (const FEvoCreature* First = Simulation->FindCreature(Born->TypeSpecimen.CreatureId)) { Place = First->Cell; } }
	Animal = FindAnimal();
	if (Place == INDEX_NONE) { if (const FEvoCreature* She = Simulation->FindCreature(Animal)) { Place = She->Cell; } }
	if (!bAway) { Before = Camera->GetPlace(); bAway = true; }
	// The animal met before, if there was one: its card has no place here.
	Player->SelectCreature(INDEX_NONE);
	if (Animal != INDEX_NONE) { Look(true); }
	else if (Place != INDEX_NONE) { Camera->FocusOnLocation(Player->GetPlanet()->GetCellWorldPosition(Place), 0.2f); }
	bWaits = UEvoOptions::Values().bStopTime;
	if (!Simulation->IsPaused())
	{
		// Fewer moves asked for: time stops or goes on, it does not slow down.
		if (UEvoOptions::Values().bCalm) { if (bWaits) { Hold(); } }
		else { bHolds |= bWaits; Simulation->PresentSplit(bWaits); }
	}
	Open();
	RefreshNow();
	// Return says "Get to know it"; what the page does not hear goes on to the game.
	SetIsFocusable(true);
	SetKeyboardFocus();
}

int32 UEvoBirthPageWidget::CountBefore(const FVector& Feet, const FVector& Away, float Distance, float Half) const
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	const AEvoPlanet* Planet = GetEvoController()->GetPlanet();
	const FEvoCreature* She = Simulation->FindCreature(Animal);
	const FEvoHexGrid& Grid = Simulation->GetGrid();
	const float Near = FMath::Cos(3.f * Grid.GetMeanCellAngle());
	int32 Count = 0;
	for (const FEvoCreature& C : Simulation->GetCreatures())
	{
		FVector There;
		if (!C.bAlive || C.Id == Animal || !She || (Grid.GetCellCenter(C.Cell) | Grid.GetCellCenter(She->Cell)) < Near || !Planet->GetCreatureLocation(C.Id, There)) { continue; }
		const FVector From = There - Feet;
		const double Nearer = -(From | Away);
		Count += Nearer > 0.3 * Half && Nearer < Distance && (From + Nearer * Away).Size() < 0.9 * Half;
	}
	return Count;
}

void UEvoBirthPageWidget::Look(bool bFirst)
{
	const AEvoPlayerController* Player = GetEvoController();
	const AEvoPlanet* Planet = Player ? Player->GetPlanet() : nullptr;
	AEvoOrbitCameraPawn* Camera = Player ? Player->GetCameraPawn() : nullptr;
	FVector Feet, Heading;
	float Ahead = 0.f, Behind = 0.f, Top = 0.f;
	if (!Camera || !Planet || !Planet->GetCreatureLocation(Animal, Feet) || !Planet->GetCreatureRenderer()->GetCreatureReach(Animal, Ahead, Behind, Top) || !Planet->GetCreatureRenderer()->GetCreatureHeading(Animal, Heading)) { return; }
	const FVector Up = (Feet - Planet->GetPlanetCenter()).GetSafeNormal(), Across = FVector::CrossProduct(Up, Heading);
	// What the camera sees at a distance of one: the width, and the height on the screen of now.
	int32 Width = 0, Tall = 0;
	Player->GetViewportSize(Width, Tall);
	const FMinimalViewInfo Seen = Player->PlayerCameraManager->GetCameraCacheView();
	const FRotationMatrix Axes(Seen.Rotation);
	const FVector Point = Seen.Location + 100. * Axes.GetScaledAxis(EAxis::X);
	FVector2D Middle, Beside;
	if (Width <= 0 || Tall <= 0 || !Player->ProjectWorldLocationToScreen(Point, Middle) || !Player->ProjectWorldLocationToScreen(Point + 10. * Axes.GetScaledAxis(EAxis::Y), Beside)) { return; }
	const double Pixels = FMath::Max(10. * (Beside.X - Middle.X), 1.), Wide = Width / Pixels, High = Tall / Pixels;
	auto Away = [&](double InSide, double InTowards) { return FVector(-InTowards * Heading - InSide * FMath::Sqrt(1. - InTowards * InTowards) * Across); };
	AEvoOrbitCameraPawn::FCloseUp View;
	View.Distance = float(FMath::Max(0.87 * (Ahead + Behind) / (SceneWidth * Wide), Top / (SceneHeight * High)));
	View.Clear = 0.5f * FMath::Max(Ahead + Behind, Top);
	if (bFirst)
	{
		int32 Least = MAX_int32;
		for (const double T : { 0.5, 0.2, 0.75 })
		{
			for (const double S : { 1., -1. })
			{
				const int32 Count = CountBefore(Feet, Away(S, T), View.Distance, 0.5f * (Ahead + Behind));
				if (Count < Least) { Least = Count; Flank = S; Facing = T; }
			}
		}
	}
	// She stands whole a little to the right and above the words.
	View.Aside = FVector2D(-0.07 * Wide + 0.5 * Flank * FMath::Sqrt(1. - Facing * Facing) * (Ahead - Behind) / View.Distance, 0.45 * Top / View.Distance - 0.1 * High);
	View.Away = Away(Flank, Facing);
	if (const UEvoPhotoSubsystem* Photos = bFirst ? UEvoPhotoSubsystem::Get(this) : nullptr) { Photos->LightUp(Up, View.Away, UEvoOptions::Values().bCalm ? 0.f : 0.9f); }
	Camera->FollowClose(Animal, View);
}

void UEvoBirthPageWidget::Settle()
{
	if (IsOpen()) { return; }
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	AEvoPlayerController* Player = GetEvoController();
	if (!Simulation || !Player) { return; }
	while (!Waiting.IsEmpty())
	{
		const FBirth Birth = Waiting[0];
		Waiting.RemoveAt(0);
		// A species already gone is not met any more: the chronicle tells it.
		const FEvoSpecies* Born = Simulation->FindSpecies(Birth.Species);
		if (Born && !Born->bExtinct) { Player->GetHUDWidget()->MakeRoom(); Begin(Birth); return; }
	}
	if (bAway)
	{
		bAway = false;
		AEvoOrbitCameraPawn* Camera = Player->GetCameraPawn();
		FVector There;
		// The animal the camera was following is found again; otherwise it rises above her, as high as it was.
		if (Camera && Before.Followed != INDEX_NONE && Player->GetPlanet()->GetCreatureLocation(Before.Followed, There)) { Player->FollowCreature(Before.Followed); Camera->SetHeight(Before.TargetAltitude); }
		else if (Camera && Player->GetPlanet()->GetCreatureLocation(Animal, There)) { Camera->FocusOnLocation(There, Before.TargetAltitude); }
		else if (Camera) { Camera->SetHeight(Before.TargetAltitude); }
	}
	if (bHolds)
	{
		bHolds = false;
		UEvoSimulationSubsystem* Mutable = GetSimulation();
		if (Mutable->IsPaused()) { Mutable->TogglePause(); }
		// Named before the end of the slow motion: it will not stop.
		else { Mutable->SetTimeSpeed(Mutable->GetTimeSpeed()); }
	}
}

void UEvoBirthPageWidget::OnClosed()
{
	Ended = FPlatformTime::Seconds();
	if (const AEvoPlayerController* Player = GetEvoController())
	{
		if (AEvoOrbitCameraPawn* Camera = Player->GetCameraPawn()) { Camera->EndClose(); }
	}
	if (const UEvoPhotoSubsystem* Photos = UEvoPhotoSubsystem::Get(this)) { Photos->EndLight(UEvoOptions::Values().bCalm ? 0.f : 0.9f); }
	if (FSlateApplication::IsInitialized()) { FSlateApplication::Get().SetAllUserFocusToGameViewport(); }
}

// ------------------------------------------------------------------------------------------------ The meeting

void UEvoBirthPageWidget::Meet()
{
	if (!IsOpen() || Step == EStep::Meeting) { return; }
	Step = EStep::Meeting;
	Since = FPlatformTime::Seconds();
	// The slow motion is over: what was to stop stops now.
	if (bWaits) { Hold(); }
	NameBox->SetText(FText::AsCultureInvariant(Typed));
	RefreshNow();
	NameBox->SetKeyboardFocus();
	// Behind the dark of the meeting, nobody sees the hour come back.
	if (const UEvoPhotoSubsystem* Photos = UEvoPhotoSubsystem::Get(this)) { Photos->EndLight(0.9f); }
}

FString UEvoBirthPageWidget::GetTyped() const { return Step == EStep::Meeting ? NameBox->GetText().ToString().TrimStartAndEnd().Left(MaxLetters) : Typed; }
void UEvoBirthPageWidget::Type(const FString& Name) { NameBox->SetText(FText::AsCultureInvariant(Name.Left(MaxLetters))); }

void UEvoBirthPageWidget::Suggest()
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	const FEvoSpecies* Born = FindBorn();
	if (!Simulation || !Born) { return; }
	auto IsTaken = [&](const FString& Name)
	{
		return Name.Equals(GetTyped(), ESearchCase::IgnoreCase) || Simulation->GetAllSpecies().ContainsByPredicate([&](const FEvoSpecies& S) { return S.Id != Species && S.Name.ToString().Equals(Name, ESearchCase::IgnoreCase); });
	};
	// Drawn here, from its number: never the random stream of the simulation, or looking at this page would change the game.
	FString Name;
	for (int32 Try = 0; Try < 40; ++Try)
	{
		Name = EvoNames::OfSpecies(Simulation->GetArchetype(Born->Archetype), HashCombineFast(HashCombineFast(uint32(Simulation->GetSeed()), uint32(Species)), uint32(++Draws))).ToString();
		if (!IsTaken(Name)) { break; }
	}
	Type(Name);
	NameBox->SetKeyboardFocus();
}

void UEvoBirthPageWidget::Keep()
{
	UEvoSimulationSubsystem* Simulation = GetSimulation();
	const FEvoSpecies* Born = FindBorn();
	const FString Name = GetTyped();
	if (Simulation && Born && !Name.IsEmpty() && Name != Born->Name.ToString()) { Simulation->RenameSpecies(Species, FText::AsCultureInvariant(Name)); }
}

void UEvoBirthPageWidget::Accept()
{
	if (!IsOpen()) { return; }
	if (Step == EStep::Meeting) { Keep(); }
	if (AEvoPlayerController* Player = GetEvoController()) { Player->GetHUDWidget()->ClosePages(); }
	Close();
	Settle();
}

void UEvoBirthPageWidget::ShowTree()
{
	Keep();
	Typed = GetTyped();
	if (AEvoPlayerController* Player = GetEvoController()) { Player->GetHUDWidget()->ShowLineage(Species, true); }
}

void UEvoBirthPageWidget::HandleName(const FText& Text, ETextCommit::Type Method) { if (Method == ETextCommit::OnEnter && Step == EStep::Meeting) { Accept(); } }

FReply UEvoBirthPageWidget::NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	if (IsOpen() && Step == EStep::Scene && Event.GetKey() == EKeys::Enter && !Event.IsRepeat()) { Meet(); return FReply::Handled(); }
	return Super::NativeOnKeyDown(Geometry, Event);
}

bool UEvoBirthPageWidget::GoBack()
{
	// She keeps the name she was born with.
	NameBox->SetText(FText::AsCultureInvariant(Typed));
	Accept();
	return true;
}

// ------------------------------------------------------------------------------------------------ What is said

namespace EvoBirth
{
	static FText Apart(EEvoSplitKind Kind)
	{
		switch (Kind)
		{
		case EEvoSplitKind::Geographic: return LOCTEXT("ApartGeographic", "Its kin grew up apart, behind a barrier.");
		case EEvoSplitKind::Island: return LOCTEXT("ApartIsland", "Its kin grew up on another land.");
		case EEvoSplitKind::Climatic: return LOCTEXT("ApartClimatic", "Its kin grew up under another climate.");
		case EEvoSplitKind::Ecological: return LOCTEXT("ApartEcological", "Its kin live, or feed, in another way.");
		case EEvoSplitKind::Behavioural: return LOCTEXT("ApartBehavioural", "Its kin choose one another.");
		default: return FText::GetEmpty();
		}
	}
	static FText Reason(EEvoSplitKind Kind)
	{
		switch (Kind)
		{
		case EEvoSplitKind::Geographic: return LOCTEXT("ReasonGeographic", "A barrier stood between two families.");
		case EEvoSplitKind::Island: return LOCTEXT("ReasonIsland", "The sea stood between two families.");
		case EEvoSplitKind::Climatic: return LOCTEXT("ReasonClimatic", "Two climates changed two families, each in its own way.");
		case EEvoSplitKind::Ecological: return LOCTEXT("ReasonEcological", "Two families no longer lived, or ate, in the same way.");
		case EEvoSplitKind::Behavioural: return LOCTEXT("ReasonBehavioural", "Two families no longer chose each other.");
		default: return LOCTEXT("ReasonUnknown", "Two families went their own ways.");
		}
	}
}

void UEvoBirthPageWidget::Refresh()
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	const FEvoSpecies* Born = FindBorn();
	if (!IsOpen() || !Simulation || !Born) { return; }
	const FEvoSpecies* Mother = Simulation->FindSpecies(Born->ParentSpeciesId);
	SetShown(ScenePart, Step == EStep::Scene);
	SetShown(MeetingPart, Step == EStep::Meeting);
	if (Step == EStep::Scene)
	{
		const FEvoCreature* She = Simulation->FindCreature(Animal);
		const bool bYoung = She && She->bAlive && She->Phenotype.MaturityAge > She->Age;
		const FText From = Mother ? Mother->Name : FText::GetEmpty();
		SetText(SceneTitle, !Mother ? LOCTEXT("SceneAlone", "This one is like no other.") : FText::Format(bYoung ? LOCTEXT("SceneYoung", "This little one is no longer a {0}.") : LOCTEXT("SceneAdult", "This one is no longer a {0}."), From));
		const FText Why = EvoBirth::Apart(Born->SplitKind), No = LOCTEXT("NoMore", "They no longer mix with the others.");
		SetText(SceneLine, Why.IsEmpty() ? No : FText::Join(FText::AsCultureInvariant(TEXT(" ")), Why, No));
		return;
	}
	SetText(WhenText, FText::Format(LOCTEXT("BornWhen", "A species is born · {0}"), EvoTell::When(*Simulation, Born->FoundedTime, Place)));
	Figure->ShowSpecies(Species);
	SetShown(MotherDisc, Mother != nullptr);
	if (Mother) { MotherDisc->ShowSpecies(Mother->Id); }
	DaughterDisc->ShowSpecies(Species);
	const int32 Generations = Mother && Born->FoundedGeneration > Mother->FoundedGeneration ? Born->FoundedGeneration - Mother->FoundedGeneration : 0;
	const FText Reason = EvoBirth::Reason(Born->SplitKind);
	SetText(StoryText, Generations > 1 ? FText::Join(FText::AsCultureInvariant(TEXT(" ")), Reason, FText::Format(LOCTEXT("InGenerations", "In {0} generations, they became two species."), Generations)) : Reason);

	const TArray<FEvoAsset> Gaps = Mother ? EvoTraitWords::Compare(*Simulation, EvoSpeciesTell::MeanBody(*Born), EvoSpeciesTell::MeanBody(*Mother), MaxDifferences) : TArray<FEvoAsset>();
	for (int32 I = 0; I < MaxDifferences; ++I)
	{
		SetShown(Named<UWidget>(TEXT("GapBox"), I), Gaps.IsValidIndex(I));
		if (!Gaps.IsValidIndex(I)) { continue; }
		SetText(Named<UTextBlock>(TEXT("GapName"), I), Gaps[I].Name);
		SetText(Named<UTextBlock>(TEXT("GapLine"), I), Gaps[I].Gain);
	}
}

void UEvoBirthPageWidget::NativeTick(const FGeometry& Geometry, float InDeltaTime)
{
	Super::NativeTick(Geometry, InDeltaTime);
	if (!IsOpen()) { return; }
	const float Age = float(FPlatformTime::Seconds() - Since);
	const bool bCalm = UEvoOptions::Values().bCalm;
	auto Come = [bCalm, Age](float From, float Seconds) { return bCalm ? (Age >= From ? 1.f : 0.f) : FMath::SmoothStep(0.f, 1.f, (Age - From) / Seconds); };
	if (Step == EStep::Meeting)
	{
		PlaceFigure(*Figure, GetRoom(Geometry, 830.f, 130.f), 900.f, 850.f, 150.f);
		MeetingPart->SetRenderOpacity(Come(0.f, 0.35f));
		return;
	}
	// She may turn while the camera is on its way; afterwards it keeps its side.
	if (Age < 1.5f) { Look(); }
	DrawRings();
	TopBand->SetRenderTranslation(FVector2D(0.f, -74.f * (1.f - Come(0.f, 0.5f))));
	Shade->SetRenderOpacity(Come(0.f, 0.6f));
	SceneTitle->SetRenderOpacity(Come(0.35f, 0.6f));
	SceneLine->SetRenderOpacity(Come(0.7f, 0.6f));
	MeetPart->SetRenderOpacity(Come(ButtonDelay, 0.4f));
	MeetPart->SetVisibility(Age >= ButtonDelay ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::HitTestInvisible);
	// Nothing is asked of the player whose time goes on.
	if (!bWaits && Age > PassingSeconds) { Accept(); }
}

void UEvoBirthPageWidget::DrawRings()
{
	const AEvoPlayerController* Player = GetEvoController();
	const AEvoPlanet* Planet = Player ? Player->GetPlanet() : nullptr;
	const FEvoHexGrid* Grid = Planet ? Planet->GetGrid() : nullptr;
	FVector Feet;
	float Half = 0.f, Middle = 0.f;
	if (!Grid || !Planet->GetCreatureLocation(Animal, Feet) || !Planet->GetCreatureRenderer()->GetCreatureSize(Animal, Half, Middle))
	{
		for (TArray<FVector>& Ring : Rings) { Ring.Reset(); }
		return;
	}
	if (!Rings[0].IsEmpty() && FVector::DistSquared(Feet, RingsAt) < FMath::Square(0.02f * Half)) { return; }
	RingsAt = Feet;
	const FVector Centre = Planet->GetPlanetCenter(), Up = (Feet - Centre).GetSafeNormal();
	FVector Side, Ahead;
	Up.FindBestAxisVectors(Side, Ahead);
	const float Sizes[] = { 0.27f, 0.37f, 0.48f };
	// In a tree or in the air, they stay at her height.
	const double Stands = FVector::Dist(Feet, Centre);
	const bool bAbove = Stands > Planet->GetGroundOrWaterRadius(Up, Grid->FindNearestCell(FVector3f(Up))) + 0.5f * Middle;
	constexpr int32 Points = 72;
	for (int32 R = 0; R < UE_ARRAY_COUNT(Rings); ++R)
	{
		Rings[R].Reset(Points + 1);
		for (int32 I = 0; I <= Points; ++I)
		{
			const double Angle = UE_DOUBLE_TWO_PI * I / Points;
			const FVector Spot = Feet + (Side * FMath::Cos(Angle) + Ahead * FMath::Sin(Angle)) * 2.f * Half * Sizes[R], Dir = (Spot - Centre).GetSafeNormal();
			Rings[R].Add(Centre + Dir * (bAbove ? Stands : Planet->GetGroundOrWaterRadius(Dir, Grid->FindNearestCell(FVector3f(Dir))) + 0.02f * Half));
		}
	}
}

int32 UEvoBirthPageWidget::NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const
{
	int32 Z = Layer;
	const AEvoPlayerController* Player = GetEvoController();
	const AEvoPlanet* Planet = Player ? Player->GetPlanet() : nullptr;
	const float Age = float(FPlatformTime::Seconds() - Since);
	FVector Ahead;
	float Half = 0.f, Middle = 0.f;
	if (IsOpen() && Step == EStep::Scene && Planet && !Rings[0].IsEmpty() && Planet->GetCreatureRenderer()->GetCreatureSize(Animal, Half, Middle) && Planet->GetCreatureRenderer()->GetCreatureHeading(Animal, Ahead))
	{
		// They lie on the ground, under everything the page writes; where she stands in front of them, they are not seen.
		const FEvoProjector Projector(*Player, Geometry);
		const FVector Up = (RingsAt - Planet->GetPlanetCenter()).GetSafeNormal(), Side = FVector::CrossProduct(Up, Ahead), Eye = Projector.GetCamera();
		auto IsBehind = [&](const FVector& Spot)
		{
			// Her length, then her width: two upright panels through the place where she stands.
			auto Hides = [&](const FVector& Normal, const FVector& Along, float Reach)
			{
				const double From = (Eye - RingsAt) | Normal, To = (Spot - RingsAt) | Normal;
				if (From * To >= 0.) { return false; }
				const FVector On = FMath::Lerp(Eye, Spot, From / (From - To)) - RingsAt;
				return FMath::Abs(On | Along) < Reach && (On | Up) < 2.f * Middle;
			};
			return Hides(Side, Ahead, 0.8f * Half) || Hides(Ahead, Side, 0.35f * Half);
		};
		const float Strengths[] = { 1.f, 0.45f, 0.2f }, Widths[] = { 2.5f, 1.5f, 1.5f };
		for (int32 R = 0; R < UE_ARRAY_COUNT(Rings) && Projector.IsReady(); ++R)
		{
			const float Shown = UEvoOptions::Values().bCalm ? 1.f : FMath::SmoothStep(0.f, 1.f, (Age - 0.8f - 0.2f * R) / 0.6f);
			if (Shown <= 0.f) { continue; }
			TArray<FVector2D> Line;
			TArray<FLinearColor> Colours;
			auto Draw = [&]()
			{
				if (Line.Num() > 1) { FSlateDrawElement::MakeLines(Out, Z, Geometry.ToPaintGeometry(), Line, Colours, ESlateDrawEffect::None, FLinearColor::White, true, Widths[R]); }
				Line.Reset();
				Colours.Reset();
			};
			for (const FVector& Spot : Rings[R])
			{
				FVector2D On;
				if (IsBehind(Spot) || !Projector.Project(FMath::Lerp(RingsAt, Spot, 0.8f + 0.2f * Shown), On)) { Draw(); continue; }
				Line.Add(On);
				// They go into the night before the words.
				const float Low = float(On.Y / FMath::Max(Geometry.GetLocalSize().Y, 1.));
				Colours.Add(UEvoUIStyle::WithAlpha(UEvoUIStyle::Get().Ivory, Strengths[R] * Shown * GetRenderOpacity() * (1.f - FMath::SmoothStep(0.72f, 0.82f, Low))));
			}
			Draw();
		}
		++Z;
	}
	return Super::NativePaint(Args, Geometry, Cull, Out, Z, Style, bParentEnabled);
}

#undef LOCTEXT_NAMESPACE
