// Evolution — scripted checks of the editor (phase 6B): strokes, sea level, climate, plantings, replay. Test worlds only.

#include "Core/EvoPlayerController.h"
#include "Core/EvoTypes.h"
#include "Ecology/EvoFoodResource.h"
#include "Ecology/EvoLandFeature.h"
#include "Objectives/EvoLevelDefinition.h"
#include "Planet/EvoHexGrid.h"
#include "Powers/EvoPowerDefinition.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Save/EvoSaveSubsystem.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "UI/EvoHeatmapPanelWidget.h"
#include "UI/EvoPowerBarWidget.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"

#if !UE_BUILD_SHIPPING
namespace EvoEditionTests
{
	/** Logs each failed condition so a failing script says what broke. */
	struct FCheck
	{
		const TCHAR* Step;
		bool bOK = true;
		void operator()(bool bCondition, const FString& What)
		{
			if (!bCondition)
			{
				bOK = false;
				UE_LOG(LogEvolution, Warning, TEXT("  %s: %s"), Step, *What);
			}
		}
	};

	struct FRig
	{
		UWorld* World = nullptr;
		UEvoSimulationSubsystem* Sim = nullptr;
		UEvoPowerSubsystem* Powers = nullptr;
		AEvoPlayerController* Player = nullptr;

		int32 Slot(const TCHAR* Asset) const
		{
			for (int32 I = 0; I < Powers->GetAvailablePowers().Num(); ++I)
			{
				if (Powers->GetToolKey(I).Contains(Asset)) { return I; }
			}
			return INDEX_NONE;
		}
		UEvoPowerDefinition* Tool(const TCHAR* Asset) const { const int32 I = Slot(Asset); return I == INDEX_NONE ? nullptr : Powers->GetAvailablePowers()[I]; }
		void Select(const TCHAR* Asset) const
		{
			Player->ClearPower();
			Player->SelectPower(Slot(Asset));
		}
		/** One held stroke, through the same code as the mouse. */
		void Stroke(const TCHAR* Asset, const TArray<int32>& Path, int32 Passes = 1) const
		{
			Select(Asset);
			for (int32 Pass = 0; Pass < Passes; ++Pass) { Player->TestStroke(Path); }
		}
	};

	static int32 CellAt(const FEvoHexGrid& Grid, float Latitude, float Longitude)
	{
		const float Lat = FMath::DegreesToRadians(Latitude), Lon = FMath::DegreesToRadians(Longitude);
		return Grid.FindNearestCell(FVector3f(FMath::Cos(Lat) * FMath::Cos(Lon), FMath::Cos(Lat) * FMath::Sin(Lon), FMath::Sin(Lat)));
	}

	/** Every derived layer agrees with the relief: lands, sea biome, sizes of the lands. */
	static void CheckLayers(FCheck& Check, const UEvoSimulationSubsystem& Sim, const TCHAR* When)
	{
		const TArray<float>& Altitudes = Sim.GetAltitudes();
		int32 Wrong = 0, Land = 0, Counted = 0;
		for (int32 Cell = 0; Cell < Altitudes.Num(); ++Cell)
		{
			const bool bLand = Altitudes[Cell] >= 0.f;
			Land += bLand;
			Wrong += bLand != (Sim.GetLandId(Cell) != INDEX_NONE);
			Wrong += bLand == (Sim.GetBiomes()[Cell] == static_cast<uint8>(EEvoBiome::Ocean));
			if (bLand)
			{
				for (const int32 N : Sim.GetGrid().GetNeighbors(Cell)) { Wrong += Altitudes[N] >= 0.f && Sim.GetLandId(N) != Sim.GetLandId(Cell); }
				Counted += 1;
			}
		}
		Check(Wrong == 0, FString::Printf(TEXT("%s: %d cells whose land, passage or biome does not follow the relief"), When, Wrong));
		Check(Sim.GetLandCount() == Sim.CountLands(Altitudes), FString::Printf(TEXT("%s: %d lands numbered, %d counted"), When, Sim.GetLandCount(), Sim.CountLands(Altitudes)));
	}

