// Evolution — fields of the world (phase 7E, Docs/PHASE_7_MONDE.md): light, wind, weather, noise, scents, substrate and heat,
// one value per cell (or per cell and habitat layer), each at its own whole number of steps. Settings, saved state, and the
// pure kernels (wind, fronts, transport) that the simulation subsystem calls from EvoSimulationFields.cpp.

#pragma once

#include "CoreMinimal.h"
#include "Core/EvoTypes.h"
#include "Ecology/EvoFoodResource.h"
#include "EvoWorldFields.generated.h"

struct FEvoHexGrid;

/** The fields of the world, in the order of their clocks. The Id of each one is its sheet in DA_FieldSenseCharter. */
UENUM(BlueprintType)
enum class EEvoWorldField : uint8
{
	Light,
	Wind,
	Weather,
	Noise,
	Scent,
	Substrate,
	Heat,
	Count UMETA(Hidden)
};
static constexpr int32 EvoWorldFieldCount = static_cast<int32>(EEvoWorldField::Count);

/** Maps of the fields (the heatmap layer's FactorIndex is Kind * 16 + channel). Appended after the other maps. */
UENUM(BlueprintType)
enum class EEvoFieldMap : uint8
{
	Daylight,
	Photoperiod,
	Wind,
	Weather,
	NoiseEmitted,
	NoiseAmbient,
	Scent,
	Substrate,
	FeltTemperature,
	BodyHeat
};

/** What leaves a scent. */
UENUM(BlueprintType)
enum class EEvoScentSource : uint8
{
	/** Animals that do not hunt, per kilogram. */
	Prey			UMETA(DisplayName = "Prey (animals that do not hunt)"),
	/** Hunters, per kilogram. */
	Hunters			UMETA(DisplayName = "Hunters"),
	/** Adults ready to breed, per kilogram. */
	Mates			UMETA(DisplayName = "Mates (adults ready to breed)"),
	/** Every adult, per kilogram (the marks of a territory). */
	Adults			UMETA(DisplayName = "Adults (territory)"),
	/** Carcass stock of the cell, per unit of meat. */
	Carcass			UMETA(DisplayName = "Carcasses")
};

USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoCalendarSettings
{
	GENERATED_BODY()

	/** Simulated seconds in a year (four seasons). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Calendar", meta = (ClampMin = "60"))
	float YearSeconds = 1800.f;

	/** Degrees the sun swings north and south of its mean course over a year (phase 7E-2). 0: no seasons, the sun keeps the
	 *  fixed course it had before phase 7E (control run "fixed season": growth, fruit and breeding as before). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Calendar", meta = (ClampMin = "0", ClampMax = "40"))
	float SeasonTilt = 20.f;

	/** Mean declination of the sun, in degrees (the fixed course before phase 7E: 12). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Calendar", meta = (ClampMin = "-30", ClampMax = "30"))
	float BaseDeclination = 12.f;

	/** Tilt at which the season effects below reach their full swing (they scale with SeasonTilt / ReferenceTilt). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Seasons", meta = (ClampMin = "1"))
	float ReferenceTilt = 20.f;

	/** Swing of plant growth with the season, at the pole and the full tilt: growth x (1 + GrowthSwing x season), season in
	 *  -1..1 = sine of the latitude x sine of the year. Its mean over a year is exactly 1 (same yearly supply as without seasons). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Seasons", meta = (ClampMin = "0", ClampMax = "0.95"))
	float GrowthSwing = 0.4f;

	/** Same for the fruit growing back on the trees. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Seasons", meta = (ClampMin = "0", ClampMax = "0.95"))
	float FruitSwing = 0.6f;

	/** Raise of the energy needed to breed in the depth of winter (share of the usual threshold, capped below a full reserve). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Seasons", meta = (ClampMin = "0"))
	float WinterBreeding = 0.15f;

	/** Degrees the wind belts follow the seasons, per degree of the yearly swing (of SeasonTilt, or 10 degrees while it is 0). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Calendar", meta = (ClampMin = "0"))
	float WindBeltShift = 0.5f;
};

/**
 * Sky and calendar set by the player (phase 7E-3, tool "Sky and seasons"): a value at 0 or below keeps the one of the config
 * (FEvoCalendarSettings::SeasonTilt and YearSeconds, UEvoSimulationConfig::DaySeconds). Lasting: saved with the game (version 18)
 * and in the models of planets, without the shifts (a new game starts its sun and its year from the beginning).
 */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoSkyLevers
{
	GENERATED_BODY()

	/** Degrees of the yearly swing of the sun (below 0: the config's). */
	UPROPERTY(BlueprintReadOnly, Category = "Sky") float SeasonTilt = -1.f;
	/** Simulated seconds of a day and of a year (0: the config's). */
	UPROPERTY(BlueprintReadOnly, Category = "Sky") float DaySeconds = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Sky") float YearSeconds = 0.f;
	/** Kept continuous across a change of length: degrees added to the angle of the sun, share of a year added to the calendar. */
	UPROPERTY() double DayShift = 0.0;
	UPROPERTY() double YearShift = 0.0;

	/** True once the player changed anything (neutral levers leave the checksum and the print of a model as before). */
	bool IsSet() const { return SeasonTilt >= 0.f || DaySeconds > 0.f || YearSeconds > 0.f || DayShift != 0.0 || YearShift != 0.0; }
};

USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoLightSettings
{
	GENERATED_BODY()

	/** Sun height (dot product of the sun and the vertical) where dusk ends and where full day begins. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Light")
	float DuskEnd = -0.06f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Light")
	float DayStart = 0.12f;

	/** Share of the light kept away by full rain (fog counts for 60 %). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Light", meta = (ClampMin = "0", ClampMax = "1"))
	float CloudDim = 0.55f;

	/** Share of the light the trees take from the ground below a full cover, and from the understory. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Light", meta = (ClampMin = "0", ClampMax = "1"))
	float CanopyShade = 0.85f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Light", meta = (ClampMin = "0", ClampMax = "1"))
	float UnderstoryShade = 0.55f;

	/** Light lost in water per unit of depth (exponential); the water layer reads a quarter of the depth. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Light", meta = (ClampMin = "0"))
	float WaterAbsorption = 6.f;
};

USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoWindSettings
{
	GENERATED_BODY()

	/** Steps between two updates (whole, so a replay falls on the same steps). 10 since the measure of 7E-1: every 3 steps
	 *  cost 0.028 ms per step for a wind that turns over hundreds of seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wind", meta = (ClampMin = "1"))
	int32 IntervalSteps = 10;

	/** Cells per second of the belts: trade winds from the east near the equator, westerlies at mid latitudes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wind", meta = (ClampMin = "0"))
	float BeltSpeed = 0.3f;

	/** Cells per second of the north-south return of the belts (towards the equator in the tropics). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wind", meta = (ClampMin = "0"))
	float ReturnSpeed = 0.08f;

	/** Cells per second of the swirls that wander across the belts (divergence free). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wind", meta = (ClampMin = "0"))
	float SwirlSpeed = 0.16f;

	/** Size of the swirls: about this many swirls around the planet. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wind", meta = (ClampMin = "0.5"))
	float SwirlScale = 2.5f;

	/** Simulated seconds for a swirl pattern to turn once around its axis. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wind", meta = (ClampMin = "10"))
	float SwirlSeconds = 900.f;

	/** Share of the speed lost on the highest ground, and the altitude where the loss is full. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wind", meta = (ClampMin = "0", ClampMax = "1"))
	float HighlandDrag = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wind", meta = (ClampMin = "0.01"))
	float HighlandAltitude = 0.5f;

	/** Effects (phase 7E-2). Glides and flights go faster with the wind behind them: speed x (1 + GlideWind x wind along the
	 *  path / glide speed), between GlideWindRange.X and .Y. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects", meta = (ClampMin = "0"))
	float GlideWind = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects")
	FVector2f GlideWindRange = FVector2f(0.3f, 2.f);

	/** Altitude a glide may gain per cell/s of wind behind it (lost against it): a landing uphill with the wind. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects", meta = (ClampMin = "0"))
	float GlideWindHeight = 0.15f;

	/** A fire spreads downwind: each burning cell sets its neighbour alight at FireWind x wind towards it (share of its own
	 *  strength, at most 1), FireSpreadRings times. The preview of the gesture shows the same zone. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects", meta = (ClampMin = "0"))
	float FireWind = 2.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects", meta = (ClampMin = "0", ClampMax = "4"))
	int32 FireSpreadRings = 2;
};

USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoWeatherSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather", meta = (ClampMin = "1"))
	int32 IntervalSteps = 10;

	/** Fronts alive at once. Each is born, drifts with the belts and dies at times set by the seed alone. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather", meta = (ClampMin = "0", ClampMax = "32"))
	int32 Fronts = 8;

	/** Mean life of a front, simulated seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather", meta = (ClampMin = "10"))
	float FrontSeconds = 300.f;

	/** Mean radius of a front, in cells. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather", meta = (ClampMin = "1"))
	float FrontRadius = 5.f;

	/** Rain starts above this strength of front times moisture. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather", meta = (ClampMin = "0", ClampMax = "0.95"))
	float RainThreshold = 0.25f;

	/** Moisture below which a front brings no rain. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather", meta = (ClampMin = "0", ClampMax = "1"))
	float DryAir = 0.25f;

	/** A storm needs this much rain and warmth (degrees where it starts and where it is full). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather", meta = (ClampMin = "0", ClampMax = "1"))
	float StormRain = 0.55f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather")
	float StormWarmFrom = 16.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather")
	float StormWarmFull = 28.f;

	/** Fog: moist air (from, full), calm wind (cells per second where it is gone), cool air (degrees where it is gone). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather", meta = (ClampMin = "0", ClampMax = "1"))
	float FogMoistureFrom = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather", meta = (ClampMin = "0", ClampMax = "1"))
	float FogMoistureFull = 0.92f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather", meta = (ClampMin = "0.01"))
	float FogCalm = 0.18f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather")
	float FogWarmth = 24.f;

	/** Effects (phase 7E-2): share of the sight lost by full fog and full rain when a hunt is spotted (at least MinSight left). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects", meta = (ClampMin = "0", ClampMax = "1"))
	float FogSight = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects", meta = (ClampMin = "0", ClampMax = "1"))
	float RainSight = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects", meta = (ClampMin = "0", ClampMax = "1"))
	float MinSight = 0.3f;

	/** Fog from which an animal looks one ring less far when it chooses where to go. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects", meta = (ClampMin = "0", ClampMax = "1.01"))
	float FogBlind = 0.6f;

	/** Lever of the player (phase 7E-3): a lasting tendency per cell, -1 (clear skies) to +1 (wet). Wet: a drizzle of this index
	 *  x tendency x moisture even without a front; clear: the rain of the fronts x (1 + tendency), none at -1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Levers", meta = (ClampMin = "0", ClampMax = "1"))
	float TendencyDrizzle = 0.45f;

	/** The moisture fog needs is lowered by this x the tendency (raised under clear skies). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Levers", meta = (ClampMin = "0", ClampMax = "1"))
	float TendencyFog = 0.3f;
};

/** How loud each act is (the noise it leaves in its cell and layer for the next step). */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoCallLoudness
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Calls", meta = (ClampMin = "0")) float Alarm = 2.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Calls", meta = (ClampMin = "0")) float Attack = 1.5f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Calls", meta = (ClampMin = "0")) float Capture = 3.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Calls", meta = (ClampMin = "0")) float Flight = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Calls", meta = (ClampMin = "0")) float Defence = 1.5f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Calls", meta = (ClampMin = "0")) float Wrestle = 2.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Calls", meta = (ClampMin = "0")) float Birth = 0.5f;
};

USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoNoiseSettings
{
	GENERATED_BODY()

	/** Noise of a walking animal per kilogram and per cell per second of its speed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Noise", meta = (ClampMin = "0"))
	float StepLoudness = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Noise")
	FEvoCallLoudness Calls;

	/** Ambient noise: breakers on the coasts per cell per second of wind (half of it on open water), rain and storm at full. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Noise", meta = (ClampMin = "0"))
	float WaveLoudness = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Noise", meta = (ClampMin = "0"))
	float RainLoudness = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Noise", meta = (ClampMin = "0"))
	float StormLoudness = 2.f;
};

USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoScentChannel
{
	GENERATED_BODY()

	/** Stable name (saves find the channel again by it). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scent")
	FName Id;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scent")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scent")
	EEvoScentSource Source = EEvoScentSource::Prey;

	/** Scent left per second, per kilogram (per unit of meat for carcasses). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scent", meta = (ClampMin = "0"))
	float Rate = 1.f;

	/** Simulated seconds for a scent to lose half of its strength. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scent", meta = (ClampMin = "0.5"))
	float HalfLife = 20.f;

	/** Strongest scent a cell can hold. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scent", meta = (ClampMin = "0.01"))
	float Max = 200.f;

	/** A trail left by the feet: its half-life follows the ground (TrackKeep of the substrate: mud and snow keep it, rock loses it). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scent")
	bool bTrail = true;
};

USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoScentSettings
{
	GENERATED_BODY()

	FEvoScentSettings();

	/** 4 since the measure of 7E-1 (every 2 steps: 0.073 ms per step); a trace moves 0.12 cell per update at 0.3 cell/s. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scent", meta = (ClampMin = "1"))
	int32 IntervalSteps = 4;

	/** Share per second that drifts to each neighbour without wind. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scent", meta = (ClampMin = "0"))
	float Diffusion = 0.05f;

	/** Largest share of a cell that leaves it in one update (the rest stays). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scent", meta = (ClampMin = "0.05", ClampMax = "0.95"))
	float MaxOutflow = 0.5f;

	/** Share per second washed away by full rain. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scent", meta = (ClampMin = "0"))
	float RainWash = 0.15f;

	/** A trace weaker than this is gone (it counts as faded): the update then skips the cells without any scent. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scent", meta = (ClampMin = "0"))
	float Floor = 0.01f;

	/** At most 8 channels. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scent")
	TArray<FEvoScentChannel> Channels;
};

/** A kind of ground. Its share of a cell is the product of its conditions, times what earlier kinds left; the last kind takes the rest. */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoSubstrateKind
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Substrate")
	FName Id;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Substrate")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Substrate")
	FLinearColor MapColor = FLinearColor::Gray;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Substrate")
	TArray<FEvoFoodDriver> Conditions;

	/** Effects (phase 7E-2), mixed by the shares of the cell. Speed and energy of a walk on the ground, relative to firm soil. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects", meta = (ClampMin = "0.05"))
	float WalkSpeed = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects", meta = (ClampMin = "0"))
	float WalkBurn = 1.f;

	/** Ease of digging: speed in burrows and of pulling food out of the ground. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects", meta = (ClampMin = "0"))
	float DigEase = 1.f;

	/** Half-life of the trails left on it, relative to the channel's own. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects", meta = (ClampMin = "0.05"))
	float TrackKeep = 1.f;
};

USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoSubstrateSettings
{
	GENERATED_BODY()

	FEvoSubstrateSettings();

	/** Steps between two updates (it also follows every change of relief at once). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Substrate", meta = (ClampMin = "1"))
	int32 IntervalSteps = 30;

	/** In order of priority, at most 8; the last one takes what the others leave. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Substrate")
	TArray<FEvoSubstrateKind> Kinds;

	/** Share of the loss of speed on soft ground that the traction of limbs touching the ground without bearing wins back. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects", meta = (ClampMin = "0", ClampMax = "1"))
	float TractionGrip = 0.5f;

	/** Strength of the effects of the ground (0: every cell walks, digs and keeps trails like firm soil; control runs). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects", meta = (ClampMin = "0", ClampMax = "1"))
	float EffectScale = 1.f;
};

USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoHeatSettings
{
	GENERATED_BODY()

	/** Steps between two updates of the felt temperature (the heat given off by the bodies is laid every step). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Heat", meta = (ClampMin = "1"))
	int32 IntervalSteps = 3;

	/** Degrees taken by one cell per second of wind, by full rain, and given by full sunshine. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Heat", meta = (ClampMin = "0"))
	float WindChill = 8.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Heat", meta = (ClampMin = "0"))
	float RainChill = 3.f;

	/** Degrees between the felt temperature in full sun and at night (half above, half below the air). 6 since phase 7E-2. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Heat", meta = (ClampMin = "0"))
	float SunWarmth = 6.f;

	/** Heat given off per kilogram to the power 0.75 (the signature a heat pit will read, phase 7F). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Heat", meta = (ClampMin = "0"))
	float BodyHeat = 1.f;
};

/**
 * Inherited regulation of the body's heat (phase 7E-2, Docs/PHASE_7_MONDE.md): r = the Regulation trait, 0 (ectotherm) to 1
 * (endotherm). f = cold felt below the comfort range of the Temperature factor, h = heat felt above it, both 0..1 over their span,
 * after the shelter of the cell. One response per body and cell, shared by the metabolism, the moves, the meals, the factor
 * stress (EvaluateEnvironment, GetFactorFit) and the heat the body gives off:
 *   activity = clamp(1 - ColdSlowdown x f x (1 - r), MinActivity, 1)  (speed, meals, energy of the moves)
 *   upkeep = BaseBurn x (r - Neutral) x (FixedCost + HeatingCost x f + CoolingCost x h)
 *   cold stress of the factor x (1 - ColdRelief x (r - Neutral)), heat stress x (1 + HeatLoad x (r - Neutral))
 * Neutral is the regulation of the founders: their burn and stress are those of before phase 7E-2, only the cold slows them.
 * A body below it is cheaper (more so in the cold, where an ectotherm slows down), one above it pays to stay active.
 */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoThermalSettings
{
	GENERATED_BODY()

	/** Trait of the genome config read as r (missing: MissingRegulation for every body). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Thermoregulation")
	FName RegulationTrait = TEXT("Regulation");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Thermoregulation", meta = (ClampMin = "0", ClampMax = "1"))
	float MissingRegulation = 0.5f;

	/** Regulation of the founders (the Thermoregulation gene's default): no change to the basal burn and to the stress. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Thermoregulation", meta = (ClampMin = "0", ClampMax = "1"))
	float Neutral = 0.5f;

	/** Degrees below the comfort range for full cold (f = 1), above it for full heat (h = 1). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Thermoregulation", meta = (ClampMin = "0.5"))
	float ColdSpan = 12.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Thermoregulation", meta = (ClampMin = "0.5"))
	float HeatSpan = 10.f;

	/** Share of the activity a full cold takes from a body that does not regulate. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Thermoregulation", meta = (ClampMin = "0", ClampMax = "1"))
	float ColdSlowdown = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Thermoregulation", meta = (ClampMin = "0.05", ClampMax = "1"))
	float MinActivity = 0.2f;

	/** Upkeep of the regulation, as shares of the basal burn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Thermoregulation", meta = (ClampMin = "0"))
	float FixedCost = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Thermoregulation", meta = (ClampMin = "0"))
	float HeatingCost = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Thermoregulation", meta = (ClampMin = "0"))
	float CoolingCost = 0.3f;

	/** How much the regulation eases the cold stress of the Temperature factor, and adds to its heat stress. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Thermoregulation", meta = (ClampMin = "0", ClampMax = "2"))
	float ColdRelief = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Thermoregulation", meta = (ClampMin = "0", ClampMax = "2"))
	float HeatLoad = 0.4f;

	/** Heat given off by a body that does not regulate, as a share of that of a full endotherm (the signature of phase 7F). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Thermoregulation", meta = (ClampMin = "0", ClampMax = "1"))
	float EctothermHeat = 0.3f;

	/** Share of the gap between felt and air temperature a burrow or the water removes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Thermoregulation", meta = (ClampMin = "0", ClampMax = "1"))
	float BurrowBuffer = 0.8f;
};

/** Thermal response of one body in one cell and layer (FEvoThermalSettings). */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoThermalResponse
{
	GENERATED_BODY()

	/** Felt temperature of the layer, in degrees. */
	UPROPERTY(BlueprintReadOnly, Category = "Thermoregulation") float Felt = 0.f;
	/** Cold and heat felt beyond the comfort range, 0..1. */
	UPROPERTY(BlueprintReadOnly, Category = "Thermoregulation") float Cold = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Thermoregulation") float Heat = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Thermoregulation") float Regulation = 0.5f;
	/** 0..1: speed, meals and energy of the moves. */
	UPROPERTY(BlueprintReadOnly, Category = "Thermoregulation") float Activity = 1.f;
	/** Energy per second the regulation adds to the burn (negative for a body more economical than the founders). */
	UPROPERTY(BlueprintReadOnly, Category = "Thermoregulation") float Upkeep = 0.f;
	/** Multipliers of the cold and heat stress of the Temperature factor. */
	UPROPERTY(BlueprintReadOnly, Category = "Thermoregulation") float ColdStress = 1.f;
	UPROPERTY(BlueprintReadOnly, Category = "Thermoregulation") float HeatStress = 1.f;
	/** Heat given off (the field Heat > emitted). */
	UPROPERTY(BlueprintReadOnly, Category = "Thermoregulation") float BodyHeat = 0.f;
};

