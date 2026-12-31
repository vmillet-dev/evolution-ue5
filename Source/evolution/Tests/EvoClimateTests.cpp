// Evolution — what the cold does to a body, and what the estimates told to the player are worth.

#include "Tests/EvoTestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Genetics/EvoGenomeConfig.h"
#include "Simulation/EvoSpeciesArchetype.h"
#include "Simulation/EvoLevelDefinition.h"
#include "Simulation/EvoHexGrid.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationLab.h"

BEGIN_DEFINE_SPEC(FEvoClimateSpec, "Evolution.Environnement.Chaleur", EvoTest::Quick)
	TUniquePtr<FEvoTestProfile> Profile;
	TUniquePtr<FEvoTestGame> Game;

	/** The founders of the sandbox, as a birth would make them. */
	FEvoCreature MakeFounder() const
	{
		const FEvoSpeciesSpawn& First = EvoTest::FindLevel(EvoTest::Sandbox)->InitialSpecies[0];
		return Game->Simulation().MakeSample(First.Genome, FMath::Max(0, Game->Simulation().FindArchetype(First.Archetype)));
	}
	/** The ground where that body suffers most from the cold (none: INDEX_NONE). */
	int32 FindBitterCold(const FEvoCreature& Animal, float& OutDamage) const
	{
		const UEvoSimulation& Sim = Game->Simulation();
		int32 Out = INDEX_NONE;
		OutDamage = 0.f;
		for (int32 Cell = 0; Cell < Sim.GetGrid().Num(); ++Cell)
		{
			if (!Sim.CanOccupy(Animal, Cell, 0) || Sim.GetCellInfo(Cell).Temperature > 0.f) { continue; }
			const float Damage = Sim.EvaluatePerformance(Animal.Phenotype, Animal.Archetype, Cell).HealthDamage;
			if (Damage > OutDamage) { OutDamage = Damage; Out = Cell; }
		}
		return Out;
	}
	/** One animal is left on the planet: its Id. */
	int32 LeaveOne() const
	{
		UEvoSimulation& Sim = Game->Simulation();
		const int32 Id = Sim.GetCreatures()[0].Id;
		for (const FEvoCreature& C : TArray<FEvoCreature>(Sim.GetCreatures()))
		{
			if (C.Id != Id)
			{
				FEvoSimulationLab(Sim).Kill(C.Id);
			}
		}
		FEvoSimulationLab(Sim).StepCreatures(1);
		return Id;
	}
	/** A body that lives in that layer and finds something to eat there: the founders' if it does, another drawn at random otherwise. */
	FEvoGenome MakeDweller(uint8 Layer, FRandomStream& Draw, TArray<int32>& OutPlaces) const
	{
		const UEvoSimulation& Sim = Game->Simulation();
		const UEvoGenomeConfig& Genes = *Sim.GetGenomeConfig();
		const FEvoGenome Founder = MakeFounder().Genome;
		for (int32 Try = 0; Try < 400; ++Try)
		{
			FEvoGenome Body = Founder;
			for (int32 G = 0; G < Genes.NumGenes() && Try > 0; ++G)
			{
				Body.Genes[G] = Draw.FRandRange(Genes.Genes[G].MinValue, Genes.Genes[G].MaxValue);
			}
			for (int32 M = 0; M < Genes.NumModules() && Try > 0; ++M)
			{
				Body.SetModule(M, Draw.RandRange(Genes.Modules[M].MinLevel, Genes.Modules[M].MaxLevel));
			}
			const FEvoCreature Animal = Sim.MakeSample(Body, 0);
			OutPlaces.Reset();
			int32 Fed = 0;
			for (int32 Cell = 0; Cell < Sim.GetNumCells(); ++Cell)
			{
				if (Sim.CanOccupy(Animal, Cell, Layer))
				{
					OutPlaces.Add(Cell);
					Fed += Sim.EvaluatePerformance(Animal.Phenotype, Animal.Archetype, Cell, Layer).FoodIntake > 0.f;
				}
			}
			if (Fed >= 60)
			{
				return Body;
			}
		}
		OutPlaces.Reset();
		return Founder;
	}
END_DEFINE_SPEC(FEvoClimateSpec)