	/** A bare ocean (relief flattened under the sea), without animals on the way. */
	static void MakeOcean(UEvoSimulationSubsystem& Sim)
	{
		TArray<int32> Cells;
		TArray<float> Deep;
		for (int32 Cell = 0; Cell < Sim.GetNumCells(); ++Cell) { Cells.Add(Cell); Deep.Add(-0.3f); }
		Sim.ApplyAltitudes(Cells, Deep);
	}

	static bool Strait(FRig& R)
	{
		FCheck Check{ TEXT("strait") };
		MakeOcean(*R.Sim);
		const FEvoHexGrid& Grid = R.Sim->GetGrid();
		Check(R.Sim->GetLandCount() == 0, TEXT("the ocean still has land"));
		// An island drawn with the raising brush, then cut in two by a strait drawn in one gesture.
		FEvoBrush Brush;
		Brush.Radius = 5.f;
		Brush.Strength = 2.f;
		R.Powers->SetBrush(Brush);
		const float Energy = R.Powers->GetEnergy();
		R.Stroke(TEXT("DA_Power_Raise"), { CellAt(Grid, 0.f, 0.f) }, 4);
		Check(R.Sim->GetLandCount() == 1, FString::Printf(TEXT("island: %d lands"), R.Sim->GetLandCount()));
		CheckLayers(Check, *R.Sim, TEXT("island"));
		const TArray<float> Island = R.Sim->GetAltitudes();
		const int32 Before = R.Powers->GetUndoCount();
		Brush.Radius = 0.f;
		Brush.Strength = 3.f;
		R.Powers->SetBrush(Brush);
		// A fast gesture: only the two ends are hovered, the stroke fills the cells in between. Back and forth to dig deep enough.
		const int32 A = CellAt(Grid, 45.f, 0.f), B = CellAt(Grid, -45.f, 0.f);
		R.Player->ClearPower();
		R.Player->SelectPower(R.Slot(TEXT("DA_Power_Water")));
		R.Player->TestStroke({ A, B, A, B, A, B, A });
		Check(R.Sim->GetLandCount() >= 2, FString::Printf(TEXT("strait: %d lands"), R.Sim->GetLandCount()));
		Check(R.Powers->GetUndoCount() == Before + 1, TEXT("the strait is not a single undo step"));
		CheckLayers(Check, *R.Sim, TEXT("strait"));
		const TArray<float> Cut = R.Sim->GetAltitudes();
		const int32 Lands = R.Sim->GetLandCount();
		Check(R.Powers->UndoLastTerraform() && R.Sim->GetAltitudes() == Island, TEXT("undo does not give back the island"));
		Check(R.Sim->GetLandCount() == 1, TEXT("the passage is not open again"));
		CheckLayers(Check, *R.Sim, TEXT("undo"));
		Check(R.Powers->RedoTerraform() && R.Sim->GetAltitudes() == Cut, TEXT("redo does not give back the strait"));
		CheckLayers(Check, *R.Sim, TEXT("redo"));
		Check(FMath::IsNearlyEqual(Energy, R.Powers->GetEnergy()), TEXT("editing spent divine energy"));
		// The history of the strokes follows the save.
		UEvoSaveSubsystem* Saves = R.World->GetGameInstance()->GetSubsystem<UEvoSaveSubsystem>();
		Check(Saves->SaveWorldToSlot(R.World, TEXT("EvoEditTest")) && Saves->LoadWorldFromSlot(R.World, TEXT("EvoEditTest")), TEXT("save or load failed"));
		Check(R.Sim->GetAltitudes() == Cut && R.Sim->GetLandCount() == Lands, TEXT("the strait changed after loading"));
		CheckLayers(Check, *R.Sim, TEXT("loaded"));
		Check(R.Powers->UndoLastTerraform() && R.Sim->GetAltitudes() == Island, TEXT("the strait cannot be undone after loading"));
		Check(R.Powers->RedoTerraform() && R.Sim->GetAltitudes() == Cut, TEXT("the strait cannot be redone after loading"));
		return Check.bOK;
	}