/** Settings of the fields of the world (DA_SimulationConfig > World fields). */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoWorldFieldSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fields") FEvoCalendarSettings Calendar;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fields") FEvoLightSettings Light;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fields") FEvoWindSettings Wind;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fields") FEvoWeatherSettings Weather;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fields") FEvoNoiseSettings Noise;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fields") FEvoScentSettings Scent;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fields") FEvoSubstrateSettings Substrate;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fields") FEvoHeatSettings Heat;

	/** Steps between two updates of a field (1 for those of every step). */
	int32 GetInterval(EEvoWorldField Field) const;
};

/** One saved channel of a field. */
USTRUCT()
struct FEvoFieldChannelSave
{
	GENERATED_BODY()

	UPROPERTY() FName Id;
	UPROPERTY() TArray<float> Values;
};

/** A field in a save (version 17): its last step and the channels that cannot be rebuilt from the rest of the save. */
USTRUCT()
struct FEvoFieldSave
{
	GENERATED_BODY()

	UPROPERTY() FName Id;
	UPROPERTY() int64 LastStep = -1;
	UPROPERTY() TArray<FEvoFieldChannelSave> Channels;
};

/** A weather front at one moment: a pure function of the seed and the time. */
struct FEvoFront
{
	FVector3f Center = FVector3f::UnitZ();
	/** Cosine of its angular radius. */
	float CosRadius = 1.f;
	float Strength = 0.f;
};

