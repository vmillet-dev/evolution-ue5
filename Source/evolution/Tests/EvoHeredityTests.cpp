// Evolution — what genes give: every one has a benefit and a cost, a child mixes its parents, and a trait follows its formula.

#include "Tests/EvoTestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Ecology/EvoFoodResource.h"
#include "Environment/EvoEnvironmentFactor.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Genetics/EvoInnovationDefinition.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoSpeciesArchetype.h"
#include "UObject/Package.h"

BEGIN_DEFINE_SPEC(FEvoHereditySpec, "Evolution.Genetique.Heredite", EvoTest::Quick)
	/** One thing a body does more or less well. */
	struct FMeasure { FString Name; float Value = 0.f; bool bMoreIsBetter = true; };

	TUniquePtr<FEvoTestProfile> Profile;
	TUniquePtr<FEvoTestGame> Game;

	UEvoSimulation& Sim() const { return Game->Simulation(); }
	const UEvoGenomeConfig& Genes() const { return *Sim().GetGenomeConfig(); }

	/** Everything the simulation reads in a body: physiology, travel in each habitat, heat, hiding, foods, comfort and abilities. */
	TArray<FMeasure> Measure(const FEvoGenome& Genome, int32 Archetype) const
	{
		FEvoCreature C;
		C.Genome = Genome;
		C.Archetype = static_cast<uint8>(Archetype);
		const FEvoPhenotype& P = C.Phenotype = Sim().ComputePhenotype(Genome, Archetype);
		C.Abilities = Sim().AbilitiesOf(C);
		TArray<FMeasure> Out = {
			{ TEXT("vitesse"), P.Speed }, { TEXT("réserve d'énergie"), P.MaxEnergy }, { TEXT("dépense au repos"), P.BaseBurn, false }, { TEXT("dépense en marche"), P.MoveBurn, false }, { TEXT("vitesse des repas"), P.EatRate },
			{ TEXT("vue"), float(P.VisionRings) }, { TEXT("perception"), P.Perception }, { TEXT("durée de vie"), P.Lifespan }, { TEXT("âge adulte"), P.MaturityAge, false }, { TEXT("délai entre portées"), P.ReproCooldown, false },
			{ TEXT("portée"), float(P.LitterSize) }, { TEXT("défense"), P.Defense }, { TEXT("grimpe"), P.Climbing }, { TEXT("résistance"), P.Resistance }, { TEXT("nageoires"), P.Fins },
			{ TEXT("cachette dans l'herbe"), FMath::Clamp(1.f - P.Body.Stature, 0.f, 0.85f) }, { TEXT("visible de loin"), FMath::Clamp(P.Body.Stature - 1.f, 0.f, 1.5f), false } };
		if (const UEvoInnovationDefinition* Glide = Sim().GetConfig()->Gliding) { Out.Add({ TEXT("vol plané"), P.GetTrait(Genes().FindTrait(Glide->RequiredTrait), 0.f) }); }
		C.State = EEvoCreatureState::Gliding;
		Out.Add({ TEXT("vitesse en plané"), Sim().GetCreatureMoveRate(C) });
		C.State = EEvoCreatureState::Walking;
		struct FPlace { EEvoHabitatLayer Layer; const TCHAR* Name; };
		for (const FPlace& Place : { FPlace{ EEvoHabitatLayer::Air, TEXT("vitesse en vol") }, { EEvoHabitatLayer::Water, TEXT("vitesse à la nage") }, { EEvoHabitatLayer::Burrow, TEXT("vitesse sous terre") }, { EEvoHabitatLayer::Canopy, TEXT("vitesse dans les branches") } })
		{
			C.Layer = C.TargetLayer = static_cast<uint8>(Place.Layer);
			Out.Add({ Place.Name, Sim().GetCreatureMoveRate(C) });
		}
		const int32 Heat = Sim().FindFactor(TEXT("Temperature"));
		const FEvoToleranceWindow& Range = P.Tolerance[Heat];
		const FEvoThermalResponse Cold = Sim().EvaluateThermalAt(P, Range.Low - 0.5f * Sim().GetConfig()->Thermal.ColdSpan), Mild = Sim().EvaluateThermalAt(P, Range.High < 1e6f ? 0.5f * (Range.Low + Range.High) : Range.Low + 5.f);
		Out.Append({ { TEXT("activité au froid"), Cold.Activity }, { TEXT("blessure du froid"), Cold.ColdStress, false }, { TEXT("blessure du chaud"), Cold.HeatStress, false }, { TEXT("dépense de chaleur"), Mild.Upkeep, false } });
		for (int32 F = 0; F < Sim().GetNumFoods(); ++F) { Out.Add({ Sim().GetFood(F)->Id.ToString(), Sim().GetFoodValue(P, Archetype, F) }); }
		for (int32 F = 0; F < Sim().GetNumFactors(); ++F)
		{
			const FEvoToleranceWindow& W = P.Tolerance[F];
			if (W.Low > -1e6f) { Out.Add({ Sim().GetFactor(F)->Id.ToString() + TEXT(", limite basse"), W.Low, false }); }
			if (W.High < 1e6f) { Out.Add({ Sim().GetFactor(F)->Id.ToString() + TEXT(", limite haute"), W.High }); }
		}
		for (int32 A = 0; A <= int32(EEvoAdaptation::Shell); ++A) { Out.Add({ StaticEnum<EEvoAdaptation>()->GetNameStringByValue(A), UEvoSimulation::HasAbility(C, static_cast<EEvoAdaptation>(A)) ? 1.f : 0.f }); }
		return Out;
	}

	/** What a body gains and loses, compared with another. */
	void Compare(const FEvoGenome& Less, const FEvoGenome& More, TArray<FString>& Gains, TArray<FString>& Costs) const
	{
		for (int32 Archetype = 0; Archetype < Sim().GetNumArchetypes(); ++Archetype)
		{
			const TArray<FMeasure> A = Measure(Less, Archetype), B = Measure(More, Archetype);
			for (int32 I = 0; I < A.Num(); ++I)
			{
				const float Change = B[I].Value - A[I].Value;
				if (FMath::Abs(Change) > FMath::Max(1e-4f, 0.005f * FMath::Abs(A[I].Value))) { ((Change > 0.f) == A[I].bMoreIsBetter ? Gains : Costs).AddUnique(A[I].Name); }
			}
		}
	}
	/** Going from the first body to the second must give something and take something. */
	void TestCompromise(const FString& What, const FEvoGenome& Less, const FEvoGenome& More)
	{
		TArray<FString> Gains, Costs;
		Compare(Less, More, Gains, Costs);
		if (Gains.IsEmpty() || Costs.IsEmpty())
		{
			AddError(FString::Printf(TEXT("%s n'a pas de %s. Il apporte : %s. Il coûte : %s."), *What, Gains.IsEmpty() ? TEXT("bénéfice") : TEXT("coût"), Gains.IsEmpty() ? TEXT("rien") : *FString::Join(Gains, TEXT(", ")), Costs.IsEmpty() ? TEXT("rien") : *FString::Join(Costs, TEXT(", "))));
		}
	}