	static bool Brushes(FRig& R)
	{
		FCheck Check{ TEXT("brush") };
		const FEvoHexGrid& Grid = R.Sim->GetGrid();
		const int32 Cell = CellAt(Grid, 10.f, 30.f);
		const TArray<float> Start = R.Sim->GetAltitudes();
		auto Changed = [&]()
		{
			int32 Count = 0;
			for (int32 I = 0; I < Start.Num(); ++I) { Count += Start[I] != R.Sim->GetAltitudes()[I]; }
			return Count;
		};
		FEvoBrush Brush;
		Brush.Radius = 0.f;
		R.Powers->SetBrush(Brush);
		R.Select(TEXT("DA_Power_Raise"));
		const FEvoStakes One = R.Powers->DescribeStakes(R.Tool(TEXT("DA_Power_Raise")), Cell);
		Check(One.Cells.Num() == 1 && R.Sim->GetAltitudes() == Start, TEXT("the preview of a single cell is wrong or changes the world"));
		R.Player->TestStroke({ Cell });
		Check(Changed() == 1 && FMath::IsNearlyEqual(R.Sim->GetAltitudes()[Cell], One.CentreAfter), TEXT("a one-cell brush does not change one cell as previewed"));
		R.Powers->UndoLastTerraform();
		// A region: a confirmation may be asked, the preview must match what is applied.
		Brush.Radius = 10.f;
		Brush.Strength = 3.f;
		Brush.Softness = 0.f;
		R.Powers->SetBrush(Brush);
		const FEvoStakes Wide = R.Powers->DescribeStakes(R.Tool(TEXT("DA_Power_Water")), Cell);
		FText Error;
		R.Powers->BeginStroke();
		R.Powers->ExecutePower(R.Tool(TEXT("DA_Power_Water")), Cell, Error);
		R.Powers->EndStroke();
		int32 Drowned = 0;
		for (int32 I = 0; I < Start.Num(); ++I) { Drowned += Start[I] >= 0.f && R.Sim->GetAltitudes()[I] < 0.f; }
		Check(Wide.Cells.Num() > 200 && Drowned == Wide.Submerged.Num(), FString::Printf(TEXT("region: %d cells, %d drowned, %d announced"), Wide.Cells.Num(), Drowned, Wide.Submerged.Num()));
		Check(R.Sim->GetLandCount() == Wide.LandsAfter, FString::Printf(TEXT("region: %d lands, %d announced"), R.Sim->GetLandCount(), Wide.LandsAfter));
		R.Powers->UndoLastTerraform();
		Check(R.Sim->GetAltitudes() == Start, TEXT("undo of a region"));
		// A picked altitude extends a plateau; smoothing brings neighbours together.
		Brush.Radius = 3.f;
		Brush.Strength = 3.f;
		R.Powers->SetBrush(Brush);
		R.Powers->PickAltitude(Cell);
		const float Plateau = R.Powers->GetPickedAltitude();
		const int32 Far = CellAt(Grid, 10.f, 50.f);
		R.Stroke(TEXT("DA_Tool_Flatten"), { Far }, 12);
		Check(FMath::IsNearlyEqual(R.Sim->GetAltitudes()[Far], Plateau, 0.013f), FString::Printf(TEXT("plateau %.3f, picked %.3f"), R.Sim->GetAltitudes()[Far], Plateau));
		R.Powers->ClearPickedAltitude();
		auto Roughness = [&]()
		{
			float Sum = 0.f;
			for (const int32 N : Grid.GetNeighbors(Cell)) { Sum += FMath::Abs(R.Sim->GetAltitudes()[N] - R.Sim->GetAltitudes()[Cell]); }
			return Sum;
		};
		TArray<int32> Peak = { Cell };
		TArray<float> High = { 0.6f };
		R.Sim->ApplyAltitudes(Peak, High);
		const float Rough = Roughness();
		R.Stroke(TEXT("DA_Tool_Smooth"), { Cell }, 4);
		Check(Roughness() < 0.35f * Rough, TEXT("smoothing leaves the peak"));
		CheckLayers(Check, *R.Sim, TEXT("brushes"));
		return Check.bOK;
	}