/**
 * State of the fields (not a UObject: the subsystem owns one). Published values are what every reader sees during a step;
 * sources and pending impulses are written during a step and published at the next update.
 */
struct EVOLUTION_API FEvoWorldFields
{
	static constexpr int32 MaxScentChannels = 8;
	static constexpr int32 MaxSubstrates = 8;

	int32 NumCells = 0;
	/** Last step each field was computed at (INDEX_NONE: never since the start or the load). */
	int64 LastStep[EvoWorldFieldCount];

	/** Direction of each neighbour in the tangent plane of the cell (same layout as the grid's CSR neighbours), from EdgeOffsets[Cell]. */
	TArray<FVector3f> EdgeDirections;
	TArray<int32> EdgeOffsets;
	/** Largest altitude step to a neighbour (rebuilt with the relief). */
	TArray<float> Slope;
	/** East and north in the tangent plane of each cell (zero at the poles), and cos 3 lat, sin 3 lat, cos 6 lat, sin 6 lat. */
	TArray<FVector3f> East, North;
	TArray<FVector4f> LatitudeTrig;
	/** Scratch of the scent update: share of each edge, kept share of each cell, rain wash of each cell. */
	TArray<float> EdgeShares, Keep, Washed;
	TArray<uint8> Scented;
	TArray<TArray<float>> ScratchChannels;
	/** Milliseconds spent per part while a step profile runs (evo.StepCost): light, wind, weather, living, scent, substrate,
	 *  felt heat, ambient noise. Never in the checksum nor in a save. */
	double ProfileMs[8] = {};
	/** Layers holding noise or heat (bits): the others are not cleared every step. */
	uint32 EmittedLayers = 0, PendingLayers = 0, HeatLayers = 0;

