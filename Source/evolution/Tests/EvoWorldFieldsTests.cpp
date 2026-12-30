// Evolution — the fields of the world: a scent is neither created nor lost, follows the wind, fades, and comes back from a save as it was.

#include "Tests/EvoTestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Algo/Accumulate.h"
#include "Simulation/EvoHexGrid.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoSimulationSnapshot.h"
#include "Simulation/EvoWorldFields.h"

BEGIN_DEFINE_SPEC(FEvoWorldFieldsSpec, "Evolution.Environnement.Champs", EvoTest::Quick)
	/** Seconds of an update of the scents in these checks. */
	static constexpr float Tick = 0.2f;

	TUniquePtr<FEvoTestProfile> Profile;
	TUniquePtr<FEvoTestGame> Game;
	/** A cell near 30 degrees north, where the scents are let go. */
	int32 Source = 0;

	UEvoSimulation& Sim() const { return Game->Simulation(); }
	const FEvoHexGrid& Grid() const { return Sim().GetGrid(); }
	const FEvoWorldFieldSettings& Settings() const { return Sim().GetConfig()->Fields; }
	static double Sum(const TArray<float>& Values) { return Algo::Accumulate(Values, 0.); }

	/** A wind towards the east (below 0: the west), in cells per second. */
	TArray<FVector3f> Blow(float East) const
	{
		TArray<FVector3f> Out;
		for (int32 Cell = 0; Cell < Grid().Num(); ++Cell) { Out.Add(FVector3f::CrossProduct(FVector3f::UnitZ(), Grid().GetCellCenter(Cell)).GetSafeNormal() * East); }
		return Out;
	}
	/** A quantity put in a cell and carried for a while. */
	TArray<float> Carry(int32 Cell, float Amount, const TArray<FVector3f>& Wind, int32 Updates) const
	{
		TArray<float> A, B;
		A.Init(0.f, Grid().Num());
		A[Cell] = Amount;
		for (int32 I = 0; I < Updates; ++I) { FEvoWorldFields::Transport(Grid(), Sim().GetWorldFields().EdgeDirections, Wind, Tick, 0.05f, 0.5f, A, B); Swap(A, B); }
		return A;
	}
	/** How far east (X) and north (Y) of the source the middle of a quantity stands, in cells. */
	FVector2f FindMiddle(const TArray<float>& Values) const
	{
		FVector3f Middle = FVector3f::ZeroVector;
		for (int32 Cell = 0; Cell < Values.Num(); ++Cell) { Middle += Grid().GetCellCenter(Cell) * Values[Cell]; }
		const FVector3f Home = Grid().GetCellCenter(Source), East = FVector3f::CrossProduct(FVector3f::UnitZ(), Home).GetSafeNormal(), Away = Middle.GetSafeNormal() - Home;
		return FVector2f(FVector3f::DotProduct(Away, East), FVector3f::DotProduct(Away, FVector3f::CrossProduct(Home, East))) / Grid().GetMeanCellAngle();
	}
	/** The fields of the game in still and dry air, without any scent, the same ground everywhere. */
	FEvoWorldFields MakeStill() const
	{
		FEvoWorldFields Copy = Sim().GetWorldFields();
		const int32 N = Grid().Num();
		Copy.Wind.Init(FVector3f::ZeroVector, N);
		Copy.Rain.Init(0.f, N);
		Copy.TrackInverse.Init(1.f, N);
		for (int32 C = 0; C < Copy.Scent.Num(); ++C) { Copy.Scent[C].Init(0.f, N); Copy.ScentSources[C].Init(0.f, N); }
		return Copy;
	}
	double CountScents() const { double Out = 0.; for (const TArray<float>& Channel : Sim().GetWorldFields().Scent) { Out += Sum(Channel); } return Out; }
END_DEFINE_SPEC(FEvoWorldFieldsSpec)

