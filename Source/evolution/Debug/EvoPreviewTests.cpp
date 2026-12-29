// Evolution — the preview of a planet that is not played yet: the same planet as the game gives, sliders that never jump, and what it costs (scripted runs only).

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING
#include "Game/EvoPlayerController.h"
#include "Core/EvoSettings.h"
#include "Core/EvoTypes.h"
#include "Simulation/EvoLevelDefinition.h"
#include "Planet/EvoGlobePainter.h"
#include "Planet/EvoPlanet.h"
#include "Planet/EvoPlanetPreview.h"
#include "Planet/EvoPlanetSliders.h"
#include "Planet/EvoPlanetTerrainComponent.h"
#include "Save/EvoSaveSubsystem.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationSnapshot.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "UI/EvoComponentsWidget.h"
#include "Narrative/EvoNames.h"
#include "Containers/Ticker.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformProcess.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UObjectIterator.h"

namespace EvoPreviewTests
{
	struct FTest
	{
		TWeakObjectPtr<UWorld> World;
		TStrongObjectPtr<UEvoPlanetPreview> Preview;
		TArray<FEvoGameSetup> Setups;
		TArray<FString> Names;
		FEvoPlanetModel Model;
		int32 At = 0, Frame = 0;
		bool bOK = true;

		void Check(bool bGood, const FString& What) { if (!bGood) { bOK = false; UE_LOG(LogEvolution, Warning, TEXT("  preview: %s"), *What); } }
	};

	static UEvoLevelDefinition* Sandbox() { return UEvoProjectSettings::Get().DefaultLevel.LoadSynchronous(); }

	static AEvoPlanet* PlanetOf(UWorld* World)
	{
		const AEvoPlayerController* Player = World ? Cast<AEvoPlayerController>(World->GetFirstPlayerController()) : nullptr;
		return Player ? Player->GetPlanet() : nullptr;
	}

	static FEvoGameSetup Made(const FEvoPlanetSliders& Sliders, int32 Seed, FName WorldId = NAME_None)
	{
		FEvoGameSetup Setup;
		Setup.Seed = Seed;
		Setup.World = WorldId;
		const FEvoStartWorld* Start = Sandbox()->FindStart(WorldId);
		Setup.bOwnPlanet = Sliders.Apply(Start ? Start->Planet : Sandbox()->Planet, Setup.Planet);
		return Setup;
	}