	// Calendar (each step): share of the year, declination of the sun (degrees) and the axis the sun turns around.
	float YearPhase = 0.f;
	float Declination = 0.f;
	FVector3f SunAxis = FVector3f::UnitZ();

	// Light (each step): light of the sky reaching the top of each cell, 0 to 1.
	TArray<float> Daylight;
	// Wind: tangent vector, cells per second.
	TArray<FVector3f> Wind;
	// Weather: 0 to 1.
	TArray<float> Fog, Rain, Storm;
	// Noise: emitted by animals this step (per layer), impulses of the acts of this step for the next one, ambient.
	TArray<float> NoiseEmitted[EvoLayerCount];
	TArray<float> NoisePending[EvoLayerCount];
	TArray<float> NoiseAmbient;
	// Scents: one published value and one source accumulator per channel.
	TArray<TArray<float>> Scent;
	TArray<TArray<float>> ScentSources;
	TArray<float> Scratch;
	// Substrate: share of each kind per cell, and the main kind. Its effects mixed by the shares (phase 7E-2, derived from the
	// shares, never saved): walk speed and energy, ease of digging, 1 / keeping of the trails.
	TArray<TArray<float>> Substrate;
	TArray<uint8> MainSubstrate;
	TArray<float> WalkSpeed, WalkBurn, DigEase, TrackInverse;
	// Seasons (phase 7E-2): sine of the latitude about the axis of the sun, and the swing of the step (sine of the year x tilt
	// over the reference tilt): the season of a cell is their product, -1 (deep winter) to 1 (high summer).
	TArray<float> SeasonLatitude;
	float SeasonSwing = 0.f;
	// Heat: felt temperature per cell, heat given off by the bodies per layer this step.
	TArray<float> FeltTemperature;
	TArray<float> HeatEmitted[EvoLayerCount];

