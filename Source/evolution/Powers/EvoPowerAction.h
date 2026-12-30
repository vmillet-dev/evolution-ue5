// Evolution — building blocks of divine powers: each power runs a list of actions on a zone.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Core/EvoTypes.h"
#include "Genetics/EvoGenome.h"
#include "Simulation/EvoWorldEditTypes.h"
#include "EvoPowerAction.generated.h"

class UEvoSimulation;
class UEvoPowerSubsystem;
class UEvoPowerDefinition;
class UEvoSpeciesArchetype;

/** Everything an action needs to know about where and how the power lands. */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoPowerContext
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Power")
	TObjectPtr<UEvoSimulation> Simulation;

	UPROPERTY(BlueprintReadOnly, Category = "Power")
	TObjectPtr<UEvoPowerSubsystem> Powers;

	UPROPERTY(BlueprintReadOnly, Category = "Power")
	TObjectPtr<const UEvoPowerDefinition> Power;

	UPROPERTY(BlueprintReadOnly, Category = "Power")
	int32 CenterCell = INDEX_NONE;

	/** Cells of the brush and their falloff weight (1 at the centre). */
	UPROPERTY(BlueprintReadOnly, Category = "Power")
	TArray<int32> Cells;

	UPROPERTY(BlueprintReadOnly, Category = "Power")
	TArray<float> Weights;

	/** Strength of the shared brush (1 for powers that do not use it). */
	UPROPERTY(BlueprintReadOnly, Category = "Power")
	float Strength = 1.f;

	/** Altitude plateaus are brought to: the one picked by the player, or the first cell of the stroke. */
	UPROPERTY(BlueprintReadOnly, Category = "Power")
	float ReferenceAltitude = 0.f;
};

/** One value of a short list, shown as a tile: a kind of ground, a scent. */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoToolChoice
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category = "Setting") FText Name;
	/** What it stands for: the tray finds its pictogram by this name (T_Icon_<Id>). */
	UPROPERTY(BlueprintReadWrite, Category = "Setting") FName Id;
};

/** A value of a tool the player sets on the tray before using it: a slider, or tiles to choose from. */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoToolSetting
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category = "Setting") FText Name;
	/** The present value in words ("2 cells", "sheltered", "14°"). */
	UPROPERTY(BlueprintReadWrite, Category = "Setting") FText Reading;
	UPROPERTY(BlueprintReadWrite, Category = "Setting") float Value = 0.f;
	UPROPERTY(BlueprintReadWrite, Category = "Setting") float Min = 0.f;
	UPROPERTY(BlueprintReadWrite, Category = "Setting") float Max = 1.f;
	UPROPERTY(BlueprintReadWrite, Category = "Setting") float Step = 0.1f;
	/** Width beside the others, in pixels of the boards (all of them shrink together when the tray is full). */
	UPROPERTY(BlueprintReadWrite, Category = "Setting") float Width = 200.f;
	/** The value that changes nothing, marked on the line (at Min or below: no mark). */
	UPROPERTY(BlueprintReadWrite, Category = "Setting") float Neutral = -1.e6f;
	/** Colours of the line, for a value that has some. */
	UPROPERTY(BlueprintReadWrite, Category = "Setting") EEvoReadingScale Scale = EEvoReadingScale::None;
	/** Not empty: tiles instead of a slider, and Value is the place in the list. */
	UPROPERTY(BlueprintReadWrite, Category = "Setting") TArray<FEvoToolChoice> Choices;
	/** The player may leave this one alone (UEvoPowerAction::ToggleSetting), and does. */
	UPROPERTY(BlueprintReadWrite, Category = "Setting") bool bOptional = false;
	UPROPERTY(BlueprintReadWrite, Category = "Setting") bool bOff = false;

	FEvoToolSetting() = default;
	FEvoToolSetting(const FText& InName, const FText& InReading, float InValue, float InMin, float InMax, float InStep, float InWidth = 200.f)
		: Name(InName), Reading(InReading), Value(InValue), Min(InMin), Max(InMax), Step(InStep), Width(InWidth) {}

	/** Nearest value the slider can hold. */
	float Snap(float Wanted) const { return FMath::Clamp(Step > 0.f ? Min + FMath::RoundToFloat((Wanted - Min) / Step) * Step : Wanted, Min, Max); }
};