void FEvoClimateSpec::Define()
{
	BeforeEach([this]()
	{
		Profile = MakeUnique<FEvoTestProfile>();
		Game = MakeUnique<FEvoTestGame>();
		Game->Start();
	});

	It(TEXT("Une source de chaleur soulage aussitôt l'activité et la santé d'un animal gelé, même temps arrêté"), [this]()
	{
		UEvoSimulation& Sim = Game->Simulation();
		const FEvoCreature Animal = MakeFounder();
		float Before = 0.f;
		const int32 Cell = FindBitterCold(Animal, Before);
		if (!TestTrue(TEXT("Cette planète a un froid qui blesse les fondateurs"), Cell != INDEX_NONE)) { return; }
		const float Active = Sim.EvaluateThermal(Animal.Phenotype, Cell, 0).Activity;

		FEvoExperimentZone Source;
		Source.CenterCell = Cell;
		Source.RadiusCells = 2.f;
		Source.Duration = Source.Remaining = 60.f;
		Source.HeatEmission = 20.f;
		Sim.AddExperimentZone(Source);
		auto Expect = [&](const TCHAR* When)
		{
			const float Damage = Sim.EvaluatePerformance(Animal.Phenotype, Animal.Archetype, Cell).HealthDamage;
			TestTrue(FString::Printf(TEXT("%s, dégâts du froid réduits (%.4f, avant %.4f)"), When, Damage, Before), Damage < Before);
			TestTrue(FString::Printf(TEXT("%s, activité relevée"), When), Sim.EvaluateThermal(Animal.Phenotype, Cell, 0).Activity > Active);
		};
		Expect(TEXT("Temps arrêté"));
		Sim.RunFor(Sim.GetStepDuration());
		Expect(TEXT("Après un pas"));
		Sim.RunFor(2.f * Sim.GetStepDuration());
		Expect(TEXT("Après trois pas"));

		Sim.RunFor(62.f);
		TestTrue(TEXT("La source éteinte, le froid blesse de nouveau"), Sim.EvaluatePerformance(Animal.Phenotype, Animal.Archetype, Cell).HealthDamage > 0.f);
	});

	It(TEXT("Le bilan annoncé pour un animal seul est celui qu'il a jusqu'à sa prochaine décision : dans chaque milieu, au froid, et jusqu'à la dernière bouchée"), [this]()
	{
		UEvoSimulation& Sim = Game->Simulation();
		FEvoSimulationLab Lab(Sim);
		// The founders leave the way: one animal, moved from place to place.
		const int32 Id = LeaveOne();
		const float Dt = Sim.GetStepDuration();
		int32 Cold = 0, Last = 0;
		FRandomStream Draw(7);
		for (uint8 Layer = 0; Layer < EvoLayerCount; ++Layer)
		{
			const FString Where = StaticEnum<EEvoHabitatLayer>()->GetNameStringByValue(Layer);
			TArray<int32> Places;
			const FEvoGenome Body = MakeDweller(Layer, Draw, Places);
			int32 Tried = 0, Wrong = 0;
			for (int32 I = 0; I < Places.Num(); I += FMath::Max(1, Places.Num() / 90))
			{
				float First = 0.f;
				for (int32 Meal = 0; Meal < 8; ++Meal)
				{
					Lab.SetGenome(Id, Body);
					Lab.Place(Id, Places[I], Layer);
					Lab.SetEnergy(Id, 0.3f);
					const FEvoCreature* Animal = Sim.FindCreature(Id);
					const int32 Steps = FMath::RoundToInt32(Sim.GetArchetype(Animal->Archetype)->Tuning.ThinkInterval / Dt);
					Lab.Rest(Id, Steps * Dt);
					const float Had = Animal->Energy;
					const FEvoHabitatPerformance There = Sim.EvaluatePerformance(Animal->Phenotype, Animal->Archetype, Places[I], Layer);
					Lab.StepCreatures(Steps);
					Animal = Sim.FindCreature(Id);
					if (!Animal)
					{
						AddError(FString::Printf(TEXT("%s : l'animal est mort dans la case %d"), *Where, Places[I]));
						return;
					}
					const float Got = (Animal->Energy - Had) / (Steps * Dt);
					++Tried;
					Cold += Meal == 0 && Sim.GetCellInfo(Places[I]).Temperature < 0.f && There.HealthDamage > 0.f;
					First = Meal == 0 ? There.FoodIntake : First;
					Last += There.FoodIntake > 0.f && There.FoodIntake < 0.9f * First;
					if (!FMath::IsNearlyEqual(Got, There.EnergyBalance, 0.02f + 0.02f * FMath::Abs(There.EnergyBalance)) && ++Wrong <= 3)
					{
						AddError(FString::Printf(TEXT("%s, case %d, repas %d : bilan annoncé %.3f par seconde, obtenu %.3f"), *Where, Places[I], Meal + 1, There.EnergyBalance, Got));
					}
					if (There.FoodIntake <= 0.f)
					{
						break;
					}
				}
			}
			TestTrue(FString::Printf(TEXT("%s : assez de repas essayés (%d)"), *Where, Tried), Tried > 50);
			TestEqual(Where + TEXT(", repas où l'estimation se trompe"), Wrong, 0);
		}
		TestTrue(FString::Printf(TEXT("Assez de lieux où le froid blesse (%d)"), Cold), Cold > 5);
		TestTrue(FString::Printf(TEXT("Assez de repas qui finissent le stock (%d)"), Last), Last > 50);
	});

	It(TEXT("Un animal est jugé dans le milieu ouvert à son corps où il vivrait le mieux : l'eau pour un nageur, là où un marcheur se noierait"), [this]()
	{
		const UEvoSimulation& Sim = Game->Simulation();
		FRandomStream Draw(7);
		int32 AtSea = 0;
		for (uint8 Layer = 0; Layer < EvoLayerCount; ++Layer)
		{
			TArray<int32> Places;
			const FEvoCreature Animal = Sim.MakeSample(MakeDweller(Layer, Draw, Places), 0);
			for (int32 I = 0; I < Places.Num(); I += FMath::Max(1, Places.Num() / 60))
			{
				const FEvoHabitatPerformance Best = Sim.EvaluateBestLayer(Animal, Places[I]);
				bool bOpen = false, bBeaten = false, bViable = false;
				for (uint8 Other = 0; Other < EvoLayerCount; ++Other)
				{
					if (!Sim.CanOccupy(Animal, Places[I], Other))
					{
						continue;
					}
					const FEvoHabitatPerformance There = Sim.EvaluatePerformance(Animal.Phenotype, Animal.Archetype, Places[I], Other);
					bOpen |= Other == static_cast<uint8>(Best.Layer);
					bViable |= There.bViable;
					bBeaten |= There.bViable == Best.bViable && There.EnergyBalance > Best.EnergyBalance;
				}
				TestTrue(FString::Printf(TEXT("Case %d, milieu %d : ouvert, le meilleur, et vivable si l'un d'eux l'est"), Places[I], Layer), bOpen && !bBeaten && Best.bViable == bViable);
				TestEqual(TEXT("La fiche d'un lieu et celle de l'animal disent la même chose"), Sim.CouldLive(Animal, Places[I]), Best.bViable);
				AtSea += Best.Biome == EEvoBiome::Ocean && Best.bViable;
			}
		}
		TestTrue(FString::Printf(TEXT("Des lieux en pleine mer où l'on peut vivre (%d)"), AtSea), AtSea > 10);
	});

	It(TEXT("Un chasseur compte sur les proies de son milieu : celles de l'eau ne nourrissent pas celui du sol"), [this]()
	{
		UEvoSimulation& Sim = Game->Simulation();
		constexpr uint8 Ground = static_cast<uint8>(EEvoHabitatLayer::Ground), Water = static_cast<uint8>(EEvoHabitatLayer::Water);
		TArray<int32> Prey;
		for (const FEvoCreature& C : Sim.GetCreatures())
		{
			Prey.Add(C.Id);
		}
		const int32 Land = Sim.GetCreatures()[0].Cell, Sea = Sim.GetAltitudes().IndexOfByPredicate([](float Altitude) { return Altitude < -0.02f && Altitude > -0.1f; });
		if (!TestTrue(TEXT("La planète a une mer peu profonde"), Sea != INDEX_NONE))
		{
			return;
		}
		for (const int32 Id : Prey)
		{
			FEvoSimulationLab(Sim).Place(Id, Sea, Water);
		}
		TestTrue(TEXT("Dans l'eau, les proies sont à portée"), Sim.HuntingOpportunity(Sea, Water) > 0.3f);
		TestEqual(TEXT("Au sol, il n'y a plus rien à chasser"), Sim.HuntingOpportunity(Land, Ground), 0.f);
		for (const int32 Id : Prey)
		{
			FEvoSimulationLab(Sim).Place(Id, Land, Ground);
		}
		TestTrue(TEXT("Revenues au sol, elles y sont à portée"), Sim.HuntingOpportunity(Land, Ground) > 0.3f);
		TestEqual(TEXT("Et plus dans l'eau"), Sim.HuntingOpportunity(Sea, Water), 0.f);
	});

	AfterEach([this]()
	{
		Game.Reset();
		Profile.Reset();
	});
}

#endif