END_DEFINE_SPEC(FEvoHereditySpec)

void FEvoHereditySpec::Define()
{
	BeforeEach([this]()
	{
		Profile = MakeUnique<FEvoTestProfile>();
		Game = MakeUnique<FEvoTestGame>();
		Game->Start();
	});

	It(TEXT("Chaque gène apporte au corps quelque chose et lui coûte quelque chose, sauf les trois du comportement"), [this]()
	{
		// They act where an animal decides: what they give and take is measured in EvoBehaviourTests.cpp.
		static const TSet<FName> Behaviours = { TEXT("Sociability"), TEXT("Caution"), TEXT("Aggression") };
		const FEvoGenome Default = Genes().MakeDefaultGenome();
		for (int32 G = 0; G < Genes().NumGenes(); ++G)
		{
			FEvoGenome Less = Default, More = Default;
			Less.Genes[G] = 0.15f;
			More.Genes[G] = 0.85f;
			if (Behaviours.Contains(Genes().Genes[G].Id))
			{
				TArray<FString> Gains, Costs;
				Compare(Less, More, Gains, Costs);
				TestEqual(TEXT("Ce que le comportement ") + Genes().Genes[G].Id.ToString() + TEXT(" change au corps"), FString::Join(Gains, TEXT(", ")) + FString::Join(Costs, TEXT(", ")), FString());
				continue;
			}
			TestCompromise(TEXT("Le gène ") + Genes().Genes[G].Id.ToString(), Less, More);
		}
	});

	It(TEXT("Chaque niveau de chaque structure apporte quelque chose et coûte quelque chose"), [this]()
	{
		// What opens a habitat needs a body able to use it: quick, light and climbing.
		FEvoGenome Able = Genes().MakeDefaultGenome();
		Able.Set(Genes().FindGene(TEXT("Speed")), 0.6f);
		Able.Set(Genes().FindGene(TEXT("Climbing")), 0.6f);
		Able.Set(Genes().FindGene(TEXT("Size")), 0.2f);
		for (int32 M = 0; M < Genes().NumModules(); ++M)
		{
			const FEvoModuleDefinition& Def = Genes().Modules[M];
			for (int32 Level = Def.MinLevel; Level < Def.MaxLevel; ++Level)
			{
				FEvoGenome Less = Able, More = Able;
				Less.SetModule(M, Level);
				More.SetModule(M, Level + 1);
				TestCompromise(FString::Printf(TEXT("La structure %s, du niveau %d au niveau %d,"), *Def.Id.ToString(), Level, Level + 1), Less, More);
			}
		}
	});

	It(TEXT("Un petit mélange ses deux parents, et un caractère caché peut revenir chez ses propres petits"), [this]()
	{
		const int32 Pigment = Genes().FindGene(TEXT("Pigment")), Shell = Genes().FindModule(TEXT("Shell"));
		FRandomStream Random(72);
		FEvoGenome A = Genes().MakeDefaultGenome(), B = A;
		A.Genes[Pigment] = 0.f;
		B.Genes[Pigment] = 1.f;
		B.SetModule(Shell, 2);
		int32 Mixed = 0, Returned = 0;
		for (int32 I = 0; I < 128; ++I)
		{
			const FEvoGenome Child = Genes().Recombine(A, B, Random);
			if (Child.Get(Pigment) != 0.f) { continue; }
			Mixed += Child.GetModule(Shell) == 2;
			Returned += Genes().Recombine(Child, A, Random).Get(Pigment) == 1.f;
		}
		TestGreaterThan(TEXT("Petits qui ont la couleur de l'un et la carapace de l'autre, sur 128"), Mixed, 0);
		TestGreaterThan(TEXT("Petits de ceux-ci qui retrouvent la couleur cachée"), Returned, 0);
	});

	It(TEXT("Un caractère suit sa formule : structures, condition, seuil, gène inconnu"), [this]()
	{
		UEvoGenomeConfig* Copy = DuplicateObject<UEvoGenomeConfig>(&Genes(), GetTransientPackage());
		const FName Legs = Genes().LegsModule, Speed(TEXT("Speed"));
		auto Add = [Copy](const TCHAR* Id, float Base, FName Gene, FName Module, float Weight, FName Required, float Max, float Threshold = 0.f)
		{
			FEvoTraitDefinition& Trait = Copy->Traits.AddDefaulted_GetRef();
			Trait.Id = Id;
			Trait.Base = Base;
			Trait.RequiredModule = Required;
			Trait.MaxValue = Max;
			FEvoTraitTerm& Term = Trait.Terms.AddDefaulted_GetRef();
			Term.Gene = Gene;
			Term.Module = Module;
			Term.Weight = Weight;
			Term.Threshold = Threshold;
		};
		Add(TEXT("Structure"), 0.f, NAME_None, Legs, 0.25f, NAME_None, 1.f);
		Add(TEXT("Condition"), 0.2f, Speed, NAME_None, 1.f, Legs, 2.f);
		Add(TEXT("Inconnu"), 0.3f, TEXT("NoSuchGene"), NAME_None, 5.f, NAME_None, 1.f);
		Add(TEXT("SousLeSeuil"), 0.5f, Speed, NAME_None, -1.f, NAME_None, 1.f, 1.f);
		Add(TEXT("AuDessus"), 0.5f, Speed, NAME_None, 1.f, NAME_None, 2.f, 0.1f);
		const FEvoCreature C = Sim().GetCreatures()[0];
		FEvoGenome Legless = C.Genome;
		Legless.SetModule(Genes().FindModule(Legs), 0);
		const float Quick = C.Genome.Get(Genes().FindGene(Speed));
		auto Read = [Copy](const FEvoGenome& G, const TCHAR* Id) { return Copy->GetTraitValue(G, Id); };
		TestNearlyEqual(TEXT("Un quart par paire de pattes"), Read(C.Genome, TEXT("Structure")), FMath::Min(1.f, 0.25f * C.Genome.GetModule(Genes().FindModule(Legs))), 1e-5f);
		TestNearlyEqual(TEXT("Avec la structure demandée"), Read(C.Genome, TEXT("Condition")), FMath::Clamp(0.2f + Quick, 0.f, 2.f), 1e-5f);
		TestEqual(TEXT("Sans elle"), Read(Legless, TEXT("Condition")), 0.f);
		TestNearlyEqual(TEXT("Un gène inconnu n'ajoute rien"), Read(C.Genome, TEXT("Inconnu")), 0.3f, 1e-5f);
		TestEqual(TEXT("Un caractère inconnu"), Read(C.Genome, TEXT("NoSuchTrait")), 0.f);
		TestNearlyEqual(TEXT("Un gène sous son seuil n'ajoute rien"), Read(C.Genome, TEXT("SousLeSeuil")), 0.5f, 1e-5f);
		TestNearlyEqual(TEXT("Au-dessus, seule compte la part qui dépasse"), Read(C.Genome, TEXT("AuDessus")), FMath::Clamp(0.5f + FMath::Max(0.f, Quick - 0.1f), 0.f, 2.f), 1e-5f);

		const FEvoPhenotype P = Copy->ComputePhenotype(C.Genome, Sim().GetArchetype(C.Archetype)->Tuning, Sim().GetFactors());
		TestTrue(TEXT("Des caractères de plus ne changent pas le corps"), P.BodyMass == C.Phenotype.BodyMass && P.Speed == C.Phenotype.Speed && P.BaseBurn == C.Phenotype.BaseBurn);
		TestNearlyEqual(TEXT("La marche est le gène de vitesse, moins un quart de la grimpe"), P.GetTrait(Copy->FindTrait(Copy->LocomotionTrait)), FMath::Clamp(Quick - 0.25f * C.Genome.Get(Genes().FindGene(TEXT("Climbing"))), 0.f, 1.f), 1e-5f);
	});

	AfterEach([this]()
	{
		Game.Reset();
		Profile.Reset();
	});
}

#endif