	/** Every world of the sandbox: untouched sliders change nothing, moved ones go one way without a jump, and what they give is told apart. */
	static void Sliders(FTest& T)
	{
		TArray<TPair<FString, FEvoPlanetGenParams>> Worlds = { { TEXT("default"), Sandbox()->Planet } };
		for (const FEvoStartWorld& W : Sandbox()->Starts) { Worlds.Emplace(W.Id.ToString(), W.Planet); }
		for (const TPair<FString, FEvoPlanetGenParams>& W : Worlds)
		{
			const FEvoPlanetSliders At = FEvoPlanetSliders::Read(W.Value);
			FEvoPlanetGenParams Out;
			T.Check(!At.Apply(W.Value, Out) && Out.Print() == W.Value.Print(), W.Key + TEXT(": untouched sliders change the planet"));
			UE_LOG(LogEvolution, Display, TEXT("  %s: water %.2f (%s), warmth %.2f (%s), relief %.2f (%s)"), *W.Key, At.Water, *FEvoPlanetSliders::GetWaterWord(At.Water).ToString(), At.Warmth,
				*FEvoPlanetSliders::GetWarmthWord(At.Warmth).ToString(), At.Relief, *FEvoPlanetSliders::GetReliefWord(At.Relief).ToString());
			for (int32 Which = 0; Which < 3; ++Which)
			{
				FEvoPlanetGenParams Last;
				float Jump = 0.f;
				bool bUp = true;
				for (int32 I = 0; I <= 400; ++I)
				{
					FEvoPlanetSliders S = At;
					(Which == 0 ? S.Water : Which == 1 ? S.Warmth : S.Relief) = I / 400.f;
					FEvoPlanetGenParams P;
					S.Apply(W.Value, P);
					if (I > 0)
					{
						const float Step = Which == 0 ? P.OceanCoverage - Last.OceanCoverage : Which == 1 ? (P.GlobalTemperatureOffset - Last.GlobalTemperatureOffset) / 24.f : 0.5f * (P.LandHeight - Last.LandHeight + P.RidgeStrength - Last.RidgeStrength);
						bUp &= Step >= -1e-4f;
						Jump = FMath::Max(Jump, FMath::Abs(Step));
						const bool bOthers = (Which == 0 || P.OceanCoverage == Last.OceanCoverage) && (Which == 1 || P.GlobalTemperatureOffset == Last.GlobalTemperatureOffset) && (Which == 2 || (P.LandHeight == Last.LandHeight && P.RidgeStrength == Last.RidgeStrength));
						bUp &= bOthers;
					}
					Last = P;
				}
				T.Check(bUp && Jump < 0.02f, FString::Printf(TEXT("%s: slider %d goes back, touches another number or jumps by %.3f"), *W.Key, Which, Jump));
			}
			// Moved, then put back where it stood.
			FEvoPlanetSliders S = At;
			S.Water = FMath::Min(1.f, At.Water + 0.2f);
			const bool bMoved = S.Apply(W.Value, Out);
			const uint32 Print = Out.Print();
			S.Water = At.Water;
			T.Check((bMoved || At.Water > 0.99f) && !S.Apply(W.Value, Out), W.Key + TEXT(": a slider put back leaves something"));
			T.Check(At.Water > 0.99f || Print != W.Value.Print(), W.Key + TEXT(": two planets, one print"));
		}
		FEvoGameSetup Plain, Own = Made({ 0.9f, 0.5f, 0.4f }, 8919);
		Plain.Seed = 8919;
		T.Check(Plain.GetPrint() == 0 && Own.GetPrint() != 0 && EvoNames::OfPlanet(8919, NAME_None, Plain.GetPrint()).ToString() == EvoNames::OfPlanet(8919).ToString()
			&& EvoNames::OfPlanet(8919, NAME_None, Own.GetPrint()).ToString() != EvoNames::OfPlanet(8919).ToString(), TEXT("names: an untouched planet must keep its own, a planet of one's own must have another"));
	}

	/** The planet painted before the game against the planet of the game: same world, same map, texel by texel. */
	static bool Same(TSharedRef<FTest> T, float)
	{
		UWorld* World = T->World.Get();
		AEvoPlanet* Planet = PlanetOf(World);
		UEvoSimulation* Sim = World ? UEvoSimulation::Get(World) : nullptr;
		if (!Planet || !Sim) { return false; }
		if (!T->Setups.IsValidIndex(T->At))
		{
			UE_LOG(LogEvolution, Display, TEXT("evo.TestPreview same: %s"), T->bOK ? TEXT("PASSED") : TEXT("FAILED"));
			return false;
		}
		const FEvoGameSetup& Setup = T->Setups[T->At];
		const FString& Name = T->Names[T->At];
		const FEvoPlanetModel* Model = Name == TEXT("model") ? &T->Model : nullptr;
		if (T->Frame == 0)
		{
			T->Preview->Ask(Sandbox(), Setup, Model);
			FEvoGameSetup Empty = Setup;
			Empty.bWithLife = false;
			Sim->StartGame(Sandbox(), Empty, Model);
			UEvoSimulationSubsystem::Get(Sim)->SetTimeSpeed(EEvoTimeSpeed::Paused);
		}
		T->Preview->Update(Planet);
		// The planet on the screen takes a few frames to be made again.
		if (++T->Frame < 12 || !T->Preview->IsSettled()) { return T->Frame < 900; }
		const UEvoSimulation* Shown = T->Preview->GetShown();
		T->Check(Shown && Shown->ComputeStateChecksum() == Sim->ComputeStateChecksum() && Shown->ComputeFieldChecksum() == Sim->ComputeFieldChecksum(), Name + TEXT(": another world than that of the game"));
		TArray<FColor> Before, After;
		if (Shown)
		{
			FEvoGlobePainter A(1024), B(1024);
			A.StartFrom(*Shown, *Planet, T->Preview->Woods);
			B.Start(*Planet, T->Preview->Woods);
			while (A.IsBusy() || B.IsBusy())
			{
				if (A.IsBusy() && A.Collect(Before)) {}
				if (B.IsBusy() && B.Collect(After)) {}
				FPlatformProcess::Sleep(0.001f);
			}
		}
		int32 Other = 0, Worst = 0, Land = 0;
		for (int32 I = 0; I < FMath::Min(Before.Num(), After.Num()); ++I)
		{
			const int32 Gap = FMath::Max(FMath::Max(FMath::Abs(Before[I].R - After[I].R), FMath::Abs(Before[I].G - After[I].G)), FMath::Max(FMath::Abs(Before[I].B - After[I].B), FMath::Abs(Before[I].A - After[I].A)));
			Other += Gap > 0;
			Worst = FMath::Max(Worst, Gap);
			Land += After[I].A > 127;
		}
		T->Check(Before.Num() == 1024 * 512 && After.Num() == Before.Num() && Worst <= 1, FString::Printf(TEXT("%s: %d texels differ, by %d at most"), *Name, Other, Worst));
		UE_LOG(LogEvolution, Display, TEXT("  %s: %d %% of land, %d texels differ by %d at most; shaped in %.1f ms, painted in %.0f and %.0f ms"), *Name, Land * 100 / FMath::Max(1, After.Num()), Other, Worst, T->Preview->GetShapeMs(),
			T->Preview->GetQuickMs(), T->Preview->GetFineMs());
		T->Frame = 0;
		++T->At;
		return true;
	}

