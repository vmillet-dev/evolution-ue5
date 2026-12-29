// Evolution — checks of the options: each choice does what it says, at once, and none touches the world that is simulated (scripted runs only: nothing is written).

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING
#include "Core/EvoInputConfig.h"
#include "Core/EvoOptions.h"
#include "Planet/EvoOrbitCameraPawn.h"
#include "Game/EvoPlayerController.h"
#include "Core/EvoSettings.h"
#include "Core/EvoTypes.h"
#include "Creatures/EvoCreatureRendererComponent.h"
#include "Objectives/EvoObjectiveSubsystem.h"
#include "Planet/EvoPlanet.h"
#include "Powers/EvoPowerDefinition.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "UI/EvoKeys.h"
#include "UI/EvoNewsSubsystem.h"
#include "UI/EvoOptionsPageWidget.h"
#include "UI/EvoUIStyle.h"
#include "Engine/Engine.h"
#include "Engine/UserInterfaceSettings.h"
#include "Engine/World.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/IConsoleManager.h"
#include "InputMappingContext.h"
#include "Internationalization/Culture.h"
#include "Scalability.h"

namespace EvoOptionTests
{
	static bool bOK = true;
	static void Check(bool bGood, const FString& What) { if (!bGood) { bOK = false; UE_LOG(LogEvolution, Warning, TEXT("  options: %s"), *What); } }

