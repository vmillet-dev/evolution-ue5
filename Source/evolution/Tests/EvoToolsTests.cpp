// Evolution — the tools of the player: what is announced is what happens, it can be undone, and the same gestures always make the same world.

#include "Tests/EvoTestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Ecology/EvoFoodResource.h"
#include "Powers/EvoPowerAction.h"
#include "Powers/EvoPowerDefinition.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Save/EvoPlanetSubsystem.h"
#include "Save/EvoSaveGame.h"
#include "Save/EvoSaveSubsystem.h"
#include "Simulation/EvoHexGrid.h"
#include "Simulation/EvoSimulation.h"
#include "Tests/EvoTestCompare.h"
#include "UI/EvoToolTrayWidget.h"

BEGIN_DEFINE_SPEC(FEvoToolsSpec, "Evolution.Gameplay.Outils", EvoTest::Quick)
	TUniquePtr<FEvoTestProfile> Profile;
	TUniquePtr<FEvoTestGame> Game;

	UEvoSimulation& Sim() const { return Game->Simulation(); }
	UEvoPowerSubsystem& Powers() const { return Game->Powers(); }
	int32 CellAt(float Latitude, float Longitude) const
	{
		const float Lat = FMath::DegreesToRadians(Latitude), Lon = FMath::DegreesToRadians(Longitude);
		return Sim().GetGrid().FindNearestCell(FVector3f(FMath::Cos(Lat) * FMath::Cos(Lon), FMath::Cos(Lat) * FMath::Sin(Lon), FMath::Sin(Lat)));
	}
	/** Every cell of the straight way between two places. */
	TArray<int32> WayBetween(int32 From, int32 To) const
	{
		TArray<int32> Out = { From };
		const FVector3f A = Sim().GetGrid().GetCellCenter(From), B = Sim().GetGrid().GetCellCenter(To);
		for (int32 Step = 1; Step <= 200; ++Step) { Out.AddUnique(Sim().GetGrid().FindNearestCell(FMath::Lerp(A, B, Step / 200.f).GetSafeNormal(), Out.Last())); }
		return Out;
	}
	void SetBrush(float Radius, float Strength, float Softness = 0.5f)
	{
		FEvoBrush Brush;
		Brush.Radius = Radius;
		Brush.Strength = Strength;
		Brush.Softness = Softness;
		Powers().SetBrush(Brush);
	}
	/** One gesture: the button held down over these cells, that many times. */
	bool Stroke(const TCHAR* Tool, const TArray<int32>& Cells, int32 Passes = 1)
	{
		UEvoPowerDefinition* Power = Game->FindTool(Tool);
		if (!TestNotNull(FString::Printf(TEXT("L'outil %s"), Tool), Power)) { return false; }
		bool bDone = true;
		FText Why;
		Powers().BeginStroke();
		for (int32 Pass = 0; Pass < Passes; ++Pass) { for (const int32 Cell : Cells) { bDone &= Powers().ExecutePower(Power, Cell, Why); } }
		Powers().EndStroke();
		return bDone;
	}
	/** The lands, their numbers and the sea follow the relief. */
	void TestFollowsRelief(const TCHAR* When)
	{
		const TArray<float>& Altitudes = Sim().GetAltitudes();
		int32 Wrong = 0;
		for (int32 Cell = 0; Cell < Altitudes.Num(); ++Cell)
		{
			const bool bLand = Altitudes[Cell] >= 0.f;
			Wrong += bLand != (Sim().GetLands().Of(Cell) != INDEX_NONE) || bLand == (Sim().GetBiomes()[Cell] == static_cast<uint8>(EEvoBiome::Ocean));
			if (bLand)
			{
				for (const int32 Near : Sim().GetGrid().GetNeighbors(Cell))
				{
					Wrong += Altitudes[Near] >= 0.f && Sim().GetLands().Of(Near) != Sim().GetLands().Of(Cell);
				}
			}
		}
		TestEqual(FString::Printf(TEXT("%s, cases dont la terre ou le milieu ne suit pas le relief"), When), Wrong, 0);
		TestEqual(FString::Printf(TEXT("%s, terres numérotées"), When), Sim().GetLands().Num(), Sim().FindLands(Altitudes).Num());
	}
	TSet<int32> FindDrowned(const TArray<float>& Before) const
	{
		TSet<int32> Out;
		for (int32 Cell = 0; Cell < Before.Num(); ++Cell) { if (Before[Cell] >= 0.f && Sim().GetAltitudes()[Cell] < 0.f) { Out.Add(Cell); } }
		return Out;
	}