	/** What differs between two moments that should be the same. */
	static FString Gap(const FEvoSimulationSnapshot& A, const FEvoSimulationSnapshot& B)
	{
		FString Out;
		for (TFieldIterator<FProperty> It(FEvoSimulationSnapshot::StaticStruct()); It; ++It)
		{
			if (It->Identical_InContainer(&A, &B)) { continue; }
			Out += TEXT(" ") + It->GetName();
			if (It->GetFName() != TEXT("Creatures")) { continue; }
			for (int32 I = 0; I < FMath::Min(A.Creatures.Num(), B.Creatures.Num()); ++I)
			{
				FString Fields;
				for (TFieldIterator<FProperty> C(FEvoCreatureSave::StaticStruct()); C; ++C)
				{
					if (C->Identical_InContainer(&A.Creatures[I], &B.Creatures[I])) { continue; }
					FString V, W;
					C->ExportTextItem_InContainer(V, &A.Creatures[I], nullptr, nullptr, PPF_None);
					C->ExportTextItem_InContainer(W, &B.Creatures[I], nullptr, nullptr, PPF_None);
					Fields += FString::Printf(TEXT(" %s %s/%s"), *C->GetName(), *V.Left(24), *W.Left(24));
				}
				if (!Fields.IsEmpty()) { Out += FString::Printf(TEXT(" [animal %d:%s]"), I, *Fields); break; }
			}
		}
		return Out;
	}