	static void Values(UWorld* World)
	{
		UEvoSimulation* Sim = UEvoSimulation::Get(World);
		AEvoPlayerController* Player = Cast<AEvoPlayerController>(World->GetFirstPlayerController());
		UEvoPowerSubsystem* Powers = UEvoPowerSubsystem::Get(World);
		UEvoNewsSubsystem* News = UEvoNewsSubsystem::Get(World);
		if (!Sim || !Player || !Powers || !News || Sim->GetCreatures().IsEmpty()) { Check(false, TEXT("no game")); return; }
		UEvoSimulationSubsystem::Get(Sim)->SetTimeSpeed(EEvoTimeSpeed::Paused);
		const uint32 Before = Sim->ComputeStateChecksum();
		auto Set = [World](const TCHAR* Name, int32 Index) { Check(UEvoOptionsPageWidget::Set(World, Name, Index), FString::Printf(TEXT("%s %d is refused"), Name, Index)); };

		// Quality: fewer shadows, never another light.
		for (int32 Q = 2; Q >= 0; --Q)
		{
			Set(TEXT("Quality"), Q);
			const Scalability::FQualityLevels Now = Scalability::GetQualityLevels();
			Check(Now.ShadowQuality == Q + 1 && Now.GlobalIlluminationQuality >= 2 && Now.PostProcessQuality >= 2 && Now.TextureQuality == 3, FString::Printf(TEXT("quality %d: shadows %d, light %d, finish %d"), Q, Now.ShadowQuality, Now.GlobalIlluminationQuality, Now.PostProcessQuality));
		}
		Set(TEXT("Quality"), 2);
		const int32 Rates[] = { 60, 120, 144, 0 };
		for (int32 I = 0; I < 4; ++I)
		{
			Set(TEXT("Rate"), I);
			Check(FMath::IsNearlyEqual(GEngine->GetMaxFPS(), float(Rates[I]), 0.5f), FString::Printf(TEXT("%d frames asked for, %.0f at most"), Rates[I], GEngine->GetMaxFPS()));
			Check(UEvoOptions::GetTargetFrames(144.f) == (Rates[I] == 60 ? 60.f : Rates[I] == 120 ? 120.f : 144.f), TEXT("the simulation does not follow the frames"));
		}
		Set(TEXT("Grass"), 0);
		const float Little = UEvoOptions::GetGrassShare();
		Set(TEXT("Grass"), 2);
		Check(Little < 1.f && UEvoOptions::GetGrassShare() > 1.f, TEXT("the grass does not follow"));
		Set(TEXT("Grass"), 1);

		// Playing.
		Set(TEXT("Keep"), 1);
		Check(UEvoOptions::GetKeepSeconds(120.f) == 300.f, TEXT("automatic saving does not follow"));
		Set(TEXT("Keep"), 0);
		Check(UEvoOptions::GetKeepSeconds(17.f) == 17.f, TEXT("the value of the project is lost"));
		const UEvoPowerDefinition *Danger = nullptr, *Sea = nullptr;
		for (const UEvoPowerDefinition* One : Powers->GetAvailablePowers()) { if (One->bRequiresConfirmation && !One->IsGlobalTool()) { Danger = One; } if (One->IsGlobalTool()) { Sea = One; } }
		if (Check(Danger && Sea, TEXT("no dangerous tool here")), Danger && Sea)
		{
			Set(TEXT("Confirm"), 0);
			Check(!Powers->NeedsConfirmation(Danger, FEvoStakes()) && Powers->NeedsConfirmation(Sea, FEvoStakes()), TEXT("without a second click: the wonders, never the sea"));
			Set(TEXT("Confirm"), 1);
			Check(Powers->NeedsConfirmation(Danger, FEvoStakes()), TEXT("the second click does not come back"));
		}
		auto Tell = [News](EEvoNewsSize Size) { FEvoNews One; One.Size = Size; One.Title = FText::AsCultureInvariant(TEXT("Test")); const int32 Told = News->GetTold(Size); News->Tell(MoveTemp(One)); return News->GetTold(Size) > Told; };
		for (int32 T = 0; T < 3; ++T)
		{
			Set(TEXT("Told"), T);
			Check(Tell(EEvoNewsSize::Large) && Tell(EEvoNewsSize::Medium) == (T >= 1) && Tell(EEvoNewsSize::Small) == (T >= 2), FString::Printf(TEXT("announcements %d: not those asked for"), T));
			const int32 Cards = News->GetTold(EEvoNewsSize::Medium);
			News->Tell(UEvoNewsSubsystem::WriteRefusal(FText::AsCultureInvariant(TEXT("Test"))));
			Check(News->GetTold(EEvoNewsSize::Medium) == Cards + 1, TEXT("a planet that is no longer saved must always be told"));
		}
		News->Clear();

		// Reading.
		Set(TEXT("Scale"), 0);
		Check(FMath::IsNearlyEqual(GetDefault<UUserInterfaceSettings>()->ApplicationScale, 0.9f, 0.001f), TEXT("the interface keeps its size"));
		Set(TEXT("Scale"), 1);
		Set(TEXT("Contrast"), 1);
		Check(UEvoUIStyle::Get().GlassOpacity > 0.95f && UEvoUIStyle::Get().Quiet != UEvoUIStyle::GetPlain().Quiet, TEXT("the contrast is the same"));
		Set(TEXT("Contrast"), 0);
		Check(&UEvoUIStyle::Get() == &UEvoUIStyle::GetPlain(), TEXT("the contrast stays"));

		// Colours of the species: another scale on the screen, the same hue in the genomes; neighbours of the round of hues always told apart by how light they are or by the
		// colour those eyes see.
		const FEvoCreature& One = Sim->GetCreatures()[0];
		const UEvoCreatureRendererComponent* Renderer = Player->GetPlanet() ? Player->GetPlanet()->GetCreatureRenderer() : nullptr;
		const float Hue = One.Genome.Hue;
		FLinearColor Seen[4][10];
		for (int32 C = 0; C < 4; ++C)
		{
			Set(TEXT("Palette"), C);
			FEvoGenome Painted = One.Genome;
			for (int32 H = 0; H < 10; ++H) { Painted.Hue = H / 10.f; Seen[C][H] = Renderer ? Renderer->GetBodyColour(One.Archetype, Painted) : FLinearColor(float(C), float(H), 0.f); }
		}
		for (int32 A = 0; A < 4; ++A)
		{
			for (int32 B = A + 1; B < 4; ++B)
			{
				float Most = 0.f;
				for (int32 H = 0; H < 10; ++H) { Most = FMath::Max(Most, FVector3f::Dist(FVector3f(Seen[A][H].R, Seen[A][H].G, Seen[A][H].B), FVector3f(Seen[B][H].R, Seen[B][H].G, Seen[B][H].B))); }
				Check(Most > 0.08f, FString::Printf(TEXT("palettes %d and %d paint the same (%.2f)"), A, B, Most));
			}
		}
		for (int32 C = 1; C < 4; ++C)
		{
			Set(TEXT("Palette"), C);
			float Closest = 10.f;
			for (int32 A = 0; A < 5; ++A)
			{
				for (int32 B = A + 1; B < 5; ++B)
				{
					FLinearColor First, Second;
					UEvoOptions::MapHue(A / 5.f, First);
					UEvoOptions::MapHue(B / 5.f, Second);
					// What those eyes keep: how light it is, and the axis they see (yellow to blue, or red to green).
					auto Light = [](const FLinearColor& L) { return FMath::Pow(L.GetLuminance(), 1.f / 2.2f); };
					auto Axis = [C](const FLinearColor& L) { const FColor S = L.ToFColor(true); return C == 3 ? (S.R - S.G) / 255.f : (0.5f * (S.R + S.G) - S.B) / 255.f; };
					Closest = FMath::Min(Closest, FMath::Abs(Light(First) - Light(Second)) + FMath::Abs(Axis(First) - Axis(Second)));
				}
			}
			Check(Closest > 0.18f, FString::Printf(TEXT("palette %d: two of its colours look alike (%.2f)"), C, Closest));
		}
		Set(TEXT("Palette"), 0);
		Check(One.Genome.Hue == Hue, TEXT("a genome was painted"));

		// Fewer moves: the camera is there at once.
		Set(TEXT("Calm"), 1);
		if (AEvoOrbitCameraPawn* Camera = Player->GetCameraPawn(); Camera && Player->GetPlanet())
		{
			const FVector Far = -Camera->GetFocusDirection();
			Camera->FocusOnLocation(Player->GetPlanet()->GetPlanetCenter() + FVector(Far.X, Far.Y, 0.3).GetSafeNormal() * 6000., 0.5f);
			Camera->Tick(0.016f);
			Check((Camera->GetFocusDirection() | FVector(Far.X, Far.Y, 0.3).GetSafeNormal()) > 0.999, TEXT("the camera still flies"));
		}
		Set(TEXT("Calm"), 0);
		Check(Sim->ComputeStateChecksum() == Before, TEXT("an option changed the world"));
	}

