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

	/** Degrees the sun swings north and south of its mean course over a year. 0 in phase 7E-1: the sun keeps its fixed course
	 *  (the nights of a game do not change); phase 7E-2 raises it with the seasonal growth and breeding. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Calendar", meta = (ClampMin = "0", ClampMax = "40"))
	float SeasonTilt = 0.f;

	/** Degrees the wind belts follow the seasons, per degree of the yearly swing (of SeasonTilt, or 10 degrees while it is 0). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Calendar", meta = (ClampMin = "0"))
	float WindBeltShift = 0.5f;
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

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Heat", meta = (ClampMin = "0"))
	float SunWarmth = 3.f;

	/** Heat given off per kilogram to the power 0.75 (the signature a heat pit will read, phase 7F). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Heat", meta = (ClampMin = "0"))
	float BodyHeat = 1.f;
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
	// Substrate: share of each kind per cell, and the main kind.
	TArray<TArray<float>> Substrate;
	TArray<uint8> MainSubstrate;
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
