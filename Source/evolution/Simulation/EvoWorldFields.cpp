// Evolution — fields of the world (phase 7E): default settings and the pure kernels (wind, fronts, transport).

#include "Simulation/EvoWorldFields.h"
#include "Simulation/EvoHexGrid.h"
#include "Async/ParallelFor.h"

#define LOCTEXT_NAMESPACE "EvoFields"

namespace EvoWorldFieldsPrivate
{
	static FEvoFoodDriver Window(EEvoCellQuantity Quantity, float ZeroBelow, float FullFrom, float FullUntil, float ZeroAbove)
	{
		FEvoFoodDriver Driver;
		Driver.Quantity = Quantity;
		Driver.ZeroBelow = ZeroBelow;
		Driver.FullFrom = FullFrom;
		Driver.FullUntil = FullUntil;
		Driver.ZeroAbove = ZeroAbove;
		return Driver;
	}
	static constexpr float Never = 1.0e6f;

	/** Belt winds (east, north components in cells per second) at a latitude in radians. */
	static void Belts(float Latitude, float ShiftDegrees, const FEvoWindSettings& S, float& East, float& North)
	{
		const float Shifted = Latitude - FMath::DegreesToRadians(ShiftDegrees);
		// cos(3 lat): easterly trades at the equator, westerlies near 60 degrees; sin(6 lat): the surface returns of the three cells.
		East = -S.BeltSpeed * FMath::Cos(3.f * Shifted);
		North = -S.ReturnSpeed * FMath::Sin(6.f * Shifted);
	}

	static FVector3f UnitFromHash(float U, float V)
	{
		const float Z = 2.f * U - 1.f;
		const float R = FMath::Sqrt(FMath::Max(0.f, 1.f - Z * Z));
		const float Phi = 2.f * UE_PI * V;
		return FVector3f(R * FMath::Cos(Phi), R * FMath::Sin(Phi), Z);
	}
}

FEvoScentSettings::FEvoScentSettings()
{
	auto Add = [this](const TCHAR* Id, const FText& Name, EEvoScentSource Source, float Rate, float HalfLife, float Max)
	{
		FEvoScentChannel& Channel = Channels.AddDefaulted_GetRef();
		Channel.Id = Id;
		Channel.DisplayName = Name;
		Channel.Source = Source;
		Channel.Rate = Rate;
		Channel.HalfLife = HalfLife;
		Channel.Max = Max;
	};
	Add(TEXT("Prey"), LOCTEXT("ScentPrey", "Prey"), EEvoScentSource::Prey, 1.f, 20.f, 1000.f);
	Add(TEXT("Carcass"), LOCTEXT("ScentCarcass", "Carrion"), EEvoScentSource::Carcass, 0.5f, 30.f, 1000.f);
	Add(TEXT("Mate"), LOCTEXT("ScentMate", "Mates"), EEvoScentSource::Mates, 1.f, 10.f, 500.f);
	Add(TEXT("Territory"), LOCTEXT("ScentTerritory", "Territory"), EEvoScentSource::Adults, 0.2f, 180.f, 1000.f);
	// Carrion lies where it fell: its smell is no trail of feet.
	Channels[1].bTrail = false;
}

