// Evolution — how many young a parent gives birth to: what its reserve can pay for, decided before any of them is drawn.

#include "Tests/EvoTestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Genetics/EvoGenomeConfig.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationLab.h"
#include "Simulation/EvoSpeciesArchetype.h"

BEGIN_DEFINE_SPEC(FEvoLitterSpec, "Evolution.Genetique.Portees", EvoTest::Quick)
	TUniquePtr<FEvoTestProfile> Profile;
	TUniquePtr<FEvoTestGame> Game;
	/** The only adult there is, where there is nothing to eat: its reserve is the one it was given. */
	int32 Parent = INDEX_NONE;
	int32 Desert = INDEX_NONE;

	UEvoSimulation& Sim() const { return Game->Simulation(); }
	FEvoSimulationLab Lab() const { return FEvoSimulationLab(Sim()); }

	void LeaveParentAlone() const
	{
		for (const FEvoCreature& C : TArray<FEvoCreature>(Sim().GetCreatures()))
		{
			if (C.Id != Parent)
			{
				Lab().Kill(C.Id);
			}
		}
	}

	/** The founders' body, that wants as many young as a body can, of this size (0 to 1 in the range of the gene). */
	FEvoGenome MakeFertile(float Size) const
	{
		const UEvoGenomeConfig& Genes = *Sim().GetGenomeConfig();
		FEvoGenome Out = Sim().FindSpecies(0)->FounderGenome;
		auto Set = [&Genes, &Out](FName Id, float Share)
		{
			const int32 Gene = Genes.FindGene(Id);
			if (Gene != INDEX_NONE)
			{
				Out.Genes[Gene] = Out.Latent[Gene] = FMath::Lerp(Genes.Genes[Gene].MinValue, Genes.Genes[Gene].MaxValue, Share);
			}
		};
		Set(TEXT("Size"), Size);
		Set(TEXT("Fertility"), 1.f);
		return Out;
	}

	/** Energy that body needs to pay for that many young and keep the share of its reserve a parent never gives. */
	float GetNeed(const FEvoCreature& Animal, int32 Young) const
	{
		const FEvoCreatureTuning& T = Sim().GetArchetype(Animal.Archetype)->Tuning;
		const float Budget = T.EnergyPerMass * FMath::Sqrt(Animal.Phenotype.BodyMass) * T.BirthEnergyFraction * (1.f + 0.35f * (Young - 1));
		return Budget / T.ReproEfficiency + 0.15f * Animal.Phenotype.MaxEnergy;
	}

	/** The young drawn by one birth, with that energy and that draw. */
	TArray<FEvoGenome> GiveBirth(const FEvoGenome& Body, float Energy, int32 Draw) const
	{
		TArray<FEvoGenome> Out;
		Lab().OnConception([&Out](const FEvoGenome&, const FEvoGenome*, TConstArrayView<FEvoGenome> Young) { Out.Append(Young); });
		Lab().SetGenome(Parent, Body);
		Lab().Place(Parent, Desert, 0);
		Lab().ReadyToBreed(Parent);
		Lab().SetEnergy(Parent, Energy / Sim().FindCreature(Parent)->Phenotype.MaxEnergy);
		Lab().Reseed(Draw);
		Lab().StepCreatures(1);
		Lab().OnConception(nullptr);
		LeaveParentAlone();
		return Out;
	}
END_DEFINE_SPEC(FEvoLitterSpec)

void FEvoLitterSpec::Define()
{
	BeforeEach([this]()
	{
		Profile = MakeUnique<FEvoTestProfile>();
		Game = MakeUnique<FEvoTestGame>();
		Game->StartFree();
		Parent = Sim().GetCreatures()[0].Id;
		LeaveParentAlone();
		Lab().StepCreatures(1);
		const FEvoCreature& Animal = *Sim().FindCreature(Parent);
		Desert = INDEX_NONE;
		for (int32 Cell = 0; Cell < Sim().GetNumCells() && Desert == INDEX_NONE; ++Cell)
		{
			const bool bBare = Sim().CanOccupy(Animal, Cell, 0) && Sim().EvaluatePerformance(Animal.Phenotype, Animal.Archetype, Cell).FoodIntake <= 0.f;
			Desert = bBare ? Cell : INDEX_NONE;
		}
	});

	It(TEXT("À la limite de sa réserve, un parent a le nombre de petits qu'elle peut payer, quels que soient les petits tirés"), [this]()
	{
		if (!TestTrue(TEXT("Un lieu sans rien à manger"), Desert != INDEX_NONE))
		{
			return;
		}
		// A middling body stops at two, a large one at three: its reserve grows faster than the price of a birth.
		struct FCase { float Size; int32 Young; };
		for (const FCase& Case : { FCase{ 0.4f, 2 }, FCase{ 1.f, 3 } })
		{
			const FEvoGenome Body = MakeFertile(Case.Size);
			const FEvoCreature Sample = Sim().MakeSample(Body, 0);
			const float Need = GetNeed(Sample, Case.Young), Most = Sample.Phenotype.MaxEnergy, Threshold = Sim().GetArchetype(0)->Tuning.ReproEnergyThreshold * Most;
			const FString Name = FString::Printf(TEXT("Taille %.1f"), Case.Size);
			if (!TestTrue(Name + TEXT(" : elle en voudrait davantage, et sa réserve s'arrête à ce nombre"), Sample.Phenotype.LitterSize >= Case.Young && Need < 0.98f * Most && 0.998f * Need > Threshold))
			{
				continue;
			}
			TSet<uint32> Litters;
			for (int32 Draw = 0; Draw < 40; ++Draw)
			{
				const TArray<FEvoGenome> Enough = GiveBirth(Body, 1.002f * Need, Draw), Short = GiveBirth(Body, 0.998f * Need, Draw);
				if (Enough.Num() != Case.Young || Short.Num() != Case.Young - 1)
				{
					AddError(FString::Printf(TEXT("%s, tirage %d : %d petits juste au-dessus de la limite et %d juste en dessous, attendu %d et %d"), *Name, Draw, Enough.Num(), Short.Num(), Case.Young, Case.Young - 1));
					break;
				}
				// The young of the smaller litter are the first ones of the other: they were drawn once, and none was sent back.
				for (int32 I = 0; I < Short.Num(); ++I)
				{
					TestTrue(FString::Printf(TEXT("%s, tirage %d : le petit %d est le même dans les deux portées"), *Name, Draw, I + 1), FMemory::Memcmp(Short[I].Genes, Enough[I].Genes, sizeof(Short[I].Genes)) == 0);
				}
				Litters.Add(FCrc::MemCrc32(Enough[0].Genes, sizeof(Enough[0].Genes)));
			}
			TestTrue(Name + TEXT(" : les tirages donnent bien des petits différents"), Litters.Num() > 10);
		}
	});

	AfterEach([this]()
	{
		Game.Reset();
		Profile.Reset();
	});
}

#endif