	static bool Sea(FRig& R)
	{
		FCheck Check{ TEXT("sea") };
		const TArray<float> Start = R.Sim->GetAltitudes();
		R.Select(TEXT("DA_Tool_SeaLevel"));
		R.Powers->SetSeaTarget(0.12f);
		const FEvoStakes Stakes = R.Powers->DescribeStakes(R.Tool(TEXT("DA_Tool_SeaLevel")), 0);
		Check(!Stakes.Submerged.IsEmpty() && Stakes.Emerged.IsEmpty() && R.Sim->GetAltitudes() == Start, TEXT("preview of a rising sea"));
		UE_LOG(LogEvolution, Display, TEXT("  sea +720 m: %s"), *R.Powers->DescribeStakesText(Stakes).ToString().Replace(TEXT("\n"), TEXT(" | ")));
		const int32 Animals = R.Sim->GetTotalPopulation();
		R.Player->ApplyGlobalTool(true);
		int32 Drowned = 0;
		for (int32 I = 0; I < Start.Num(); ++I) { Drowned += Start[I] >= 0.f && R.Sim->GetAltitudes()[I] < 0.f; }
		Check(Drowned == Stakes.Submerged.Num() && R.Sim->GetSeaLevel() == 0.12f, FString::Printf(TEXT("%d cells drowned, %d announced"), Drowned, Stakes.Submerged.Num()));
		CheckLayers(Check, *R.Sim, TEXT("high sea"));
		R.Sim->RunHeadless(5.f);
		for (const FEvoCreature& C : R.Sim->GetCreatures())
		{
			if (!R.Sim->CanOccupy(C, C.Cell, C.Layer) && C.State != EEvoCreatureState::Gliding) { Check(false, TEXT("an animal stays where it cannot live")); break; }
		}
		Check(R.Powers->UndoLastTerraform() && R.Sim->GetAltitudes() == Start && R.Sim->GetSeaLevel() == 0.f, TEXT("the old shores do not come back"));
		Check(R.Powers->RedoTerraform() && R.Sim->GetSeaLevel() == 0.12f, TEXT("redo of the sea level"));
		// The world kept before the transformation gives back the life too.
		UEvoSaveSubsystem* Saves = R.World->GetGameInstance()->GetSubsystem<UEvoSaveSubsystem>();
		Check(Saves->HasSaveBeforeChange() && Saves->LoadWorldFromSlot(R.World, UEvoSaveSubsystem::BeforeChangeSlot), TEXT("no world kept before the transformation"));
		Check(R.Sim->GetTotalPopulation() == Animals && R.Sim->GetAltitudes() == Start, TEXT("the world kept before differs"));
		return Check.bOK;
	}

