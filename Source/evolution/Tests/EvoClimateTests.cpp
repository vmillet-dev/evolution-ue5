// Evolution — what the cold does to a body, and what the estimates told to the player are worth.

#include "Tests/EvoTestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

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

	It(TEXT("Le bilan annoncé pour un animal seul est celui que la simulation lui applique"), [this]()
	{
		UEvoSimulation& Sim = Game->Simulation();
		// The founders leave the way: one animal, moved from place to place.
		const int32 Id = Sim.GetCreatures()[0].Id;
		for (const FEvoCreature& C : TArray<FEvoCreature>(Sim.GetCreatures())) { if (C.Id != Id) { FEvoSimulationLab(Sim).Kill(C.Id); } }
		FEvoSimulationLab(Sim).StepCreatures(1);
		int32 Tried = 0, Wrong = 0;
		for (int32 Cell = 0; Cell < Sim.GetGrid().Num(); Cell += 7)
		{
			const FEvoCreature* Animal = Sim.GetCreatures().FindByPredicate([Id](const FEvoCreature& C) { return C.Id == Id; });
			if (!TestNotNull(TEXT("L'animal de l'essai est vivant"), Animal)) { return; }
			if (!Sim.CanOccupy(*Animal, Cell, 0)) { continue; }
			FEvoSimulationLab(Sim).Place(Id, Cell, 0);
			FEvoSimulationLab(Sim).SetEnergy(Id, 0.5f);
			Animal = Sim.GetCreatures().FindByPredicate([Id](const FEvoCreature& C) { return C.Id == Id; });
			const float Had = Animal->Energy, Expected = Sim.EvaluatePerformance(Animal->Phenotype, Animal->Archetype, Cell).EnergyBalance;
			FEvoSimulationLab(Sim).StepCreatures(1);
			Animal = Sim.GetCreatures().FindByPredicate([Id](const FEvoCreature& C) { return C.Id == Id; });
			if (!Animal) { AddError(FString::Printf(TEXT("L'animal est mort dans la case %d"), Cell)); return; }
			const float Got = (Animal->Energy - Had) / Sim.GetStepDuration();
			++Tried;
			if (!FMath::IsNearlyEqual(Got, Expected, 0.02f + 0.02f * FMath::Abs(Expected)))
			{
				if (++Wrong <= 5) { AddError(FString::Printf(TEXT("Case %d : bilan annoncé %.3f par seconde, obtenu %.3f"), Cell, Expected, Got)); }
			}
		}
		TestTrue(FString::Printf(TEXT("Assez de lieux essayés (%d)"), Tried), Tried > 50);
		TestEqual(TEXT("Lieux où l'estimation se trompe"), Wrong, 0);
	});

	AfterEach([this]()
	{
		Game.Reset();
		Profile.Reset();
	});
}

#endif