	/** A planet of one's own kept in a save goes on exactly as if it had never been closed, and so does the planet shaped from it. */
	static void Saves(FTest& T)
	{
		UWorld* World = T.World.Get();
		UEvoSimulation* Sim = UEvoSimulation::Get(World);
		UEvoSaveSubsystem* Saves = World->GetGameInstance()->GetSubsystem<UEvoSaveSubsystem>();
		const FEvoGameSetup Setup = Made({ 0.86f, 0.2f, 0.95f }, 8919);
		T.Check(Setup.bOwnPlanet, TEXT("nothing moved"));
		Sim->StartGame(Sandbox(), Setup);
		Sim->RunFor(60.f);
		const float Offset = Sim->GetPlanetParams().GlobalTemperatureOffset;
		const uint32 Kept = Sim->ComputeStateChecksum(), Print = Sim->GetSetup().GetPrint();
		T.Check(FMath::IsNearlyEqual(Offset, Setup.Planet.GlobalTemperatureOffset) && Saves->SaveWorldToSlot(World, TEXT("EvoPreviewTest")), TEXT("it is not kept"));
		FEvoPlanetModel Model;
		Sim->CapturePlanet(Model);
		Sim->RunFor(120.f);
		const uint32 Later = Sim->ComputeStateChecksum();
		// Another planet in between: nothing of the first must be left in memory.
		FEvoGameSetup Plain;
		Plain.Seed = 5;
		Sim->StartGame(Sandbox(), Plain);
		T.Check(!Sim->GetSetup().bOwnPlanet && Sim->GetPlanetParams().GlobalTemperatureOffset == Sandbox()->Planet.GlobalTemperatureOffset, TEXT("the next game inherits the sliders"));
		T.Check(Saves->LoadWorldFromSlot(World, TEXT("EvoPreviewTest")) && Sim->ComputeStateChecksum() == Kept && Sim->GetSetup().GetPrint() == Print && Sim->GetPlanetParams().GlobalTemperatureOffset == Offset, TEXT("it comes back different"));
		Sim->RunFor(120.f);
		T.Check(Sim->ComputeStateChecksum() == Later, TEXT("it does not go on the same after a save"));
		// A moment put back goes on exactly as the game that was never left, on a populated world too; if not, what leaves first.
		for (const TPair<const TCHAR*, float>& Case : { TPair<const TCHAR*, float>(TEXT("own planet"), 60.f), TPair<const TCHAR*, float>(TEXT("populated"), 720.f) })
		{
			FEvoGameSetup Crowd;
			Crowd.Seed = 64352;
			Crowd.bFreeEvolution = true;
			Sim->StartGame(Sandbox(), Case.Value > 100.f ? Crowd : Setup);
			Sim->RunFor(Case.Value);
			FEvoSimulationSnapshot Then, One, Two;
			Sim->CaptureSnapshot(Then);
			Sim->RunFor(120.f);
			Sim->CaptureSnapshot(One);
			const uint32 Straight = Sim->ComputeStateChecksum(), Fields = Sim->ComputeFieldChecksum();
			Sim->RestoreSnapshot(Sandbox(), Then);
			Sim->RunFor(120.f);
			Sim->CaptureSnapshot(Two);
			const bool bSame = Sim->ComputeStateChecksum() == Straight && Sim->ComputeFieldChecksum() == Fields;
			T.Check(bSame, FString::Printf(TEXT("%s: 120 s after the moment, another world:%s"), Case.Key, bSame ? TEXT("") : *Gap(One, Two).Left(900)));
			UE_LOG(LogEvolution, Display, TEXT("  %s: %d animals at the moment, %d two minutes later, %s"), Case.Key, Then.Creatures.Num(), One.Creatures.Num(), bSame ? TEXT("the same with or without leaving") : TEXT("not the same"));
		}
		FEvoGameSetup Again;
		Again.Seed = 77;
		Sim->StartGame(Sandbox(), Again, &Model);
		T.Check(Sim->GetSetup().bOwnPlanet && Sim->GetPlanetParams().GlobalTemperatureOffset == Offset && Sim->GetSetup().ModelPrint != 0, TEXT("a model loses the sliders of its planet"));
		UEvoSimulationSubsystem::Get(Sim)->SetTimeSpeed(EEvoTimeSpeed::Paused);
	}