	static bool Climate(FRig& R)
	{
		FCheck Check{ TEXT("climate") };
		const FEvoHexGrid& Grid = R.Sim->GetGrid();
		int32 Cell = INDEX_NONE;
		for (int32 I = 0; I < Grid.Num() && Cell == INDEX_NONE; ++I)
		{
			if (R.Sim->GetAltitudes()[I] > 0.05f && R.Sim->GetAltitudes()[I] < 0.3f && FMath::Abs(Grid.GetLatitude(I)) < 25.f && R.Sim->GetLandSize(I) > 50) { Cell = I; }
		}
		auto* Local = R.Tool(TEXT("DA_Tool_Climate"));
		auto* Action = Local ? Local->FindAction<UEvoAction_SetClimate>() : nullptr;
		Check(Action != nullptr, TEXT("no local climate tool"));
		if (!Action) { return false; }
		Action->Temperature = 5.f;
		Action->Humidity = 0.8f;
		FEvoBrush Brush;
		Brush.Radius = 3.f;
		Brush.Strength = 3.f;
		R.Powers->SetBrush(Brush);
		UE_LOG(LogEvolution, Display, TEXT("  climate: %s"), *R.Powers->DescribeStakesText(R.Powers->DescribeStakes(Local, Cell)).ToString().Replace(TEXT("\n"), TEXT(" | ")));
		R.Stroke(TEXT("DA_Tool_Climate"), { Cell }, 6);
		Check(FMath::IsNearlyEqual(R.Sim->GetSettledTemperature(Cell), 5.f, 0.5f), FString::Printf(TEXT("settled temperature %.1f"), R.Sim->GetSettledTemperature(Cell)));
		R.Sim->RunHeadless(300.f);
		Check(FMath::Abs(R.Sim->GetTemperatures()[Cell] - 5.f) < 5.f, FString::Printf(TEXT("after 5 min %.1f deg C"), R.Sim->GetTemperatures()[Cell]));
		Check(R.Sim->GetCellSettings(Cell).Humidity > 0.05f && FMath::Abs(R.Sim->GetSettledHumidity(Cell) - 0.8f) < 0.15f, FString::Printf(TEXT("settled moisture %.2f"), R.Sim->GetSettledHumidity(Cell)));
		// Rain is passing, the setting is lasting: the readout keeps them apart.
		R.Stroke(TEXT("DA_Power_Rain"), { Cell }, 2);
		const FString Text = UEvoHeatmapPanelWidget::DescribeCell(*R.Sim, Cell).ToString();
		UE_LOG(LogEvolution, Display, TEXT("  readout: %s"), *Text.Replace(TEXT("\n"), TEXT(" | ")));
		const float Rain = R.Sim->GetCellSettings(Cell).Rain;
		R.Sim->RunHeadless(90.f);
		Check(Rain > 0.1f && FMath::IsNearlyEqual(R.Sim->GetCellSettings(Cell).Rain, Rain * 0.5f, Rain * 0.1f), TEXT("rain does not fade by half in 90 s"));
		return Check.bOK;
	}