FEvoSubstrateSettings::FEvoSubstrateSettings()
{
	using namespace EvoWorldFieldsPrivate;
	using Q = EEvoCellQuantity;
	// Effects (phase 7E-2): walk speed, walk energy, ease of digging, keeping of the trails.
	auto Add = [this](const TCHAR* Id, const FText& Name, const FLinearColor& Color, std::initializer_list<FEvoFoodDriver> Conditions, FVector4f Effects)
	{
		FEvoSubstrateKind& Kind = Kinds.AddDefaulted_GetRef();
		Kind.Id = Id;
		Kind.DisplayName = Name;
		Kind.MapColor = Color;
		Kind.Conditions = Conditions;
		Kind.WalkSpeed = Effects.X;
		Kind.WalkBurn = Effects.Y;
		Kind.DigEase = Effects.Z;
		Kind.TrackKeep = Effects.W;
	};
	// In order of priority: snow on cold land, rock on steep slopes, sand on low shores and hot dry plains, mud on flat wet ground.
	Add(TEXT("Snow"), LOCTEXT("GroundSnow", "Snow"), FLinearColor(0.93f, 0.96f, 1.f),
		{ Window(Q::Temperature, -Never * 2.f, -Never, -4.f, 0.f), Window(Q::Altitude, -0.0001f, 0.f, Never, Never * 2.f) }, FVector4f(0.9f, 1.1f, 0.6f, 2.5f));
	Add(TEXT("Rock"), LOCTEXT("GroundRock", "Rock"), FLinearColor(0.42f, 0.41f, 0.40f),
		{ Window(Q::Slope, 0.3f, 0.45f, Never, Never * 2.f) }, FVector4f(0.97f, 1.03f, 0.15f, 0.3f));
	Add(TEXT("Sand"), LOCTEXT("GroundSand", "Sand"), FLinearColor(0.93f, 0.84f, 0.58f),
		{ Window(Q::Shore, 0.35f, 0.6f, Never, Never * 2.f), Window(Q::Altitude, -Never * 2.f, -Never, 0.05f, 0.14f) }, FVector4f(0.95f, 1.05f, 1.4f, 0.8f));
	Add(TEXT("Dunes"), LOCTEXT("GroundDunes", "Dunes"), FLinearColor(0.96f, 0.70f, 0.38f),
		{ Window(Q::Humidity, -Never * 2.f, -Never, 0.15f, 0.3f), Window(Q::Temperature, 14.f, 22.f, Never, Never * 2.f) }, FVector4f(0.9f, 1.1f, 1.3f, 0.5f));
	Add(TEXT("Mud"), LOCTEXT("GroundMud", "Mud"), FLinearColor(0.33f, 0.24f, 0.15f),
		{ Window(Q::Humidity, 0.36f, 0.5f, Never, Never * 2.f), Window(Q::Slope, -Never * 2.f, -Never, 0.16f, 0.26f), Window(Q::Temperature, 0.f, 3.f, Never, Never * 2.f) }, FVector4f(0.87f, 1.13f, 1.2f, 2.5f));
	Add(TEXT("Soil"), LOCTEXT("GroundSoil", "Soil"), FLinearColor(0.52f, 0.39f, 0.22f), {}, FVector4f(1.f, 1.f, 1.f, 1.f));
}

int32 FEvoWorldFieldSettings::GetInterval(EEvoWorldField Field) const
{
	switch (Field)
	{
	case EEvoWorldField::Wind: return FMath::Max(1, Wind.IntervalSteps);
	case EEvoWorldField::Weather: return FMath::Max(1, Weather.IntervalSteps);
	case EEvoWorldField::Scent: return FMath::Max(1, Scent.IntervalSteps);
	case EEvoWorldField::Substrate: return FMath::Max(1, Substrate.IntervalSteps);
	case EEvoWorldField::Heat: return FMath::Max(1, Heat.IntervalSteps);
	default: return 1;
	}
}

FName FEvoWorldFields::FieldId(EEvoWorldField Field)
{
	static const FName Ids[] = { TEXT("Light"), TEXT("Wind"), TEXT("Weather"), TEXT("Noise"), TEXT("Scent"), TEXT("Substrate"), TEXT("Heat") };
	static_assert(UE_ARRAY_COUNT(Ids) == EvoWorldFieldCount, "one Id per field");
	return Ids[static_cast<int32>(Field)];
}