/**
 * One effect of a power (raise the ground, cool, kill a fraction of the creatures...).
 * Powers are DataAssets listing actions: combine existing ones to make a new power, or subclass
 * in Blueprint and override Apply (the simulation exposes its commands to Blueprint).
 */
UCLASS(Abstract, EditInlineNew, DefaultToInstanced, Blueprintable, CollapseCategories)
class EVOLUTION_API UEvoPowerAction : public UObject
{
	GENERATED_BODY()

public:
	/** Reshapes the brush falloff (2 = concentrated in the centre, 0 = flat). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Zone", meta = (ClampMin = "0", ClampMax = "8"))
	float WeightExponent = 1.f;

	/** Cells whose falloff weight is below this are left alone (0.6 = only the core of the brush). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Zone", meta = (ClampMin = "0", ClampMax = "1"))
	float MinWeight = 0.f;

	/** False refuses the power with OutReason (checked before any action runs or energy is spent). */
	UFUNCTION(BlueprintNativeEvent, Category = "Evolution|Powers")
	bool CanApply(const FEvoPowerContext& Context, FText& OutReason) const;

	UFUNCTION(BlueprintNativeEvent, Category = "Evolution|Powers")
	void Apply(const FEvoPowerContext& Context) const;

	/** Adds what the action is about to touch to the stakes shown before the gesture. Must change nothing. */
	UFUNCTION(BlueprintNativeEvent, Category = "Evolution|Powers")
	void DescribeStakes(const FEvoPowerContext& Context, UPARAM(ref) FEvoStakes& Stakes) const;

	/** Values the player may change (the world's copy of the tool holds them, never the asset). None: nothing to set. */
	UFUNCTION(BlueprintNativeEvent, Category = "Evolution|Powers")
	void GetSettings(UEvoPowerSubsystem* Powers, TArray<FEvoToolSetting>& OutSettings) const;

	/** Index: position in GetSettings. Value: already clamped and stepped; for tiles, the place in the list. */
	UFUNCTION(BlueprintNativeEvent, Category = "Evolution|Powers")
	void ChangeSetting(UEvoPowerSubsystem* Powers, int32 Index, float Value);

	/** Leaves an optional setting alone, or takes it back. */
	virtual void ToggleSetting(UEvoPowerSubsystem* Powers, int32 Index) {}

	/** True for an action on the whole planet (sea level, sky): prepared and applied from the tray, always confirmed. */
	virtual bool IsGlobal() const { return false; }

	/** True when a held gesture brings the ground to a value the player chose (a climate, a wind, a ground): the brush has no strength
	 *  nor edge of its own to set, only a size. */
	virtual bool AimsAtValue() const { return false; }

	/** Gives up what was prepared on the tray (global tools): back to what the world holds. */
	virtual void CancelSettings(UEvoPowerSubsystem* Powers) {}

	/** The brush after WeightExponent and MinWeight. */
	UFUNCTION(BlueprintPure, Category = "Evolution|Powers")
	void GetZone(const FEvoPowerContext& Context, TArray<int32>& OutCells, TArray<float>& OutWeights) const;
};

/** Raises (positive) or lowers (negative, creates seas and lakes) the ground. Undoable. */
UCLASS(meta = (DisplayName = "Modify altitude"))
class EVOLUTION_API UEvoAction_ModifyAltitude : public UEvoPowerAction
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action")
	float Delta = 0.1f;

	virtual void Apply_Implementation(const FEvoPowerContext& Context) const override;
	virtual void DescribeStakes_Implementation(const FEvoPowerContext& Context, FEvoStakes& Stakes) const override;
};