	static bool Palette(FRig& R)
	{
		FCheck Check{ TEXT("palette") };
		const FEvoHexGrid& Grid = R.Sim->GetGrid();
		FText Error;
		for (const FEvoPlanting& P : R.Sim->GetPlantings())
		{
			const TCHAR* Asset = P.Id == TEXT("Lichen") ? TEXT("DA_Tool_Lichen") : P.Id == TEXT("Mushrooms") ? TEXT("DA_Tool_Mushrooms") : P.Id == TEXT("Cacti") ? TEXT("DA_Tool_Cacti")
				: P.Id == TEXT("Thicket") ? TEXT("DA_Tool_Thicket") : P.Id == TEXT("HealingHerbs") ? TEXT("DA_Tool_Herbs") : P.Id == TEXT("Reef") ? TEXT("DA_Tool_Reef") : TEXT("DA_Tool_Willows");
			UEvoPowerDefinition* Tool = R.Tool(Asset);
			Check(Tool != nullptr, FString::Printf(TEXT("no tool for %s"), *P.Id.ToString()));
			if (!Tool) { continue; }
			int32 Best = 0, Worst = 0;
			for (int32 I = 0; I < Grid.Num(); ++I)
			{
				if (R.Sim->GetPlantingSuitability(P, I) > R.Sim->GetPlantingSuitability(P, Best)) { Best = I; }
				if (R.Sim->GetAltitudes()[I] < R.Sim->GetAltitudes()[Worst]) { Worst = I; }
			}
			const float Allowed = R.Sim->GetPlantingSuitability(P, Best);
			Check(Allowed > 0.3f, FString::Printf(TEXT("%s: nowhere to live (%.2f)"), *P.Id.ToString(), Allowed));
			R.Powers->ResetBrush();
			Check(!R.Powers->ExecutePower(Tool, Worst, Error), FString::Printf(TEXT("%s planted in the open sea"), *P.Id.ToString()));
			if (P.Food != INDEX_NONE)
			{
				Check(!R.Sim->HasConsumer(P.Food), FString::Printf(TEXT("%s already has consumers"), *P.Id.ToString()));
				Check(R.Sim->GetFoodAmount(P.Food, Best) == 0.f && R.Sim->GetFoodPotential(P.Food, Best) == 0.f, FString::Printf(TEXT("%s grows without being planted"), *P.Id.ToString()));
			}
			const bool bPlanted = R.Powers->ExecutePower(Tool, Best, Error) && R.Powers->ExecutePower(Tool, Best, Error);
			Check(bPlanted && R.Sim->GetPlantingCover(P.Id, Best) > 0.1f, FString::Printf(TEXT("%s refused: %s"), *P.Id.ToString(), *Error.ToString()));
			if (P.Food != INDEX_NONE)
			{
				const float Capacity = R.Sim->GetFoodPotential(P.Food, Best), Young = R.Sim->GetFoodAmount(P.Food, Best);
				Check(Young < 0.25f * Capacity, FString::Printf(TEXT("%s: %.1f of %.1f at once"), *P.Id.ToString(), Young, Capacity));
				R.Sim->RunHeadless(120.f);
				const float Grown = R.Sim->GetFoodAmount(P.Food, Best), Limit = R.Sim->GetFood(P.Food)->Capacity;
				Check(Grown > Young && Grown <= Limit * 1.001f, FString::Printf(TEXT("%s: %.1f then %.1f, limit %.1f"), *P.Id.ToString(), Young, Grown, Limit));
				const FString Text = UEvoHeatmapPanelWidget::DescribeCell(*R.Sim, Best).ToString();
				UE_LOG(LogEvolution, Display, TEXT("  %s at cell %d: cover %.2f, stock %.1f of %.1f, consumer %d | %s"), *P.Id.ToString(), Best, R.Sim->GetPlantingCover(P.Id, Best), Grown,
					R.Sim->GetFoodPotential(P.Food, Best), R.Sim->HasConsumer(P.Food) ? 1 : 0, *Text.Replace(TEXT("\n"), TEXT(" | ")));
			}
		}
		return Check.bOK;
	}

