// Evolution — checks of the great moments: a birth, a silent planet, the end of a challenge (scripted runs only).

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING
#include "Core/EvoOptions.h"
#include "Core/EvoOrbitCameraPawn.h"
#include "Core/EvoPlayerController.h"
#include "Core/EvoTypes.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "UI/EvoBirthPageWidget.h"
#include "UI/EvoFigure.h"
#include "UI/EvoHUDWidget.h"
#include "UI/EvoNewsSubsystem.h"
#include "Creatures/EvoCreatureRendererComponent.h"
#include "Planet/EvoPlanet.h"
#include "Components/TextBlock.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"

namespace EvoMomentTests
{
	/** The world when a page opened: looking at it changes nothing but a name. */
	static uint32 Marked = 0;
	static EEvoTimeSpeed Speed = EEvoTimeSpeed::Normal;
	static float Height = 0.f;
	static int32 Followed = INDEX_NONE;

	static FString TextOf(const UUserWidget& In, const FString& Name) { const UTextBlock* Text = Cast<UTextBlock>(In.GetWidgetFromName(*Name)); return Text && Text->IsVisible() ? Text->GetText().ToString() : FString(); }

	static bool Check(UWorld* World, const TArray<FString>& Args, FString& Why)
	{
		const FString Mode = Args.IsEmpty() ? FString() : Args[0], First = Args.IsValidIndex(1) ? Args[1] : FString();
		AEvoPlayerController* Player = Cast<AEvoPlayerController>(World->GetFirstPlayerController());
		UEvoHUDWidget* HUD = Player ? Player->GetHUDWidget() : nullptr;
		UEvoSimulationSubsystem* Sim = UEvoSimulationSubsystem::Get(World);
		if (!HUD || !Sim) { Why = TEXT("no game"); return false; }
		auto Fail = [&Why](const FString& What) { Why += What + TEXT("; "); };
		const UEvoBirthPageWidget* Birth = HUD->GetBirthPage();
		const FEvoSpecies* Born = Sim->FindSpecies(Birth->GetSubject());
		const FEvoSpecies* Mother = Born ? Sim->FindSpecies(Born->ParentSpeciesId) : nullptr;
		if (Mode == TEXT("mark")) { Marked = Sim->ComputeStateChecksum(); }
		else if (Mode == TEXT("before")) { Speed = Sim->GetTimeSpeed(); Height = Player->GetCameraPawn()->GetPlace().TargetAltitude; Followed = Player->GetFollowedCreature(); }
		else if (Mode == TEXT("same")) { if (Sim->ComputeStateChecksum() != Marked) { Fail(TEXT("the world has changed")); } }
		else if (Mode == TEXT("scene"))
		{
			// The camera is on one of them, the words name the mother, and time is slowed or stopped.
			if (!Birth->IsOpen() || Birth->GetStep() != UEvoBirthPageWidget::EStep::Scene || !Born) { Why = TEXT("no scene"); return false; }
			const FEvoCreature* She = Sim->FindCreature(Birth->GetAnimal());
			if (!She || She->SpeciesId != Born->Id || Player->GetFollowedCreature() != Birth->GetAnimal()) { Fail(TEXT("the camera is on nobody")); }
			const FString Title = TextOf(*Birth, TEXT("SceneTitle"));
			if (Mother && !Title.Contains(Mother->Name.ToString())) { Fail(TEXT("the mother is not named")); }
			if (TextOf(*Birth, TEXT("SceneLine")).IsEmpty()) { Fail(TEXT("no reason")); }
			if (Sim->GetTimeScale() > 0.5f && UEvoOptions::Values().bStopTime) { Fail(FString::Printf(TEXT("time runs at %.2f"), Sim->GetTimeScale())); }
			// She stands on the screen, whole and near.
			const AEvoPlanet* Planet = Player->GetPlanet();
			FVector Feet;
			FVector2D On;
			float Half = 0.f, Middle = 0.f;
			int32 Width = 0, Tall = 0;
			Player->GetViewportSize(Width, Tall);
			if (!Planet->GetCreatureLocation(Birth->GetAnimal(), Feet) || !Planet->GetCreatureRenderer()->GetCreatureSize(Birth->GetAnimal(), Half, Middle)) { Fail(TEXT("she is not drawn")); }
			const FVector Up = (Feet - Planet->GetPlanetCenter()).GetSafeNormal();
			if (!Player->ProjectWorldLocationToScreen(Feet + Up * Middle, On) || On.X < 0.4 * Width || On.X > 0.76 * Width || On.Y < 0.25 * Tall || On.Y > 0.64 * Tall) { Fail(FString::Printf(TEXT("she stands at %.2f, %.2f of the screen"), On.X / FMath::Max(Width, 1), On.Y / FMath::Max(Tall, 1))); }
			// No frame of the HUD over the scene.
			if (HUD->GetWidgetFromName(TEXT("StopFrame"))->IsVisible()) { Fail(TEXT("the frame of the stopped time is there")); }
			// Told once: here.
			const UEvoNewsSubsystem* News = UEvoNewsSubsystem::Get(World);
			for (const FEvoNews& One : News->GetThread()) { if (One.SpeciesId == Born->Id && One.Sign == TEXT("Genes")) { Fail(TEXT("a card says it too")); } }
			UE_LOG(LogEvolution, Display, TEXT("  scene: \"%s\" \"%s\"; %d waiting, time %.2f; at %.2f, %.2f of the screen, %.0f long, %.0f high, camera at %.0f"), *Title, *TextOf(*Birth, TEXT("SceneLine")), Birth->GetNumWaiting(), Sim->GetTimeScale(),
				On.X / FMath::Max(Width, 1), On.Y / FMath::Max(Tall, 1), 2.f * Half, 2.f * Middle, FVector::Dist(Feet, Player->GetCameraPawn()->GetActorLocation()));
		}
		else if (Mode == TEXT("meeting"))
		{
			if (!Birth->IsOpen() || Birth->GetStep() != UEvoBirthPageWidget::EStep::Meeting || !Born) { Why = TEXT("no meeting"); return false; }
			const UEvoFigure* Figure = Cast<UEvoFigure>(Birth->GetWidgetFromName(TEXT("Figure")));
			if (!Figure || !Figure->IsShown()) { Fail(TEXT("nobody in the light")); }
			if (Birth->GetTyped().IsEmpty()) { Fail(TEXT("no name")); }
			// What is typed goes to her name at once.
			if (!Birth->GetWidgetFromName(TEXT("NameBox"))->HasKeyboardFocus()) { Fail(TEXT("the name does not listen")); }
			FString Gaps;
			int32 Count = 0;
			for (int32 I = 0; I < UEvoBirthPageWidget::MaxDifferences; ++I)
			{
				const FString Name = TextOf(*Birth, FString::Printf(TEXT("GapName%d"), I)), Line = TextOf(*Birth, FString::Printf(TEXT("GapLine%d"), I));
				if (Name.IsEmpty()) { continue; }
				++Count;
				Gaps += Name + TEXT(" (") + Line + TEXT(") ");
				if (Name.Contains(TEXT("%")) || Line.Contains(TEXT("%"))) { Fail(TEXT("figures where words are wanted")); }
			}
			if (Mother && Count == 0) { Fail(TEXT("nothing sets her apart")); }
			UE_LOG(LogEvolution, Display, TEXT("  meeting: %s | %s | \"%s\" | %s| paused %d"), *Birth->GetTyped(), *TextOf(*Birth, TEXT("WhenText")), *TextOf(*Birth, TEXT("StoryText")), *Gaps, Sim->IsPaused());
		}
		else if (Mode == TEXT("named"))
		{
			// The page is gone, the species has its name, and time does what it did before.
			if (Birth->IsOpen()) { Fail(TEXT("the page is still open")); }
			if (!Born || Born->Name.ToString() != FString::JoinBy(TArrayView<const FString>(Args).RightChop(1), TEXT(" "), [](const FString& S) { return S; })) { Fail(FString::Printf(TEXT("its name is %s"), Born ? *Born->Name.ToString() : TEXT("?"))); }
		}
		else if (Mode == TEXT("after"))
		{
			// Time and the camera do what they did.
			if (Birth->IsOpen()) { Fail(TEXT("the page is still open")); }
			if (Sim->GetTimeSpeed() != Speed) { Fail(TEXT("time does not go on as before")); }
			if (!FMath::IsNearlyEqual(Player->GetCameraPawn()->GetPlace().TargetAltitude, Height, 0.01f)) { Fail(FString::Printf(TEXT("the camera goes to %.2f, not to %.2f"), Player->GetCameraPawn()->GetPlace().TargetAltitude, Height)); }
			if (Followed != INDEX_NONE && Player->GetFollowedCreature() != Followed) { Fail(TEXT("the animal it followed is lost")); }
			if (Birth->IsPending()) { Fail(TEXT("a birth still waits")); }
		}
		else if (Mode == TEXT("closed")) { if (Birth->IsOpen()) { Fail(TEXT("the page is open")); } }
		else if (Mode == TEXT("stopped")) { if (!Sim->IsPaused()) { Fail(TEXT("time goes on")); } }
		else if (Mode == TEXT("waiting")) { if (Birth->GetNumWaiting() != FCString::Atoi(*First)) { Fail(FString::Printf(TEXT("%d waiting"), Birth->GetNumWaiting())); } }
		else { Fail(TEXT("unknown check")); }
		return Why.IsEmpty();
	}