void FEvoWorldFieldsSpec::Define()
{
	BeforeEach([this]()
	{
		Profile = MakeUnique<FEvoTestProfile>();
		Game = MakeUnique<FEvoTestGame>();
		Game->Start();
		Source = Grid().FindNearestCell(FVector3f(FMath::Cos(PI / 6.f), 0.f, FMath::Sin(PI / 6.f)));
	});

	Describe(TEXT("Une odeur"), [this]()
	{
		It(TEXT("ne se crée ni ne se perd en se répandant, même par grand vent et aux pôles"), [this]()
		{
			TArray<float> A, B;
			for (int32 Cell = 0; Cell < Grid().Num(); ++Cell) { A.Add(100.f * FEvoWorldFields::Hash01(Cell, 3u)); }
			const double Before = Sum(A);
			TArray<FVector3f> Strong = Sim().GetWorldFields().Wind;
			for (FVector3f& One : Strong) { One *= 4.f; }
			for (int32 I = 0; I < 500; ++I) { FEvoWorldFields::Transport(Grid(), Sim().GetWorldFields().EdgeDirections, I % 2 ? Strong : TArray<FVector3f>(), Tick, 0.05f, 0.5f, A, B); Swap(A, B); }
			TestNearlyEqual(TEXT("Total après cinq cents mises à jour, contre le total du début"), Sum(A), Before, 1e-4 * Before);
			TestGreaterEqual(TEXT("La case la plus pauvre"), FMath::Min(A), 0.f, 0.f);
			for (const float Pole : { 1.f, -1.f }) { TestNearlyEqual(TEXT("Total d'une odeur lâchée à un pôle dans les vents du jeu"), Sum(Carry(Grid().FindNearestCell(FVector3f(0.f, 0.f, Pole)), 500.f, Sim().GetWorldFields().Wind, 200)), 500., 0.01); }
		});

		It(TEXT("reste centrée en air calme, et le vent l'emporte de sa vitesse dans son sens"), [this]()
		{
			const FVector2f Still = FindMiddle(Carry(Source, 1000.f, Blow(0.f), 100)), East = FindMiddle(Carry(Source, 1000.f, Blow(0.3f), 100)), West = FindMiddle(Carry(Source, 1000.f, Blow(-0.3f), 100));
			TestLessThan(TEXT("Déplacement en air calme, en cases"), Still.Size(), 0.15f, 0.f);
			// Six cells along a great circle in twenty seconds, a little less for the middle of what has spread.
			TestTrue(FString::Printf(TEXT("Un vent d'est de 0,3 case/s l'emporte de %.2f cases en vingt secondes (de 3 à 7,5 attendues)"), East.X), East.X > 3.f && East.X < 7.5f);
			TestNearlyEqual(TEXT("Déplacement par le vent contraire"), West.X, -East.X, 0.15f * East.X);
		});

		It(TEXT("se partage également autour d'une case à cinq voisines"), [this]()
		{
			int32 Pentagon = 0;
			while (Pentagon < Grid().Num() && Grid().GetNeighbors(Pentagon).Num() != 5) { ++Pentagon; }
			if (!TestLessThan(TEXT("Rang d'une case à cinq voisines"), Pentagon, Grid().Num())) { return; }
			const TArray<float> Spread = Carry(Pentagon, 100.f, {}, 1);
			TestNearlyEqual(TEXT("Part gardée"), Spread[Pentagon], 95.f, 1e-3f);
			for (const int32 Next : Grid().GetNeighbors(Pentagon)) { TestNearlyEqual(TEXT("Part d'une voisine"), Spread[Next], 1.f, 1e-4f); }
		});

		It(TEXT("s'efface de moitié en sa demi-vie, plus vite sous la pluie, sans dépasser son plafond ni laisser de trace infime"), [this]()
		{
			FEvoWorldFields Copy = MakeStill();
			FEvoScentSettings Scents = Settings().Scent;
			if (!TestGreaterThan(TEXT("Nombre d'odeurs"), Copy.Scent.Num(), 0)) { return; }
			const FEvoScentChannel& Channel = Scents.Channels[0];
			Scents.Floor = 0.f;
			Copy.ScentSources[0][Source] = 50.f;
			for (int32 I = 0; I < FMath::RoundToInt(Channel.HalfLife / Tick); ++I) { Copy.AdvanceScent(Grid(), Scents, Tick); }
			TestNearlyEqual(TEXT("Reste de 50 après une demi-vie"), Sum(Copy.Scent[0]), 25., 0.5);

			Copy.Rain.Init(1.f, Grid().Num());
			const double Before = Sum(Copy.Scent[0]);
			Copy.AdvanceScent(Grid(), Scents, 1.f);
			TestNearlyEqual(TEXT("Part gardée après une seconde de pluie"), Sum(Copy.Scent[0]) / Before, FMath::Pow(0.5, 1. / Channel.HalfLife) * FMath::Exp(-double(Scents.RainWash)), 1e-3);

			Copy.ScentSources[0][Source] = 100.f * Channel.Max;
			Copy.AdvanceScent(Grid(), Scents, Tick);
			TestLessEqual(TEXT("Odeur la plus forte, contre son plafond"), FMath::Max(Copy.Scent[0]), Channel.Max, 0.f);

			Scents.Floor = FMath::Max(Settings().Scent.Floor, 0.01f);
			for (int32 I = 0; I < 50; ++I) { Copy.AdvanceScent(Grid(), Scents, Tick); }
			TestFalse(TEXT("Une trace plus faible que le plancher demeure"), Copy.Scent[0].ContainsByPredicate([&Scents](float V) { return V > 0.f && V < Scents.Floor; }));
		});
	});

	It(TEXT("Une partie reprise retrouve la lumière, le vent, la météo et les odeurs, puis les mêmes vingt-cinq pas"), [this]()
	{
		const float Step = Sim().GetStepDuration();
		const int32 Weather = Settings().GetInterval(EEvoWorldField::Weather);
		Sim().RunFor(60.f);
		// Just before the weather changes, then just after.
		for (const int32 Rest : { Weather - 1, 1 })
		{
			for (int32 I = 0; I < 2 * Weather && Sim().GetStepCount() % Weather != Rest; ++I) { Sim().RunFor(Step * 0.5f); }
			const FString When = FString::Printf(TEXT("sauvé au pas %lld, météo tous les %d"), Sim().GetStepCount(), Weather);
			FEvoSimulationSnapshot Kept;
			Sim().CaptureSnapshot(Kept);
			const FEvoWorldFields Before = Sim().GetWorldFields();
			Sim().RunFor(Step * 24.5f);
			const uint32 Fields = Sim().ComputeFieldChecksum(), State = Sim().ComputeStateChecksum();
			Sim().RestoreSnapshot(Sim().GetLevel(), Kept);
			const FEvoWorldFields& After = Sim().GetWorldFields();
			bool bSteps = true;
			for (int32 F = 0; F < EvoWorldFieldCount; ++F) { bSteps &= After.LastStep[F] == Before.LastStep[F]; }
			for (int32 L = 0; L < EvoLayerCount; ++L) { bSteps &= After.NoisePending[L] == Before.NoisePending[L]; }
			TestTrue(When + TEXT(" : lumière, vent et météo"), After.Daylight == Before.Daylight && After.Wind == Before.Wind && After.Fog == Before.Fog && After.Rain == Before.Rain && After.Storm == Before.Storm);
			TestTrue(When + TEXT(" : odeurs, sol, chaleur et bruits"), After.Scent == Before.Scent && After.ScentSources == Before.ScentSources && After.Substrate == Before.Substrate && After.FeltTemperature == Before.FeltTemperature && After.NoiseAmbient == Before.NoiseAmbient && bSteps);
			Sim().RunFor(Step * 24.5f);
			TestEqual(When + TEXT(" : champs vingt-cinq pas plus tard"), Sim().ComputeFieldChecksum(), Fields);
			TestEqual(When + TEXT(" : vivant vingt-cinq pas plus tard"), Sim().ComputeStateChecksum(), State);
		}
	});

	It(TEXT("Une sauvegarde d'avant les champs les calcule en se chargeant, et les animaux laissent de nouvelles odeurs"), [this]()
	{
		Sim().RunFor(30.f);
		FEvoSimulationSnapshot Older;
		Sim().CaptureSnapshot(Older);
		Older.Version = 16;
		Older.Fields.Reset();
		Sim().RestoreSnapshot(Sim().GetLevel(), Older);
		const FEvoWorldFields& W = Sim().GetWorldFields();
		TestEqual(TEXT("Odeurs au chargement"), CountScents(), 0.);
		TestEqual(TEXT("Pas de la météo"), W.LastStep[int32(EEvoWorldField::Weather)], Sim().GetStepCount());
		int32 Bad = 0;
		for (int32 Cell = 0; Cell < Grid().Num(); ++Cell) { Bad += !FMath::IsFinite(W.FeltTemperature[Cell]) || !FMath::IsFinite(W.Rain[Cell]) || !FMath::IsFinite(W.Daylight[Cell]); }
		TestEqual(TEXT("Cases aux valeurs non finies"), Bad, 0);
		Sim().RunFor(2.f);
		TestGreaterThan(TEXT("Odeurs deux secondes plus tard"), CountScents(), 0., 0.);
	});

	It(TEXT("Un geste sur le relief change aussitôt la pente, le vent attend son heure"), [this]()
	{
		int32 Plain = 0;
		for (int32 Cell = 1; Cell < Grid().Num(); ++Cell) { if (FMath::Abs(Sim().GetAltitudes()[Cell] - 0.1f) < FMath::Abs(Sim().GetAltitudes()[Plain] - 0.1f)) { Plain = Cell; } }
		const int64 WindStep = Sim().GetFieldStep(EEvoWorldField::Wind);
		const float Slope = Sim().GetWorldFields().Slope[Plain];
		const TArray<int32> Cells = { Plain };
		const TArray<float> Weights = { 1.f };
		Sim().ApplyAltitudeDelta(Cells, Weights, 0.3f);
		TestGreaterThan(TEXT("Pente après le geste"), Sim().GetWorldFields().Slope[Plain], Slope + 0.1f);
		TestEqual(TEXT("Pas du dernier vent"), Sim().GetFieldStep(EEvoWorldField::Wind), WindStep);
	});

	AfterEach([this]()
	{
		Game.Reset();
		Profile.Reset();
	});
}

#endif