void FEvoWorldFields::Allocate(const FEvoHexGrid& Grid, const FEvoWorldFieldSettings& Settings)
{
	const int32 N = Grid.Num();
	NumCells = N;
	ResetClocks();
	EdgeOffsets.SetNumUninitialized(N + 1);
	EdgeDirections.Reset();
	for (int32 Cell = 0; Cell < N; ++Cell)
	{
		EdgeOffsets[Cell] = EdgeDirections.Num();
		const FVector3f& P = Grid.GetCellCenter(Cell);
		for (const int32 Neighbor : Grid.GetNeighbors(Cell))
		{
			// The neighbour seen from this cell, in its tangent plane.
			const FVector3f Q = Grid.GetCellCenter(Neighbor);
			EdgeDirections.Add((Q - P * FVector3f::DotProduct(Q, P)).GetSafeNormal());
		}
	}
	EdgeOffsets[N] = EdgeDirections.Num();
	East.SetNumUninitialized(N);
	North.SetNumUninitialized(N);
	LatitudeTrig.SetNumUninitialized(N);
	for (int32 Cell = 0; Cell < N; ++Cell)
	{
		const FVector3f& P = Grid.GetCellCenter(Cell);
		const FVector3f Side = FVector3f::CrossProduct(FVector3f::UnitZ(), P);
		const float Length = Side.Size();
		// Belts are zero at the poles (cos 3 lat and sin 6 lat vanish there): no direction needed.
		East[Cell] = Length > 1.e-5f ? Side / Length : FVector3f::ZeroVector;
		North[Cell] = FVector3f::CrossProduct(P, East[Cell]);
		const float Latitude = FMath::Asin(FMath::Clamp(P.Z, -1.f, 1.f));
		LatitudeTrig[Cell] = FVector4f(FMath::Cos(3.f * Latitude), FMath::Sin(3.f * Latitude), FMath::Cos(6.f * Latitude), FMath::Sin(6.f * Latitude));
	}
	Slope.Init(0.f, N);
	Daylight.Init(0.f, N);
	Wind.Init(FVector3f::ZeroVector, N);
	Fog.Init(0.f, N);
	Rain.Init(0.f, N);
	Storm.Init(0.f, N);
	for (int32 L = 0; L < EvoLayerCount; ++L)
	{
		NoiseEmitted[L].Init(0.f, N);
		NoisePending[L].Init(0.f, N);
		HeatEmitted[L].Init(0.f, N);
	}
	NoiseAmbient.Init(0.f, N);
	const int32 Channels = FMath::Min(Settings.Scent.Channels.Num(), MaxScentChannels);
	Scent.SetNum(Channels);
	ScentSources.SetNum(Channels);
	for (int32 C = 0; C < Channels; ++C)
	{
		Scent[C].Init(0.f, N);
		ScentSources[C].Init(0.f, N);
	}
	Scratch.Init(0.f, N);
	const int32 Kinds = FMath::Min(Settings.Substrate.Kinds.Num(), MaxSubstrates);
	Substrate.SetNum(Kinds);
	for (TArray<float>& Share : Substrate) { Share.Init(0.f, N); }
	MainSubstrate.Init(0, N);
	for (TArray<float>* Mix : { &WalkSpeed, &WalkBurn, &DigEase, &TrackInverse }) { Mix->Init(1.f, N); }
	FeltTemperature.Init(0.f, N);
	// The sun turns about the axis of the planet's orbit (tilted 23 degrees, as the sky draws it).
	SunAxis = FVector3f(FRotator(0.f, 0.f, 23.f).Quaternion().RotateVector(FVector::UpVector));
	SeasonLatitude.SetNumUninitialized(N);
	for (int32 Cell = 0; Cell < N; ++Cell) { SeasonLatitude[Cell] = FMath::Clamp(FVector3f::DotProduct(Grid.GetCellCenter(Cell), SunAxis), -1.f, 1.f); }
	SeasonSwing = 0.f;
}

