// Evolution — project settings (Project Settings > Game > Evolution).

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "EvoSettings.generated.h"

class UEvoSimulationConfig;
class UEvoGenomeConfig;
class UEvoBiomeSet;
class UEvoLensSet;
class UEvoLevelDefinition;
class UEvoUIStyle;

/**
 * Default data assets used by every subsystem. Everything is data: swap an asset here to
 * re-tune the whole game without touching code.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Evolution"))
class EVOLUTION_API UEvoProjectSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UEvoProjectSettings();

	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	UPROPERTY(Config, EditAnywhere, Category = "Data")
	TSoftObjectPtr<UEvoSimulationConfig> SimulationConfig;

	UPROPERTY(Config, EditAnywhere, Category = "Data")
	TSoftObjectPtr<UEvoGenomeConfig> GenomeConfig;

	UPROPERTY(Config, EditAnywhere, Category = "Data")
	TSoftObjectPtr<UEvoBiomeSet> BiomeSet;

	/** Level started by "New game". */
	UPROPERTY(Config, EditAnywhere, Category = "Levels")
	TSoftObjectPtr<UEvoLevelDefinition> DefaultLevel;

	/** Challenges proposed when a game is created, in this order. */
	UPROPERTY(Config, EditAnywhere, Category = "Levels")
	TArray<TSoftObjectPtr<UEvoLevelDefinition>> Challenges;

	/** Planet simulated behind the main menu. */
	UPROPERTY(Config, EditAnywhere, Category = "Levels")
	TSoftObjectPtr<UEvoLevelDefinition> MenuBackgroundLevel;

	UPROPERTY(Config, EditAnywhere, Category = "Maps", meta = (AllowedClasses = "/Script/Engine.World"))
	FSoftObjectPath PlanetMap;

	UPROPERTY(Config, EditAnywhere, Category = "Maps", meta = (AllowedClasses = "/Script/Engine.World"))
	FSoftObjectPath MainMenuMap;

	/** Colours, sizes, shapes and font of the interface. */
	UPROPERTY(Config, EditAnywhere, Category = "Interface")
	TSoftObjectPtr<UEvoUIStyle> UIStyle;

	/** The maps of the world as they are told and painted. */
	UPROPERTY(Config, EditAnywhere, Category = "Interface")
	TSoftObjectPtr<UEvoLensSet> Lenses;

	/** Covers the screen from one world to another. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Interface")
	TSoftClassPtr<class UEvoLoadingWidget> LoadingClass;

	UPROPERTY(Config, EditAnywhere, Category = "Save")
	FString SaveSlotName = TEXT("EvolutionSave");

	/** Real seconds between two automatic saves (0 = disabled). */
	UPROPERTY(Config, EditAnywhere, Category = "Save", meta = (ClampMin = "0"))
	float AutoSaveInterval = 120.f;

	static const UEvoProjectSettings& Get() { return *GetDefault<UEvoProjectSettings>(); }

	/** Loads every default asset named above. The settings only know paths: whoever asks holds them, or they are collected and loaded again in the
	 *  middle of a game (UEvoGameInstance holds them for the whole session). */
	TArray<UObject*> LoadDefaults() const;

	/** An asset the game cannot do without: built-in values stand for it, and the log names the one that is missing. The caller knows its type, not the settings. */
	template <typename T>
	static T* LoadRequired(const TSoftObjectPtr<T>& Asset)
	{
		if (T* Loaded = Asset.LoadSynchronous())
		{
			return Loaded;
		}
		ReportMissing(Asset.ToSoftObjectPath());
		return GetMutableDefault<T>();
	}

private:
	static void ReportMissing(const FSoftObjectPath& Path);
};