	static bool Living(FRig& R)
	{
		FCheck Check{ TEXT("living") };
		R.Sim->RunHeadless(120.f);
		const int32 Herd = R.Sim->GetCreatures()[0].Cell;
		R.Player->SetInspectedSpecies(R.Sim->GetCreatures()[0].SpeciesId);
		const int32 Species = R.Player->GetInspectedSpecies();
		const int32 Followed = R.Sim->GetCreatures()[0].Id;
		R.Player->FollowCreature(Followed);
		for (const EEvoTimeSpeed Speed : { EEvoTimeSpeed::Fast, EEvoTimeSpeed::Paused })
		{
			R.Sim->SetTimeSpeed(Speed);
			const int32 Map = R.Player->GetHeatmap();
			const FEvoHexGrid& Grid = R.Sim->GetGrid();
			const FVector3f Centre = Grid.GetCellCenter(Herd);
			const int32 Near = Grid.FindNearestCell((Centre + FVector3f(0.12f, 0.1f, 0.f)).GetSafeNormal(), Herd);
			R.Powers->ResetBrush();
			const float Trees = R.Sim->GetTreeCover()[Near];
			R.Stroke(TEXT("DA_Power_Forest"), { Near });
			Check(R.Sim->GetTreeCover()[Near] >= Trees, TEXT("no tree planted"));
			FEvoBrush Brush;
			Brush.Radius = 1.f;
			Brush.Strength = 3.f;
			R.Powers->SetBrush(Brush);
			R.Stroke(TEXT("DA_Power_Water"), { Near }, 4);
			Check(R.Sim->GetAltitudes()[Near] < 0.f, TEXT("no lake dug"));
			R.Player->ClearPower();
			Check(R.Sim->GetTimeSpeed() == Speed, TEXT("editing changed the speed"));
			Check(R.Player->GetHeatmap() == Map && R.Player->GetInspectedSpecies() == Species, TEXT("editing lost the map or the species"));
			Check(R.Player->GetFollowedCreature() == Followed, TEXT("editing stopped the follow"));
			CheckLayers(Check, *R.Sim, TEXT("lake"));
		}
		R.Player->StopFollowing();
		// The twenty actions of 5D all have a place, and only one.
		TMap<int32, int32> Places;
		for (int32 I = 0; I < 20; ++I)
		{
			const UEvoPowerDefinition* Tool = R.Powers->GetAvailablePowers()[I];
			const int32 Page = UEvoPowerBarWidget::GetPage(*Tool);
			const TArray<EEvoToolFamily> Families = UEvoPowerBarWidget::GetFamilies(Page);
			Check(Families.IsEmpty() || Families.Contains(Tool->GetFamily()), FString::Printf(TEXT("%s has no place"), *Tool->GetName()));
			++Places.FindOrAdd(static_cast<int32>(Tool->GetFamily()));
		}
		Check(Places.FindRef(1) == 2 && Places.FindRef(2) == 2 && Places.FindRef(3) == 4 && Places.FindRef(4) == 2 && Places.FindRef(5) == 3 && Places.FindRef(6) == 5 && Places.FindRef(7) == 2,
			TEXT("the twenty actions are not where the roadmap puts them"));
		return Check.bOK;
	}

	static bool Front(FRig& R)
	{
		FCheck Check{ TEXT("front") };
		R.Sim->SetTimeSpeed(EEvoTimeSpeed::Paused);
		int32 Cell = 0;
		for (int32 I = 0; I < R.Sim->GetNumCells(); ++I) { if (R.Sim->GetLandSize(I) > R.Sim->GetLandSize(Cell)) { Cell = I; } }
		R.Powers->AddEnergy(100.f);
		FText Error;
		UEvoPowerDefinition* Ice = R.Tool(TEXT("DA_Power_Ice"));
		Check(Ice && R.Powers->ExecutePower(Ice, Cell, Error) && R.Sim->GetExperimentZones().Num() > 0, TEXT("no glaciation"));
		if (!Check.bOK) { return false; }
		const int32 Start = R.Sim->GetExperimentZones().Last().Cells.Num();
		const TSet<int32> First = R.Sim->GetExperimentZones().Last().Cells;
		R.Sim->RunHeadless(180.f);
		const int32 Peak = R.Sim->GetExperimentZones().Last().Cells.Num();
		R.Sim->RunHeadless(150.f);
		const int32 Late = R.Sim->GetExperimentZones().IsEmpty() ? 0 : R.Sim->GetExperimentZones().Last().Cells.Num();
		const TSet<int32> Covered = R.Sim->GetExperimentZones().IsEmpty() ? TSet<int32>() : R.Sim->GetExperimentZones().Last().Cells;
		R.Sim->RunHeadless(40.f);
		Check(Peak > Start * 2 && Late < Peak && R.Sim->GetExperimentZones().IsEmpty(), FString::Printf(TEXT("front %d -> %d -> %d cells"), Start, Peak, Late));
		float Soil = 0.f;
		for (const int32 C : First) { Soil += R.Sim->GetCellSettings(C).Soil / First.Num(); }
		Check(Soil > 0.1f, FString::Printf(TEXT("the ground left by the ice is not richer (%.2f)"), Soil));
		UE_LOG(LogEvolution, Display, TEXT("  ice front %d -> %d -> %d cells, soil %+.2f"), Start, Peak, Late, Soil);
		return Check.bOK;
	}