uint32 FEvoWorldFields::Checksum() const
{
	uint32 Hash = FCrc::MemCrc32(LastStep, sizeof(LastStep));
	auto Mix = [&Hash](const auto& Values) { Hash = FCrc::MemCrc32(Values.GetData(), Values.Num() * Values.GetTypeSize(), Hash); };
	for (const float Value : { YearPhase, Declination, SeasonSwing }) { Hash = HashCombine(Hash, GetTypeHash(Value)); }
	Mix(Daylight); Mix(Wind); Mix(Fog); Mix(Rain); Mix(Storm); Mix(NoiseAmbient); Mix(FeltTemperature); Mix(MainSubstrate);
	for (int32 L = 0; L < EvoLayerCount; ++L) { Mix(NoiseEmitted[L]); Mix(NoisePending[L]); Mix(HeatEmitted[L]); }
	for (const TArray<float>& Values : Scent) { Mix(Values); }
	for (const TArray<float>& Values : ScentSources) { Mix(Values); }
	for (const TArray<float>& Values : Substrate) { Mix(Values); }
	return Hash;
}

float FEvoWorldFields::Hash01(uint32 A, uint32 B, uint32 C, uint32 D)
{
	// PCG-style mixing: the same on every platform, no random stream to save.
	uint32 H = A * 747796405u + 2891336453u;
	for (const uint32 V : { B, C, D })
	{
		H ^= V + 0x9e3779b9u + (H << 6) + (H >> 2);
		H = ((H >> ((H >> 28u) + 4u)) ^ H) * 277803737u;
		H = (H >> 22u) ^ H;
	}
	return static_cast<float>(H >> 8) / 16777216.f;
}

namespace EvoWorldFieldsPrivate
{
	/** The four swirls at one moment: their direction and phase (once per update, never per cell). */
	struct FSwirls
	{
		FVector3f D[4];
		float Phase[4];
	};

	static FSwirls MakeSwirls(double Time, int32 Seed, const FEvoWindSettings& S)
	{
		FSwirls Out;
		const uint32 Base = static_cast<uint32>(Seed);
		for (uint32 K = 0; K < 4; ++K)
		{
			const FVector3f Start = UnitFromHash(FEvoWorldFields::Hash01(Base, 11u, K, 1u), FEvoWorldFields::Hash01(Base, 11u, K, 2u));
			const FVector3f Axis = UnitFromHash(FEvoWorldFields::Hash01(Base, 11u, K, 3u), FEvoWorldFields::Hash01(Base, 11u, K, 4u));
			const double Turns = Time / FMath::Max(10.f, S.SwirlSeconds) * (0.6 + 0.8 * FEvoWorldFields::Hash01(Base, 11u, K, 5u)) * (FEvoWorldFields::Hash01(Base, 11u, K, 6u) < 0.5f ? -1.0 : 1.0);
			Out.D[K] = Start.RotateAngleAxis(static_cast<float>(FMath::Fmod(Turns, 1.0) * 360.0), Axis);
			Out.Phase[K] = 2.f * UE_PI * FEvoWorldFields::Hash01(Base, 11u, K, 7u);
		}
		return Out;
	}

	/** Swirl wind at a point: the rotated gradient of a stream function (divergence free). */
	static FORCEINLINE FVector3f Swirl(const FVector3f& P, const FSwirls& Swirls, float Scale, float Speed)
	{
		FVector3f Gradient = FVector3f::ZeroVector;
		for (int32 K = 0; K < 4; ++K)
		{
			const float Dot = FVector3f::DotProduct(P, Swirls.D[K]);
			Gradient += (Swirls.D[K] - P * Dot) * FMath::Cos(Scale * UE_PI * Dot + Swirls.Phase[K]);
		}
		return FVector3f::CrossProduct(P, Gradient) * (Speed * 0.5f);
	}
}