/** Brings the ground towards a plateau (picked altitude) or softens it towards its surroundings. Undoable. */
UCLASS(meta = (DisplayName = "Sculpt (flatten, smooth)"))
class EVOLUTION_API UEvoAction_Sculpt : public UEvoPowerAction
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action")
	EEvoSculptMode Mode = EEvoSculptMode::Flatten;

	/** Largest step of a pass (altitude, flatten) or share of the gap closed (smooth), at strength 1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action", meta = (ClampMin = "0.01", ClampMax = "1"))
	float Amount = 0.12f;

	virtual void Apply_Implementation(const FEvoPowerContext& Context) const override;
	virtual void DescribeStakes_Implementation(const FEvoPowerContext& Context, FEvoStakes& Stakes) const override;
};

/** Moves the sea of the whole planet to the level chosen on the tray. Always previewed, always confirmed, undoable. */
UCLASS(meta = (DisplayName = "Sea level"))
class EVOLUTION_API UEvoAction_SeaLevel : public UEvoPowerAction
{
	GENERATED_BODY()

public:
	/** Step of the target, in metres. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action", meta = (ClampMin = "10"))
	float StepMeters = 100.f;

	virtual bool CanApply_Implementation(const FEvoPowerContext& Context, FText& OutReason) const override;
	virtual void Apply_Implementation(const FEvoPowerContext& Context) const override;
	virtual void DescribeStakes_Implementation(const FEvoPowerContext& Context, FEvoStakes& Stakes) const override;
	virtual void GetSettings_Implementation(UEvoPowerSubsystem* Powers, TArray<FEvoToolSetting>& OutSettings) const override;
	virtual void ChangeSetting_Implementation(UEvoPowerSubsystem* Powers, int32 Index, float Value) override;
	virtual bool IsGlobal() const override { return true; }
	virtual void CancelSettings(UEvoPowerSubsystem* Powers) override;
};

/**
 * Sky and seasons: tilt of the seasons, length of the day and of the year, for the whole planet. Prepared in the
 * tray, applied from it (always confirmed); the sun and the year go on from where they are. A milieu, never a lineage.
 */
UCLASS(meta = (DisplayName = "Sky and seasons"))
class EVOLUTION_API UEvoAction_SetSky : public UEvoPowerAction
{
	GENERATED_BODY()

public:
#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif

	/** Values prepared on the tray (below 0: what the world holds when the tool is opened). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action") float SeasonTilt = -1.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action") float DayMinutes = -1.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action") float YearMinutes = -1.f;
	/** Limits of the sliders: degrees of tilt, minutes of a day, minutes of a year. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action") float MaxTilt = 40.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action") FVector2f DayRange = FVector2f(1.f, 12.f);
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action") FVector2f YearRange = FVector2f(10.f, 60.f);

	/** What a gesture would set: the prepared values, or those the world holds. */
	void GetTargets(const UEvoSimulation& Simulation, float& OutTilt, float& OutDaySeconds, float& OutYearSeconds) const;

	virtual bool CanApply_Implementation(const FEvoPowerContext& Context, FText& OutReason) const override;
	virtual void Apply_Implementation(const FEvoPowerContext& Context) const override;
	virtual void DescribeStakes_Implementation(const FEvoPowerContext& Context, FEvoStakes& Stakes) const override;
	virtual void GetSettings_Implementation(UEvoPowerSubsystem* Powers, TArray<FEvoToolSetting>& OutSettings) const override;
	virtual void ChangeSetting_Implementation(UEvoPowerSubsystem* Powers, int32 Index, float Value) override;
	virtual bool IsGlobal() const override { return true; }
	virtual void CancelSettings(UEvoPowerSubsystem* Powers) override;
};

/** Lasting wind: brings the wind of a zone towards a factor of what the belts blow there (0: a sheltered calm). */
UCLASS(meta = (DisplayName = "Set wind"))
class EVOLUTION_API UEvoAction_SetWind : public UEvoPowerAction
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action", meta = (ClampMin = "0", ClampMax = "3")) float Factor = 2.f;
	/** Share of the gap closed by one pass at strength 1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action", meta = (ClampMin = "0.01", ClampMax = "1")) float Share = 0.5f;

	virtual void Apply_Implementation(const FEvoPowerContext& Context) const override;
	virtual void DescribeStakes_Implementation(const FEvoPowerContext& Context, FEvoStakes& Stakes) const override;
	virtual void GetSettings_Implementation(UEvoPowerSubsystem* Powers, TArray<FEvoToolSetting>& OutSettings) const override;
	virtual void ChangeSetting_Implementation(UEvoPowerSubsystem* Powers, int32 Index, float Value) override;
	virtual bool AimsAtValue() const override { return true; }
};

/** Lasting weather: clearer (-1) or wetter (+1) skies over a zone; the fronts keep passing. */
UCLASS(meta = (DisplayName = "Set weather"))
class EVOLUTION_API UEvoAction_SetWeather : public UEvoPowerAction
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action", meta = (ClampMin = "-1", ClampMax = "1")) float Tendency = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action", meta = (ClampMin = "0.01", ClampMax = "1")) float Share = 0.5f;

	virtual void Apply_Implementation(const FEvoPowerContext& Context) const override;
	virtual void DescribeStakes_Implementation(const FEvoPowerContext& Context, FEvoStakes& Stakes) const override;
	virtual void GetSettings_Implementation(UEvoPowerSubsystem* Powers, TArray<FEvoToolSetting>& OutSettings) const override;
	virtual void ChangeSetting_Implementation(UEvoPowerSubsystem* Powers, int32 Index, float Value) override;
	virtual bool AimsAtValue() const override { return true; }
};