	FEvoWorldFields() { ResetClocks(); }
	void ResetClocks() { for (int64& Step : LastStep) { Step = INDEX_NONE; } }
	bool IsReady() const { return NumCells > 0; }

	/** Sizes every array to the grid (all zero) and caches the edge directions. */
	void Allocate(const FEvoHexGrid& Grid, const FEvoWorldFieldSettings& Settings);

	/** Hash of every published value, source and pending impulse (apart from the biological checksum). */
	uint32 Checksum() const;

	static FName FieldId(EEvoWorldField Field);

	/** Wind of the belts and swirls at a point (unit vector), before the drag of the relief. Pure function. */
	static FVector3f ComputeWind(const FVector3f& Point, double Time, int32 Seed, float BeltShiftDegrees, const FEvoWindSettings& Settings);

	/** ComputeWind over the whole grid, with the cached latitudes (once per update). */
	void ComputeWindField(const FEvoHexGrid& Grid, double Time, int32 Seed, float BeltShiftDegrees, const FEvoWindSettings& Settings, TArray<FVector3f>& Out) const;

	/** The fronts alive at a moment (pure function of the seed and the time). */
	static void ComputeFronts(double Time, int32 Seed, float CellAngle, const FEvoWindSettings& Wind, const FEvoWeatherSettings& Settings, TArray<FEvoFront>& Out);

	/**
	 * Carries a quantity one update forward: towards each neighbour at Diffusion + 2/3 of the wind along the edge (per second),
	 * at most MaxOutflow of the cell leaving it. Reads In only; conserves the total exactly (no decay here).
	 */
	static void Transport(const FEvoHexGrid& Grid, TConstArrayView<FVector3f> EdgeDirections, TConstArrayView<FVector3f> Wind, float Dt, float Diffusion, float MaxOutflow,
		TConstArrayView<float> In, TArray<float>& Out);
	/** The two halves of Transport: the share each edge carries during Dt and the share each cell keeps... */
	static void MakeShares(const FEvoHexGrid& Grid, TConstArrayView<FVector3f> EdgeDirections, TConstArrayView<FVector3f> Wind, float Dt, float Diffusion, float MaxOutflow,
		TArray<float>& Shares, TArray<float>& Kept, TConstArrayView<uint8> Active = TConstArrayView<uint8>());
	/** ...then moving a quantity by them (as many quantities as needed with the same shares). */
	static void Spread(const FEvoHexGrid& Grid, TConstArrayView<float> Shares, TConstArrayView<float> Kept, TConstArrayView<float> In, TArray<float>& Out);

	/**
	 * One update of every scent channel over Span seconds: the sources laid since the last update join the field (and are
	 * emptied), then it is carried by the wind (Transport), fades by its half-life, is washed by the rain and capped.
	 */
	void AdvanceScent(const FEvoHexGrid& Grid, const FEvoScentSettings& Settings, float Span);

	/** Deterministic hash in [0, 1). */
	static float Hash01(uint32 A, uint32 B, uint32 C = 0u, uint32 D = 0u);
};
