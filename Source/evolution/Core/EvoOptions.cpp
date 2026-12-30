// Evolution — options of the application.

#include "Core/EvoOptions.h"
#include "Core/EvoProfile.h"
#include "Core/EvoTypes.h"
#include "Engine/Engine.h"
#include "Engine/UserInterfaceSettings.h"
#include "HAL/IConsoleManager.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"

UEvoOptions& UEvoOptions::Get()
{
	UEvoOptions* Mine = GEngine ? Cast<UEvoOptions>(GEngine->GetGameUserSettings()) : nullptr;
	// Commandlets, and the first moments of the engine.
	return Mine ? *Mine : *GetMutableDefault<UEvoOptions>();
}

void UEvoOptions::Start()
{
	LoadSettings(true);
	ApplyNonResolutionSettings();
}

void UEvoOptions::SetToDefaults()
{
	Super::SetToDefaults();
	Kept = FEvoOptionValues();
	PaintQuality(EEvoQuality::Beautiful);
}

void UEvoOptions::LoadSettings(bool bForceReload)
{
	const TCHAR* EnginePart = TEXT("/Script/Engine.GameUserSettings");
	const bool bPlayer = FEvoProfile::IsPlayer();
	Super::LoadSettings(bForceReload);
	// The engine writes its settings each time a game closes: a run that is not the player's leaves the file alone.
	if (FConfigFile* File = GConfig ? GConfig->FindConfigFile(GGameUserSettingsIni) : nullptr) { File->NoSave = !bPlayer; }
	if (!bPlayer)
	{
		Kept = FEvoOptionValues();
		Kept.bLargeText = FParse::Param(FCommandLine::Get(), TEXT("EvoLargeText"));
		SetFrameRateLimit(0.f);
		PaintQuality(EEvoQuality::Beautiful);
		return;
	}
	if (bEngineAdopted) { return; }
	bEngineAdopted = true;
	if (GConfig && GConfig->DoesSectionExist(EnginePart, GGameUserSettingsIni)) { LoadConfig(UGameUserSettings::StaticClass(), *GGameUserSettingsIni); }
	else { PaintQuality(EEvoQuality::Beautiful); }
}

void UEvoOptions::SaveSettings() { if (FEvoProfile::IsPlayer()) { Super::SaveSettings(); } }

void UEvoOptions::ApplyNonResolutionSettings()
{
	Super::ApplyNonResolutionSettings();
	GetMutableDefault<UUserInterfaceSettings>()->ApplicationScale = FMath::Clamp(Kept.InterfaceScale, 80, 120) / 100.f;
	// How many pixels are drawn follows the size of the screen (0: the rule of the engine, which then sharpens the image over the frames); the light quality draws half as many.
	auto Tell = [](const TCHAR* Name, float Value, EConsoleVariableFlags By) { if (IConsoleVariable* One = IConsoleManager::Get().FindConsoleVariable(Name)) { One->Set(Value, By); } };
	Tell(TEXT("r.ScreenPercentage"), 0.f, ECVF_SetByScalability);
	Tell(TEXT("r.ScreenPercentage.Auto.PixelCountMultiplier"), GetQuality() == EEvoQuality::Light ? 0.5f : 1.f, ECVF_SetByGameSetting);
}

void UEvoOptions::Settle()
{
	++Serial;
	ApplyNonResolutionSettings();
	SaveSettings();
	OnChanged.Broadcast();
}

void UEvoOptions::Change(TFunctionRef<void(FEvoOptionValues&)> How)
{
	How(Kept);
	Settle();
}

// ------------------------------------------------------------------------------------------------ Kept by the engine

void UEvoOptions::PaintQuality(EEvoQuality Quality)
{
	// The light of the world is the same everywhere: indirect lighting and post processing never go down to where the colours would change.
	const int32 Costly = Quality == EEvoQuality::Beautiful ? 3 : Quality == EEvoQuality::Balanced ? 2 : 1, Finish = Quality == EEvoQuality::Light ? 2 : 3;
	SetViewDistanceQuality(3);
	SetTextureQuality(3);
	SetFoliageQuality(3);
	SetShadowQuality(Costly);
	SetGlobalIlluminationQuality(FMath::Max(Costly, 2));
	SetReflectionQuality(Costly);
	SetVisualEffectQuality(Costly);
	SetShadingQuality(Finish);
	SetAntiAliasingQuality(Finish);
	SetPostProcessingQuality(Finish);
	ScalabilityQuality.ResolutionQuality = 0.f;
}

EEvoQuality UEvoOptions::GetQuality() const
{
	const int32 Costly = GetShadowQuality();
	return Costly >= 3 ? EEvoQuality::Beautiful : Costly == 2 ? EEvoQuality::Balanced : EEvoQuality::Light;
}

void UEvoOptions::SetQuality(EEvoQuality Quality)
{
	PaintQuality(Quality);
	Settle();
}

void UEvoOptions::SetFrames(int32 PerSecond)
{
	SetFrameRateLimit(float(FMath::Max(PerSecond, 0)));
	Settle();
}

EEvoWindow UEvoOptions::GetWindow() const { return GetFullscreenMode() == EWindowMode::Windowed ? EEvoWindow::Window : GetFullscreenMode() == EWindowMode::Fullscreen ? EEvoWindow::FullScreen : EEvoWindow::Borderless; }

void UEvoOptions::SetWindow(EEvoWindow Window)
{
	SetFullscreenMode(Window == EEvoWindow::Window ? EWindowMode::Windowed : Window == EEvoWindow::FullScreen ? EWindowMode::Fullscreen : EWindowMode::WindowedFullscreen);
	if (FEvoProfile::IsPlayer() && FApp::CanEverRender())
	{
		// A window leaves the desktop around it.
		const FIntPoint Desktop = GetDesktopResolution();
		SetScreenResolution(Window == EEvoWindow::Window ? FIntPoint(FMath::Max(1280, Desktop.X * 4 / 5), FMath::Max(720, Desktop.Y * 4 / 5)) : Desktop);
		ApplyResolutionSettings(false);
		ConfirmVideoMode();
	}
	Settle();
}

// ------------------------------------------------------------------------------------------------ What the values mean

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
	const int32 Most = Get().GetFrames();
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