	static void Keys(UWorld* World)
	{
		AEvoPlayerController* Player = Cast<AEvoPlayerController>(World->GetFirstPlayerController());
		const UEvoInputConfig* Config = Player ? Player->GetInputConfig() : nullptr;
		if (!Config) { Check(false, TEXT("no keys")); return; }
		auto Mapped = [Player, Config](const UInputAction* Action, const FKey& Key)
		{
			const UInputMappingContext* Context = EvoKeys::MakeContext(Player, *Config);
			return Context->GetMappings().ContainsByPredicate([Action, &Key](const FEnhancedActionKeyMapping& M) { return M.Action == Action && M.Key == Key; });
		};
		for (const EvoKeys::FAction& Action : EvoKeys::GetAll())
		{
			Check(Config->*(Action.Bound) != nullptr && !Action.Does.IsEmpty() && EvoKeys::Get(Action.Id) == Action.Preset && Mapped(Config->*(Action.Bound), Action.Preset), FString::Printf(TEXT("%s has no key on the first day"), *Action.Id.ToString()));
		}
		// Another key; then one that is taken: they change places; then one that belongs to the tools.
		Check(EvoKeys::Change(TEXT("NextHerd"), EKeys::G).IsEmpty() && EvoKeys::Get(TEXT("NextHerd")) == EKeys::G && Mapped(Config->NextHerd, EKeys::G) && !Mapped(Config->NextHerd, EKeys::Tab), TEXT("the next herd does not take G"));
		Check(!EvoKeys::Change(TEXT("NextHerd"), EKeys::P).IsEmpty() && EvoKeys::Get(TEXT("NextHerd")) == EKeys::P && EvoKeys::Get(TEXT("Observe")) == EKeys::G && Mapped(Config->Observe, EKeys::G), TEXT("P and G do not change places"));
		Check(!EvoKeys::Change(TEXT("Observe"), EKeys::Four).IsEmpty() && EvoKeys::Get(TEXT("Observe")) == EKeys::G, TEXT("a digit leaves the tools"));
		Check(!EvoKeys::IsFree(EKeys::Escape) && !EvoKeys::IsFree(EKeys::LeftMouseButton) && !EvoKeys::IsFree(EKeys::LeftControl) && EvoKeys::IsFree(EKeys::B), TEXT("keys that keep their place"));
		Check(!Config->MappingContext->GetMappings().ContainsByPredicate([](const FEnhancedActionKeyMapping& M) { return M.Key == EKeys::G; }), TEXT("the asset of the project was changed"));
		TSet<FName> Taken;
		for (const EvoKeys::FAction& Action : EvoKeys::GetAll()) { Check(!Taken.Contains(EvoKeys::Get(Action.Id).GetFName()), TEXT("two actions on one key")); Taken.Add(EvoKeys::Get(Action.Id).GetFName()); }
		UEvoOptions::Get().Change([](FEvoOptionValues& V) { V.Keys.Reset(); });
		Check(EvoKeys::Get(TEXT("NextHerd")) == EKeys::Tab && EvoKeys::Get(TEXT("Observe")) == EKeys::P, TEXT("the keys of the first day do not come back"));
	}

