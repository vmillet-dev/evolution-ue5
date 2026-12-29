// Evolution — what the living read of the fields of the world (phase 7E-2, Docs/MONDE.md). evo.TestFieldEffects runs
// one controlled experiment per effect, on a copy of a living animal and on fields set by hand, then puts the world back:
// - a glide of one cell with the wind behind, against and calm (speed, crossing time, landing a little uphill);
// - a fire spread downwind, turned back with the wind, and the preview of the gesture against what it really burns;
// - a year of seasons (yearly growth and fruit exactly as without seasons, longer days in summer, no season without tilt);
// - the same walk on every ground (speed, energy, digging, half-life of the trails);
// - the regulation of the body's heat, from ectotherm to endotherm, in the cold and the warmth, by day and by night (activity,
//   upkeep, stress of the Temperature factor, heat given off, burrow), and its energy balance both ways;
// - fog and rain on the sight of a hunt and on the view of a walk.
// PASSED / FAILED in the log.

#include "Core/EvoTypes.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationSnapshot.h"
#include "Simulation/EvoSimulationLab.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoWorldFields.h"
#include "Simulation/EvoWorldEditTypes.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Powers/EvoPowerAction.h"
#include "Simulation/EvoHexGrid.h"
#include "Creatures/EvoCreatureVisualSet.h"
#include "Game/EvoPlayerController.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "UObject/Package.h"

#if !UE_BUILD_SHIPPING
namespace EvoFieldEffectTests
{
	static constexpr uint8 Ground = static_cast<uint8>(EEvoHabitatLayer::Ground);

	static double Total(const TArray<float>& Values)
	{
		double Sum = 0.0;
		for (const float V : Values) { Sum += V; }
		return Sum;
	}