/** Painted ground: a kind of substrate (sand, rock, mud, snow...) takes a share of a zone; None gives it back to nature. */
UCLASS(meta = (DisplayName = "Paint ground"))
class EVOLUTION_API UEvoAction_PaintGround : public UEvoPowerAction
{
	GENERATED_BODY()

public:
	/** Id of a substrate kind of DA_SimulationConfig > World fields (None: back to the rules of nature). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action", meta = (GetOptions = "/Script/evolution.EvoWorldOptions.GetSubstrates")) FName Kind = TEXT("Sand");
	/** Share of the cell the kind takes at the centre once painted over. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action", meta = (ClampMin = "0", ClampMax = "1")) float Amount = 0.8f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action", meta = (ClampMin = "0.01", ClampMax = "1")) float Share = 0.5f;

	virtual bool CanApply_Implementation(const FEvoPowerContext& Context, FText& OutReason) const override;
	virtual void Apply_Implementation(const FEvoPowerContext& Context) const override;
	virtual void DescribeStakes_Implementation(const FEvoPowerContext& Context, FEvoStakes& Stakes) const override;
	virtual void GetSettings_Implementation(UEvoPowerSubsystem* Powers, TArray<FEvoToolSetting>& OutSettings) const override;
	virtual void ChangeSetting_Implementation(UEvoPowerSubsystem* Powers, int32 Index, float Value) override;
	virtual bool AimsAtValue() const override { return true; }
};

/** What a temporary emission gives off. */
UENUM(BlueprintType)
enum class EEvoFieldEmission : uint8
{
	/** Ambient noise that covers the sounds of the place. */
	Noise,
	/** A scent laid on a channel of the scent field, carried by the wind. */
	Scent,
	/** Degrees added to (or taken from) the felt temperature. */
	Heat
};

/**
 * Temporary emission: a rumble, a lure scent, or a source of heat (or cold) over a zone for a while, through an
 * experiment zone (saved with the game, never in a model of planet). Heat acts at once on the regulation of the bodies.
 */
UCLASS(meta = (DisplayName = "Field emission"))
class EVOLUTION_API UEvoAction_FieldEmission : public UEvoPowerAction
{
	GENERATED_BODY()

public:
#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action") EEvoFieldEmission Kind = EEvoFieldEmission::Heat;
	/** At the centre: noise added to the ambient, scent laid per second, or felt degrees (negative: a cold breath). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action") float Amount = 12.f;
	/** Limits of the slider of the amount. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action") FVector2f AmountRange = FVector2f(-20.f, 20.f);
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action") float AmountStep = 2.f;
	/** Channel of the scent field (Id) a scent is laid on. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action", meta = (GetOptions = "/Script/evolution.EvoWorldOptions.GetScents")) FName ScentChannel = TEXT("Prey");
	/** Simulated seconds it lasts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action", meta = (ClampMin = "10")) float Duration = 120.f;

	virtual bool CanApply_Implementation(const FEvoPowerContext& Context, FText& OutReason) const override;
	virtual void Apply_Implementation(const FEvoPowerContext& Context) const override;
	virtual void DescribeStakes_Implementation(const FEvoPowerContext& Context, FEvoStakes& Stakes) const override;
	virtual void GetSettings_Implementation(UEvoPowerSubsystem* Powers, TArray<FEvoToolSetting>& OutSettings) const override;
	virtual void ChangeSetting_Implementation(UEvoPowerSubsystem* Powers, int32 Index, float Value) override;
};

/** Local climate: brings the lasting temperature and humidity of a zone to the values of two sliders. */
UCLASS(meta = (DisplayName = "Set local climate"))
class EVOLUTION_API UEvoAction_SetClimate : public UEvoPowerAction
{
	GENERATED_BODY()

public:
#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action", meta = (ScriptName = "UseTemperature")) bool bTemperature = true;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action") float Temperature = 18.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action", meta = (ScriptName = "UseHumidity")) bool bHumidity = true;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action", meta = (ClampMin = "0", ClampMax = "1")) float Humidity = 0.6f;
	/** Share of the gap closed by one pass at strength 1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action", meta = (ClampMin = "0.01", ClampMax = "1")) float Share = 0.35f;

	virtual bool CanApply_Implementation(const FEvoPowerContext& Context, FText& OutReason) const override;
	virtual void Apply_Implementation(const FEvoPowerContext& Context) const override;
	virtual void DescribeStakes_Implementation(const FEvoPowerContext& Context, FEvoStakes& Stakes) const override;
	virtual void GetSettings_Implementation(UEvoPowerSubsystem* Powers, TArray<FEvoToolSetting>& OutSettings) const override;
	virtual void ChangeSetting_Implementation(UEvoPowerSubsystem* Powers, int32 Index, float Value) override;
	virtual void ToggleSetting(UEvoPowerSubsystem* Powers, int32 Index) override;
	virtual bool AimsAtValue() const override { return true; }
};

/** Plants a food of the config (bPlanted) or a land feature (thicket, herbs...): it takes root, grows and spreads by the common rules. */
UCLASS(meta = (DisplayName = "Plant"))
class EVOLUTION_API UEvoAction_Plant : public UEvoPowerAction
{
	GENERATED_BODY()

public:
#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif

	/** Id of a planted food or of a land feature of the simulation config. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action", meta = (GetOptions = "/Script/evolution.EvoWorldOptions.GetPlantings")) FName Planting;
	/** Cover added by one pass at strength 1 (negative: uproots). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action", meta = (ClampMin = "-1", ClampMax = "1")) float Amount = 0.3f;

	virtual bool CanApply_Implementation(const FEvoPowerContext& Context, FText& OutReason) const override;
	virtual void Apply_Implementation(const FEvoPowerContext& Context) const override;
	virtual void DescribeStakes_Implementation(const FEvoPowerContext& Context, FEvoStakes& Stakes) const override;
};

/** Shifts the target temperature (or adds a transient heat that fades). */
UCLASS(meta = (DisplayName = "Modify temperature"))
class EVOLUTION_API UEvoAction_ModifyTemperature : public UEvoPowerAction
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action")
	float DeltaCelsius = 2.5f;

	/** Fades away by itself (fires, eruptions) instead of a lasting change. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action")
	bool bTransient = false;

	virtual void Apply_Implementation(const FEvoPowerContext& Context) const override;
	virtual void DescribeStakes_Implementation(const FEvoPowerContext& Context, FEvoStakes& Stakes) const override;
};

/** Rain (positive) or drought (negative). */
UCLASS(meta = (DisplayName = "Modify humidity"))
class EVOLUTION_API UEvoAction_ModifyHumidity : public UEvoPowerAction
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action")
	float Delta = 0.18f;