	/** One slider moved at every frame, then left alone. Alone on the machine. */
	struct FCost { double Start = 0., Last = 0.; int32 Phase = 0; TArray<float> Quiet, Moving; float Shape = 0.f, Quick = 0.f, Fine = 0.f, Settled = 0.f; int32 Shaped = 0; double Left = 0.; };
	static bool Cost(TSharedRef<FCost> C, TWeakObjectPtr<UWorld> World, float)
	{
		UEvoComponentsWidget* Page = nullptr;
		for (TObjectIterator<UEvoComponentsWidget> It; It; ++It) { if (It->GetWorld() == World.Get() && It->IsInViewport()) { Page = *It; } }
		if (!Page) { UE_LOG(LogEvolution, Warning, TEXT("evo.TestPreview cost: open the page first (evo.Components planet)")); return false; }
		const UEvoPlanetPreview* Preview = Page->GetPreview();
		const double Now = FPlatformTime::Seconds(), Since = Now - C->Start;
		if (C->Last > 0.) { (C->Phase == 0 ? C->Quiet : C->Moving).Add(float((Now - C->Last) * 1000.)); }
		C->Last = Now;
		if (C->Phase == 0 && Since > 3.) { C->Phase = 1; C->Shaped = Preview ? Preview->GetNumShaped() : 0; }
		if (C->Phase == 1)
		{
			const float P = 0.5f + 0.48f * FMath::Sin(float(Since) * 1.7f);
			Page->MoveSliders(P, -1.f, 1.f - P, 0);
			if (Preview) { C->Shape = FMath::Max(C->Shape, Preview->GetShapeMs()); C->Quick = FMath::Max(C->Quick, Preview->GetQuickMs()); }
			if (Since > 9.) { C->Phase = 2; C->Left = Now; C->Shaped = Preview->GetNumShaped() - C->Shaped; }
			return true;
		}
		if (C->Phase == 2)
		{
			if (!Preview->IsSettled() && Now - C->Left < 10.) { return true; }
			C->Settled = float(Now - C->Left);
			C->Fine = Preview->GetFineMs();
			auto Tell = [](TArray<float>& F) { F.Sort(); double Sum = 0.; for (const float V : F) { Sum += V; } return FString::Printf(TEXT("mean %.2f ms, 99th %.2f, longest %.2f"), Sum / FMath::Max(1, F.Num()), F[F.Num() * 99 / 100], F.Last()); };
			UE_LOG(LogEvolution, Display, TEXT("evo.TestPreview cost: page at rest: %s; slider moving: %s"), *Tell(C->Quiet), *Tell(C->Moving));
			UE_LOG(LogEvolution, Display, TEXT("evo.TestPreview cost: %d planets in 6 s, each shaped in %.1f ms at most on the game thread, painted in %.0f ms elsewhere; fine map %.0f ms, there %.2f s after the hand let go"), C->Shaped, C->Shape, C->Quick, C->Fine, C->Settled);
			return false;
		}
		return true;
	}