	static void Run(UWorld* World)
	{
		UEvoSimulation* Sim = UEvoSimulation::Get(World);
		if (!Sim || !Sim->HasWorld() || !Sim->GetWorldFields().IsReady()) { UE_LOG(LogEvolution, Display, TEXT("evo.TestFieldEffects: FAILED (no world)")); return; }
		int32 Failures = 0, Checks = 0;
		auto Check = [&](bool bCondition, const FString& What)
		{
			++Checks;
			if (!bCondition) { ++Failures; UE_LOG(LogEvolution, Warning, TEXT("  effects: %s"), *What); }
		};
		const FEvoHexGrid& Grid = Sim->GetGrid();
		UEvoSimulationConfig* Config = const_cast<UEvoSimulationConfig*>(Sim->GetConfig());
		const FEvoWorldFieldSettings& S = Config->Fields;
		const int32 N = Grid.Num();
		const TArray<float>& Alt = Sim->GetAltitudes();
		const float CellAngle = Grid.GetMeanCellAngle();

		// The subject: a living adult on the ground (copies of it only: the live animal is never touched).
		const FEvoCreature* Found = nullptr;
		for (const FEvoCreature& C : Sim->GetCreatures())
		{
			if (C.bAlive && C.Layer == Ground && C.Age >= C.Phenotype.MaturityAge) { Found = &C; break; }
		}
		if (!Found) { UE_LOG(LogEvolution, Display, TEXT("evo.TestFieldEffects: FAILED (no adult on the ground)")); return; }
		FEvoCreature Body = *Found;
		Body.Activity = 1.f;
		Body.ThermalUpkeep = 0.f;

		FEvoSimulationSnapshot Original;
		Sim->CaptureSnapshot(Original);
		const bool bWasExperiment = Sim->IsExperiment();
		Sim->SetExperiment(true);
		FEvoWorldFields& W = FEvoSimulationLab(*Sim).Fields();
		const FEvoWorldFields Kept = W;

		// A plain at mid latitude whose neighbours are all on land.
		int32 Plain = INDEX_NONE;
		for (int32 Cell = 0; Cell < N; ++Cell)
		{
			if (Alt[Cell] < 0.05f) { continue; }
			bool bLand = true;
			for (const int32 Neighbor : Grid.GetNeighbors(Cell)) { bLand &= Alt[Neighbor] > 0.02f; }
			if (bLand && (Plain == INDEX_NONE || FMath::Abs(FMath::Abs(Grid.GetLatitude(Cell)) - 30.f) < FMath::Abs(FMath::Abs(Grid.GetLatitude(Plain)) - 30.f))) { Plain = Cell; }
		}
		if (Plain == INDEX_NONE) { Sim->SetExperiment(bWasExperiment); UE_LOG(LogEvolution, Display, TEXT("evo.TestFieldEffects: FAILED (no plain)")); return; }
		const int32 Next = Grid.GetNeighbors(Plain)[0];
		const FVector3f Edge = W.EdgeDirections[W.EdgeOffsets[Plain]];

		// --- Wind: the same glide of one cell with the wind behind, calm and against.
		{
			const FEvoWindSettings& Wind = S.Wind;
			FEvoCreature Glider = Body;
			Glider.State = EEvoCreatureState::Gliding;
			Glider.Cell = Plain;
			Glider.TargetCell = Next;
			auto RateWith = [&](float Along) { W.Wind[Plain] = Edge * Along; return Sim->GetCreatureMoveRate(Glider); };
			const float Behind = RateWith(0.3f), Calm = RateWith(0.f), Against = RateWith(-0.3f);
			const float Gain = FMath::Clamp(1.f + Wind.GlideWind * 0.3f / FMath::Max(0.1f, Config->GlideSpeed), Wind.GlideWindRange.X, Wind.GlideWindRange.Y);
			const float Loss = FMath::Clamp(1.f - Wind.GlideWind * 0.3f / FMath::Max(0.1f, Config->GlideSpeed), Wind.GlideWindRange.X, Wind.GlideWindRange.Y);
			Check(Behind > Calm && Calm > Against, FString::Printf(TEXT("glide: %.3f cells/s with the wind behind, %.3f calm, %.3f against"), Behind, Calm, Against));
			Check(FMath::IsNearlyEqual(Behind / Calm, Gain, 1.e-3f) && FMath::IsNearlyEqual(Against / Calm, Loss, 1.e-3f),
				FString::Printf(TEXT("glide: wind of 0.3 cell/s gives x%.3f behind and x%.3f against (expected x%.3f and x%.3f)"), Behind / Calm, Against / Calm, Gain, Loss));
			UE_LOG(LogEvolution, Display, TEXT("  effects: glide of one cell in %.2f s with a wind of 0.3 cell/s behind, %.2f s calm, %.2f s against"), 1.f / Behind, 1.f / Calm, 1.f / Against);
			// Landing a little higher than the start: only with the wind behind.
			const float Needed = Config->GlideHeight, Bonus = Wind.GlideWindHeight * 0.3f;
			int32 From = INDEX_NONE, To = INDEX_NONE, Side = 0;
			for (int32 Cell = 0; Cell < N && From == INDEX_NONE; ++Cell)
			{
				if (Alt[Cell] < 0.02f) { continue; }
				const TConstArrayView<int32> Neighbors = Grid.GetNeighbors(Cell);
				for (int32 K = 0; K < Neighbors.Num(); ++K)
				{
					const float Rise = Alt[Neighbors[K]] - Alt[Cell];
					if (Rise > Needed + 0.2f * Bonus && Rise < Needed + 0.8f * Bonus && Sim->IsCellLayerOpen(Neighbors[K], Ground)) { From = Cell; To = Neighbors[K]; Side = K; break; }
				}
			}
			if (From != INDEX_NONE)
			{
				Glider.Cell = From;
				Glider.TargetCell = To;
				const FVector3f Dir = W.EdgeDirections[W.EdgeOffsets[From] + Side];
				W.Wind[From] = Dir * 0.3f;
				const bool bBehind = FEvoSimulationLab(*Sim).CanLandGlide(Glider, To, Ground);
				W.Wind[From] = FVector3f::ZeroVector;
				const bool bCalm = FEvoSimulationLab(*Sim).CanLandGlide(Glider, To, Ground);
				W.Wind[From] = Dir * -0.3f;
				const bool bAgainst = FEvoSimulationLab(*Sim).CanLandGlide(Glider, To, Ground);
				Check(bBehind && !bCalm && !bAgainst, FString::Printf(TEXT("landing %.3f higher: behind %d, calm %d, against %d (expected 1 0 0)"), Alt[To] - Alt[From], bBehind, bCalm, bAgainst));
				UE_LOG(LogEvolution, Display, TEXT("  effects: a landing %.3f higher than the start (glide height %.2f) is reached only with the wind behind"), Alt[To] - Alt[From], Needed);
			}
			else { UE_LOG(LogEvolution, Display, TEXT("  effects: no slope of the right height for the landing check on this planet")); }
			W.Wind = Kept.Wind;
		}

		// --- Wind and fire: calm, an east wind, the same wind turned back; the preview against the burn.
		{
			TArray<int32> Brush = { Plain };
			TArray<float> Weights = { 1.f };
			for (const int32 Neighbor : Grid.GetNeighbors(Plain)) { Brush.Add(Neighbor); Weights.Add(0.6f); }
			const FVector3f Home = Grid.GetCellCenter(Plain);
			const FVector3f East = FVector3f::CrossProduct(FVector3f::UnitZ(), Home).GetSafeNormal();
			auto Blow = [&](float Speed)
			{
				for (int32 Cell = 0; Cell < N; ++Cell) { W.Wind[Cell] = FVector3f::CrossProduct(FVector3f::UnitZ(), Grid.GetCellCenter(Cell)).GetSafeNormal() * Speed; }
			};
			auto Eastward = [&](const TArray<int32>& Cells, const TArray<float>& Strengths)
			{
				FVector3f Sum = FVector3f::ZeroVector;
				for (int32 I = 0; I < Cells.Num(); ++I) { Sum += Grid.GetCellCenter(Cells[I]) * Strengths[I]; }
				return FVector3f::DotProduct(Sum.GetSafeNormal() - Home, East) / CellAngle;
			};
			TArray<int32> Cells;
			TArray<float> Strengths;
			Blow(0.f);
			Sim->ComputeFireZone(Brush, Weights, Cells, Strengths);
			const float Still = Eastward(Cells, Strengths);
			Check(Cells.Num() == Brush.Num() && Strengths == Weights, FString::Printf(TEXT("fire in calm air: %d cells for a brush of %d"), Cells.Num(), Brush.Num()));
			Blow(0.3f);
			Sim->ComputeFireZone(Brush, Weights, Cells, Strengths);
			const int32 Spread = Cells.Num() - Brush.Num();
			const float Downwind = Eastward(Cells, Strengths);
			Blow(-0.3f);
			Sim->ComputeFireZone(Brush, Weights, Cells, Strengths);
			const float Back = Eastward(Cells, Strengths);
			Check(Spread > 0 && Downwind > Still + 0.2f && Back < Still - 0.2f && FMath::Abs((Downwind - Still) + (Back - Still)) < 0.35f * (Downwind - Still),
				FString::Printf(TEXT("fire: %d more cells with an east wind, centre %+.2f cells east (calm %+.2f), turned back %+.2f"), Spread, Downwind, Still, Back));
			UE_LOG(LogEvolution, Display, TEXT("  effects: a fire of %d cells takes %d more with an east wind of 0.3 cell/s; its centre moves %+.2f cells east, %+.2f with the wind turned back"),
				Brush.Num(), Spread, Downwind - Still, Back - Still);
			// The footprint shown before the gesture is the zone it burns.
			UEvoAction_AddPlants* Fire = NewObject<UEvoAction_AddPlants>(GetTransientPackage());
			Fire->CapacityFraction = 0.f;
			Fire->BurnFraction = 1.f;
			FEvoPowerContext Context;
			Context.Simulation = Sim;
			Context.Cells = Brush;
			Context.Weights = Weights;
			Context.CenterCell = Plain;
			Context.Strength = 1.f;
			Blow(0.3f);
			FEvoStakes Stakes;
			Stakes.Cells = Brush;
			Stakes.Weights = Weights;
			Fire->DescribeStakes(Context, Stakes);
			const TArray<float> Grass = Sim->GetBiomass();
			const TArray<float> Trees = Sim->GetTreeCover();
			Fire->Apply(Context);
			TSet<int32> Burnt, Shown;
			for (int32 Cell = 0; Cell < N; ++Cell)
			{
				if (Sim->GetBiomass()[Cell] < Grass[Cell] - 1.e-5f || Sim->GetTreeCover()[Cell] < Trees[Cell] - 1.e-6f) { Burnt.Add(Cell); }
			}
			for (int32 I = 0; I < Stakes.Cells.Num(); ++I)
			{
				const int32 Cell = Stakes.Cells[I];
				if (Stakes.Weights.IsValidIndex(I) && Stakes.Weights[I] > 0.f && (Grass[Cell] > 1.e-3f || Trees[Cell] > 1.e-4f)) { Shown.Add(Cell); }
			}
			const int32 Unshown = Burnt.Difference(Shown).Num(), Spared = Shown.Difference(Burnt).Num();
			Check(Unshown == 0 && Spared == 0 && Burnt.Num() > Brush.Num() / 2, FString::Printf(TEXT("fire preview: %d cells burnt, %d shown; %d burnt but not shown, %d shown but spared"), Burnt.Num(), Shown.Num(), Unshown, Spared));
			UE_LOG(LogEvolution, Display, TEXT("  effects: the preview of the fire shows the %d cells it burns"), Burnt.Num());
			W.Wind = Kept.Wind;
		}

		// --- Seasons: a year sampled at 48 dates.
		{
			int32 High = 0, Low = 0;
			for (int32 Cell = 1; Cell < N; ++Cell)
			{
				if (FMath::Abs(W.SeasonLatitude[Cell] - 0.87f) < FMath::Abs(W.SeasonLatitude[High] - 0.87f)) { High = Cell; }
				if (FMath::Abs(W.SeasonLatitude[Cell]) < FMath::Abs(W.SeasonLatitude[Low])) { Low = Cell; }
			}
			const FEvoCalendarSettings& Calendar = S.Calendar;
			const int64 Year = FMath::Max<int64>(4, static_cast<int64>(FMath::RoundToDouble(Calendar.YearSeconds * FMath::Max(1, Config->StepsPerSecond))));
			constexpr int32 Samples = 48;
			double Growth = 0.0, Fruit = 0.0;
			float Summer = 0.f, Winter = 0.f, Deepest = 0.f, Equator = 0.f;
			for (int32 K = 0; K < Samples; ++K)
			{
				FEvoSimulationLab(*Sim).SetCalendar(Year * K / Samples);
				const float Season = Sim->GetSeason(High);
				Growth += FMath::Max(0.05f, 1.f + Calendar.GrowthSwing * Season);
				Fruit += FMath::Max(0.05f, 1.f + Calendar.FruitSwing * Season);
				Deepest = FMath::Min(Deepest, Season);
				Equator = FMath::Max(Equator, FMath::Abs(Sim->GetSeason(Low)));
				if (K == Samples / 4) { Summer = Sim->GetPhotoperiod(High); }
				if (K == 3 * Samples / 4) { Winter = Sim->GetPhotoperiod(High); }
			}
			Growth /= Samples;
			Fruit /= Samples;
			Check(FMath::Abs(Growth - 1.0) < 1.e-3 && FMath::Abs(Fruit - 1.0) < 1.e-3, FString::Printf(TEXT("seasons: yearly mean of growth x%.4f and fruit x%.4f (expected x1)"), Growth, Fruit));
			Check(Summer > Winter + 0.1f, FString::Printf(TEXT("seasons: day of %.2f in summer against %.2f in winter at the high latitude"), Summer, Winter));
			Check(Equator < 0.06f, FString::Printf(TEXT("seasons: %.3f of swing on the sun's equator"), Equator));
			const float Breeding = 1.f + Calendar.WinterBreeding * FMath::Max(0.f, -Deepest);
			Check(Breeding > 1.f, FString::Printf(TEXT("seasons: breeding asks x%.3f of reserve in the depth of winter"), Breeding));
			UE_LOG(LogEvolution, Display, TEXT("  effects: at %.0f deg from the sun's course, growth x%.2f to x%.2f over the year (mean x%.4f), fruit mean x%.4f, day %.2f in summer and %.2f in winter, breeding asks x%.2f of reserve in winter"),
				FMath::RadiansToDegrees(FMath::Asin(W.SeasonLatitude[High])), 1.f + Calendar.GrowthSwing * Deepest, 1.f - Calendar.GrowthSwing * Deepest, Growth, Fruit, Summer, Winter, Breeding);
			// No tilt: no season, the sun of before phase 7E.
			const float Tilt = Calendar.SeasonTilt;
			Config->Fields.Calendar.SeasonTilt = 0.f;
			FEvoSimulationLab(*Sim).SetCalendar(Year / 4);
			Check(Sim->GetSeason(High) == 0.f && W.Declination == Calendar.BaseDeclination, FString::Printf(TEXT("no tilt: season %.3f, declination %.2f"), Sim->GetSeason(High), W.Declination));
			Config->Fields.Calendar.SeasonTilt = Tilt;
			FEvoSimulationLab(*Sim).SetCalendar(Sim->GetStepCount());
		}

		// --- Ground: the same walk on every kind of ground.
		{
			const FEvoSubstrateSettings& Ground_ = S.Substrate;
			const int32 Kinds = FMath::Min(W.Substrate.Num(), Ground_.Kinds.Num());
			FEvoCreature Walker = Body;
			Walker.State = EEvoCreatureState::Walking;
			Walker.Layer = Ground;
			Walker.TargetLayer = Ground;
			Walker.Cell = Plain;
			Walker.TargetCell = Next;
			auto Pure = [&](int32 Kind)
			{
				for (int32 K = 0; K < Kinds; ++K) { W.Substrate[K][Plain] = K == Kind ? 1.f : 0.f; }
				FEvoSimulationLab(*Sim).RemixGround();
			};
			Pure(Kinds - 1);
			const float Firm = Sim->GetCreatureMoveRate(Walker);
			const float Scale = Ground_.EffectScale;
			const int32 TrailChannel = S.Scent.Channels.IndexOfByPredicate([](const FEvoScentChannel& C) { return C.bTrail; });
			FString Line;
			for (int32 Kind = 0; Kind < Kinds; ++Kind)
			{
				const FEvoSubstrateKind& Def = Ground_.Kinds[Kind];
				Pure(Kind);
				float Speed = FMath::Lerp(1.f, Def.WalkSpeed, Scale);
				if (Speed < 1.f && Walker.Phenotype.Body.Traction > 0.f) { Speed = 1.f - (1.f - Speed) * (1.f - FMath::Clamp(Ground_.TractionGrip * Walker.Phenotype.Body.Traction, 0.f, 1.f)); }
				const float Rate = Sim->GetCreatureMoveRate(Walker) / FMath::Max(Firm, 1.e-6f);
				const float Burn = Sim->GetWalkBurn(Plain), Dig = Sim->GetDigEase(Plain);
				Check(FMath::IsNearlyEqual(Rate, Speed, 1.e-3f) && FMath::IsNearlyEqual(Burn, FMath::Lerp(1.f, Def.WalkBurn, Scale), 1.e-4f) && FMath::IsNearlyEqual(Dig, FMath::Lerp(1.f, Def.DigEase, Scale), 1.e-4f),
					FString::Printf(TEXT("ground %s: speed x%.3f (expected x%.3f), energy x%.3f, digging x%.3f"), *Def.Id.ToString(), Rate, Speed, Burn, Dig));
				// Half-life of a trail on it: the ground everywhere, still and dry air.
				float Kept50 = 0.f, Seconds = 0.f;
				if (TrailChannel != INDEX_NONE)
				{
					FEvoWorldFields Copy = W;
					FEvoScentSettings Settings = S.Scent;
					Settings.Floor = 0.f;
					for (FVector3f& V : Copy.Wind) { V = FVector3f::ZeroVector; }
					for (float& V : Copy.Rain) { V = 0.f; }
					const float Keep = FMath::Max(0.05f, FMath::Lerp(1.f, Def.TrackKeep, Scale));
					Copy.TrackInverse.Init(1.f / Keep, N);
					for (int32 C = 0; C < Copy.Scent.Num(); ++C) { Copy.Scent[C].Init(0.f, N); Copy.ScentSources[C].Init(0.f, N); }
					Copy.ScentSources[TrailChannel][Plain] = 50.f;
					Seconds = Settings.Channels[TrailChannel].HalfLife * Keep;
					const int32 Updates = FMath::Max(1, FMath::RoundToInt(Seconds / 0.2f));
					for (int32 I = 0; I < Updates; ++I) { Copy.AdvanceScent(Grid, Settings, 0.2f); }
					Kept50 = static_cast<float>(Total(Copy.Scent[TrailChannel]));
					Check(FMath::Abs(Kept50 - 25.f) < 0.75f, FString::Printf(TEXT("ground %s: %.2f of a trail of 50 left after %.0f s (expected 25)"), *Def.Id.ToString(), Kept50, Seconds));
				}
				Line += FString::Printf(TEXT(" %s speed x%.2f energy x%.2f digging x%.2f trail %.0f s;"), *Def.Id.ToString(), Rate, Burn, Dig, Seconds);
			}
			UE_LOG(LogEvolution, Display, TEXT("  effects: the same walk on each ground:%s"), *Line);
			for (int32 K = 0; K < Kinds; ++K) { W.Substrate[K] = Kept.Substrate[K]; }
			FEvoSimulationLab(*Sim).RemixGround();
		}

		// --- Regulation of the body's heat: ectotherm (0), founders (0.5), endotherm (1).
		{
			const FEvoThermalSettings& Th = Config->Thermal;
			const int32 Gene = Sim->GetGenomeConfig()->FindGene(TEXT("Thermoregulation"));
			const int32 TF = Sim->FindFactor(TEXT("Temperature"));
			Check(Gene != INDEX_NONE && TF != INDEX_NONE, TEXT("regulation: the genome has no Thermoregulation gene or the config no Temperature factor"));
			if (Gene != INDEX_NONE && TF != INDEX_NONE)
			{
				auto With = [&](float R) { FEvoGenome G = Body.Genome; G.Genes[Gene] = R; return Sim->ComputePhenotype(G, Body.Archetype); };
				const FEvoPhenotype Ecto = With(0.f), Meso = With(0.5f), Endo = With(1.f);
				const FEvoToleranceWindow Range = Meso.Tolerance[TF];
				const float Air = Sim->GetFactorValues(TF)[Plain];
				// Felt temperature set by hand: half the cold span below the comfort range, then in its middle.
				auto Feel = [&](float Target) { W.FeltTemperature[Plain] = Sim->GetTemperatures()[Plain] + (Target - Air); };
				const float ColdTarget = Range.Low - 0.5f * Th.ColdSpan;
				const float WarmTarget = FMath::IsFinite(Range.High) && Range.High < 1.e6f ? 0.5f * (Range.Low + Range.High) : Range.Low + 5.f;
				Feel(ColdTarget);
				const FEvoThermalResponse ColdE = Sim->EvaluateThermal(Ecto, Plain, Ground), ColdM = Sim->EvaluateThermal(Meso, Plain, Ground), ColdN = Sim->EvaluateThermal(Endo, Plain, Ground);
				const FEvoThermalResponse Burrow = Sim->EvaluateThermal(Ecto, Plain, static_cast<uint8>(EEvoHabitatLayer::Burrow));
				Feel(WarmTarget);
				const FEvoThermalResponse WarmE = Sim->EvaluateThermal(Ecto, Plain, Ground), WarmM = Sim->EvaluateThermal(Meso, Plain, Ground), WarmN = Sim->EvaluateThermal(Endo, Plain, Ground);
				W.FeltTemperature = Kept.FeltTemperature;
				Check(FMath::IsNearlyEqual(ColdE.Regulation, 0.f, 1.e-4f) && FMath::IsNearlyEqual(ColdM.Regulation, 0.5f, 1.e-4f) && FMath::IsNearlyEqual(ColdN.Regulation, 1.f, 1.e-4f),
					FString::Printf(TEXT("regulation trait %.3f / %.3f / %.3f for genes 0 / 0.5 / 1"), ColdE.Regulation, ColdM.Regulation, ColdN.Regulation));
				Check(ColdE.Activity < ColdM.Activity && ColdM.Activity < ColdN.Activity && FMath::IsNearlyEqual(ColdN.Activity, 1.f),
					FString::Printf(TEXT("cold: activity %.3f / %.3f / %.3f (ectotherm < founders < endotherm = 1)"), ColdE.Activity, ColdM.Activity, ColdN.Activity));
				Check(WarmE.Activity == 1.f && WarmM.Activity == 1.f && WarmN.Activity == 1.f, FString::Printf(TEXT("warm: activity %.3f / %.3f / %.3f (all 1)"), WarmE.Activity, WarmM.Activity, WarmN.Activity));
				Check(ColdE.Upkeep < 0.f && ColdM.Upkeep == 0.f && ColdN.Upkeep > 0.f && WarmE.Upkeep < 0.f && WarmM.Upkeep == 0.f && WarmN.Upkeep > 0.f,
					FString::Printf(TEXT("upkeep: cold %.3f / %.3f / %.3f, warm %.3f / %.3f / %.3f (thrifty < founders 0 < costly)"), ColdE.Upkeep, ColdM.Upkeep, ColdN.Upkeep, WarmE.Upkeep, WarmM.Upkeep, WarmN.Upkeep));
				Check(ColdN.Upkeep - ColdE.Upkeep > WarmN.Upkeep - WarmE.Upkeep, FString::Printf(TEXT("heating: the gap of upkeep is %.3f in the cold against %.3f in the warmth"), ColdN.Upkeep - ColdE.Upkeep, WarmN.Upkeep - WarmE.Upkeep));
				Check(ColdE.ColdStress > 1.f && ColdN.ColdStress < 1.f && FMath::IsNearlyEqual(ColdM.ColdStress, 1.f) && ColdN.HeatStress > ColdE.HeatStress,
					FString::Printf(TEXT("stress: cold x%.2f / x%.2f / x%.2f, heat x%.2f / x%.2f"), ColdE.ColdStress, ColdM.ColdStress, ColdN.ColdStress, ColdE.HeatStress, ColdN.HeatStress));
				Check(FMath::IsNearlyEqual(ColdE.BodyHeat / FMath::Max(ColdN.BodyHeat, 1.e-6f), Th.EctothermHeat, 1.e-3f),
					FString::Printf(TEXT("heat given off: ectotherm %.3f against endotherm %.3f (expected x%.2f)"), ColdE.BodyHeat, ColdN.BodyHeat, Th.EctothermHeat));
				Check(FMath::IsNearlyEqual(Burrow.Felt - Air, (1.f - Th.BurrowBuffer) * (ColdE.Felt - Air), 1.e-3f),
					FString::Printf(TEXT("burrow: felt %.2f against %.2f on the ground (air %.2f)"), Burrow.Felt, ColdE.Felt, Air));
				UE_LOG(LogEvolution, Display, TEXT("  effects: felt %.1f deg (comfort from %.1f): activity %.2f / %.2f / %.2f, upkeep %+.3f / %+.3f / %+.3f per s; felt %.1f deg: upkeep %+.3f / %+.3f / %+.3f (ectotherm / founders / endotherm)"),
					ColdE.Felt, Range.Low, ColdE.Activity, ColdM.Activity, ColdN.Activity, ColdE.Upkeep, ColdM.Upkeep, ColdN.Upkeep, WarmE.Felt, WarmE.Upkeep, WarmM.Upkeep, WarmN.Upkeep);
				// Energy balance both ways, in basal burns per second: rich food (3) and poor food (1), in the cold and the warmth.
				auto Balance = [&](const FEvoPhenotype& P, const FEvoThermalResponse& R, float Intake) { return (Intake * R.Activity - 1.f) * P.BaseBurn - R.Upkeep; };
				const float RichColdE = Balance(Ecto, ColdE, 3.f), RichColdN = Balance(Endo, ColdN, 3.f);
				const float PoorColdE = Balance(Ecto, ColdE, 1.f), PoorColdN = Balance(Endo, ColdN, 1.f);
				const float PoorWarmE = Balance(Ecto, WarmE, 1.f), PoorWarmN = Balance(Endo, WarmN, 1.f);
				Check(RichColdN > RichColdE && PoorColdE > PoorColdN && PoorWarmE > PoorWarmN,
					FString::Printf(TEXT("both ways: rich and cold endotherm %+.3f vs ectotherm %+.3f; poor and cold %+.3f vs %+.3f; poor and warm %+.3f vs %+.3f"),
						RichColdN, RichColdE, PoorColdN, PoorColdE, PoorWarmN, PoorWarmE));
				UE_LOG(LogEvolution, Display, TEXT("  effects: energy balance (per s) rich and cold: endotherm %+.3f, ectotherm %+.3f; poor and cold: %+.3f, %+.3f; poor and warm: %+.3f, %+.3f"),
					RichColdN, RichColdE, PoorColdN, PoorColdE, PoorWarmN, PoorWarmE);
				// Day and night: the felt temperature of the cell, the sun up then down.
				W.Daylight[Plain] = 1.f;
				FEvoSimulationLab(*Sim).RefreshHeat();
				const float Day = W.FeltTemperature[Plain];
				W.Daylight[Plain] = 0.f;
				FEvoSimulationLab(*Sim).RefreshHeat();
				const float Night = W.FeltTemperature[Plain];
				Check(FMath::IsNearlyEqual(Day - Night, S.Heat.SunWarmth, 1.e-3f), FString::Printf(TEXT("day and night: felt %.2f by day, %.2f by night (expected %.1f apart)"), Day, Night, S.Heat.SunWarmth));
				W.Daylight = Kept.Daylight;
				W.FeltTemperature = Kept.FeltTemperature;
				// The stress of the Temperature factor where the air is colder than the comfort range (the same multiplier).
				int32 Cold = INDEX_NONE;
				for (int32 Cell = 0; Cell < N && Cold == INDEX_NONE; ++Cell) { if (Alt[Cell] > 0.f && Sim->GetFactorValues(TF)[Cell] < Range.Low - 2.f) { Cold = Cell; } }
				if (Cold != INDEX_NONE)
				{
					auto StressOf = [&](const FEvoPhenotype& P) { for (const FEvoFactorFit& Fit : Sim->GetFactorFit(P, Cold)) { if (Fit.Factor == TF) { return Fit.Stress; } } return 0.f; };
					const float StressE = StressOf(Ecto), StressM = StressOf(Meso), StressN = StressOf(Endo);
					const float Expected = (1.f + Th.ColdRelief * Th.Neutral) / FMath::Max(1.e-3f, 1.f - Th.ColdRelief * (1.f - Th.Neutral));
					Check(StressE > StressM && StressM > StressN && FMath::IsNearlyEqual(StressE / FMath::Max(StressN, 1.e-6f), Expected, 1.e-2f * Expected),
						FString::Printf(TEXT("cold stress of the factor: %.3f / %.3f / %.3f (ratio %.3f, expected %.3f)"), StressE, StressM, StressN, StressE / FMath::Max(StressN, 1.e-6f), Expected));
				}
				else { UE_LOG(LogEvolution, Display, TEXT("  effects: no land colder than the comfort range on this planet for the stress check")); }
			}
		}

		// --- Fog and rain: sight in a hunt, view of a walk.
		{
			FEvoCreature Watcher = Body;
			Watcher.Cell = Plain;
			const FEvoWeatherSettings& Weather = S.Weather;
			W.Fog[Plain] = 0.f;
			W.Rain[Plain] = 0.f;
			const float Clear = Sim->GetHuntSight(Watcher);
			const int32 Rings = Sim->GetViewRings(Watcher);
			W.Fog[Plain] = 1.f;
			const float Fog = Sim->GetHuntSight(Watcher);
			const int32 FogRings = Sim->GetViewRings(Watcher);
			W.Fog[Plain] = 0.f;
			W.Rain[Plain] = 1.f;
			const float Rain = Sim->GetHuntSight(Watcher);
			W.Fog = Kept.Fog;
			W.Rain = Kept.Rain;
			if (Clear > 0.f)
			{
				Check(FMath::IsNearlyEqual(Fog / Clear, FMath::Max(Weather.MinSight, 1.f - Weather.FogSight), 1.e-4f) && FMath::IsNearlyEqual(Rain / Clear, FMath::Max(Weather.MinSight, 1.f - Weather.RainSight), 1.e-4f),
					FString::Printf(TEXT("sight: x%.3f in full fog, x%.3f in full rain"), Fog / Clear, Rain / Clear));
			}
			Check(Weather.FogBlind > 1.f || FogRings == FMath::Max(1, Rings - 1), FString::Printf(TEXT("view: %d rings in clear air, %d in thick fog"), Rings, FogRings));
			UE_LOG(LogEvolution, Display, TEXT("  effects: sight in a hunt x%.2f in full fog, x%.2f in full rain; view of %d rings, %d in thick fog"), Clear > 0.f ? Fog / Clear : 0.f, Clear > 0.f ? Rain / Clear : 0.f, Rings, FogRings);
		}

		// --- Maps: each map of the fields reads the cell as it stands (a value 0..1 for the colours, a reading in words), with the
		// response of the subject on the heat maps. Reading changes nothing (the field checksum is the same before and after).
		{
			W = Kept;
			const uint32 Before = Sim->ComputeFieldChecksum();
			int32 Maps = 0, Read = 0;
			bool bRange = true;
			for (const FEvoHeatmapLayer& Layer : Sim->GetHeatmapLayers())
			{
				if (Layer.Source != EEvoHeatmapSource::WorldField) { continue; }
				++Maps;
				const float Value = Sim->GetFieldMapValue(Layer.FactorIndex, Plain);
				bRange &= Value >= 0.f && Value <= 1.f;
				const FText Text = Sim->DescribeFieldMap(Layer.FactorIndex, Plain, Found);
				Read += !Text.IsEmpty();
				UE_LOG(LogEvolution, Display, TEXT("  effects: map %s at cell %d: %s"), *Layer.Name.ToString(), Plain, *Text.ToString().Replace(TEXT("\n"), TEXT(" | ")));
			}
			Check(Maps > 0 && Read == Maps && bRange && Sim->ComputeFieldChecksum() == Before, FString::Printf(TEXT("maps: %d of %d read, values in range %d, fields unchanged %d"), Read, Maps, bRange, Sim->ComputeFieldChecksum() == Before));
		}

		// --- Signature of the regulation on the body (phase 7E-3): the look the renderer draws from the thermal response. The
		// founders at rest look as before; a coat thickens and pales above them, bare dark skin below; a regulating body raises its
		// coat in the cold and flushes its extremities in the heat, a body that does not regulate does neither.
		{
			const FEvoRegulationLook Look;
			const FLinearColor Base(0.5f, 0.35f, 0.2f);
			auto Luminance = [](const FLinearColor& C) { return 0.2126f * C.R + 0.7152f * C.G + 0.0722f * C.B; };
			FLinearColor Rest, Ends;
			float Girth = 0.f;
			Look.Apply(Base, Look.Neutral, 0.f, 0.f, Rest, Ends, Girth);
			Check(Rest == Base && Ends == Base && Girth == 1.f, TEXT("signature: the founders at rest look different"));
			FLinearColor EndoBody, EndoEnds, EctoBody, EctoEnds;
			float EndoGirth = 0.f, EctoGirth = 0.f;
			Look.Apply(Base, 1.f, 0.f, 0.f, EndoBody, EndoEnds, EndoGirth);
			Look.Apply(Base, 0.f, 0.f, 0.f, EctoBody, EctoEnds, EctoGirth);
			Check(Luminance(EndoBody) > Luminance(Base) && EndoGirth > 1.f && Luminance(EctoBody) < Luminance(Base) && EctoGirth < 1.f,
				FString::Printf(TEXT("signature: coat %.3f (girth %.3f), bare skin %.3f (girth %.3f), base %.3f"), Luminance(EndoBody), EndoGirth, Luminance(EctoBody), EctoGirth, Luminance(Base)));
			FLinearColor HotBody, HotEnds, CoolEnds, Unused;
			float ColdGirth = 0.f, Ignored = 0.f;
			Look.Apply(Base, 1.f, 0.f, 1.f, HotBody, HotEnds, Ignored);
			Look.Apply(Base, 0.f, 0.f, 1.f, Unused, CoolEnds, Ignored);
			Look.Apply(Base, 1.f, 1.f, 0.f, Unused, Unused, ColdGirth);
			Check(HotEnds.R - HotEnds.G > HotBody.R - HotBody.G + 0.1f && CoolEnds == EctoBody && ColdGirth > EndoGirth,
				FString::Printf(TEXT("signature: flushed ends (r-g %.2f, body %.2f), ectotherm ends unchanged %d, girth raised in the cold %.3f > %.3f"),
					HotEnds.R - HotEnds.G, HotBody.R - HotBody.G, CoolEnds == EctoBody, ColdGirth, EndoGirth));
			UE_LOG(LogEvolution, Display, TEXT("  effects: signature coat girth x%.3f, bare skin x%.3f, raised in full cold x%.3f; flushed ends in full heat r-g %.2f"), EndoGirth, EctoGirth, ColdGirth, HotEnds.R - HotEnds.G);
		}

		W = Kept;
		FEvoSimulationLab(*Sim).SetCalendar(Sim->GetStepCount());
		Sim->RestoreSnapshot(Sim->GetLevel(), Original);
		Sim->SetExperiment(bWasExperiment);
		UE_LOG(LogEvolution, Display, TEXT("evo.TestFieldEffects: %s (%d checks, %d failed)"), Failures == 0 ? TEXT("PASSED") : TEXT("FAILED"), Checks, Failures);
	}