	/** Same seed, same gestures at the same steps: same world. */
	static bool Replay(FRig& R)
	{
		FCheck Check{ TEXT("replay") };
		uint32 Sums[2] = {};
		UEvoLevelDefinition* Level = R.Sim->GetLevel();
		for (uint32& Sum : Sums)
		{
			R.Sim->StartNewGame(Level, 4242);
			R.Powers->InitializeForLevel(Level);
			R.Sim->SetTimeSpeed(EEvoTimeSpeed::Paused);
			const FEvoHexGrid& Grid = R.Sim->GetGrid();
			R.Sim->RunHeadless(30.f);
			R.Stroke(TEXT("DA_Power_Raise"), { CellAt(Grid, 5.f, 10.f), CellAt(Grid, 5.f, 40.f) }, 2);
			R.Sim->RunHeadless(30.f);
			R.Stroke(TEXT("DA_Power_Forest"), { CellAt(Grid, 15.f, 60.f) });
			R.Stroke(TEXT("DA_Tool_Climate"), { CellAt(Grid, -15.f, 60.f) }, 2);
			R.Powers->UndoLastTerraform();
			R.Stroke(TEXT("DA_Tool_Enrich"), { CellAt(Grid, 0.f, 90.f) });
			R.Select(TEXT("DA_Tool_SeaLevel"));
			R.Powers->SetSeaTarget(0.05f);
			R.Player->ApplyGlobalTool(false);
			R.Sim->RunHeadless(240.f);
			Sum = R.Sim->ComputeStateChecksum();
		}
		Check(Sums[0] == Sums[1], TEXT("two identical games differ"));
		UE_LOG(LogEvolution, Display, TEXT("  replay %08x / %08x"), Sums[0], Sums[1]);
		return Check.bOK;
	}

	static FAutoConsoleCommandWithWorldAndArgs Command(TEXT("evo.TestEdition"), TEXT("evo.TestEdition strait|brush|sea|climate|palette|living|front|replay (test worlds only: each step restarts the level)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			FRig R;
			R.World = World;
			R.Sim = UEvoSimulationSubsystem::Get(World);
			R.Powers = UEvoPowerSubsystem::Get(World);
			R.Player = World ? Cast<AEvoPlayerController>(World->GetFirstPlayerController()) : nullptr;
			const FString Step = Args.IsEmpty() ? TEXT("strait") : Args[0];
			bool bPassed = false;
			if (R.Sim && R.Powers && R.Player && R.Sim->GetLevel())
			{
				UEvoLevelDefinition* Level = R.Sim->GetLevel();
				R.Sim->StartNewGame(Level, 1000);
				R.Powers->InitializeForLevel(Level);
				R.Sim->SetTimeSpeed(EEvoTimeSpeed::Paused);
				bPassed = Step == TEXT("strait") ? Strait(R) : Step == TEXT("brush") ? Brushes(R) : Step == TEXT("sea") ? Sea(R) : Step == TEXT("climate") ? Climate(R)
					: Step == TEXT("palette") ? Palette(R) : Step == TEXT("living") ? Living(R) : Step == TEXT("front") ? Front(R) : Step == TEXT("replay") && Replay(R);
				R.Player->ClearPower();
			}
			UE_LOG(LogEvolution, Display, TEXT("evo.TestEdition %s: %s"), *Step, bPassed ? TEXT("PASSED") : TEXT("FAILED"));
		}));
}
#endif