	static FAutoConsoleCommandWithWorldAndArgs TestCommand(TEXT("evo.TestPreview"), TEXT("evo.TestPreview sliders|same|saves|cost: planets before their first day (scripted runs only)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UEvoSimulation* Sim = UEvoSimulation::Get(World);
			if (!Sim || !UEvoProjectSettings::IsScriptedRun()) { return; }
			const FString Step = Args.IsEmpty() ? TEXT("sliders") : Args[0];
			TSharedRef<FTest> T = MakeShared<FTest>();
			T->World = World;
			if (Step == TEXT("cost"))
			{
				TSharedRef<FCost> C = MakeShared<FCost>();
				C->Start = FPlatformTime::Seconds();
				FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([C, Weak = TWeakObjectPtr<UWorld>(World)](float Dt) { return Cost(C, Weak, Dt); }));
				return;
			}
			if (Step == TEXT("same"))
			{
				T->Preview = TStrongObjectPtr<UEvoPlanetPreview>(NewObject<UEvoPlanetPreview>());
				auto Add = [&T](const TCHAR* Name, const FEvoGameSetup& Setup) { T->Names.Add(Name); T->Setups.Add(Setup); };
				// A planet shaped by hand first: its model is what the menu will show too.
				FEvoGameSetup Plain;
				Plain.Seed = 4242;
				Sim->StartGame(Sandbox(), Made({ 0.62f, 0.4f, 0.8f }, 4242));
				for (int32 Cell = 0; Cell < Sim->GetNumCells(); Cell += 7) { Sim->ChangeAltitude({ Cell }, { 1.f }, 0.35f); }
				Sim->CapturePlanet(T->Model);
				Add(TEXT("untouched"), Made(FEvoPlanetSliders::Read(Sandbox()->Planet), 64352));
				Add(TEXT("dry and high"), Made({ 0.2f, 0.75f, 1.f }, 64352));
				Add(TEXT("ocean and frozen"), Made({ 0.92f, 0.f, 0.5f }, 8919));
				Add(TEXT("flat"), Made({ 0.5f, 0.5f, 0.f }, 1000));
				Add(TEXT("model"), Plain);
				for (const FEvoStartWorld& W : Sandbox()->Starts) { FEvoGameSetup S; S.World = W.Id; S.Seed = 777; Add(*W.Id.ToString(), S); }
				FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([T](float Dt) { return Same(T, Dt); }));
				return;
			}
			if (Step == TEXT("saves")) { Saves(*T); }
			else { Sliders(*T); }
			UE_LOG(LogEvolution, Display, TEXT("evo.TestPreview %s: %s"), *Step, T->bOK ? TEXT("PASSED") : TEXT("FAILED"));
		}));

	/** The planet on the screen itself, changed again and again: what the frames that follow cost (works in the menu too). */
	static FAutoConsoleCommandWithWorldAndArgs WorldCostCommand(TEXT("evo.WorldCost"), TEXT("evo.WorldCost <n> [seconds between two]: another planet on the screen n times; milliseconds of the start, then of the frames that follow (scripted runs only)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UEvoSimulation* Sim = UEvoSimulation::Get(World);
			if (!UEvoProjectSettings::IsScriptedRun() || !Sim || !Sim->HasWorld()) { return; }
			struct FRun { int32 Left = 0, Frame = -1, Seed = 0; float Every = 1.f; double Last = 0., Next = 0.; float Start = 0.f; TArray<float> Frames; };
			TSharedRef<FRun> Run = MakeShared<FRun>();
			Run->Left = Args.IsEmpty() ? 5 : FCString::Atoi(*Args[0]);
			Run->Every = Args.IsValidIndex(1) ? FCString::Atof(*Args[1]) : 1.f;
			Run->Seed = Sim->GetSeed();
			TWeakObjectPtr<UWorld> Weak = World;
			FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Run, Weak](float)
			{
				UEvoSimulation* Now = Weak.IsValid() ? UEvoSimulation::Get(Weak.Get()) : nullptr;
				if (!Now) { return false; }
				const double Time = FPlatformTime::Seconds();
				if (Run->Frame >= 0) { Run->Frames.Add(float((Time - Run->Last) * 1000.)); ++Run->Frame; }
				Run->Last = Time;
				if (Time < Run->Next) { return true; }
				if (Run->Frame >= 0)
				{
					FString First;
					for (int32 I = 0; I < FMath::Min(10, Run->Frames.Num()); ++I) { First += FString::Printf(TEXT("%.1f "), Run->Frames[I]); }
					TArray<float> Sorted = Run->Frames;
					Sorted.Sort();
					UE_LOG(LogEvolution, Display, TEXT("evo.WorldCost: started in %.1f ms; first frames %s... worst %.1f, median %.1f, %d frames"), Run->Start, *First, Sorted.Last(), Sorted[Sorted.Num() / 2], Sorted.Num());
				}
				if (Run->Frame >= 0) { for (TObjectIterator<UEvoPlanetTerrainComponent> It; It; ++It) { if (It->GetWorld() == Weak.Get()) { UE_LOG(LogEvolution, Display, TEXT("  ground %08x, seed %d"), It->GetGeometryPrint(), Run->Seed); } } }
				if (Run->Left-- <= 0) { UE_LOG(LogEvolution, Display, TEXT("evo.WorldCost: done")); return false; }
				FEvoGameSetup Setup = Now->GetSetup();
				Setup.Seed = Run->Seed = Run->Seed + 1;
				Setup.bWithLife = false;
				UEvoLevelDefinition* Level = Now->GetLevel();
				Now->StartGame(Level, Setup, nullptr);
				Run->Start = float((FPlatformTime::Seconds() - Time) * 1000.);
				Run->Last = FPlatformTime::Seconds();
				Run->Next = Time + Run->Every;
				Run->Frame = 0;
				Run->Frames.Reset();
				return true;
			}));
		}));

	static FAutoConsoleCommandWithWorldAndArgs SlidersCommand(TEXT("evo.Sliders"), TEXT("evo.Sliders <water> <warmth> <relief> [seed]: moves those of the page of evo.Components planet (below 0: as it is)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			auto Number = [&Args](int32 I) { return Args.IsValidIndex(I) ? FCString::Atof(*Args[I]) : -1.f; };
			for (TObjectIterator<UEvoComponentsWidget> It; It; ++It) { if (It->GetWorld() == World && It->IsInViewport()) { It->MoveSliders(Number(0), Number(1), Number(2), int32(Number(3))); } }
		}));
}
#endif