	virtual void Apply_Implementation(const FEvoPowerContext& Context) const override;
	virtual void DescribeStakes_Implementation(const FEvoPowerContext& Context, FEvoStakes& Stakes) const override;
};

/** Grows plants (fraction of the maximum biomass). */
UCLASS(meta = (DisplayName = "Add plants"))
class EVOLUTION_API UEvoAction_AddPlants : public UEvoPowerAction
{
	GENERATED_BODY()

public:
	/** Density sown: no cell is filled beyond this share of the maximum biomass (slider when adjustable). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action", meta = (ClampMin = "0", ClampMax = "1"))
	float Density = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action")
	bool bAdjustableDensity = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action")
	float CapacityFraction = 0.3f;

	/** Negative values burn the plants (fraction removed). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action", meta = (ClampMin = "0", ClampMax = "1"))
	float BurnFraction = 0.f;

	virtual void Apply_Implementation(const FEvoPowerContext& Context) const override;
	virtual void DescribeStakes_Implementation(const FEvoPowerContext& Context, FEvoStakes& Stakes) const override;
	virtual void GetSettings_Implementation(UEvoPowerSubsystem* Powers, TArray<FEvoToolSetting>& OutSettings) const override;
	virtual void ChangeSetting_Implementation(UEvoPowerSubsystem* Powers, int32 Index, float Value) override;
};

/** Enriches (ashes, compost) or impoverishes the soil. */
UCLASS(meta = (DisplayName = "Modify fertility"))
class EVOLUTION_API UEvoAction_ModifyFertility : public UEvoPowerAction
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action")
	float Delta = 0.3f;

	virtual void Apply_Implementation(const FEvoPowerContext& Context) const override;
	virtual void DescribeStakes_Implementation(const FEvoPowerContext& Context, FEvoStakes& Stakes) const override;
};

/** Pushes any environment factor that accepts offsets (custom factors), found by Id. */
UCLASS(meta = (DisplayName = "Modify environment factor"))
class EVOLUTION_API UEvoAction_ModifyFactor : public UEvoPowerAction
{
	GENERATED_BODY()

public:
#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action", meta = (GetOptions = "/Script/evolution.EvoWorldOptions.GetFactors"))
	FName FactorId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action")
	float Delta = 1.f;

	virtual void Apply_Implementation(const FEvoPowerContext& Context) const override;
};

/** Cosmic rays: births in the zone mutate more for a while (1 = twice the variation). */
UCLASS(meta = (DisplayName = "Boost mutations"))
class EVOLUTION_API UEvoAction_MutationBoost : public UEvoPowerAction
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action", meta = (ClampMin = "0"))
	float Boost = 2.f;

	virtual void Apply_Implementation(const FEvoPowerContext& Context) const override;
	virtual void DescribeStakes_Implementation(const FEvoPowerContext& Context, FEvoStakes& Stakes) const override;
};

/** Disease: deadlier in crowded cells and in genetically uniform species. */
UCLASS(meta = (DisplayName = "Epidemic"))
class EVOLUTION_API UEvoAction_Epidemic : public UEvoPowerAction
{
	GENERATED_BODY()

public:
	/** Death chance at the centre of a crowded cell for a uniform species. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action", meta = (ClampMin = "0", ClampMax = "1"))
	float Severity = 0.6f;

	virtual void Apply_Implementation(const FEvoPowerContext& Context) const override;
	virtual void DescribeStakes_Implementation(const FEvoPowerContext& Context, FEvoStakes& Stakes) const override;
};

/** Kills a fraction of the creatures in the zone. */
UCLASS(meta = (DisplayName = "Cull creatures"))
class EVOLUTION_API UEvoAction_Cull : public UEvoPowerAction
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action", meta = (ClampMin = "0", ClampMax = "1"))
	float Fraction = 0.9f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action")
	EEvoDeathCause Cause = EEvoDeathCause::Catastrophe;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action")
	bool bOnlyPredators = false;

	virtual void Apply_Implementation(const FEvoPowerContext& Context) const override;
	virtual void DescribeStakes_Implementation(const FEvoPowerContext& Context, FEvoStakes& Stakes) const override;
};

/** Manna: feeds the creatures of the zone. */
UCLASS(meta = (DisplayName = "Feed creatures"))
class EVOLUTION_API UEvoAction_Feed : public UEvoPowerAction
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action", meta = (ClampMin = "0", ClampMax = "1"))
	float EnergyFraction = 0.5f;

	virtual void Apply_Implementation(const FEvoPowerContext& Context) const override;
	virtual void DescribeStakes_Implementation(const FEvoPowerContext& Context, FEvoStakes& Stakes) const override;
};

/** Places a group of a brand new species. */
UCLASS(meta = (DisplayName = "Introduce species"))
class EVOLUTION_API UEvoAction_IntroduceSpecies : public UEvoPowerAction
{
	GENERATED_BODY()

public:
#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif

	/** Kind of animal (None = first archetype of the simulation config). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action")
	TObjectPtr<UEvoSpeciesArchetype> Archetype;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action", meta = (ClampMin = "1"))
	int32 Count = 12;

	/** Use the archetype's founder genes (otherwise FounderGenome). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action")
	bool bUseArchetypeFounder = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action", meta = (EditCondition = "!bUseArchetypeFounder"))
	FEvoGenome FounderGenome;

	virtual bool CanApply_Implementation(const FEvoPowerContext& Context, FText& OutReason) const override;
	virtual void Apply_Implementation(const FEvoPowerContext& Context) const override;
	virtual void DescribeStakes_Implementation(const FEvoPowerContext& Context, FEvoStakes& Stakes) const override;
};

/** A question ready to be asked in the laboratory: the conditions that answer it. */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoLabQuestion
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Question") FText Text;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Question") float TemperatureOffset = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Question") float HumidityOffset = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Question", meta = (ClampMin = "0")) float FoodGrowth = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Question", meta = (ClampMin = "0")) float HuntingFactor = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Question", meta = (ClampMin = "0")) float Competition = 1.f;
};

/**
 * Ecological laboratory (vision 7.2): the zone of the power gets temporary conditions (temperature, humidity, food,
 * hunting, darkness) for Duration seconds, then returns to normal. Animals come and go: it is not a cage.
 * Sanctuary (no hunting), darkness and glaciation are zones too.
 */
UCLASS(meta = (DisplayName = "Experiment zone"))
class EVOLUTION_API UEvoAction_ExperimentZone : public UEvoPowerAction
{
	GENERATED_BODY()

public:
#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif

	/** Ice front: radius at the start of a zone that advances to the radius of the power, then retreats (0 = fixed zone). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action", meta = (ClampMin = "0"))
	float FrontStart = 0.f;

	/** Fertility left in the ground the front uncovers. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action", meta = (ClampMin = "0", ClampMax = "1"))
	float Moraine = 0.f;

	/** Shown on the map, in the hover panel and in the journal. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action")
	FText Label;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action")
	FLinearColor Color = FLinearColor(0.6f, 0.85f, 1.f);

	/** Simulated seconds the conditions last. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action", meta = (ClampMin = "5"))
	float Duration = 180.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action")
	float TemperatureOffset = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action")
	float HumidityOffset = 0.f;

	/** Regrowth of plants and produced foods (1 = unchanged). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action", meta = (ClampMin = "0"))
	float FoodGrowth = 1.f;

	/** Success of hunts on prey inside (0 = sanctuary, 1 = unchanged). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action", meta = (ClampMin = "0"))
	float HuntingFactor = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action", meta = (ClampMin = "0"))
	float Competition = 1.f;

	/** The conditions are the player's: placed first, then set on a card beside the zone (tool "Experimental zone"). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action")
	bool bAdjustable = false;

	/** Questions offered on that card; the player can also set each condition. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action", meta = (EditCondition = "bAdjustable"))
	TArray<FEvoLabQuestion> Questions;

	/** Does the zone hold exactly the conditions of a question? */
	bool Asks(const FEvoLabQuestion& Question) const;
	/** Sets the conditions of a question; the duration stays. */
	void Ask(const FEvoLabQuestion& Question);

	/** Night inside, whatever the sun (night vision becomes an asset). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action")
	bool bDarkness = false;

	virtual void Apply_Implementation(const FEvoPowerContext& Context) const override;
	virtual void DescribeStakes_Implementation(const FEvoPowerContext& Context, FEvoStakes& Stakes) const override;
	virtual void GetSettings_Implementation(UEvoPowerSubsystem* Powers, TArray<FEvoToolSetting>& OutSettings) const override;
	virtual void ChangeSetting_Implementation(UEvoPowerSubsystem* Powers, int32 Index, float Value) override;
};

/**
 * Blessing (vision 7.3): favours, for a while, the members of the most numerous lineage of the zone whose gene lies
 * on one side of the species mean (they reproduce at a lower energy). Selection on existing variation, never a mutation.
 */
UCLASS(meta = (DisplayName = "Blessing (temporary selection)"))
class EVOLUTION_API UEvoAction_Blessing : public UEvoPowerAction
{
	GENERATED_BODY()

public:
#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action", meta = (GetOptions = "/Script/evolution.EvoGeneOptions.GetGenes"))
	FName Gene;