FVector3f FEvoWorldFields::ComputeWind(const FVector3f& P, double Time, int32 Seed, float BeltShiftDegrees, const FEvoWindSettings& S)
{
	using namespace EvoWorldFieldsPrivate;
	FVector3f Result = FVector3f::ZeroVector;
	FVector3f East = FVector3f::CrossProduct(FVector3f::UnitZ(), P);
	const float EastLength = East.Size();
	if (EastLength > 1.e-5f)
	{
		East /= EastLength;
		const FVector3f North = FVector3f::CrossProduct(P, East);
		float U = 0.f, V = 0.f;
		Belts(FMath::Asin(FMath::Clamp(P.Z, -1.f, 1.f)), BeltShiftDegrees, S, U, V);
		Result = East * U + North * V;
	}
	return Result + Swirl(P, MakeSwirls(Time, Seed, S), S.SwirlScale, S.SwirlSpeed);
}

void FEvoWorldFields::ComputeWindField(const FEvoHexGrid& Grid, double Time, int32 Seed, float BeltShiftDegrees, const FEvoWindSettings& S, TArray<FVector3f>& Out) const
{
	using namespace EvoWorldFieldsPrivate;
	// The same winds as ComputeWind, with the trigonometry of each latitude cached at allocation:
	// cos 3(lat - shift) and sin 6(lat - shift) by the angle sum formulas.
	const FSwirls Swirls = MakeSwirls(Time, Seed, S);
	const float Shift = FMath::DegreesToRadians(BeltShiftDegrees);
	const float C3 = FMath::Cos(3.f * Shift), S3 = FMath::Sin(3.f * Shift), C6 = FMath::Cos(6.f * Shift), S6 = FMath::Sin(6.f * Shift);
	Out.SetNumUninitialized(NumCells);
	for (int32 Cell = 0; Cell < NumCells; ++Cell)
	{
		const FVector4f& T = LatitudeTrig[Cell];
		const float U = -S.BeltSpeed * (T.X * C3 + T.Y * S3);
		const float V = -S.ReturnSpeed * (T.W * C6 - T.Z * S6);
		const FVector3f& P = Grid.GetCellCenter(Cell);
		Out[Cell] = East[Cell] * U + North[Cell] * V + Swirl(P, Swirls, S.SwirlScale, S.SwirlSpeed);
	}
}

void FEvoWorldFields::ComputeFronts(double Time, int32 Seed, float CellAngle, const FEvoWindSettings& Wind, const FEvoWeatherSettings& S, TArray<FEvoFront>& Out)
{
	using namespace EvoWorldFieldsPrivate;
	Out.Reset();
	const uint32 Base = static_cast<uint32>(Seed);
	for (int32 F = 0; F < FMath::Clamp(S.Fronts, 0, 32); ++F)
	{
		const uint32 Front = static_cast<uint32>(F);
		const double Life = FMath::Max(10.f, S.FrontSeconds) * (0.7 + 0.6 * Hash01(Base, 23u, Front, 1u));
		const double Local = Time + Life * Hash01(Base, 23u, Front, 2u);
		const double Generation = FMath::FloorToDouble(Local / Life);
		const float Age = static_cast<float>(Local - Generation * Life);
		const uint32 G = static_cast<uint32>(static_cast<int64>(Generation) & 0xffffffff);
		// Born anywhere between 70 degrees south and north, then carried by the belts of its latitude.
		const FVector3f Birth = UnitFromHash(0.03f + 0.94f * Hash01(Base, 29u + Front, G, 3u), Hash01(Base, 29u + Front, G, 4u));
		float Latitude = FMath::Asin(Birth.Z);
		float Longitude = FMath::Atan2(Birth.Y, Birth.X);
		float U = 0.f, V = 0.f;
		Belts(Latitude, 0.f, Wind, U, V);
		Longitude += U * CellAngle * Age / FMath::Max(0.2f, FMath::Cos(Latitude));
		Latitude = FMath::Clamp(Latitude + V * CellAngle * Age, -1.45f, 1.45f);
		FEvoFront& Made = Out.AddDefaulted_GetRef();
		Made.Center = FVector3f(FMath::Cos(Latitude) * FMath::Cos(Longitude), FMath::Cos(Latitude) * FMath::Sin(Longitude), FMath::Sin(Latitude));
		Made.CosRadius = FMath::Cos(FMath::Max(1.f, S.FrontRadius) * CellAngle * (0.7f + 0.6f * Hash01(Base, 29u + Front, G, 5u)));
		Made.Strength = FMath::Sin(UE_PI * Age / static_cast<float>(Life)) * (0.6f + 0.4f * Hash01(Base, 29u + Front, G, 6u));
	}
}