	static FAutoConsoleCommandWithWorldAndArgs TestCommand(TEXT("evo.TestOptions"), TEXT("evo.TestOptions values|keys: each option does what it says and leaves the world alone (scripted runs only)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			const FString Step = Args.IsEmpty() ? TEXT("values") : Args[0];
			bOK = World && UEvoProjectSettings::IsScriptedRun();
			if (bOK && Step == TEXT("keys")) { Keys(World); } else if (bOK) { Values(World); }
			UE_LOG(LogEvolution, Display, TEXT("evo.TestOptions %s: %s"), *Step, bOK ? TEXT("PASSED") : TEXT("FAILED"));
		}));

	static FAutoConsoleCommandWithWorldAndArgs SetCommand(TEXT("evo.Option"), TEXT("evo.Option <name> <choice>: Quality, Window, Rate, Grass, Edges, Language, StopTime, Keep, Hints, Confirm, Told, TextSize, Scale, Palette, Calm, Contrast"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (Args.Num() < 2 || !UEvoOptionsPageWidget::Set(World, FName(*Args[0]), FCString::Atoi(*Args[1]))) { UE_LOG(LogEvolution, Error, TEXT("evo.Option: no such choice")); }
		}));

	static FAutoConsoleCommand KeyCommand(TEXT("evo.Key"), TEXT("evo.Key <action> <key>: gives a key to an action (TogglePause, NextHerd, Follow, CycleHeatmap, Book, Undo, Observe, SpeedUp, SpeedDown)"),
		FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString>& Args)
		{
			if (Args.Num() < 2 || !EvoKeys::Find(FName(*Args[0]))) { UE_LOG(LogEvolution, Error, TEXT("evo.Key: no such action")); return; }
			const FText Said = EvoKeys::Change(FName(*Args[0]), FKey(*Args[1]));
			UE_LOG(LogEvolution, Display, TEXT("evo.Key %s: %s %s"), *Args[0], *EvoKeys::Word(FName(*Args[0])).ToString(), *Said.ToString());
		}));

	/** What is kept, for a player who comes back (Tools/PlayCopy.ps1). */
	static FAutoConsoleCommand SayCommand(TEXT("evo.Options"), TEXT("evo.Options: the options as they are kept"), FConsoleCommandDelegate::CreateLambda([]()
	{
		FString Text;
		const FEvoOptionValues Now = UEvoOptions::Values(), First;
		FEvoOptionValues::StaticStruct()->ExportText(Text, &Now, &First, nullptr, PPF_None, nullptr);
		const Scalability::FQualityLevels Levels = Scalability::GetQualityLevels();
		UE_LOG(LogEvolution, Display, TEXT("evo.Options: %s"), *Text);
		UE_LOG(LogEvolution, Display, TEXT("  engine: shadows %d, light %d, %.0f frames at most, language %s, interface %.2f, window mode %d (%d x %d)"), Levels.ShadowQuality, Levels.GlobalIlluminationQuality, GEngine->GetMaxFPS(),
			*FInternationalization::Get().GetCurrentLanguage()->GetName(), GetDefault<UUserInterfaceSettings>()->ApplicationScale, int32(GEngine->GetGameUserSettings()->GetFullscreenMode()), GEngine->GetGameUserSettings()->GetScreenResolution().X, GEngine->GetGameUserSettings()->GetScreenResolution().Y);
	}));
}
#endif