	/** +1 favours high values of the gene, -1 low ones. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action")
	float Direction = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action", meta = (ClampMin = "0", ClampMax = "1"))
	float Strength = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action", meta = (ClampMin = "5"))
	float Duration = 240.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action")
	FText Label;

	virtual bool CanApply_Implementation(const FEvoPowerContext& Context, FText& OutReason) const override;
	virtual void Apply_Implementation(const FEvoPowerContext& Context) const override;
	virtual void DescribeStakes_Implementation(const FEvoPowerContext& Context, FEvoStakes& Stakes) const override;
	virtual void GetSettings_Implementation(UEvoPowerSubsystem* Powers, TArray<FEvoToolSetting>& OutSettings) const override;
	virtual void ChangeSetting_Implementation(UEvoPowerSubsystem* Powers, int32 Index, float Value) override;
};

/** A paired release uses two clicks but pays only once, when both sites have been validated. */
UCLASS(meta = (DisplayName = "Paired release"))
class EVOLUTION_API UEvoAction_PairedRelease : public UEvoPowerAction
{
	GENERATED_BODY()

public:
#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif

	UPROPERTY(EditAnywhere, Category = "Action", meta = (ClampMin = "1"))
	int32 GroupSize = 10;

	virtual bool CanApply_Implementation(const FEvoPowerContext& Context, FText& OutReason) const override;
	virtual void Apply_Implementation(const FEvoPowerContext& Context) const override;
	virtual void DescribeStakes_Implementation(const FEvoPowerContext& Context, FEvoStakes& Stakes) const override;
};

/** Dense forest: raises the tree cover of the zone (the climate keeps it, or lets it decline where trees cannot live). */
UCLASS(meta = (DisplayName = "Grow trees"))
class EVOLUTION_API UEvoAction_GrowTrees : public UEvoPowerAction
{
	GENERATED_BODY()

public:
	/** Density planted: the cover is never raised beyond it (slider when adjustable). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action", meta = (ClampMin = "0", ClampMax = "1"))
	float Density = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action")
	bool bAdjustableDensity = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action", meta = (ClampMin = "0", ClampMax = "1"))
	float Amount = 0.6f;

	virtual bool CanApply_Implementation(const FEvoPowerContext& Context, FText& OutReason) const override;
	virtual void Apply_Implementation(const FEvoPowerContext& Context) const override;
	virtual void DescribeStakes_Implementation(const FEvoPowerContext& Context, FEvoStakes& Stakes) const override;
	virtual void GetSettings_Implementation(UEvoPowerSubsystem* Powers, TArray<FEvoToolSetting>& OutSettings) const override;
	virtual void ChangeSetting_Implementation(UEvoPowerSubsystem* Powers, int32 Index, float Value) override;
};

/** Meteor impact: crater with a rim, fire, transient heat, fertile ashes, victims. */
UCLASS(meta = (DisplayName = "Impact"))
class EVOLUTION_API UEvoAction_Impact : public UEvoPowerAction
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action")
	float CraterDepth = 0.45f;

	virtual void Apply_Implementation(const FEvoPowerContext& Context) const override;
	virtual void DescribeStakes_Implementation(const FEvoPowerContext& Context, FEvoStakes& Stakes) const override;
};

/**
 * Writes a line in the journal ({0} = number of victims of the power so far, if any). The line becomes
 * the text of the power's event in the history (with its victims per species and its place).
 */
UCLASS(meta = (DisplayName = "Journal entry"))
class EVOLUTION_API UEvoAction_JournalEntry : public UEvoPowerAction
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action", meta = (MultiLine = true))
	FText Message;

	/** Only used when the action runs outside a power (events of powers are always in the Power category). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action")
	EEvoJournalCategory Category = EEvoJournalCategory::Power;

	/** Major: banner and automatic pause. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action")
	bool bMajor = false;

	virtual void Apply_Implementation(const FEvoPowerContext& Context) const override;
};