void FEvoWorldFields::AdvanceScent(const FEvoHexGrid& Grid, const FEvoScentSettings& Settings, float Span)
{
	const int32 N = NumCells;
	// Shares of every edge and rain of every cell are the same for all the channels: computed once per update.
	// The sources join the fields first; only the cells holding some scent need the shares of their edges.
	const int32 Channels = FMath::Min(Scent.Num(), Settings.Channels.Num());
	Scented.SetNumZeroed(N);
	FMemory::Memzero(Scented.GetData(), N);
	for (int32 Ch = 0; Ch < Channels; ++Ch)
	{
		TArray<float>& Field = Scent[Ch];
		TArray<float>& Sources = ScentSources[Ch];
		for (int32 Cell = 0; Cell < N; ++Cell)
		{
			Field[Cell] += Sources[Cell];
			Scented[Cell] |= Field[Cell] > 0.f;
		}
		FMemory::Memzero(Sources.GetData(), N * sizeof(float));
	}
	MakeShares(Grid, EdgeDirections, Wind, Span, Settings.Diffusion, Settings.MaxOutflow, EdgeShares, Keep, Scented);
	const float Wash = Settings.RainWash * Span;
	Washed.SetNumUninitialized(N);
	for (int32 Cell = 0; Cell < N; ++Cell) { Washed[Cell] = Rain[Cell] > 0.f ? FMath::Exp(-Wash * Rain[Cell]) : 1.f; }
	// Every channel over the edges (the same shares for all), then fade, wash, cap and floor.
	ScratchChannels.SetNum(Channels);
	for (TArray<float>& Out : ScratchChannels)
	{
		Out.SetNumUninitialized(N);
		FMemory::Memzero(Out.GetData(), N * sizeof(float));
	}
	// A channel never reads another one: one per thread, the edges always in the order of the cells.
	ParallelFor(Channels, [&](int32 Ch)
	{
		const FEvoScentChannel& Channel = Settings.Channels[Ch];
		TArray<float>& Field = Scent[Ch];
		const TArray<float>& Moved = ScratchChannels[Ch];
		float* Out = ScratchChannels[Ch].GetData();
		int32 Edge = 0;
		for (int32 Cell = 0; Cell < N; ++Cell)
		{
			const TConstArrayView<int32> Neighbors = Grid.GetNeighbors(Cell);
			const float Amount = Field[Cell];
			if (Amount > 0.f)
			{
				Out[Cell] += Amount * Keep[Cell];
				for (int32 K = 0; K < Neighbors.Num(); ++K) { Out[Neighbors[K]] += Amount * EdgeShares[Edge + K]; }
			}
			Edge += Neighbors.Num();
		}
		const float Fade = FMath::Pow(0.5f, Span / FMath::Max(0.5f, Channel.HalfLife));
		if (Channel.bTrail && TrackInverse.Num() == N)
		{
			// Trails last as long as the ground keeps them (phase 7E-2): half-life x TrackKeep of the cell's substrate.
			const float Halvings = Span / FMath::Max(0.5f, Channel.HalfLife);
			for (int32 Cell = 0; Cell < N; ++Cell)
			{
				const float Value = Moved[Cell] > 0.f ? FMath::Min(Channel.Max, Moved[Cell] * FMath::Exp2(-Halvings * TrackInverse[Cell]) * Washed[Cell]) : 0.f;
				Field[Cell] = Value >= Settings.Floor ? Value : 0.f;
			}
			return;
		}
		for (int32 Cell = 0; Cell < N; ++Cell)
		{
			const float Value = FMath::Min(Channel.Max, Moved[Cell] * Fade * Washed[Cell]);
			Field[Cell] = Value >= Settings.Floor ? Value : 0.f;
		}
	});
}

