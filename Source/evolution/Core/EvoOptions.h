// Evolution — what the player sets once for the whole application, kept apart from the games.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameUserSettings.h"
#include "InputCoreTypes.h"
#include "EvoOptions.generated.h"

UENUM() enum class EEvoQuality : uint8 { Light, Balanced, Beautiful };
UENUM() enum class EEvoWindow : uint8 { Window, Borderless, FullScreen };
UENUM() enum class EEvoGrass : uint8 { Little, Normal, Dense };
/** Which news are told: the large ones; the cards too; everything. */
UENUM() enum class EEvoTold : uint8 { Major, Notable, All };
/** Colours of the species: their own, or a scale told apart without red and green, without green, without blue. The genomes keep their hue. */
UENUM() enum class EEvoPalette : uint8 { Natural, Protan, Deutan, Tritan };

/** A key the player had changed before Enhanced Input kept them (UEvoInputSettings). */
USTRUCT()
struct FEvoKeyChoice
{
	GENERATED_BODY()
	UPROPERTY(Config) FName Action;
	UPROPERTY(Config) FKey Key;
};

/** What Evolution adds to the settings of the engine, at what it is on the first day: "as at the start" gives a tab these again. */
USTRUCT()
struct EVOLUTION_API FEvoOptionValues
{
	GENERATED_BODY()

	// ---- Image
	UPROPERTY(Config) EEvoGrass Grass = EEvoGrass::Normal;

	// ---- Keys and mouse
	/** From 0 to 1, 0.5: as designed; half to twice as fast. */
	UPROPERTY(Config) float Turning = 0.5f;
	UPROPERTY(Config) float Zooming = 0.5f;
	/** The mouse against an edge of the screen turns the planet. */
	UPROPERTY(Config) bool bEdges = false;
	/** Read once, from a file written before Enhanced Input kept the keys. */
	UPROPERTY(Config) TArray<FEvoKeyChoice> Keys;

	// ---- Game
	UPROPERTY(Config) bool bStopTime = true;
	/** Minutes between two moments kept by themselves. */
	UPROPERTY(Config) int32 KeepMinutes = 2;
	UPROPERTY(Config) bool bHints = true;
	UPROPERTY(Config) bool bConfirm = true;
	UPROPERTY(Config) EEvoTold Told = EEvoTold::All;

	// ---- Reading
	UPROPERTY(Config) bool bLargeText = false;
	/** Percent. */
	UPROPERTY(Config) int32 InterfaceScale = 100;
	UPROPERTY(Config) EEvoPalette Palette = EEvoPalette::Natural;
	UPROPERTY(Config) bool bCalm = false;
	UPROPERTY(Config) bool bContrast = false;

	/** Brings back within its bounds what a file changed by hand or damaged may hold: every reader may count on it. */
	void KeepWithinBounds();
};

/**
 * The settings of the player: those the engine keeps (window, frames, quality of the image) and those of Evolution, in the same file (GameUserSettings.ini).
 * DefaultEngine.ini gives this class to the engine. Whoever needs a value reads it here at the moment it needs it. Another profile than the player's (a test) keeps
 * its own in a file of its own: it starts from the values of the first day, and never reads nor writes those of the player.
 */
UCLASS()
class EVOLUTION_API UEvoOptions : public UGameUserSettings
{
	GENERATED_BODY()

public:
	static UEvoOptions& Get();
	static const FEvoOptionValues& Values() { return Get().Kept; }
	const FEvoOptionValues& GetKept() const { return Kept; }

	/** Once per game, by the game instance: reads the file again and applies it. */
	void Start();
	/** Changes some values, applies them and writes them down. */
	void Change(TFunctionRef<void(FEvoOptionValues&)> How);
	/** Applies the values as they are and tells whoever follows them. Writes nothing. */
	void Reapply();

#if WITH_DEV_AUTOMATION_TESTS
	/** First-day settings, uncapped and running, for this measurement only. */
	void ApplyForMeasurement();
#endif

	// ---- Kept by the engine
	EEvoQuality GetQuality() const;
	void SetQuality(EEvoQuality Quality);
	/** Alt+Enter and F11 change it too. */
	EEvoWindow GetWindow() const;
	void SetWindow(EEvoWindow Window);
	/** Frames per second at most (0: free). */
	int32 GetFrames() const { return FMath::RoundToInt32(GetFrameRateLimit()); }
	void SetFrames(int32 PerSecond);
	/** Two letters ("fr", "en"): kept by the engine beside its other languages. Another profile than the player's changes it for its own game only. */
	static FString GetLanguage();
	static void SetLanguage(const FString& Culture);

	virtual void SetToDefaults() override;
	virtual void LoadSettings(bool bForceReload = false) override;
	virtual void SaveSettings() override;
	virtual void ApplyNonResolutionSettings() override;
	/** The engine throws the whole file away when the format of its own part changes: only its part starts over here. */
	virtual void ValidateSettings() override;

	/** Any value has changed. */
	FSimpleMulticastDelegate OnChanged;
	/** Rises with each change. */
	int32 GetSerial() const { return Serial; }

	/** Share of the grass and of the small plants of the ground. */
	static float GetGrassShare();
	/** From half to twice, 1 in the middle of the slider. */
	static float GetPace(float Slider) { return FMath::Pow(4.f, FMath::Clamp(Slider, 0.f, 1.f) - 0.5f); }
	/** Seconds between two moments kept by themselves (Preset: value of the project, used as long as the player has not chosen). */
	static float GetKeepSeconds(float Preset);
	/** Frames per second the simulation leaves room for (Preset: value of its settings). */
	static float GetTargetFrames(float Preset);
	/** A hue of the genomes as the player sees it. False: as it is. */
	static bool MapHue(float Hue, FLinearColor& Out);

private:
	/** Levels of the engine for each quality: the colours are the same in the three. */
	void PaintQuality(EEvoQuality Quality);
	/** Applied, written down and told. */
	void Settle();

	UPROPERTY(Config) FEvoOptionValues Kept;
	/** The part of the engine is read under the name of this class; until then it was under the name of its own. */
	UPROPERTY(Config) bool bEngineAdopted = false;
	int32 Serial = 1;
};
