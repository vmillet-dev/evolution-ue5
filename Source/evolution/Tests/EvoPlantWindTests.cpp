// Evolution — the wind the plants feel is the one of the simulation.

#include "Tests/EvoTestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Planet/EvoFieldArrowsComponent.h"
#include "Planet/EvoPlantWind.h"
#include "Simulation/EvoHexGrid.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationLab.h"
#include "Simulation/EvoWorldFields.h"

BEGIN_DEFINE_SPEC(FEvoPlantWindSpec, "Evolution.Environnement.VentDesPlantes", EvoTest::Quick)
	TUniquePtr<FEvoTestProfile> Profile;
	TUniquePtr<FEvoTestGame> Game;
	FEvoPlantWind Wind;
	/** The speed its arrows are drawn at full length for. */
	float Full = 0.f;

	UEvoSimulation& Sim() const { return Game->Simulation(); }
	/** Largest gap between what the plants feel in a cell and the wind there, as its map draws it. */
	float FindGap() const
	{
		float Out = 0.f;
		for (int32 Cell = 0; Cell < Sim().GetNumCells(); ++Cell)
		{
			Out = FMath::Max(Out, FVector3f::Dist(Wind.Get()[Cell], (Sim().GetWind(Cell) / Full).GetClampedToMaxSize(1.f)));
		}
		return Out;
	}
	bool Follow(float Seconds)
	{
		bool bChanged = false;
		for (int32 Frame = 0; Frame < FMath::RoundToInt(Seconds * 60.f); ++Frame)
		{
			bChanged = Wind.Follow(Sim(), Full, 1.f / 60.f, false);
		}
		return bChanged;
	}
END_DEFINE_SPEC(FEvoPlantWindSpec)

void FEvoPlantWindSpec::Define()
{
	BeforeEach([this]()
	{
		Profile = MakeUnique<FEvoTestProfile>();
		Game = MakeUnique<FEvoTestGame>();
		Game->StartAlone(EvoTest::Seed);
		Sim().RunFor(30.f);
		Full = GetDefault<UEvoFieldArrowsComponent>()->FullSpeed;
		Wind = FEvoPlantWind();
	});

	It(TEXT("Une plante sent le vent de sa case, dans le sens et à la force de sa flèche sur la carte"), [this]()
	{
		TestTrue(TEXT("Un monde qui s'ouvre a son vent tout de suite"), Wind.Follow(Sim(), Full, 1.f / 60.f, true));
		if (!TestEqual(TEXT("Un vent par case"), Wind.Get().Num(), Sim().GetNumCells())) { return; }
		TestLessThan(TEXT("Écart avec les flèches"), FindGap(), 0.001f);
		float Strongest = 0.f;
		for (const FVector3f& One : Wind.Get()) { Strongest = FMath::Max(Strongest, One.Size()); }
		TestTrue(FString::Printf(TEXT("Un vrai vent, et jamais plus que la pleine force (%.2f)"), Strongest), Strongest > 0.4f && Strongest < 1.0001f);
	});

	It(TEXT("Un vent qui tourne ou qui tombe se sent peu à peu, en une seconde environ, puis plus rien n'est envoyé"), [this]()
	{
		Wind.Follow(Sim(), Full, 1.f / 60.f, true);
		for (FVector3f& One : FEvoSimulationLab(Sim()).Fields().Wind) { One = -0.5f * One; }
		const float Change = FindGap();
		if (!TestGreaterThan(TEXT("Changement à suivre"), Change, 0.5f)) { return; }
		Follow(1.f / 60.f);
		TestGreaterThan(TEXT("Part qui reste après une image"), FindGap() / Change, 0.9f);
		Follow(1.f);
		TestLessThan(TEXT("Part qui reste après une seconde"), FindGap() / Change, 0.1f);
		TestFalse(TEXT("Le vent installé, la carte ne change plus"), Follow(4.f));
		for (FVector3f& One : FEvoSimulationLab(Sim()).Fields().Wind) { One = FVector3f::ZeroVector; }
		Follow(5.f);
		float Left = 0.f;
		for (const FVector3f& One : Wind.Get()) { Left = FMath::Max(Left, One.Size()); }
		TestLessThan(TEXT("Force qui reste quand le vent est tombé"), Left, 0.01f);
	});

	AfterEach([this]()
	{
		Game.Reset();
		Profile.Reset();
	});
}

#endif