END_DEFINE_SPEC(FEvoToolsSpec)

void FEvoToolsSpec::Define()
{
	BeforeEach([this]()
	{
		Profile = MakeUnique<FEvoTestProfile>();
		Game = MakeUnique<FEvoTestGame>();
		Game->StartFree(1000);
	});

	It(TEXT("Un détroit creusé d'un geste coupe une île en deux, se défait, se refait, et reste défaisable après une reprise"), [this]()
	{
		TArray<int32> Everywhere;
		for (int32 Cell = 0; Cell < Sim().GetNumCells(); ++Cell) { Everywhere.Add(Cell); }
		TArray<float> Deep;
		Deep.Init(-0.3f, Everywhere.Num());
		Sim().ApplyAltitudes(Everywhere, Deep);
		TestEqual(TEXT("Terres d'un océan"), Sim().GetLands().Num(), 0);

		const float Energy = Powers().GetEnergy();
		SetBrush(5.f, 2.f);
		Stroke(TEXT("DA_Power_Raise"), { CellAt(0.f, 0.f) }, 4);
		TestEqual(TEXT("Terres après avoir levé une île"), Sim().GetLands().Num(), 1);
		TestFollowsRelief(TEXT("Île"));
		const TArray<float> Island = Sim().GetAltitudes();
		const int32 Steps = Powers().GetUndoCount();
		SetBrush(0.f, 3.f);
		Stroke(TEXT("DA_Power_Water"), WayBetween(CellAt(45.f, 0.f), CellAt(-45.f, 0.f)), 6);
		const TArray<float> Cut = Sim().GetAltitudes();
		TestGreaterEqual(TEXT("Terres après le détroit"), Sim().GetLands().Num(), 2);
		TestEqual(TEXT("Gestes à défaire"), Powers().GetUndoCount(), Steps + 1);
		TestFollowsRelief(TEXT("Détroit"));

		TestTrue(TEXT("Défaire rend l'île entière"), Powers().UndoLastTerraform() && Sim().GetAltitudes() == Island && Sim().GetLands().Num() == 1);
		TestFollowsRelief(TEXT("Défait"));
		TestTrue(TEXT("Refaire rend le détroit"), Powers().RedoTerraform() && Sim().GetAltitudes() == Cut);
		TestFollowsRelief(TEXT("Refait"));
		TestNearlyEqual(TEXT("Énergie divine, l'édition étant libre"), Powers().GetEnergy(), Energy);

		const TStrongObjectPtr<UEvoSaveGame> Kept(EvoTest::WriteAndRead(*Game));
		if (!TestTrue(TEXT("La partie est reprise"), Kept && Game->Saves().Restore(Game->GetWorld(), *Kept))) { return; }
		TestTrue(TEXT("Le détroit est là"), Sim().GetAltitudes() == Cut);
		TestFollowsRelief(TEXT("Repris"));
		TestTrue(TEXT("Il se défait encore"), Powers().UndoLastTerraform() && Sim().GetAltitudes() == Island);
		TestTrue(TEXT("Et se refait"), Powers().RedoTerraform() && Sim().GetAltitudes() == Cut);
	});

	It(TEXT("L'aperçu d'un pinceau annonce exactement ce que le geste change, d'une case à une région"), [this]()
	{
		const int32 Cell = CellAt(10.f, 30.f);
		const TArray<float> Start = Sim().GetAltitudes();
		SetBrush(0.f, 1.f);
		const FEvoStakes One = Powers().DescribeStakes(Game->FindTool(TEXT("DA_Power_Raise")), Cell);
		TestTrue(TEXT("L'aperçu d'une case ne change pas le monde"), One.Cells.Num() == 1 && Sim().GetAltitudes() == Start);
		Stroke(TEXT("DA_Power_Raise"), { Cell });
		int32 Changed = 0;
		for (int32 I = 0; I < Start.Num(); ++I) { Changed += Start[I] != Sim().GetAltitudes()[I]; }
		TestEqual(TEXT("Cases changées"), Changed, 1);
		TestNearlyEqual(TEXT("Altitude, contre celle annoncée"), Sim().GetAltitudes()[Cell], One.CentreAfter);
		Powers().UndoLastTerraform();

		SetBrush(10.f, 3.f, 0.f);
		const FEvoStakes Wide = Powers().DescribeStakes(Game->FindTool(TEXT("DA_Power_Water")), Cell);
		Stroke(TEXT("DA_Power_Water"), { Cell });
		TestGreaterThan(TEXT("Cases d'une région"), Wide.Cells.Num(), 200);
		TestEqual(TEXT("Cases noyées, contre celles annoncées"), FindDrowned(Start).Num(), Wide.Submerged.Num());
		TestEqual(TEXT("Terres, contre celles annoncées"), Sim().GetLands().Num(), Wide.LandsAfter);
		TestTrue(TEXT("Défaire rend la région"), Powers().UndoLastTerraform() && Sim().GetAltitudes() == Start);
	});

	It(TEXT("Un plateau prend l'altitude choisie, et le lissage efface un pic"), [this]()
	{
		const int32 Cell = CellAt(10.f, 30.f), Far = CellAt(10.f, 50.f);
		SetBrush(3.f, 3.f);
		Powers().PickAltitude(Cell);
		Stroke(TEXT("DA_Tool_Flatten"), { Far }, 12);
		TestNearlyEqual(TEXT("Altitude du plateau, contre celle choisie"), Sim().GetAltitudes()[Far], Powers().GetPickedAltitude(), 0.013f);
		Powers().ClearPickedAltitude();

		auto Roughness = [&]() { float Sum = 0.f; for (const int32 Near : Sim().GetGrid().GetNeighbors(Cell)) { Sum += FMath::Abs(Sim().GetAltitudes()[Near] - Sim().GetAltitudes()[Cell]); } return Sum; };
		TArray<int32> Peak = { Cell };
		TArray<float> High = { 0.6f };
		Sim().ApplyAltitudes(Peak, High);
		const float Rough = Roughness();
		Stroke(TEXT("DA_Tool_Smooth"), { Cell }, 4);
		TestLessThan(TEXT("Rugosité après le lissage"), Roughness(), 0.35f * Rough);
		TestFollowsRelief(TEXT("Lissé"));
	});

	It(TEXT("La mer monte comme annoncé, chacun gagne un lieu où il peut vivre, et le monde gardé avant rend la vie perdue"), [this]()
	{
		const TArray<float> Start = Sim().GetAltitudes();
		const int32 Animals = Sim().GetTotalPopulation();
		TestTrue(TEXT("Le monde d'avant est gardé"), Game->Planets().KeepNow(Game->GetWorld(), EEvoMomentKind::BeforeChange));
		Powers().SetSeaTarget(0.12f);
		const FEvoStakes Stakes = Powers().DescribeStakes(Game->FindTool(TEXT("DA_Tool_SeaLevel")), 0);
		TestTrue(TEXT("L'aperçu noie des terres sans rien changer"), !Stakes.Submerged.IsEmpty() && Stakes.Emerged.IsEmpty() && Sim().GetAltitudes() == Start);
		TestTrue(TEXT("La mer monte"), Stroke(TEXT("DA_Tool_SeaLevel"), { 0 }));
		TestEqual(TEXT("Niveau de la mer"), Sim().GetSeaLevel(), 0.12f);
		TestEqual(TEXT("Cases noyées, contre celles annoncées"), FindDrowned(Start).Num(), Stakes.Submerged.Num());
		TestFollowsRelief(TEXT("Mer haute"));
		Sim().RunFor(5.f);
		int32 Lost = 0;
		for (const FEvoCreature& C : Sim().GetCreatures()) { Lost += C.State != EEvoCreatureState::Gliding && !Sim().CanOccupy(C, C.Cell, C.Layer); }
		TestEqual(TEXT("Animaux là où ils ne peuvent pas vivre cinq secondes plus tard"), Lost, 0);
		TestTrue(TEXT("Défaire rend les rivages"), Powers().UndoLastTerraform() && Sim().GetAltitudes() == Start && Sim().GetSeaLevel() == 0.f);
		TestTrue(TEXT("Refaire rend la mer haute"), Powers().RedoTerraform() && Sim().GetSeaLevel() == 0.12f);

		const FEvoPlanetEntry* Planet = Game->Planets().GetCurrent();
		const FEvoMomentCard* Before = Planet ? Planet->GetBefore() : nullptr;
		EEvoReadResult Read = EEvoReadResult::Missing;
		const UEvoSaveGame* Kept = Before ? Game->Planets().Open(Planet->Id, Before->Number, Read) : nullptr;
		if (!TestTrue(TEXT("Le monde d'avant se rouvre"), Kept && Game->Saves().Restore(Game->GetWorld(), *Kept))) { return; }
		TestTrue(TEXT("Il rend le relief"), Sim().GetAltitudes() == Start);
		TestEqual(TEXT("Il rend les animaux"), Sim().GetTotalPopulation(), Animals);
	});

	It(TEXT("Un climat réglé tient, une pluie s'efface de moitié en une minute et demie"), [this]()
	{
		int32 Cell = 0;
		while (Cell < Sim().GetNumCells() && !(Sim().GetAltitudes()[Cell] > 0.05f && Sim().GetAltitudes()[Cell] < 0.3f && FMath::Abs(Sim().GetGrid().GetLatitude(Cell)) < 25.f && Sim().GetLands().GetSizeAround(Cell) > 50))
		{
			++Cell;
		}
		UEvoPowerDefinition* Tool = Game->FindTool(TEXT("DA_Tool_Climate"));
		UEvoAction_SetClimate* Action = Tool ? Tool->FindAction<UEvoAction_SetClimate>() : nullptr;
		if (!TestTrue(TEXT("Une plaine chaude et l'outil de climat existent"), Cell < Sim().GetNumCells() && Action)) { return; }
		Action->Temperature = 5.f;
		Action->Humidity = 0.8f;
		SetBrush(3.f, 3.f);
		Stroke(TEXT("DA_Tool_Climate"), { Cell }, 14);
		TestNearlyEqual(TEXT("Température installée"), Sim().GetSettledTemperature(Cell), 5.f, 0.5f);
		Sim().RunFor(300.f);
		TestNearlyEqual(TEXT("Température cinq minutes plus tard"), Sim().GetTemperatures()[Cell], 5.f, 5.f);
		TestNearlyEqual(TEXT("Humidité installée"), Sim().GetSettledHumidity(Cell), 0.8f, 0.15f);
		Stroke(TEXT("DA_Power_Rain"), { Cell }, 2);
		const float Rain = Sim().GetCellSettings(Cell).Rain;
		TestGreaterThan(TEXT("Pluie versée"), Rain, 0.1f);
		Sim().RunFor(90.f);
		TestNearlyEqual(TEXT("Pluie quatre-vingt-dix secondes plus tard"), Sim().GetCellSettings(Cell).Rain, 0.5f * Rain, 0.1f * Rain);
	});

	It(TEXT("Une plantation ne prend que là où elle peut vivre, part de rien et pousse jusqu'à sa limite"), [this]()
	{
		static const TMap<FName, const TCHAR*> Tools = { { TEXT("Lichen"), TEXT("DA_Tool_Lichen") }, { TEXT("Mushrooms"), TEXT("DA_Tool_Mushrooms") }, { TEXT("Cacti"), TEXT("DA_Tool_Cacti") }, { TEXT("Thicket"), TEXT("DA_Tool_Thicket") },
			{ TEXT("HealingHerbs"), TEXT("DA_Tool_Herbs") }, { TEXT("Reef"), TEXT("DA_Tool_Reef") }, { TEXT("DwarfWillows"), TEXT("DA_Tool_Willows") } };
		TestGreaterThan(TEXT("Plantations du jeu"), Sim().GetPlantings().Num(), 0);
		for (const FEvoPlanting& P : Sim().GetPlantings())
		{
			const FString Name = P.Id.ToString();
			UEvoPowerDefinition* Tool = Tools.Contains(P.Id) ? Game->FindTool(Tools[P.Id]) : nullptr;
			if (!TestNotNull(Name + TEXT(" : son outil"), Tool)) { continue; }
			// A world of the first day for each: what the herd learns to eat meanwhile does not count.
			Game->StartFree(1000);
			int32 Best = 0, Worst = 0;
			for (int32 Cell = 0; Cell < Sim().GetNumCells(); ++Cell)
			{
				if (Sim().GetPlantingSuitability(P, Cell) > Sim().GetPlantingSuitability(P, Best)) { Best = Cell; }
				if (Sim().GetAltitudes()[Cell] < Sim().GetAltitudes()[Worst]) { Worst = Cell; }
			}
			TestGreaterThan(Name + TEXT(" : le meilleur endroit de la planète"), Sim().GetPlantingSuitability(P, Best), 0.3f);
			if (P.Food != INDEX_NONE) { TestTrue(Name + TEXT(" : rien n'en pousse ni ne s'en nourrit au premier jour"), Sim().GetFoodAmount(P.Food, Best) == 0.f && Sim().GetFoodPotential(P.Food, Best) == 0.f && !Sim().HasConsumer(P.Food)); }
			FText Why;
			Powers().ResetBrush();
			TestFalse(Name + TEXT(" : planté en pleine mer"), Powers().ExecutePower(Tool, Worst, Why));
			TestTrue(Name + TEXT(" : planté au bon endroit"), Powers().ExecutePower(Tool, Best, Why) && Powers().ExecutePower(Tool, Best, Why));
			TestGreaterThan(Name + TEXT(" : sol couvert"), Sim().GetPlantingCover(P.Id, Best), 0.1f);
			if (P.Food == INDEX_NONE) { continue; }
			const float Young = Sim().GetFoodAmount(P.Food, Best);
			TestLessThan(Name + TEXT(" : stock le jour même"), Young, 0.25f * Sim().GetFoodPotential(P.Food, Best));
			Sim().RunFor(120.f);
			TestGreaterThan(Name + TEXT(" : stock deux minutes plus tard"), Sim().GetFoodAmount(P.Food, Best), Young, 0.f);
			TestLessEqual(Name + TEXT(" : stock contre sa limite"), Sim().GetFoodAmount(P.Food, Best), 1.001f * Sim().GetFood(P.Food)->Capacity, 0.f);
		}
	});

	It(TEXT("Une glaciation avance puis recule, et laisse une terre plus riche"), [this]()
	{
		int32 Cell = 0;
		for (int32 I = 0; I < Sim().GetNumCells(); ++I)
		{
			if (Sim().GetLands().GetSizeAround(I) > Sim().GetLands().GetSizeAround(Cell))
			{
				Cell = I;
			}
		}
		Powers().AddEnergy(100.f);
		if (!TestTrue(TEXT("La glaciation commence"), Stroke(TEXT("DA_Power_Ice"), { Cell }) && !Sim().GetExperimentZones().IsEmpty())) { return; }
		auto Count = [this]() { return Sim().GetExperimentZones().IsEmpty() ? 0 : Sim().GetExperimentZones().Last().Cells.Num(); };
		const TSet<int32> First = Sim().GetExperimentZones().Last().Cells;
		Sim().RunFor(180.f);
		const int32 Peak = Count();
		Sim().RunFor(150.f);
		const int32 Late = Count();
		Sim().RunFor(40.f);
		TestGreaterThan(TEXT("Cases de glace trois minutes plus tard"), Peak, 2 * First.Num());
		TestLessThan(TEXT("Cases de glace vers la fin"), Late, Peak);
		TestEqual(TEXT("Cases de glace à la fin"), Count(), 0);
		float Soil = 0.f;
		for (const int32 One : First) { Soil += Sim().GetCellSettings(One).Soil / First.Num(); }
		TestGreaterThan(TEXT("Richesse laissée au sol"), Soil, 0.1f);
	});

	It(TEXT("La même graine et les mêmes gestes aux mêmes pas donnent le même monde"), [this]()
	{
		uint32 Ends[2] = {};
		for (uint32& End : Ends)
		{
			Game->StartFree(4242);
			Powers().ResetBrush();
			Sim().RunFor(30.f);
			Stroke(TEXT("DA_Power_Raise"), WayBetween(CellAt(5.f, 10.f), CellAt(5.f, 40.f)), 2);
			Sim().RunFor(30.f);
			Stroke(TEXT("DA_Power_Forest"), { CellAt(15.f, 60.f) });
			Stroke(TEXT("DA_Tool_Climate"), { CellAt(-15.f, 60.f) }, 2);
			Powers().UndoLastTerraform();
			Stroke(TEXT("DA_Tool_Enrich"), { CellAt(0.f, 90.f) });
			Powers().SetSeaTarget(0.05f);
			Stroke(TEXT("DA_Tool_SeaLevel"), { 0 });
			Sim().RunFor(240.f);
			End = Sim().ComputeStateChecksum();
		}
		TestEqual(TEXT("État du monde à la seconde partie"), Ends[1], Ends[0]);
	});

	It(TEXT("Un prodige se paie de son prix ; sans l'énergie, il est refusé et la planète ne change pas"), [this]()
	{
		// Only a challenge counts the energy.
		Game->Start(EvoTest::Glaciation);
		UEvoPowerDefinition* Rain = Game->FindTool(TEXT("DA_Power_Rain"));
		if (!TestNotNull(TEXT("La pluie est au joueur"), Rain) || !TestTrue(TEXT("Elle a un prix"), Powers().UsesDivineEnergy() && Powers().GetCost(Rain) > 0.f)) { return; }
		const int32 Cell = Game->GetCrowdedCell();
		FText Why;
		int32 Paid = 0;
		for (; Paid < 100 && Powers().GetEnergy() >= Powers().GetCost(Rain); ++Paid)
		{
			const float Before = Powers().GetEnergy();
			TestTrue(TEXT("La pluie tombe"), Powers().ExecutePower(Rain, Cell, Why));
			TestNearlyEqual(TEXT("Énergie dépensée, contre son prix"), Before - Powers().GetEnergy(), Powers().GetCost(Rain), 0.01f);
		}
		TestTrue(TEXT("Quelques pluies vident la réserve"), Paid > 0 && Paid < 100);
		const uint32 World = Sim().ComputeStateChecksum();
		const float Left = Powers().GetEnergy();
		TestFalse(TEXT("Une de plus est acceptée"), Powers().ExecutePower(Rain, Cell, Why));
		TestFalse(TEXT("Le refus ne dit pas pourquoi"), Why.IsEmpty());
		TestTrue(TEXT("Rien n'a été pris, rien n'a changé"), Powers().GetEnergy() == Left && Sim().ComputeStateChecksum() == World);
	});

	It(TEXT("Chaque outil a sa place dans une famille, avec ses deux touches"), [this]()
	{
		for (int32 I = 0; I < Powers().GetAvailablePowers().Num(); ++I) { TestEqual(Powers().GetAvailablePowers()[I]->GetName() + TEXT(", nombre de touches"), UEvoToolTrayWidget::GetKeys(Powers(), I).Num(), 2); }
	});

	AfterEach([this]()
	{
		Game.Reset();
		Profile.Reset();
	});
}

#endif
