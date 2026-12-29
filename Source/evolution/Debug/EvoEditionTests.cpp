// Evolution — scripted checks of the editor (phase 6B): strokes, sea level, climate, plantings, replay. Test worlds only.

#include "Game/EvoPlayerController.h"
#include "Core/EvoTypes.h"
#include "Ecology/EvoFoodResource.h"
#include "Ecology/EvoLandFeature.h"
#include "Simulation/EvoLevelDefinition.h"
#include "Simulation/EvoHexGrid.h"
#include "Planet/EvoPlanet.h"
#include "Planet/EvoFieldArrowsComponent.h"
#include "Powers/EvoPowerAction.h"
#include "Simulation/EvoSimulationCVars.h"
#include "EngineUtils.h"
#include "Powers/EvoPowerDefinition.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Save/EvoPlanetSubsystem.h"
#include "Save/EvoSaveGame.h"
#include "Save/EvoSaveSubsystem.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationLab.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "UI/EvoPlaceReading.h"
#include "UI/EvoToolTrayWidget.h"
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
		UEvoSimulation* Sim = nullptr;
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
	static void CheckLayers(FCheck& Check, const UEvoSimulation& Sim, const TCHAR* When)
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
	static void MakeOcean(UEvoSimulation& Sim)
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
		R.Sim->RunFor(5.f);
		for (const FEvoCreature& C : R.Sim->GetCreatures())
		{
			if (!R.Sim->CanOccupy(C, C.Cell, C.Layer) && C.State != EEvoCreatureState::Gliding) { Check(false, TEXT("an animal stays where it cannot live")); break; }
		}
		Check(R.Powers->UndoLastTerraform() && R.Sim->GetAltitudes() == Start && R.Sim->GetSeaLevel() == 0.f, TEXT("the old shores do not come back"));
		Check(R.Powers->RedoTerraform() && R.Sim->GetSeaLevel() == 0.12f, TEXT("redo of the sea level"));
		// The world kept before the transformation gives back the life too.
		UEvoSaveSubsystem* Saves = R.World->GetGameInstance()->GetSubsystem<UEvoSaveSubsystem>();
		UEvoPlanetSubsystem* Planets = UEvoPlanetSubsystem::Get(R.World);
		const FEvoPlanetEntry* Planet = Planets->GetCurrent();
		const FEvoMomentCard* Before = Planet ? Planet->GetBefore() : nullptr;
		EEvoReadResult Read = EEvoReadResult::Missing;
		const UEvoSaveGame* Kept = Before ? Planets->Open(Planet->Id, Before->Number, Read) : nullptr;
		Check(Kept && Saves->Restore(R.World, *Kept), TEXT("no world kept before the transformation"));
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
		// Only the size of the brush counts for a tool that aims at a value: a held gesture gets there, whatever the strength of the others.
		R.Stroke(TEXT("DA_Tool_Climate"), { Cell }, 14);
		Check(FMath::IsNearlyEqual(R.Sim->GetSettledTemperature(Cell), 5.f, 0.5f), FString::Printf(TEXT("settled temperature %.1f"), R.Sim->GetSettledTemperature(Cell)));
		R.Sim->RunFor(300.f);
		Check(FMath::Abs(R.Sim->GetTemperatures()[Cell] - 5.f) < 5.f, FString::Printf(TEXT("after 5 min %.1f deg C"), R.Sim->GetTemperatures()[Cell]));
		Check(R.Sim->GetCellSettings(Cell).Humidity > 0.05f && FMath::Abs(R.Sim->GetSettledHumidity(Cell) - 0.8f) < 0.15f, FString::Printf(TEXT("settled moisture %.2f"), R.Sim->GetSettledHumidity(Cell)));
		// Rain is passing, the setting is lasting: the readout keeps them apart.
		R.Stroke(TEXT("DA_Power_Rain"), { Cell }, 2);
		const FString Text = EvoPlace::Describe(*R.Sim, Cell).ToString();
		UE_LOG(LogEvolution, Display, TEXT("  readout: %s"), *Text.Replace(TEXT("\n"), TEXT(" | ")));
		const float Rain = R.Sim->GetCellSettings(Cell).Rain;
		R.Sim->RunFor(90.f);
		Check(Rain > 0.1f && FMath::IsNearlyEqual(R.Sim->GetCellSettings(Cell).Rain, Rain * 0.5f, Rain * 0.1f), TEXT("rain does not fade by half in 90 s"));
		return Check.bOK;
	}

	static bool Palette(FRig& R)
	{
		FCheck Check{ TEXT("palette") };
		const FEvoHexGrid& Grid = R.Sim->GetGrid();
		FText Error;
		// Nobody digests a planted food in a fresh world. Judged at the start: each planting below grows for two minutes, and
		// the herd may evolve a taste for the next food meanwhile (a fungivore of the third generation, seed 1000).
		TSet<int32> EatenAtStart;
		for (const FEvoPlanting& P : R.Sim->GetPlantings())
		{
			if (P.Food != INDEX_NONE && R.Sim->HasConsumer(P.Food)) { EatenAtStart.Add(P.Food); }
		}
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
				if (R.Sim->HasConsumer(P.Food))
				{
					// Who already digests it, after the minutes the earlier plantings were left to grow (observed, not judged).
					for (const FEvoCreature& C : R.Sim->GetCreatures())
					{
						float Scale = 0.f, Digestion = 0.f;
						if (C.bAlive && FEvoSimulationLab(*R.Sim).GetFoodDigestion(C, P.Food, Scale, Digestion))
						{
							UE_LOG(LogEvolution, Display, TEXT("  palette: %s digested by creature %d (species %d, generation %d, archetype %d): %.3f at t=%.0f s"),
								*P.Id.ToString(), C.Id, C.SpeciesId, C.Generation, C.Archetype, Digestion, R.Sim->GetSimTime());
							break;
						}
					}
				}
				Check(!EatenAtStart.Contains(P.Food), FString::Printf(TEXT("%s already has consumers in a fresh world"), *P.Id.ToString()));
				Check(R.Sim->GetFoodAmount(P.Food, Best) == 0.f && R.Sim->GetFoodPotential(P.Food, Best) == 0.f, FString::Printf(TEXT("%s grows without being planted"), *P.Id.ToString()));
			}
			const bool bPlanted = R.Powers->ExecutePower(Tool, Best, Error) && R.Powers->ExecutePower(Tool, Best, Error);
			Check(bPlanted && R.Sim->GetPlantingCover(P.Id, Best) > 0.1f, FString::Printf(TEXT("%s refused: %s"), *P.Id.ToString(), *Error.ToString()));
			if (P.Food != INDEX_NONE)
			{
				const float Capacity = R.Sim->GetFoodPotential(P.Food, Best), Young = R.Sim->GetFoodAmount(P.Food, Best);
				Check(Young < 0.25f * Capacity, FString::Printf(TEXT("%s: %.1f of %.1f at once"), *P.Id.ToString(), Young, Capacity));
				R.Sim->RunFor(120.f);
				const float Grown = R.Sim->GetFoodAmount(P.Food, Best), Limit = R.Sim->GetFood(P.Food)->Capacity;
				Check(Grown > Young && Grown <= Limit * 1.001f, FString::Printf(TEXT("%s: %.1f then %.1f, limit %.1f"), *P.Id.ToString(), Young, Grown, Limit));
				const FString Text = EvoPlace::Describe(*R.Sim, Best).ToString();
				UE_LOG(LogEvolution, Display, TEXT("  %s at cell %d: cover %.2f, stock %.1f of %.1f, consumer %d | %s"), *P.Id.ToString(), Best, R.Sim->GetPlantingCover(P.Id, Best), Grown,
					R.Sim->GetFoodPotential(P.Food, Best), R.Sim->HasConsumer(P.Food) ? 1 : 0, *Text.Replace(TEXT("\n"), TEXT(" | ")));
			}
		}
		return Check.bOK;
	}

	static bool Living(FRig& R)
	{
		FCheck Check{ TEXT("living") };
		R.Sim->RunFor(120.f);
		const int32 Herd = R.Sim->GetCreatures()[0].Cell;
		R.Player->SetInspectedSpecies(R.Sim->GetCreatures()[0].SpeciesId);
		const int32 Species = R.Player->GetInspectedSpecies();
		const int32 Followed = R.Sim->GetCreatures()[0].Id;
		R.Player->FollowCreature(Followed);
		for (const EEvoTimeSpeed Speed : { EEvoTimeSpeed::Fast, EEvoTimeSpeed::Paused })
		{
			UEvoSimulationSubsystem::Get(R.Sim)->SetTimeSpeed(Speed);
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
			Check(UEvoSimulationSubsystem::Get(R.Sim)->GetTimeSpeed() == Speed, TEXT("editing changed the speed"));
			Check(R.Player->GetHeatmap() == Map && R.Player->GetInspectedSpecies() == Species, TEXT("editing lost the map or the species"));
			Check(R.Player->GetFollowedCreature() == Followed, TEXT("editing stopped the follow"));
			CheckLayers(Check, *R.Sim, TEXT("lake"));
		}
		R.Player->StopFollowing();
		// The twenty actions of 5D keep the nature that makes them free or not, wherever the interface shows them; each has two keys.
		TMap<int32, int32> Places;
		for (int32 I = 0; I < R.Powers->GetAvailablePowers().Num(); ++I)
		{
			const UEvoPowerDefinition* Tool = R.Powers->GetAvailablePowers()[I];
			Check(UEvoToolTrayWidget::GetKeys(*R.Powers, I).Num() == 2, FString::Printf(TEXT("%s has no place"), *Tool->GetName()));
			if (I < 20) { ++Places.FindOrAdd(static_cast<int32>(Tool->GetFamily())); }
		}
		Check(Places.FindRef(1) == 2 && Places.FindRef(2) == 2 && Places.FindRef(3) == 4 && Places.FindRef(4) == 2 && Places.FindRef(5) == 3 && Places.FindRef(6) == 5 && Places.FindRef(7) == 2,
			TEXT("the twenty actions are not where the roadmap puts them"));
		return Check.bOK;
	}

	static bool Front(FRig& R)
	{
		FCheck Check{ TEXT("front") };
		UEvoSimulationSubsystem::Get(R.Sim)->SetTimeSpeed(EEvoTimeSpeed::Paused);
		int32 Cell = 0;
		for (int32 I = 0; I < R.Sim->GetNumCells(); ++I) { if (R.Sim->GetLandSize(I) > R.Sim->GetLandSize(Cell)) { Cell = I; } }
		R.Powers->AddEnergy(100.f);
		FText Error;
		UEvoPowerDefinition* Ice = R.Tool(TEXT("DA_Power_Ice"));
		Check(Ice && R.Powers->ExecutePower(Ice, Cell, Error) && R.Sim->GetExperimentZones().Num() > 0, TEXT("no glaciation"));
		if (!Check.bOK) { return false; }
		const int32 Start = R.Sim->GetExperimentZones().Last().Cells.Num();
		const TSet<int32> First = R.Sim->GetExperimentZones().Last().Cells;
		R.Sim->RunFor(180.f);
		const int32 Peak = R.Sim->GetExperimentZones().Last().Cells.Num();
		R.Sim->RunFor(150.f);
		const int32 Late = R.Sim->GetExperimentZones().IsEmpty() ? 0 : R.Sim->GetExperimentZones().Last().Cells.Num();
		const TSet<int32> Covered = R.Sim->GetExperimentZones().IsEmpty() ? TSet<int32>() : R.Sim->GetExperimentZones().Last().Cells;
		R.Sim->RunFor(40.f);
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
			UEvoSimulationSubsystem::Get(R.Sim)->SetTimeSpeed(EEvoTimeSpeed::Paused);
			const FEvoHexGrid& Grid = R.Sim->GetGrid();
			R.Sim->RunFor(30.f);
			R.Stroke(TEXT("DA_Power_Raise"), { CellAt(Grid, 5.f, 10.f), CellAt(Grid, 5.f, 40.f) }, 2);
			R.Sim->RunFor(30.f);
			R.Stroke(TEXT("DA_Power_Forest"), { CellAt(Grid, 15.f, 60.f) });
			R.Stroke(TEXT("DA_Tool_Climate"), { CellAt(Grid, -15.f, 60.f) }, 2);
			R.Powers->UndoLastTerraform();
			R.Stroke(TEXT("DA_Tool_Enrich"), { CellAt(Grid, 0.f, 90.f) });
			R.Select(TEXT("DA_Tool_SeaLevel"));
			R.Powers->SetSeaTarget(0.05f);
			R.Player->ApplyGlobalTool(false);
			R.Sim->RunFor(240.f);
			Sum = R.Sim->ComputeStateChecksum();
		}
		Check(Sums[0] == Sums[1], TEXT("two identical games differ"));
		UE_LOG(LogEvolution, Display, TEXT("  replay %08x / %08x"), Sums[0], Sums[1]);
		return Check.bOK;
	}

	/** Index of the "World" wind map in the heatmaps, INDEX_NONE without it. */
	static int32 WindMap(const UEvoSimulation& Sim)
	{
		const TArray<FEvoHeatmapLayer> Layers = Sim.GetHeatmapLayers();
		return Layers.IndexOfByPredicate([](const FEvoHeatmapLayer& L) { return L.Source == EEvoHeatmapSource::WorldField && L.FactorIndex / 16 == static_cast<int32>(EEvoFieldMap::Wind); });
	}

	/**
	 * Levers of the world (phase 7E-3): the tools in the palette and their families, sky and seasons without a jump of the sun,
	 * a sheltered valley read by the map and its arrows, a wet coast then clear skies, sand painted then given back, heat, noise
	 * and a lure for a while, the chronicle, a save in the middle, the model of planet (neutral prints as before), the long winter
	 * without heat source, and both modes (research: each lever waits for its planetary node).
	 */
	static bool Levers(FRig& R)
	{
		FCheck Check{ TEXT("levers") };
		UEvoSimulation& Sim = *R.Sim;
		const FEvoHexGrid& Grid = Sim.GetGrid();
		const int32 N = Grid.Num();
		static const TCHAR* Tools[] = { TEXT("DA_Tool_Sky"), TEXT("DA_Tool_Wind"), TEXT("DA_Tool_Weather"), TEXT("DA_Tool_Ground"), TEXT("DA_Tool_Noise"), TEXT("DA_Tool_Scent"), TEXT("DA_Tool_Heat") };
		static const EEvoToolFamily Families[] = { EEvoToolFamily::Climate, EEvoToolFamily::Climate, EEvoToolFamily::Climate, EEvoToolFamily::Terrain,
			EEvoToolFamily::Laboratory, EEvoToolFamily::Laboratory, EEvoToolFamily::Laboratory };
		for (int32 I = 0; I < UE_ARRAY_COUNT(Tools); ++I)
		{
			const UEvoPowerDefinition* Tool = R.Tool(Tools[I]);
			Check(Tool != nullptr, FString::Printf(TEXT("%s is not in the palette"), Tools[I]));
			if (!Tool) { continue; }
			Check(Tool->GetFamily() == Families[I], FString::Printf(TEXT("%s is not in its family"), Tools[I]));
			Check(!R.Powers->IsToolLocked(Tool), FString::Printf(TEXT("%s is locked in free evolution"), Tools[I]));
		}
		Check(R.Tool(Tools[0]) && R.Tool(Tools[0])->IsGlobalTool() && !R.Tool(Tools[1])->IsGlobalTool(), TEXT("only the sky is a global tool"));
		if (!Check.bOK) { return false; }
		R.Powers->AddEnergy(100.f);
		FText Error;

		// ---- Sky and seasons: the sun and the year go on from where they are.
		Sim.RunFor(37.f);
		UEvoPowerDefinition* SkyTool = R.Tool(Tools[0]);
		auto* Sky = SkyTool->FindAction<UEvoAction_SetSky>();
		const float Angle0 = Sim.GetSunAngle();
		const float Phase0 = Sim.GetYearPhase(Sim.GetStepCount());
		R.Select(Tools[0]);
		Sky->ChangeSetting(R.Powers, 0, 35.f);
		Sky->ChangeSetting(R.Powers, 1, 3.f);
		Sky->ChangeSetting(R.Powers, 2, 15.f);
		UE_LOG(LogEvolution, Display, TEXT("  sky: %s"), *R.Powers->DescribeStakesText(R.Powers->DescribeStakes(SkyTool, 0)).ToString().Replace(TEXT("\n"), TEXT(" | ")));
		const int32 Gestures0 = Sim.GetChronicle().Interventions.Num();
		R.Player->ApplyGlobalTool(false);
		const float Angle1 = Sim.GetSunAngle();
		const float Phase1 = Sim.GetYearPhase(Sim.GetStepCount());
		Check(Sim.GetSeasonTilt() == 35.f && Sim.GetDaySeconds() == 180.f && Sim.GetYearSeconds() == 900.f,
			FString::Printf(TEXT("sky set to %.1f deg, day %.0f s, year %.0f s"), Sim.GetSeasonTilt(), Sim.GetDaySeconds(), Sim.GetYearSeconds()));
		Check(FMath::Abs(FMath::FindDeltaAngleDegrees(Angle0, Angle1)) < 0.05f && FMath::Abs(Phase1 - Phase0) < 1e-4f,
			FString::Printf(TEXT("the sun jumped %.3f deg, the year %.5f"), FMath::FindDeltaAngleDegrees(Angle0, Angle1), Phase1 - Phase0));
		const float Expected = Sim.GetConfig()->Fields.Calendar.BaseDeclination + 35.f * FMath::Sin(2.f * UE_PI * Phase1);
		Check(FMath::IsNearlyEqual(Sim.GetSunDeclination(), Expected, 1e-3f), FString::Printf(TEXT("declination %.3f instead of %.3f"), Sim.GetSunDeclination(), Expected));
		Sim.RunFor(90.f);
		const float Turned = FMath::Fmod(Sim.GetSunAngle() - Angle1 + 720.f, 360.f);
		Check(FMath::Abs(Turned - 180.f) < 1.f, FString::Printf(TEXT("a day of 3 min turned the sun %.1f deg in 90 s"), Turned));
		UE_LOG(LogEvolution, Display, TEXT("  sky: sun %.2f -> %.2f deg at the change, +%.1f deg in 90 s; year %.4f -> %.4f"), Angle0, Angle1, Turned, Phase0, Phase1);

		// ---- Wind: a sheltered valley, read by the map and its arrows.
		int32 Valley = INDEX_NONE;
		for (int32 Cell = 0; Cell < N && Valley == INDEX_NONE; ++Cell)
		{
			if (Sim.GetAltitudes()[Cell] > 0.03f && Sim.GetAltitudes()[Cell] < 0.25f && FMath::Abs(Grid.GetLatitude(Cell)) < 50.f && Sim.GetWind(Cell).Size() > 0.12f) { Valley = Cell; }
		}
		Check(Valley != INDEX_NONE, TEXT("no windy land"));
		if (Valley == INDEX_NONE) { return false; }
		FEvoBrush Brush;
		Brush.Radius = 2.f;
		Brush.Strength = 1.f;
		R.Powers->SetBrush(Brush);
		UEvoPowerDefinition* WindTool = R.Tool(Tools[1]);
		WindTool->FindAction<UEvoAction_SetWind>()->ChangeSetting(R.Powers, 0, 0.f);
		const FEvoStakes WindStakes = R.Powers->DescribeStakes(WindTool, Valley);
		UE_LOG(LogEvolution, Display, TEXT("  wind: %s"), *R.Powers->DescribeStakesText(WindStakes).ToString().Replace(TEXT("\n"), TEXT(" | ")));
		const float Blowing = Sim.GetWind(Valley).Size();
		R.Stroke(Tools[1], { Valley }, 6);
		Check(Sim.GetWindSetting(Valley) < 0.05f && Sim.GetWind(Valley).Size() <= Blowing * Sim.GetWindSetting(Valley) + 1e-4f,
			FString::Printf(TEXT("sheltered valley: setting %.2f, wind %.3f -> %.3f"), Sim.GetWindSetting(Valley), Blowing, Sim.GetWind(Valley).Size()));
		int32 Outside = 0;
		for (int32 Cell = 0; Cell < N; ++Cell) { Outside += Sim.GetWindSetting(Cell) != 1.f && !WindStakes.Cells.Contains(Cell); }
		Check(Outside == 0, FString::Printf(TEXT("%d cells sheltered outside the zone shown before the gesture"), Outside));
		UE_LOG(LogEvolution, Display, TEXT("  wind map: %s"), *Sim.DescribeFieldMap(static_cast<int32>(EEvoFieldMap::Wind) * 16, Valley).ToString().Replace(TEXT("\n"), TEXT(" | ")));
		AEvoPlanet* Planet = nullptr;
		for (TActorIterator<AEvoPlanet> It(R.World); It; ++It) { Planet = *It; }
		if (Planet && Planet->GetFieldArrows() && WindMap(Sim) != INDEX_NONE)
		{
			// The arrows drawn are those of the wind the simulation holds, the shelter included.
			R.Player->SetHeatmap(WindMap(Sim));
			UEvoFieldArrowsComponent* Arrows = Planet->GetFieldArrows();
			Arrows->Refresh(true);
			int32 Blowing2 = 0;
			for (int32 Cell = 0; Cell < N; ++Cell) { Blowing2 += Sim.GetWind(Cell).Size() >= Arrows->CalmSpeed; }
			Check(Arrows->GetArrowCount() == Blowing2 && Blowing2 > 0, FString::Printf(TEXT("%d arrows for %d cells where the wind blows"), Arrows->GetArrowCount(), Blowing2));
			UE_LOG(LogEvolution, Display, TEXT("  wind arrows: %d drawn for %d windy cells"), Arrows->GetArrowCount(), Blowing2);
			R.Player->SetHeatmap(0);
			Arrows->Refresh(true);
			Check(Arrows->GetArrowCount() == 0, TEXT("arrows left without the wind map"));
		}

		// ---- Weather: a wet coast, then clear skies (the most humid land, five cells at least from the valley).
		const float Apart = FMath::Cos(5.f * Grid.GetMeanCellAngle());
		auto Far = [&Grid, Apart](int32 A, int32 B) { return B == INDEX_NONE || FVector3f::DotProduct(Grid.GetCellCenter(A), Grid.GetCellCenter(B)) < Apart; };
		int32 Coast = INDEX_NONE;
		for (int32 Cell = 0; Cell < N; ++Cell)
		{
			if (Sim.GetAltitudes()[Cell] > 0.f && Far(Cell, Valley) && (Coast == INDEX_NONE || Sim.GetHumidities()[Cell] > Sim.GetHumidities()[Coast])) { Coast = Cell; }
		}
		const FEvoWeatherSettings& WeatherSettings = Sim.GetConfig()->Fields.Weather;
		const float Moisture = Coast == INDEX_NONE ? 0.f : FMath::SmoothStep(WeatherSettings.DryAir, FMath::Min(1.f, WeatherSettings.DryAir + 0.5f), Sim.GetHumidities()[Coast]);
		const float Drizzle = (WeatherSettings.TendencyDrizzle * Moisture - WeatherSettings.RainThreshold) / (1.f - WeatherSettings.RainThreshold);
		Check(Coast != INDEX_NONE && Drizzle > 0.f, FString::Printf(TEXT("no land humid enough for a drizzle (moisture %.2f)"), Moisture));
		if (Coast == INDEX_NONE || Drizzle <= 0.f) { return false; }
		UEvoPowerDefinition* WeatherTool = R.Tool(Tools[2]);
		auto* Weather = WeatherTool->FindAction<UEvoAction_SetWeather>();
		Weather->ChangeSetting(R.Powers, 0, 1.f);
		R.Stroke(Tools[2], { Coast }, 6);
		const FEvoWorldFields& W = Sim.GetWorldFields();
		const float WetDrizzle = (Sim.GetWeatherSetting(Coast) * WeatherSettings.TendencyDrizzle * Moisture - WeatherSettings.RainThreshold) / (1.f - WeatherSettings.RainThreshold);
		Check(Sim.GetWeatherSetting(Coast) > 0.95f && W.Rain[Coast] >= WetDrizzle - 1e-4f, FString::Printf(TEXT("wet coast: tendency %.2f, rain %.3f (drizzle %.3f)"), Sim.GetWeatherSetting(Coast), W.Rain[Coast], WetDrizzle));
		const float WetRain = W.Rain[Coast], WetFog = W.Fog[Coast];
		Weather->ChangeSetting(R.Powers, 0, -1.f);
		R.Stroke(Tools[2], { Coast }, 8);
		Check(Sim.GetWeatherSetting(Coast) < -0.95f && W.Rain[Coast] == 0.f, FString::Printf(TEXT("clear skies: tendency %.2f, rain %.2f"), Sim.GetWeatherSetting(Coast), W.Rain[Coast]));
		UE_LOG(LogEvolution, Display, TEXT("  weather: wet rain %.2f fog %.2f, clear rain %.2f fog %.2f"), WetRain, WetFog, W.Rain[Coast], W.Fog[Coast]);

		// ---- Ground: sand painted on soil, then given back to nature.
		const TArray<FEvoSubstrateKind>& Kinds = Sim.GetConfig()->Fields.Substrate.Kinds;
		const int32 Sand = Sim.FindSubstrateKind(TEXT("Sand"));
		const int32 Soil = W.Substrate.Num() - 1;
		int32 Field = INDEX_NONE;
		for (int32 Cell = 0; Cell < N && Field == INDEX_NONE; ++Cell)
		{
			if (Sim.GetAltitudes()[Cell] > 0.f && W.Substrate[Soil][Cell] > 0.7f && Far(Cell, Valley) && Far(Cell, Coast)) { Field = Cell; }
		}
		Check(Sand != INDEX_NONE && Field != INDEX_NONE, TEXT("no sand kind or no field of soil"));
		if (Sand == INDEX_NONE || Field == INDEX_NONE) { return false; }
		const float NaturalSand = W.Substrate[Sand][Field];
		UEvoPowerDefinition* GroundTool = R.Tool(Tools[3]);
		auto* Ground = GroundTool->FindAction<UEvoAction_PaintGround>();
		Ground->ChangeSetting(R.Powers, 0, static_cast<float>(Sand));
		Ground->ChangeSetting(R.Powers, 1, 0.8f);
		UE_LOG(LogEvolution, Display, TEXT("  ground: %s"), *R.Powers->DescribeStakesText(R.Powers->DescribeStakes(GroundTool, Field)).ToString().Replace(TEXT("\n"), TEXT(" | ")));
		R.Stroke(Tools[3], { Field }, 8);
		const float Walk = FMath::Lerp(1.f, Kinds[Sand].WalkSpeed, Sim.GetConfig()->Fields.Substrate.EffectScale);
		Check(W.Substrate[Sand][Field] > 0.78f && W.MainSubstrate[Field] == Sand && Sim.GetWalkSpeed(Field) < 1.f - 0.6f * (1.f - Walk),
			FString::Printf(TEXT("painted sand %.2f (main %d), walk x%.3f"), W.Substrate[Sand][Field], W.MainSubstrate[Field], Sim.GetWalkSpeed(Field)));
		Ground->ChangeSetting(R.Powers, 0, static_cast<float>(FMath::Min(Kinds.Num(), FEvoWorldFields::MaxSubstrates)));
		R.Stroke(Tools[3], { Field }, 10);
		Check(Sim.GetGroundPaint(Sand, Field) == 0.f && FMath::IsNearlyEqual(W.Substrate[Sand][Field], NaturalSand, 1e-4f),
			FString::Printf(TEXT("given back to nature: paint %.3f, sand %.3f (rules %.3f)"), Sim.GetGroundPaint(Sand, Field), W.Substrate[Sand][Field], NaturalSand));

		// ---- Emissions: heat felt at once by the bodies, a rumble covering the place, a lure carried by the wind.
		const int32 Warm = Field;
		FEvoSimulationLab(Sim).RefreshHeat();
		const float Felt0 = W.FeltTemperature[Warm];
		const float Ambient0 = W.NoiseAmbient[Warm];
		R.Powers->ResetBrush();
		Check(R.Powers->ExecutePower(R.Tool(Tools[6]), Warm, Error), FString::Printf(TEXT("heat source refused: %s"), *Error.ToString()));
		FEvoSimulationLab(Sim).RefreshHeat();
		Check(FMath::IsNearlyEqual(W.FeltTemperature[Warm] - Felt0, 12.f, 0.01f), FString::Printf(TEXT("the heat source adds %.2f deg felt instead of 12"), W.FeltTemperature[Warm] - Felt0));
		Check(R.Powers->ExecutePower(R.Tool(Tools[4]), Warm, Error), FString::Printf(TEXT("rumble refused: %s"), *Error.ToString()));
		Check(FMath::IsNearlyEqual(W.NoiseAmbient[Warm] - Ambient0, 3.f, 0.01f), FString::Printf(TEXT("the rumble adds %.2f to the ambient noise instead of 3"), W.NoiseAmbient[Warm] - Ambient0));
		const int32 Prey = Sim.GetConfig()->Fields.Scent.Channels.IndexOfByPredicate([](const FEvoScentChannel& C) { return C.Id == TEXT("Prey"); });
		const float Scent0 = Prey != INDEX_NONE ? W.Scent[Prey][Coast] : 0.f;
		Check(R.Powers->ExecutePower(R.Tool(Tools[5]), Coast, Error), FString::Printf(TEXT("lure refused: %s"), *Error.ToString()));
		Sim.RunFor(4.f);
		Check(Prey != INDEX_NONE && W.Scent[Prey][Coast] > Scent0 + 10.f, FString::Printf(TEXT("the lure laid %.1f of scent"), Prey != INDEX_NONE ? W.Scent[Prey][Coast] - Scent0 : 0.f));
		Check(Sim.GetChronicle().Interventions.Num() >= Gestures0 + 7, FString::Printf(TEXT("%d gestures in the chronicle for 7 levers"), Sim.GetChronicle().Interventions.Num() - Gestures0));

		// ---- Saved in the middle (a source still burning): the levers come back, and 30 s later the world is the one of a game
		// never interrupted (the noise and heat of the bodies are laid again at the first step, as in TestFields).
		UEvoSaveSubsystem* Saves = R.World->GetGameInstance()->GetSubsystem<UEvoSaveSubsystem>();
		const float ValleySetting = Sim.GetWindSetting(Valley);
		Check(Saves->SaveWorldToSlot(R.World, TEXT("EvoEditTest")), TEXT("save"));
		Sim.RunFor(30.f);
		const uint32 Sum = Sim.ComputeStateChecksum(), Fields = Sim.ComputeFieldChecksum();
		Check(Saves->LoadWorldFromSlot(R.World, TEXT("EvoEditTest")), TEXT("load"));
		UEvoSimulationSubsystem::Get(&Sim)->SetTimeSpeed(EEvoTimeSpeed::Paused);
		Check(Sim.GetSeasonTilt() == 35.f && Sim.GetDaySeconds() == 180.f && Sim.GetWindSetting(Valley) == ValleySetting && Sim.GetZoneHeat(Warm) == 12.f, TEXT("a lever did not come back"));
		Sim.RunFor(30.f);
		Check(Sim.ComputeStateChecksum() == Sum && Sim.ComputeFieldChecksum() == Fields, FString::Printf(TEXT("a game reloaded in the middle ends differently (%08x %08x, %08x %08x)"), Sum, Fields, Sim.ComputeStateChecksum(), Sim.ComputeFieldChecksum()));
		Sim.RunFor(120.f);
		Check(Sim.GetZoneHeat(Warm) == 0.f && Sim.GetZoneNoise(Warm) == 0.f, TEXT("the emissions outlasted their time"));

		// ---- Model of planet: the lasting levers go with it, never the weather of the moment; a neutral model prints as before.
		FEvoPlanetModel Model;
		Sim.CapturePlanet(Model);
		Check(Model.SeasonTilt == 35.f && Model.DaySeconds == 180.f && Model.YearSeconds == 900.f && Model.Levers.ContainsByPredicate([](const FEvoModelLayer& L) { return L.Id == TEXT("Wind"); })
			&& Model.Levers.ContainsByPredicate([](const FEvoModelLayer& L) { return L.Id == TEXT("Weather"); }), TEXT("the model lost a lever"));
		FEvoPlanetModel Neutral = Model;
		Neutral.SeasonTilt = -1.f;
		Neutral.DaySeconds = Neutral.YearSeconds = 0.f;
		Neutral.Levers.Reset();
		uint32 Old = FCrc::MemCrc32(Neutral.Altitude.GetData(), Neutral.Altitude.Num() * sizeof(float));
		Old = FCrc::MemCrc32(Neutral.TemperatureOffset.GetData(), Neutral.TemperatureOffset.Num() * sizeof(float), Old);
		Old = FMath::Max(1u, FCrc::MemCrc32(Neutral.HumiditySetting.GetData(), Neutral.HumiditySetting.Num() * sizeof(float), Old));
		Check(Neutral.Print() == Old && Model.Print() != Old, TEXT("prints of the models"));
		UEvoLevelDefinition* Level = Sim.GetLevel();
		FEvoGameSetup Setup;
		Setup.Seed = 1000;
		Sim.StartGame(Level, Setup, &Model);
		R.Powers->InitializeForLevel(Level);
		UEvoSimulationSubsystem::Get(&Sim)->SetTimeSpeed(EEvoTimeSpeed::Paused);
		Check(Sim.GetSeasonTilt() == 35.f && Sim.GetYearSeconds() == 900.f && Sim.GetWindSetting(Valley) == ValleySetting && Sim.GetSkyLevers().DayShift == 0.0
			&& Sim.GetExperimentZones().IsEmpty() && Sim.GetWeatherSetting(Coast) < -0.95f, TEXT("a game started from the model lost a lever or kept the weather of the moment"));

		// ---- The long winter: no heat source where no tool may warm the planet.
		const UEvoLevelDefinition* Winter = LoadObject<UEvoLevelDefinition>(nullptr, TEXT("/Game/Data/Levels/DA_Challenge_Glaciation.DA_Challenge_Glaciation"));
		auto Holds = [Winter](const TCHAR* Asset) { return Winter && Winter->Palette.ContainsByPredicate([Asset](const UEvoPowerDefinition* P) { return P && P->GetName() == Asset; }); };
		Check(Winter && !Holds(TEXT("DA_Tool_Heat")) && Holds(TEXT("DA_Tool_Wind")) && Holds(TEXT("DA_Tool_Sky")), TEXT("palette of the long winter"));

		// ---- Research: each lever waits for its planetary node (a discovery, or two objectives).
		const int32 Previous = EvoCVars::FreeEvolution.GetValueOnGameThread();
		EvoCVars::FreeEvolution->Set(0, ECVF_SetByConsole);
		Sim.StartNewGame(Level, 1000);
		R.Powers->InitializeForLevel(Level);
		UEvoSimulationSubsystem::Get(&Sim)->SetTimeSpeed(EEvoTimeSpeed::Paused);
		EvoCVars::FreeEvolution->Set(Previous, ECVF_SetByConsole);
		int32 Locked = 0;
		for (const TCHAR* Asset : Tools) { Locked += R.Tool(Asset) && R.Powers->IsToolLocked(R.Tool(Asset)); }
		Check(Locked == UE_ARRAY_COUNT(Tools), FString::Printf(TEXT("%d levers locked of %d at the start of a game with the tree"), Locked, static_cast<int32>(UE_ARRAY_COUNT(Tools))));
		FEvoEvent Mountains;
		Mountains.Type = EEvoEventType::Colonization;
		Mountains.Category = EEvoEventCategory::Ecological;
		Mountains.Context.Biome = static_cast<int32>(EEvoBiome::Mountain);
		Mountains.Context.LivingSpecies = 1;
		Sim.RecordEvent(Mountains);
		Sim.RunFor(1.f);
		Check(!R.Powers->IsToolLocked(R.Tool(Tools[2])) && R.Powers->IsToolLocked(R.Tool(Tools[1])), TEXT("mountains settled: the weather opens, the winds wait"));
		Sim.CompleteResearchObjective();
		Sim.CompleteResearchObjective();
		Sim.RunFor(1.f);
		Locked = 0;
		for (const TCHAR* Asset : Tools) { Locked += R.Tool(Asset) && R.Powers->IsToolLocked(R.Tool(Asset)); }
		Check(Locked == 0, FString::Printf(TEXT("%d levers still locked after two objectives"), Locked));
		return Check.bOK;
	}

	static FAutoConsoleCommandWithWorldAndArgs Command(TEXT("evo.TestEdition"), TEXT("evo.TestEdition strait|brush|sea|climate|palette|living|front|replay|levers (test worlds only: each step restarts the level)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			FRig R;
			R.World = World;
			R.Sim = UEvoSimulation::Get(World);
			R.Powers = UEvoPowerSubsystem::Get(World);
			R.Player = World ? Cast<AEvoPlayerController>(World->GetFirstPlayerController()) : nullptr;
			const FString Step = Args.IsEmpty() ? TEXT("strait") : Args[0];
			bool bPassed = false;
			if (R.Sim && R.Powers && R.Player && R.Sim->GetLevel())
			{
				UEvoLevelDefinition* Level = R.Sim->GetLevel();
				R.Sim->StartNewGame(Level, 1000);
				R.Powers->InitializeForLevel(Level);
				UEvoSimulationSubsystem::Get(R.Sim)->SetTimeSpeed(EEvoTimeSpeed::Paused);
				bPassed = Step == TEXT("strait") ? Strait(R) : Step == TEXT("brush") ? Brushes(R) : Step == TEXT("sea") ? Sea(R) : Step == TEXT("climate") ? Climate(R)
					: Step == TEXT("palette") ? Palette(R) : Step == TEXT("living") ? Living(R) : Step == TEXT("front") ? Front(R) : Step == TEXT("levers") ? Levers(R) : Step == TEXT("replay") && Replay(R);
				R.Player->ClearPower();
			}
			UE_LOG(LogEvolution, Display, TEXT("evo.TestEdition %s: %s"), *Step, bPassed ? TEXT("PASSED") : TEXT("FAILED"));
		}));
}
#endif