void FEvoWorldFields::MakeShares(const FEvoHexGrid& Grid, TConstArrayView<FVector3f> Directions, TConstArrayView<FVector3f> WindField, float Dt, float Diffusion, float MaxOutflow,
	TArray<float>& Shares, TArray<float>& Kept, TConstArrayView<uint8> Active)
{
	const int32 N = Grid.Num();
	Shares.SetNumUninitialized(Directions.Num());
	Kept.SetNumUninitialized(N);
	int32 Edge = 0;
	for (int32 Cell = 0; Cell < N; ++Cell)
	{
		const int32 Count = Grid.GetNeighbors(Cell).Num();
		// A cell with nothing to carry needs no share (Spread skips it too).
		if (!Active.IsEmpty() && !Active[Cell])
		{
			Edge += Count;
			continue;
		}
		const FVector3f W = WindField.IsEmpty() ? FVector3f::ZeroVector : WindField[Cell];
		float Total = 0.f;
		for (int32 K = 0; K < Count; ++K)
		{
			// Upwind flux through one side of a cell one unit wide: 2/3 of the wind along the edge.
			const float Rate = Diffusion + (2.f / 3.f) * FMath::Max(0.f, FVector3f::DotProduct(W, Directions[Edge + K]));
			Shares[Edge + K] = Rate;
			Total += Rate;
		}
		// At most MaxOutflow of the cell leaves it: every edge is cut in the same proportion, the rest stays.
		const float Leaving = Total * Dt;
		const float Scale = Dt * (Leaving > MaxOutflow ? MaxOutflow / Leaving : 1.f);
		float Out = 0.f;
		for (int32 K = 0; K < Count; ++K)
		{
			Shares[Edge + K] *= Scale;
			Out += Shares[Edge + K];
		}
		Kept[Cell] = 1.f - Out;
		Edge += Count;
	}
}

void FEvoWorldFields::Spread(const FEvoHexGrid& Grid, TConstArrayView<float> Shares, TConstArrayView<float> Kept, TConstArrayView<float> In, TArray<float>& Out)
{
	const int32 N = Grid.Num();
	Out.SetNumUninitialized(N);
	FMemory::Memzero(Out.GetData(), N * sizeof(float));
	int32 Edge = 0;
	for (int32 Cell = 0; Cell < N; ++Cell)
	{
		const TConstArrayView<int32> Neighbors = Grid.GetNeighbors(Cell);
		const float Amount = In[Cell];
		if (Amount > 0.f)
		{
			Out[Cell] += Amount * Kept[Cell];
			for (int32 K = 0; K < Neighbors.Num(); ++K) { Out[Neighbors[K]] += Amount * Shares[Edge + K]; }
		}
		Edge += Neighbors.Num();
	}
}

void FEvoWorldFields::Transport(const FEvoHexGrid& Grid, TConstArrayView<FVector3f> Directions, TConstArrayView<FVector3f> WindField, float Dt, float Diffusion, float MaxOutflow,
	TConstArrayView<float> In, TArray<float>& Out)
{
	TArray<float> Shares, Kept;
	MakeShares(Grid, Directions, WindField, Dt, Diffusion, MaxOutflow, Shares, Kept);
	Spread(Grid, Shares, Kept, In, Out);
}

#undef LOCTEXT_NAMESPACE
