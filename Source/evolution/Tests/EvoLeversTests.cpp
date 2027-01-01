// Evolution — the levers of the world: sky and seasons, wind, weather, ground, heat, noise and scents, as the player sets them.

#include "Tests/EvoTestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Powers/EvoPowerAction.h"
#include "Powers/EvoPowerDefinition.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Save/EvoSaveGame.h"
#include "Save/EvoSaveSubsystem.h"
#include "Simulation/EvoHexGrid.h"
#include "Simulation/EvoLevelDefinition.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoSimulationLab.h"
#include "Simulation/EvoWorldFields.h"
#include "Tests/EvoTestCompare.h"
#include "Engine/World.h"

BEGIN_DEFINE_SPEC(FEvoLeversSpec, "Evolution.Gameplay.Leviers", EvoTest::Quick)
	static constexpr const TCHAR* Sky = TEXT("DA_Tool_Sky");
	static constexpr const TCHAR* Wind = TEXT("DA_Tool_Wind");
	static constexpr const TCHAR* Weather = TEXT("DA_Tool_Weather");
	static constexpr const TCHAR* Ground = TEXT("DA_Tool_Ground");
	static constexpr const TCHAR* Noise = TEXT("DA_Tool_Noise");
	static constexpr const TCHAR* Scent = TEXT("DA_Tool_Scent");
	static constexpr const TCHAR* Heat = TEXT("DA_Tool_Heat");

	TUniquePtr<FEvoTestProfile> Profile;
	TUniquePtr<FEvoTestGame> Game;

	UEvoSimulation& Sim() const { return Game->Simulation(); }
	UEvoPowerSubsystem& Powers() const { return Game->Powers(); }
	const FEvoWorldFields& Fields() const { return Sim().GetWorldFields(); }

	/** Setting number Index of a tool, as its slider gives it. */
	template <typename T> void Set(const TCHAR* Tool, int32 Index, float Value)
	{
		UEvoPowerDefinition* Power = Game->FindTool(Tool);
		T* Action = Power ? Power->FindAction<T>() : nullptr;
		if (TestNotNull(FString::Printf(TEXT("L'outil %s et son réglage"), Tool), Action)) { Action->ChangeSetting(&Powers(), Index, Value); }
	}
	bool Stroke(const TCHAR* Tool, int32 Cell, int32 Passes = 1)
	{
		bool bDone = true;
		FText Why;
		Powers().BeginStroke();
		for (int32 Pass = 0; Pass < Passes; ++Pass) { bDone &= Powers().ExecutePower(Game->FindTool(Tool), Cell, Why); }
		Powers().EndStroke();
		return TestTrue(FString::Printf(TEXT("Le geste de %s est accepté : %s"), Tool, *Why.ToString()), bDone);
	}
	int32 FindCell(TFunctionRef<bool(int32)> Wanted)
	{
		int32 Cell = 0;
		while (Cell < Sim().GetNumCells() && !Wanted(Cell)) { ++Cell; }
		return TestTrue(TEXT("La planète a un lieu pour cet essai"), Cell < Sim().GetNumCells()) ? Cell : INDEX_NONE;
	}
	int32 FindValley() { return FindCell([this](int32 Cell) { return Sim().GetAltitudes()[Cell] > 0.03f && Sim().GetAltitudes()[Cell] < 0.25f && FMath::Abs(Sim().GetGrid().GetLatitude(Cell)) < 50.f && Sim().GetWind(Cell).Size() > 0.12f; }); }
	/** The most humid land. */
	int32 FindCoast() const
	{
		int32 Best = INDEX_NONE;
		for (int32 Cell = 0; Cell < Sim().GetNumCells(); ++Cell) { if (Sim().GetAltitudes()[Cell] > 0.f && (Best == INDEX_NONE || Sim().GetHumidities()[Cell] > Sim().GetHumidities()[Best])) { Best = Cell; } }
		return Best;
	}
	void Shelter(int32 Valley)
	{
		FEvoBrush Brush;
		Brush.Radius = 2.f;
		Powers().SetBrush(Brush);
		Set<UEvoAction_SetWind>(Wind, 0, 0.f);
		Stroke(Wind, Valley, 6);
	}
	void SetSky(float Tilt, float DayMinutes, float YearMinutes)
	{
		Set<UEvoAction_SetSky>(Sky, 0, Tilt);
		Set<UEvoAction_SetSky>(Sky, 1, DayMinutes);
		Set<UEvoAction_SetSky>(Sky, 2, YearMinutes);
		Stroke(Sky, 0);
	}
	int32 CountLocked() const { int32 Out = 0; for (const TCHAR* Tool : { Sky, Wind, Weather, Ground, Noise, Scent, Heat }) { Out += Powers().IsToolLocked(Game->FindTool(Tool)); } return Out; }
