// Evolution — options of the application.

#include "Core/EvoOptions.h"
#include "Core/EvoSettings.h"
#include "Core/EvoTypes.h"
#include "Engine/Engine.h"
#include "Engine/UserInterfaceSettings.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/IConsoleManager.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"

void UEvoOptions::Start()
{
	if (UEvoProjectSettings::IsScriptedRun())
	{
		Kept = FEvoOptionValues();
		Kept.bLargeText = FParse::Param(FCommandLine::Get(), TEXT("EvoLargeText"));
		// The engine writes the settings of the image each time a game closes: a run of checks leaves those of the player alone.
		if (FConfigFile* File = GConfig ? GConfig->FindConfigFile(GGameUserSettingsIni) : nullptr) { File->NoSave = true; }
	}
	Apply(nullptr);
}

void UEvoOptions::Change(TFunctionRef<void(FEvoOptionValues&)> How)
{
	const FEvoOptionValues Before = Kept;
	How(Kept);
	++Serial;
	Apply(&Before);
	if (!UEvoProjectSettings::IsScriptedRun()) { SaveConfig(); }
	OnChanged.Broadcast();
}

void UEvoOptions::Apply(const FEvoOptionValues* Before)
{
	if (auto* Interface = GetMutableDefault<UUserInterfaceSettings>()) { Interface->ApplicationScale = FMath::Clamp(Kept.InterfaceScale, 80, 120) / 100.f; }
	UGameUserSettings* Engine = GEngine ? GEngine->GetGameUserSettings() : nullptr;
	if (!Engine || !FApp::CanEverRender() || IsRunningCommandlet()) { return; }

	// Quality: the light of the world is the same everywhere (indirect lighting and post processing never go down to where the colours would change).
	const bool bQuality = !Before || Before->Quality != Kept.Quality;
	if (bQuality)
	{
		const int32 Costly = Kept.Quality == EEvoQuality::Beautiful ? 3 : Kept.Quality == EEvoQuality::Balanced ? 2 : 1, Finish = Kept.Quality == EEvoQuality::Light ? 2 : 3;
		Engine->SetViewDistanceQuality(3);
		Engine->SetTextureQuality(3);
		Engine->SetFoliageQuality(3);
		Engine->SetShadowQuality(Costly);
		Engine->SetGlobalIlluminationQuality(FMath::Max(Costly, 2));
		Engine->SetReflectionQuality(Costly);
		Engine->SetVisualEffectQuality(Costly);
		Engine->SetShadingQuality(Finish);
		Engine->SetAntiAliasingQuality(Finish);
		Engine->SetPostProcessingQuality(Finish);
		// How many pixels are drawn follows the size of the screen (0: the rule of the engine, which then sharpens the image over the frames); the light one draws half as many.
		Engine->ScalabilityQuality.ResolutionQuality = 0.f;
		auto Tell = [](const TCHAR* Name, float Value, EConsoleVariableFlags By) { if (IConsoleVariable* One = IConsoleManager::Get().FindConsoleVariable(Name)) { One->Set(Value, By); } };
		Tell(TEXT("r.ScreenPercentage"), 0.f, ECVF_SetByScalability);
		Tell(TEXT("r.ScreenPercentage.Auto.PixelCountMultiplier"), Kept.Quality == EEvoQuality::Light ? 0.5f : 1.f, ECVF_SetByGameSetting);
	}
	// (Checks and measures go as fast as they can, whatever was written.)
	const bool bFrames = !Before || Before->FramesPerSecond != Kept.FramesPerSecond;
	if (bFrames) { Engine->SetFrameRateLimit(float(FMath::Max(Kept.FramesPerSecond, 0))); }
	if (bQuality || bFrames) { Engine->ApplyNonResolutionSettings(); }

	// The window belongs to the engine: Alt+Enter and F11 change it too. Only a choice made here moves it; at the start it is read.
	const EWindowMode::Type Modes[] = { EWindowMode::Windowed, EWindowMode::WindowedFullscreen, EWindowMode::Fullscreen };
	if (!Before) { Kept.Window = Engine->GetFullscreenMode() == EWindowMode::Windowed ? EEvoWindow::Window : Engine->GetFullscreenMode() == EWindowMode::Fullscreen ? EEvoWindow::FullScreen : EEvoWindow::Borderless; }
	else if (Before->Window != Kept.Window && !UEvoProjectSettings::IsScriptedRun())
	{
		const FIntPoint Desktop = Engine->GetDesktopResolution();
		Engine->SetFullscreenMode(Modes[int32(Kept.Window)]);
		// A window leaves the desktop around it.
		Engine->SetScreenResolution(Kept.Window == EEvoWindow::Window ? FIntPoint(FMath::Max(1280, Desktop.X * 4 / 5), FMath::Max(720, Desktop.Y * 4 / 5)) : Desktop);
		Engine->ApplyResolutionSettings(false);
		Engine->ConfirmVideoMode();
	}
	if (Before && !UEvoProjectSettings::IsScriptedRun()) { Engine->SaveSettings(); }
}

float UEvoOptions::GetGrassShare()
{
	switch (Values().Grass)
	{
	case EEvoGrass::Little: return 0.45f;
	case EEvoGrass::Dense: return 1.5f;
	default: return 1.f;
	}
}

float UEvoOptions::GetKeepSeconds(float Preset) { return Values().KeepMinutes == FEvoOptionValues().KeepMinutes ? Preset : 60.f * Values().KeepMinutes; }

float UEvoOptions::GetTargetFrames(float Preset)
{
	// Fewer frames asked for: the steps of the simulation take the time that is left.
	const int32 Most = Values().FramesPerSecond;
	return Most > 0 && Preset > 0.f ? FMath::Min(Preset, float(Most)) : Preset;
}

bool UEvoOptions::MapHue(float Hue, FLinearColor& Out)
{
	const EEvoPalette Palette = Values().Palette;
	if (Palette == EEvoPalette::Natural) { return false; }
	// Round scales whose neighbours differ by how light they are as much as by their colour: the three kinds of eyes tell them apart.
	static const FColor Scales[3][5] =
	{
		{ FColor(0x1B, 0x4F, 0xA0), FColor(0x6F, 0xA8, 0xE8), FColor(0xEA, 0xF1, 0xF5), FColor(0xF3, 0xD6, 0x4B), FColor(0x8A, 0x72, 0x20) },
		{ FColor(0x26, 0x4B, 0x9A), FColor(0x7D, 0xB3, 0xE6), FColor(0xF4, 0xF0, 0xE6), FColor(0xF2, 0xA3, 0x3A), FColor(0x8C, 0x5A, 0x1E) },
		{ FColor(0x8E, 0x1F, 0x2F), FColor(0xF0, 0x7F, 0x86), FColor(0xF6, 0xEF, 0xEF), FColor(0x3F, 0xB8, 0xAF), FColor(0x12, 0x5E, 0x63) }
	};
	const FColor(&Scale)[5] = Scales[int32(Palette) - 1];
	const float At = FMath::Frac(Hue) * 5.f;
	const int32 From = FMath::FloorToInt32(At) % 5;
	Out = FMath::Lerp(FLinearColor(Scale[From]), FLinearColor(Scale[(From + 1) % 5]), FMath::Frac(At));
	return true;
}