	static FAutoConsoleCommandWithWorldAndArgs CheckCommand(TEXT("evo.CheckMoment"), TEXT("evo.CheckMoment before|after|mark|same|scene|meeting|named <name>|closed|stopped|waiting <n>"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			FString Why;
			const bool bOK = World && Check(World, Args, Why);
			if (!Why.IsEmpty()) { UE_LOG(LogEvolution, Warning, TEXT("  moment %s: %s"), Args.IsEmpty() ? TEXT("") : *Args[0], *Why); }
			UE_LOG(LogEvolution, Display, TEXT("evo.CheckMoment %s: %s"), Args.IsEmpty() ? TEXT("") : *Args[0], bOK ? TEXT("PASSED") : TEXT("FAILED"));
		}));

	/** The gestures of the page. */
	static FAutoConsoleCommandWithWorldAndArgs BirthCommand(TEXT("evo.Birth"), TEXT("evo.Birth again [species]|all|type <name>: shows the birth of a species again, of all those that live, or types a name in its page"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			const AEvoPlayerController* Player = World ? Cast<AEvoPlayerController>(World->GetFirstPlayerController()) : nullptr;
			UEvoHUDWidget* HUD = Player ? Player->GetHUDWidget() : nullptr;
			const UEvoSimulationSubsystem* Sim = UEvoSimulationSubsystem::Get(World);
			if (!HUD || !Sim || Args.IsEmpty()) { return; }
			if (Args[0] == TEXT("type")) { HUD->GetBirthPage()->Type(FString::JoinBy(TArrayView<const FString>(Args).RightChop(1), TEXT(" "), [](const FString& S) { return S; })); return; }
			// The last species born, the one asked for, or every one that lives.
			if (Args[0] == TEXT("all")) { for (const FEvoSpecies& One : Sim->GetAllSpecies()) { if (!One.bExtinct) { HUD->ShowBirth(One.Id, INDEX_NONE); } } return; }
			int32 Id = Args.IsValidIndex(1) ? FCString::Atoi(*Args[1]) : INDEX_NONE;
			if (Id == INDEX_NONE) { for (const FEvoSpecies& S : Sim->GetAllSpecies()) { if (!S.bExtinct && S.ParentSpeciesId != INDEX_NONE) { Id = S.Id; } } }
			const FEvoSpecies* S = Sim->FindSpecies(Id);
			if (S) { HUD->ShowBirth(Id, INDEX_NONE); }
			UE_LOG(LogEvolution, Display, TEXT("evo.Birth: %s"), S ? *S->Name.ToString() : TEXT("nobody"));
		}));
}
#endif
