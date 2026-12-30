// Evolution — checks of the great moments: a birth, a silent planet, the end of a challenge (scripted runs only).

#include "Debug/EvoFormerNames.h"
#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING
#include "Core/EvoOptions.h"
#include "Planet/EvoOrbitCameraPawn.h"
#include "Game/EvoPlayerController.h"
#include "Core/EvoTypes.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationLab.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "UI/EvoBirthPageWidget.h"
#include "UI/EvoFigure.h"
#include "UI/EvoHUDWidget.h"
#include "UI/EvoNewsSubsystem.h"
#include "Narrative/EvoNames.h"
#include "UI/EvoSilencePageWidget.h"
#include "UI/EvoVerdictPageWidget.h"
#include "UI/EvoChronicleTell.h"
#include "UI/EvoPagesWidget.h"
#include "Simulation/EvoLevelDefinition.h"
#include "Objectives/EvoObjective.h"
#include "Objectives/EvoObjectiveSubsystem.h"
#include "Powers/EvoPowerAction.h"
#include "Powers/EvoPowerDefinition.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Save/EvoPlanetSubsystem.h"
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

	static FString TextOf(const UUserWidget& In, const FString& Name) { const UTextBlock* Text = Cast<UTextBlock>(EvoFormer::Find(In, Name)); return Text && Text->IsVisible() ? Text->GetText().ToString() : FString(); }

	static bool Check(UWorld* World, const TArray<FString>& Args, FString& Why)
	{
		const FString Mode = Args.IsEmpty() ? FString() : Args[0], First = Args.IsValidIndex(1) ? Args[1] : FString();
		AEvoPlayerController* Player = Cast<AEvoPlayerController>(World->GetFirstPlayerController());
		UEvoHUDWidget* HUD = Player ? Player->GetHUDWidget() : nullptr;
		UEvoSimulation* Sim = UEvoSimulation::Get(World);
		if (!HUD || !Sim) { Why = TEXT("no game"); return false; }
		auto Fail = [&Why](const FString& What) { Why += What + TEXT("; "); };
		const UEvoBirthPageWidget* Birth = HUD->GetPages()->Make<UEvoBirthPageWidget>();
		const FEvoSpecies* Born = Sim->FindSpecies(Birth->GetSubject());
		const FEvoSpecies* Mother = Born ? Sim->FindSpecies(Born->ParentSpeciesId) : nullptr;
		if (Mode == TEXT("mark")) { Marked = Sim->ComputeStateChecksum(); }
		else if (Mode == TEXT("before")) { Speed = UEvoSimulationSubsystem::Get(Sim)->GetTimeSpeed(); Height = Player->GetCameraPawn()->GetPlace().TargetAltitude; Followed = Player->GetFollowedCreature(); }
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
			if (UEvoSimulationSubsystem::Get(Sim)->GetTimeScale() > 0.5f && UEvoOptions::Values().bStopTime) { Fail(FString::Printf(TEXT("time runs at %.2f"), UEvoSimulationSubsystem::Get(Sim)->GetTimeScale())); }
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
			if (EvoFormer::Find(*HUD, TEXT("StopFrame"))->IsVisible()) { Fail(TEXT("the frame of the stopped time is there")); }
			// Told once: here.
			const UEvoNewsSubsystem* News = UEvoNewsSubsystem::Get(World);
			for (const FEvoNews& One : News->GetThread()) { if (One.SpeciesId == Born->Id && One.Sign == TEXT("Genes")) { Fail(TEXT("a card says it too")); } }
			UE_LOG(LogEvolution, Display, TEXT("  scene: \"%s\" \"%s\"; %d waiting, time %.2f; at %.2f, %.2f of the screen, %.0f long, %.0f high, camera at %.0f"), *Title, *TextOf(*Birth, TEXT("SceneLine")), Birth->GetNumWaiting(), UEvoSimulationSubsystem::Get(Sim)->GetTimeScale(),
				On.X / FMath::Max(Width, 1), On.Y / FMath::Max(Tall, 1), 2.f * Half, 2.f * Middle, FVector::Dist(Feet, Player->GetCameraPawn()->GetActorLocation()));
		}
		else if (Mode == TEXT("meeting"))
		{
			if (!Birth->IsOpen() || Birth->GetStep() != UEvoBirthPageWidget::EStep::Meeting || !Born) { Why = TEXT("no meeting"); return false; }
			const UEvoFigure* Figure = Cast<UEvoFigure>(EvoFormer::Find(*Birth, TEXT("Figure")));
			if (!Figure || !Figure->IsShown()) { Fail(TEXT("nobody in the light")); }
			if (Birth->GetTyped().IsEmpty()) { Fail(TEXT("no name")); }
			// What is typed goes to her name at once.
			if (!EvoFormer::Find(*Birth, TEXT("NameBox"))->HasKeyboardFocus()) { Fail(TEXT("the name does not listen")); }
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
			UE_LOG(LogEvolution, Display, TEXT("  meeting: %s | %s | \"%s\" | %s| paused %d"), *Birth->GetTyped(), *TextOf(*Birth, TEXT("WhenText")), *TextOf(*Birth, TEXT("StoryText")), *Gaps, UEvoSimulationSubsystem::Get(Sim)->IsPaused());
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
			if (UEvoSimulationSubsystem::Get(Sim)->GetTimeSpeed() != Speed) { Fail(TEXT("time does not go on as before")); }
			if (!FMath::IsNearlyEqual(Player->GetCameraPawn()->GetPlace().TargetAltitude, Height, 0.01f)) { Fail(FString::Printf(TEXT("the camera goes to %.2f, not to %.2f"), Player->GetCameraPawn()->GetPlace().TargetAltitude, Height)); }
			if (Followed != INDEX_NONE && Player->GetFollowedCreature() != Followed) { Fail(TEXT("the animal it followed is lost")); }
			if (Birth->IsPending()) { Fail(TEXT("a birth still waits")); }
		}
		else if (Mode == TEXT("closed")) { if (Birth->IsOpen()) { Fail(TEXT("the page is open")); } }
		else if (Mode == TEXT("stopped")) { if (!UEvoSimulationSubsystem::Get(Sim)->IsPaused()) { Fail(TEXT("time goes on")); } }
		else if (Mode == TEXT("waiting")) { if (Birth->GetNumWaiting() != FCString::Atoi(*First)) { Fail(FString::Printf(TEXT("%d waiting"), Birth->GetNumWaiting())); } }
		else if (Mode == TEXT("silence"))
		{
			const UEvoSilencePageWidget* Page = HUD->GetPages()->Make<UEvoSilencePageWidget>();
			if (!Page->IsOpen()) { Why = TEXT("no page"); return false; }
			const FEvoFall& Fall = Page->GetFall();
			const FEvoLifeRegistry& Life = Sim->GetLifeRegistry();
			const AEvoOrbitCameraPawn* Camera = Player->GetCameraPawn();
			// The last to die, counted again; its name in the farewell.
			int32 Last = INDEX_NONE;
			for (int32 I = 0; I < Life.Num(); ++I) { if (Life.Died[I] < 0.f) { Fail(TEXT("somebody lives")); break; } if (Last == INDEX_NONE || Life.Died[I] >= Life.Died[Last]) { Last = I; } }
			const FString Farewell = TextOf(*Page, TEXT("FarewellText"));
			if (Last == INDEX_NONE || Life.Ids[Last] != Fall.Animal || !Farewell.Contains(EvoNames::Of(Fall.Animal).ToString())) { Fail(TEXT("the last one is not named")); }
			// Its numbers hold together.
			int32 Counted = 0, Before = 0;
			for (int32 I = 0; I < Life.Num(); ++I) { Counted += Life.Died[I] > Fall.Start; Before += Life.Born[I] <= Fall.Start && Life.Died[I] > Fall.Start; }
			if (Counted != Fall.Deaths || Before + Fall.Births != Fall.Deaths || Fall.Start >= Fall.End || (Fall.DeathsByCause.IsValidIndex(Fall.Worst) && Fall.DeathsByCause[Fall.Worst] > Fall.Deaths)) { Fail(FString::Printf(TEXT("%d deaths, %d births, %d alive before"), Fall.Deaths, Fall.Births, Before)); }
			if (Before != Fall.High) { Fail(FString::Printf(TEXT("%d animals said, %d counted"), Fall.High, Before)); }
			FString Images;
			for (int32 I = 0; I < UEvoSilencePageWidget::MaxSteps; ++I)
			{
				const FString Title = TextOf(*Page, FString::Printf(TEXT("StepTitle%d"), I)), Line = TextOf(*Page, FString::Printf(TEXT("StepLine%d"), I));
				if (Title.IsEmpty() || Line.IsEmpty()) { Fail(FString::Printf(TEXT("image %d says nothing"), I)); }
				Images += FString::Printf(TEXT("%s (%s) > "), *Title, *Line);
			}
			// The right word: a lineage in danger is another matter.
			if (Page->Read().Contains(TEXT("danger"))) { Fail(TEXT("it speaks of danger")); }
			if (!UEvoSimulationSubsystem::Get(Sim)->IsPaused()) { Fail(TEXT("time goes on")); }
			if (Camera->GetFrozen() < 0.99f || Camera->GetPlace().TargetAltitude < 1.f) { Fail(TEXT("the planet keeps its colours, or is too close")); }
			for (const FEvoNews& One : UEvoNewsSubsystem::Get(World)->GetThread()) { if (One.Title.ToString().Contains(TEXT("planète")) || One.Title.ToString().Contains(TEXT("planet"))) { Fail(TEXT("a card says it too")); } }
			UE_LOG(LogEvolution, Display, TEXT("  silence: \"%s\" | %s| from %.0f s (%d animals) to %.0f s, %d deaths, %d births, origin %d at %.0f s"), *Farewell, *Images, Fall.Start, Fall.High, Fall.End, Fall.Deaths, Fall.Births, Fall.Cause, Fall.CauseTime);
		}
		else if (Mode == TEXT("doors"))
		{
			// In that order; the first one is the way back when, and only when, this very game was kept before the end with somebody alive.
			const UEvoSilencePageWidget* Page = HUD->GetPages()->Make<UEvoSilencePageWidget>();
			FString Doors;
			for (const UEvoSilencePageWidget::EDoor Door : Page->GetDoors()) { Doors += Door == UEvoSilencePageWidget::EDoor::Back ? TEXT("Back,") : Door == UEvoSilencePageWidget::EDoor::Sow ? TEXT("Sow,") : TEXT("Restart,"); }
			if (Doors != First + TEXT(",")) { Fail(TEXT("doors: ") + Doors); }
			const UEvoPlanetSubsystem* Planets = UEvoPlanetSubsystem::Get(World);
			const FEvoMomentCard* Card = Planets->GetCurrent() ? Planets->GetCurrent()->Moments.FindByPredicate([Page](const FEvoMomentCard& One) { return One.Number == Page->GetMoment(); }) : nullptr;
			if (First.StartsWith(TEXT("Back")) && (!Card || Card->Seconds > Page->GetFall().End || Card->Individuals < 2)) { Fail(TEXT("the way back leads nowhere")); }
			for (int32 I = 0; I < Page->GetDoors().Num(); ++I) { if (TextOf(*Page, FString::Printf(TEXT("DoorTitle%d"), I)).IsEmpty() || TextOf(*Page, FString::Printf(TEXT("DoorLine%d"), I)).IsEmpty()) { Fail(FString::Printf(TEXT("door %d says nothing"), I)); } }
			UE_LOG(LogEvolution, Display, TEXT("  doors: %s \"%s\" (%s); kept at %.0f s with %d animals"), *Doors, *TextOf(*Page, TEXT("DoorTitle0")), *TextOf(*Page, TEXT("DoorLine0")), Card ? Card->Seconds : -1.f, Card ? Card->Individuals : 0);
		}
		else if (Mode == TEXT("verdict"))
		{
			const UEvoVerdictPageWidget* Page = HUD->GetPages()->Make<UEvoVerdictPageWidget>();
			const FEvoVerdict& V = Page->GetVerdict();
			const UEvoLevelDefinition* Level = Sim->GetLevel();
			if (!Page->IsOpen() || !V.bValid || !Level) { Why = TEXT("no verdict"); return false; }
			const bool bWon = First == TEXT("won");
			const UEvoObjectiveSubsystem* Goals = UEvoObjectiveSubsystem::Get(World);
			if (V.bWon != bWon || (Sim->GetSetup().Outcome == EEvoGameOutcome::Won) != bWon) { Fail(TEXT("the wrong verdict")); }
			if (!TextOf(*Page, TEXT("KickerText")).Contains(Level->Title.ToString()) || TextOf(*Page, TEXT("TitleText")).IsEmpty()) { Fail(TEXT("it does not say of what")); }
			// One number, that of the last day, counted again.
			const UEvoObjective* Goal = bWon ? Level->Objectives.Last().Get() : Level->Objectives[Goals->GetCurrentObjectiveIndex()].Get();
			const UEvoObjective_Endure* Endure = Cast<UEvoObjective_Endure>(Goal);
			const bool bLineage = Endure && Endure->bFirstLineage;
			int32 Alive = 0;
			for (const FEvoCreature& C : Sim->GetCreatures()) { Alive += C.bAlive && (!bLineage || Sim->FindSpecies(C.SpeciesId)->LineageId == Sim->GetAllSpecies()[0].LineageId); }
			const FString Said = TextOf(*Page, bWon ? TEXT("WonNumber") : TEXT("LostNumber"));
			if (Said != FText::AsNumber(V.Have).ToString() || (Endure && (V.Have != Alive || V.Need != Endure->MinAnimals)) || (bWon ? V.Have < V.Need : V.Have >= V.Need)) { Fail(FString::Printf(TEXT("it says %s, %d of %d, for %d alive"), *Said, V.Have, V.Need, Alive)); }
			if (!bWon && Sim->GetSetup().Reason == EEvoLossReason::Time && V.Need - V.Have > 1 && !V.Title.ToString().Contains(FString::FromInt(V.Need - V.Have))) { Fail(TEXT("the title does not say how many are missing")); }
			if (!bWon && V.Story.IsEmpty()) { Fail(TEXT("nothing says what happened")); }
			// The way there, in the order of time; its numbers against the curves of the species.
			FString Way;
			float Last = -1.f;
			for (int32 I = 0; I < V.Points.Num(); ++I)
			{
				const FEvoVerdictPoint& Point = V.Points[I];
				if (Point.Time < Last || TextOf(*Page, FString::Printf(TEXT("PointTitle%d"), I)).IsEmpty() || TextOf(*Page, FString::Printf(TEXT("PointLine%d"), I)).IsEmpty()) { Fail(FString::Printf(TEXT("moment %d"), I)); }
				Last = Point.Time;
				Way += FString::Printf(TEXT("%s (%s, %.0f s) > "), *Point.Title.ToString(), *Point.Line.ToString(), Point.Time);
				if (Point.Kind != FEvoVerdictPoint::EKind::Worst && Point.Kind != FEvoVerdictPoint::EKind::Peak) { continue; }
				// Every curve of every species, one sample at a time: none goes beyond, but for what happened between two samples.
				for (float Time = 40.f; Time < Sim->GetSetup().EndTime - 24.f; Time += 5.f)
				{
					int32 Then = 0;
					for (const FEvoSpecies& S : Sim->GetAllSpecies())
					{
						const int32 At = FMath::RoundToInt((Time - S.FoundedTime) / FMath::Max(S.HistorySampleInterval, 0.1f)) - 1;
						if ((!bLineage || S.LineageId == Sim->GetAllSpecies()[0].LineageId) && S.PopulationHistory.IsValidIndex(At)) { Then += FMath::RoundToInt(S.PopulationHistory[At]); }
					}
					const int32 Slack = 3 + Point.Alive / 12;
					if (Then > 0 && (Point.Kind == FEvoVerdictPoint::EKind::Worst ? Then < Point.Alive - Slack : Then > Point.Alive + Slack)) { Fail(FString::Printf(TEXT("%d alive at %.0f s, beyond %d"), Then, Time, Point.Alive)); break; }
				}
			}
			if (V.Points.Num() < 3 || V.Points[0].Kind != FEvoVerdictPoint::EKind::Start || V.Points.Last().Kind != FEvoVerdictPoint::EKind::End) { Fail(TEXT("the way there is not whole")); }
			// Where it turned can be read again.
			FEvoStory Story;
			if (V.Turning == INDEX_NONE || !EvoChronicleTell::Read(World, *Sim, V.Turning, Story)) { Fail(TEXT("the turning point leads nowhere")); }
			if (!UEvoSimulationSubsystem::Get(Sim)->IsPaused()) { Fail(TEXT("time goes on")); }
			// The scene: one of them, in daylight; in the evening, hardly any colour left.
			const AEvoOrbitCameraPawn* Camera = Player->GetCameraPawn();
			if (Alive > 0 && (Page->ShowsPlanet() || Player->GetFollowedCreature() != Page->GetWitness())) { Fail(TEXT("nobody in the scene")); }
			if (bWon ? Camera->GetFrozen() > 0.01f : Camera->GetFrozen() < 0.5f) { Fail(TEXT("the wrong light")); }
			UE_LOG(LogEvolution, Display, TEXT("  verdict: \"%s\" %d / %d \"%s\" | \"%s\" | %s| %s"), *V.Title.ToString(), V.Have, V.Need, *V.Counted.ToString(), *V.Story.ToString(), *Way, *V.Record.ToString());
		}
		else if (Mode == TEXT("alive")) { if (Sim->GetTotalPopulation() < 2 || HUD->IsPageOpen()) { Fail(FString::Printf(TEXT("%d animals"), Sim->GetTotalPopulation())); } }
		else if (Mode == TEXT("sowing"))
		{
			// The tool is in hand, it can be paid, the planet has its colours again.
			const UEvoPowerDefinition* Tool = Player->GetSelectedPower();
			const UEvoPowerSubsystem* Powers = UEvoPowerSubsystem::Get(World);
			if (HUD->IsPageOpen() || !Tool || !Tool->FindAction<UEvoAction_IntroduceSpecies>()) { Fail(TEXT("no tool in hand")); }
			else if (Powers->UsesDivineEnergy() && Powers->GetEnergy() < Powers->GetCost(Tool)) { Fail(TEXT("it cannot be paid")); }
			if (Player->GetCameraPawn()->GetFrozen() > 0.01f) { Fail(TEXT("the colours did not come back")); }
		}
		else { Fail(TEXT("unknown check")); }
		return Why.IsEmpty();
	}

	static FAutoConsoleCommandWithWorldAndArgs CheckCommand(TEXT("evo.CheckMoment"), TEXT("evo.CheckMoment before|after|mark|same|scene|meeting|named <name>|closed|stopped|waiting <n>|silence|doors <Back,Sow,Restart>|sowing|alive|verdict <won|lost>"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			FString Why;
			const bool bOK = World && Check(World, Args, Why);
			if (!Why.IsEmpty()) { UE_LOG(LogEvolution, Warning, TEXT("  moment %s: %s"), Args.IsEmpty() ? TEXT("") : *Args[0], *Why); }
			UE_LOG(LogEvolution, Display, TEXT("evo.CheckMoment %s: %s"), Args.IsEmpty() ? TEXT("") : *Args[0], bOK ? TEXT("PASSED") : TEXT("FAILED"));
		}));

	/** A cold that comes for good, as in the challenge of the long winter: the climate is what ends them. */
	static FAutoConsoleCommandWithWorldAndArgs WinterCommand(TEXT("evo.Winter"), TEXT("evo.Winter <degrees per minute> <most>: the climate of the whole planet changes (test worlds only)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (UEvoSimulation* Sim = UEvoSimulation::Get(World); Sim && Args.Num() > 1) { Sim->SetClimateDrift(FCString::Atof(*Args[0]), FCString::Atof(*Args[1])); }
		}));

	/** One after the other, of one cause: what the page of the silence says of ends that take too long to wait for. */
	static FAutoConsoleCommandWithWorldAndArgs EndCommand(TEXT("evo.EndBy"), TEXT("evo.EndBy Starvation|OldAge|Predation|Catastrophe|Disease: every animal dies of it, one after the other (test worlds only)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UEvoSimulation* Sim = UEvoSimulation::Get(World);
			const int64 Cause = Args.IsEmpty() ? INDEX_NONE : StaticEnum<EEvoDeathCause>()->GetValueByNameString(Args[0]);
			if (!Sim || Cause == INDEX_NONE) { UE_LOG(LogEvolution, Error, TEXT("evo.EndBy: no such cause")); return; }
			for (int32 Guard = 0; Guard < 4000 && Sim->GetTotalPopulation() > 0; ++Guard)
			{
				const FEvoCreature* One = Sim->GetCreatures().FindByPredicate([](const FEvoCreature& C) { return C.bAlive; });
				if (One) { FEvoSimulationLab(*Sim).Kill(One->Id, static_cast<EEvoDeathCause>(Cause)); }
				Sim->RunFor(4.f * Sim->GetStepDuration());
			}
			UE_LOG(LogEvolution, Display, TEXT("evo.EndBy %s: %d animals left at %.0f s"), *Args[0], Sim->GetTotalPopulation(), Sim->GetSimTime());
		}));

	/** The gestures of the page. */
	static FAutoConsoleCommandWithWorldAndArgs BirthCommand(TEXT("evo.Birth"), TEXT("evo.Birth again [species]|all|type <name>: shows the birth of a species again, of all those that live, or types a name in its page"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			const AEvoPlayerController* Player = World ? Cast<AEvoPlayerController>(World->GetFirstPlayerController()) : nullptr;
			UEvoHUDWidget* HUD = Player ? Player->GetHUDWidget() : nullptr;
			const UEvoSimulation* Sim = UEvoSimulation::Get(World);
			if (!HUD || !Sim || Args.IsEmpty()) { return; }
			if (Args[0] == TEXT("type")) { HUD->GetPages()->Make<UEvoBirthPageWidget>()->Type(FString::JoinBy(TArrayView<const FString>(Args).RightChop(1), TEXT(" "), [](const FString& S) { return S; })); return; }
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