	static FAutoConsoleCommandWithWorldAndArgs TestCommand(TEXT("evo.TestFieldEffects"), TEXT("evo.TestFieldEffects: what the living read of the fields (wind, fire, seasons, ground, heat, fog), one controlled experiment each (PASSED / FAILED)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World) { Run(World); }));

	/** Sets the regulation gene of the followed animal (disposable world), and optionally warms or cools its cell for two minutes:
	 *  the signature of the regulation as the game draws it (levers_views.txt). */
	static void Regulation(const TArray<FString>& Args, UWorld* World)
	{
		UEvoSimulation* Sim = UEvoSimulation::Get(World);
		const UEvoGenomeConfig* Genomes = Sim ? Sim->GetGenomeConfig() : nullptr;
		const APlayerController* Player = World ? World->GetFirstPlayerController() : nullptr;
		const AEvoPlayerController* Controller = Cast<AEvoPlayerController>(Player);
		const FEvoCreature* C = Sim && Controller ? Sim->FindCreature(Controller->GetFollowedCreature()) : nullptr;
		const int32 Gene = Genomes ? Genomes->FindGene(TEXT("Thermoregulation")) : INDEX_NONE;
		if (!C || Gene == INDEX_NONE || Args.IsEmpty()) { UE_LOG(LogEvolution, Display, TEXT("evo.Regulation <0..1> [heat <degrees>]: follow an animal first (evo.Podium)")); return; }
		FEvoGenome Genome = C->Genome;
		Genome.Genes[Gene] = FMath::Clamp(FCString::Atof(*Args[0]), 0.f, 1.f);
		const int32 Id = C->Id, Cell = C->Cell;
		FEvoSimulationLab(*Sim).SetGenome(Id, Genome);
		if (Args.Num() >= 3 && Args[1] == TEXT("heat"))
		{
			FEvoExperimentZone Zone;
			Zone.CenterCell = Cell;
			Zone.RadiusCells = 1.5f;
			Zone.Duration = 120.f;
			Zone.HeatEmission = FCString::Atof(*Args[2]);
			Zone.Label = NSLOCTEXT("EvoFields", "DevHeat", "Heat source");
			Sim->AddExperimentZone(Zone);
			FEvoSimulationLab(*Sim).RefreshHeat();
		}
		C = Sim->FindCreature(Id);
		const FEvoThermalResponse R = C ? Sim->EvaluateThermal(C->Phenotype, C->Cell, C->Layer) : FEvoThermalResponse();
		UE_LOG(LogEvolution, Display, TEXT("evo.Regulation: creature %d regulation %.2f, felt %.1f deg, cold %.2f, heat %.2f, activity %.2f, upkeep %.3f/s"),
			Id, R.Regulation, R.Felt, R.Cold, R.Heat, R.Activity, R.Upkeep);
	}

	static FAutoConsoleCommandWithWorldAndArgs RegulationCommand(TEXT("evo.Regulation"), TEXT("evo.Regulation <0..1> [heat <degrees>]: regulation gene of the followed animal, and a heat source on its cell (disposable world)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Regulation));
}
#endif