END_DEFINE_SPEC(FEvoLeversSpec)

void FEvoLeversSpec::Define()
{
	BeforeEach([this]()
	{
		Profile = MakeUnique<FEvoTestProfile>();
		Game = MakeUnique<FEvoTestGame>();
		Game->StartFree(1000);
		Powers().AddEnergy(100.f);
		Sim().RunFor(37.f);
	});

	It(TEXT("Changer le ciel ne fait sauter ni le soleil ni la saison, puis le jour a sa nouvelle durée"), [this]()
	{
		const float Sun = Sim().GetSunAngle(), Year = Sim().GetCalendar().GetYearPhase(Sim().GetStepCount());
		SetSky(35.f, 3.f, 15.f);
		TestTrue(TEXT("Inclinaison, jour et année sont ceux choisis"), Sim().GetCalendar().GetTilt() == 35.f && Sim().GetCalendar().GetDaySeconds() == 180.f && Sim().GetCalendar().GetYearSeconds() == 900.f);
		const float Now = Sim().GetSunAngle(), Phase = Sim().GetCalendar().GetYearPhase(Sim().GetStepCount());
		TestNearlyEqual(TEXT("Saut du soleil, en degrés"), FMath::FindDeltaAngleDegrees(Sun, Now), 0.f, 0.05f);
		TestNearlyEqual(TEXT("Moment de l'année"), Phase, Year, 1e-4f);
		TestNearlyEqual(TEXT("Hauteur du soleil"), Sim().GetSunDeclination(), Sim().GetConfig()->Fields.Calendar.BaseDeclination + 35.f * FMath::Sin(2.f * UE_PI * Phase), 1e-3f);
		Sim().RunFor(90.f);
		TestNearlyEqual(TEXT("Tour du soleil en la moitié d'un jour, en degrés"), FMath::Fmod(Sim().GetSunAngle() - Now + 720.f, 360.f), 180.f, 1.f);
	});

	It(TEXT("Une vallée abritée n'a plus de vent, et rien ne change hors de la zone annoncée"), [this]()
	{
		const int32 Valley = FindValley();
		if (Valley == INDEX_NONE) { return; }
		FEvoBrush Brush;
		Brush.Radius = 2.f;
		Powers().SetBrush(Brush);
		const TArray<int32> Announced = Powers().DescribeStakes(Game->FindTool(Wind), Valley).Cells;
		const float Before = Sim().GetWind(Valley).Size();
		Shelter(Valley);
		TestLessThan(TEXT("Part du vent laissée"), Sim().GetCellLevers().GetWind(Valley), 0.05f, 0.f);
		TestLessEqual(TEXT("Vent dans la vallée"), Sim().GetWind(Valley).Size(), Before * Sim().GetCellLevers().GetWind(Valley) + 1e-4f, 0.f);
		int32 Outside = 0;
		for (int32 Cell = 0; Cell < Sim().GetNumCells(); ++Cell)
		{
			Outside += Sim().GetCellLevers().GetWind(Cell) != 1.f && !Announced.Contains(Cell);
		}
		TestEqual(TEXT("Cases abritées sans être annoncées"), Outside, 0);
	});

	It(TEXT("Un temps humide fait pleuvoir une côte, un ciel dégagé arrête la pluie"), [this]()
	{
		const FEvoWeatherSettings& S = Sim().GetConfig()->Fields.Weather;
		const int32 Coast = FindCoast();
		const float Moisture = FMath::SmoothStep(S.DryAir, FMath::Min(1.f, S.DryAir + 0.5f), Sim().GetHumidities()[Coast]);
		Set<UEvoAction_SetWeather>(Weather, 0, 1.f);
		Stroke(Weather, Coast, 6);
		const float Drizzle = (Sim().GetCellLevers().GetWeather(Coast) * S.TendencyDrizzle * Moisture - S.RainThreshold) / (1.f - S.RainThreshold);
		TestGreaterThan(TEXT("Tendance humide installée"), Sim().GetCellLevers().GetWeather(Coast), 0.95f, 0.f);
		TestGreaterThan(TEXT("Bruine attendue sur la terre la plus humide"), Drizzle, 0.f, 0.f);
		TestGreaterEqual(TEXT("Pluie, contre cette bruine"), Fields().Rain[Coast], Drizzle, 1e-4f);
		Set<UEvoAction_SetWeather>(Weather, 0, -1.f);
		Stroke(Weather, Coast, 8);
		TestLessThan(TEXT("Tendance sèche installée"), Sim().GetCellLevers().GetWeather(Coast), -0.95f, 0.f);
		TestEqual(TEXT("Pluie sous un ciel dégagé"), Fields().Rain[Coast], 0.f);
	});

	It(TEXT("Du sable peint ralentit la marche, puis la terre rendue à la nature redevient ce qu'elle était"), [this]()
	{
		const FEvoSubstrateSettings& S = Sim().GetConfig()->Fields.Substrate;
		const int32 Sand = Sim().FindSubstrateKind(TEXT("Sand")), Soil = Fields().Substrate.Num() - 1;
		const int32 Field = FindCell([this, Soil](int32 Cell) { return Sim().GetAltitudes()[Cell] > 0.f && Fields().Substrate[Soil][Cell] > 0.7f; });
		if (!TestNotEqual(TEXT("Rang du sable"), Sand, int32(INDEX_NONE)) || Field == INDEX_NONE) { return; }
		const float Natural = Fields().Substrate[Sand][Field];
		Set<UEvoAction_PaintGround>(Ground, 0, float(Sand));
		Set<UEvoAction_PaintGround>(Ground, 1, 0.8f);
		Stroke(Ground, Field, 8);
		TestGreaterThan(TEXT("Part de sable"), Fields().Substrate[Sand][Field], 0.78f, 0.f);
		TestEqual(TEXT("Sol principal"), int32(Fields().MainSubstrate[Field]), Sand);
		TestLessThan(TEXT("Vitesse de la marche"), Sim().GetWalkSpeed(Field), 1.f - 0.6f * (1.f - FMath::Lerp(1.f, S.Kinds[Sand].WalkSpeed, S.EffectScale)), 0.f);
		// The setting after the last ground: nature.
		Set<UEvoAction_PaintGround>(Ground, 0, float(FMath::Min(S.Kinds.Num(), int32(FEvoWorldFields::MaxSubstrates))));
		Stroke(Ground, Field, 10);
		TestEqual(TEXT("Sable peint qui reste"), Sim().GetCellLevers().GetGround(Sand, Field), 0.f);
		TestNearlyEqual(TEXT("Sable naturel"), Fields().Substrate[Sand][Field], Natural, 1e-4f);
	});

	It(TEXT("Une source chauffe aussitôt, un grondement couvre les bruits, un leurre sent, et tout s'arrête à son heure"), [this]()
	{
		const int32 Place = FindCell([this](int32 Cell) { return Sim().GetAltitudes()[Cell] > 0.f; }), Coast = FindCoast();
		if (Place == INDEX_NONE) { return; }
		FEvoSimulationLab(Sim()).RefreshHeat();
		const float Felt = Fields().FeltTemperature[Place], Ambient = Fields().NoiseAmbient[Place];
		Stroke(Heat, Place);
		FEvoSimulationLab(Sim()).RefreshHeat();
		TestNearlyEqual(TEXT("Degrés ressentis de plus"), Fields().FeltTemperature[Place] - Felt, 12.f, 0.01f);
		Stroke(Noise, Place);
		TestNearlyEqual(TEXT("Bruit de fond de plus"), Fields().NoiseAmbient[Place] - Ambient, 3.f, 0.01f);
		const int32 Prey = Sim().GetConfig()->Fields.Scent.Channels.IndexOfByPredicate([](const FEvoScentChannel& C) { return C.Id == TEXT("Prey"); });
		const float Smell = Fields().Scent[Prey][Coast];
		Stroke(Scent, Coast);
		Sim().RunFor(4.f);
		TestGreaterThan(TEXT("Odeur de proie quatre secondes plus tard"), Fields().Scent[Prey][Coast], Smell + 10.f);
		Sim().RunFor(150.f);
		TestTrue(TEXT("La chaleur et le bruit ont cessé"), Sim().GetZoneLayers().GetHeat(Place) == 0.f && Sim().GetZoneLayers().GetNoise(Place) == 0.f);
	});

	It(TEXT("Une partie reprise au milieu des réglages finit comme si elle n'avait pas été quittée"), [this]()
	{
		const int32 Valley = FindValley();
		if (Valley == INDEX_NONE) { return; }
		SetSky(35.f, 3.f, 15.f);
		Shelter(Valley);
		Stroke(Heat, Valley);
		const float Left = Sim().GetCellLevers().GetWind(Valley);
		const int32 Gestures = Sim().GetChronicle().Interventions.Num();
		TestGreaterEqual(TEXT("Gestes dans la chronique"), Gestures, 3);
		const TStrongObjectPtr<UEvoSaveGame> Kept(EvoTest::WriteAndRead(*Game));
		Sim().RunFor(30.f);
		const uint32 State = Sim().ComputeStateChecksum(), Field = Sim().ComputeFieldChecksum();
		if (!TestTrue(TEXT("La partie est reprise"), Kept && Game->Saves().Restore(Game->GetWorld(), *Kept))) { return; }
		TestTrue(TEXT("Chaque réglage est revenu"), Sim().GetCalendar().GetTilt() == 35.f && Sim().GetCalendar().GetDaySeconds() == 180.f && Sim().GetCellLevers().GetWind(Valley) == Left && Sim().GetZoneLayers().GetHeat(Valley) == 12.f);
		Sim().RunFor(30.f);
		TestEqual(TEXT("Le vivant trente secondes plus tard"), Sim().ComputeStateChecksum(), State);
		TestEqual(TEXT("Les champs trente secondes plus tard"), Sim().ComputeFieldChecksum(), Field);
	});

	It(TEXT("Un modèle de planète emporte les réglages durables, jamais la météo du moment"), [this]()
	{
		const int32 Valley = FindValley(), Coast = FindCoast();
		if (Valley == INDEX_NONE) { return; }
		SetSky(35.f, 3.f, 15.f);
		Shelter(Valley);
		Set<UEvoAction_SetWeather>(Weather, 0, -1.f);
		Stroke(Weather, Coast, 8);
		Stroke(Heat, Valley);
		const float Left = Sim().GetCellLevers().GetWind(Valley);
		FEvoPlanetModel Model;
		Sim().CapturePlanet(Model);
		auto Holds = [&Model](const TCHAR* Id) { return Model.Levers.ContainsByPredicate([Id](const FEvoModelLayer& L) { return L.Id == Id; }); };
		TestTrue(TEXT("Il garde le ciel, le vent et la tendance du temps"), Model.SeasonTilt == 35.f && Model.DaySeconds == 180.f && Model.YearSeconds == 900.f && Holds(TEXT("Wind")) && Holds(TEXT("Weather")));

		// Without levers nor uneven rain, a model has the print it had before they existed: the records made on it are found again.
		FEvoPlanetModel Plain = Model;
		Plain.SeasonTilt = -1.f;
		Plain.DaySeconds = Plain.YearSeconds = 0.f;
		Plain.Levers.Reset();
		Plain.Rainfall.Reset();
		uint32 Old = FCrc::MemCrc32(Plain.Altitude.GetData(), Plain.Altitude.Num() * sizeof(float));
		Old = FCrc::MemCrc32(Plain.TemperatureOffset.GetData(), Plain.TemperatureOffset.Num() * sizeof(float), Old);
		Old = FMath::Max(1u, FCrc::MemCrc32(Plain.HumiditySetting.GetData(), Plain.HumiditySetting.Num() * sizeof(float), Old));
		TestEqual(TEXT("Empreinte d'un modèle sans réglage"), Plain.Print(), Old);
		TestNotEqual(TEXT("Empreinte du modèle réglé"), Model.Print(), Old);

		FEvoGameSetup Setup;
		Setup.Seed = 1000;
		Setup.bFreeEvolution = true;
		Game->Start(EvoTest::FindLevel(EvoTest::Sandbox), Setup, &Model);
		TestTrue(TEXT("La partie qui en part a les réglages durables"), Sim().GetCalendar().GetTilt() == 35.f && Sim().GetCalendar().GetYearSeconds() == 900.f && Sim().GetCellLevers().GetWind(Valley) == Left && Sim().GetCellLevers().GetWeather(Coast) < -0.95f);
		TestTrue(TEXT("Elle n'a ni la source de chaleur ni l'année déjà passée"), Sim().GetExperimentZones().IsEmpty() && Sim().GetCalendar().GetLevers().YearShift == 0.);
	});

	It(TEXT("Avec l'arbre de recherche, chaque levier attend sa piste"), [this]()
	{
		TestEqual(TEXT("Leviers verrouillés en évolution libre"), CountLocked(), 0);
		Game->Start(EvoTest::Sandbox, 1000);
		TestEqual(TEXT("Leviers verrouillés au premier jour"), CountLocked(), 7);
		FEvoEvent Settled;
		Settled.Type = EEvoEventType::Colonization;
		Settled.Category = EEvoEventCategory::Ecological;
		Settled.Context.Biome = static_cast<int32>(EEvoBiome::Mountain);
		Settled.Context.LivingSpecies = 1;
		Sim().RecordEvent(Settled);
		Sim().RunFor(1.f);
		TestTrue(TEXT("La montagne habitée ouvre la météo, pas encore les vents"), !Powers().IsToolLocked(Game->FindTool(Weather)) && Powers().IsToolLocked(Game->FindTool(Wind)));
		Sim().CompleteResearchObjective();
		Sim().CompleteResearchObjective();
		Sim().RunFor(1.f);
		TestEqual(TEXT("Leviers verrouillés après deux objectifs"), CountLocked(), 0);
	});

	It(TEXT("Glaciation ne donne aucune source de chaleur, mais laisse le vent et le ciel"), [this]()
	{
		const UEvoLevelDefinition* Winter = EvoTest::FindLevel(EvoTest::Glaciation);
		auto Holds = [Winter](const TCHAR* Tool) { return Winter->Palette.ContainsByPredicate([Tool](const UEvoPowerDefinition* P) { return P && P->GetName() == Tool; }); };
		TestTrue(TEXT("La palette du défi"), !Holds(Heat) && Holds(Wind) && Holds(Sky));
	});

	AfterEach([this]()
	{
		Game.Reset();
		Profile.Reset();
	});
}

#endif
