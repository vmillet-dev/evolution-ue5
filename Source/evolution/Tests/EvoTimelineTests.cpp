// Evolution — a planet taken up again from its file lives the same life, image after image, as if it had never been left.

#include "Tests/EvoTestTimeline.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Objectives/EvoDirectorSubsystem.h"
#include "Save/EvoPlanetSubsystem.h"
#include "Save/EvoSaveGame.h"
#include "Save/EvoSaveSubsystem.h"
#include "Simulation/EvoLevelDefinition.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationLab.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Tests/EvoTestGame.h"
#include "Engine/World.h"
#include "UObject/Package.h"

BEGIN_DEFINE_SPEC(FEvoTimelineSpec, "Evolution.Sauvegardes.Continuite", EvoTest::Quick)
	TUniquePtr<FEvoTestProfile> Profile;
	TUniquePtr<FEvoTestGame> Game;

	/** Ten seconds of the planet between two looks. */
	int64 GetInterval() const { return FMath::RoundToInt64(10.f / Game->Simulation().GetStepDuration()); }

	/** The same game each time, down to its number. Level: the sandbox if none is given. */
	void StartSame(UEvoLevelDefinition* Level = nullptr)
	{
		FEvoGameSetup Setup;
		Setup.Seed = EvoTest::Seed;
		Setup.GameId = 1;
		Game->Start(Level ? Level : EvoTest::FindLevel(EvoTest::Sandbox), Setup);
	}
	/** Under an ice of the player, which gives the director something to say. */
	void StartUnderIce(UEvoLevelDefinition* Level = nullptr)
	{
		StartSame(Level);
		TestTrue(TEXT("Une glace est posée"), Game->Use(TEXT("DA_Power_Ice"), Game->Simulation().GetCreatures()[0].Cell));
	}
	/** Until the director has proposed an optional goal. It goes on looking. */
	bool StartWithGoal()
	{
		StartUnderIce();
		FEvoTimeline Before;
		return TestTrue(TEXT("La partie avance par images"), Before.Live(*Game, 1, 7 * GetInterval(), { EEvoTimeSpeed::Fast, 60.f }))
			&& TestFalse(TEXT("Aucun défi du directeur n'est en cours"), UEvoDirectorSubsystem::Get(Game->GetWorld())->GetActiveChallenges().IsEmpty());
	}

	/** Another launch by the same player, who opens the planet again from its last file. */
	bool ResumeFromDisk()
	{
		Game.Reset();
		Game = MakeUnique<FEvoTestGame>();
		UEvoPlanetSubsystem& Planets = Game->Planets();
		const FEvoPlanetEntry* Last = Planets.GetLast();
		if (!TestNotNull(TEXT("La planète est dans la liste du lancement suivant"), Last))
		{
			return false;
		}
		const uint32 Id = Last->Id;
		const int32 Moment = Last->GetNewest()->Number;
		EEvoReadResult Result = EEvoReadResult::Missing;
		const TStrongObjectPtr<UEvoSaveGame> Read(Planets.Open(Id, Moment, Result));
		if (!TestTrue(TEXT("Le fichier se relit"), Read.IsValid()) || !TestTrue(TEXT("Le monde est remis en place"), Game->Saves().Restore(Game->GetWorld(), *Read)))
		{
			return false;
		}
		Planets.Resume(Game->GetWorld(), Id, Moment);
		return true;
	}

	void ExpectSame(const TCHAR* What, const FEvoTimeline& Expected, const FEvoTimeline& Actual)
	{
		const TOptional<FEvoDivergence> Found = Expected.FindFirstDivergence(Actual);
		TestEqual(What, Found ? Found->ToString() : FString(), FString());
	}
END_DEFINE_SPEC(FEvoTimelineSpec)

void FEvoTimelineSpec::Define()
{
	BeforeEach([this]()
	{
		Profile = MakeUnique<FEvoTestProfile>();
		Game = MakeUnique<FEvoTestGame>();
	});

	It(TEXT("Une partie écrite sur le disque puis reprise suit la partie continue à chaque intervalle, défis et récit compris"), [this]()
	{
		if (!StartWithGoal())
		{
			return;
		}
		// The file is written first: both lives go on from the very same world.
		if (!TestTrue(TEXT("La planète est écrite sur le disque"), Game->Planets().KeepNow(Game->GetWorld(), EEvoMomentKind::Kept)))
		{
			return;
		}
		FEvoTimeline Continued;
		if (!TestTrue(TEXT("La partie continue avance"), Continued.Live(*Game, 12, GetInterval(), { EEvoTimeSpeed::Fast, 60.f })))
		{
			return;
		}
		if (!ResumeFromDisk())
		{
			return;
		}
		TestFalse(TEXT("Le défi du directeur a disparu à la reprise"), UEvoDirectorSubsystem::Get(Game->GetWorld())->GetActiveChallenges().IsEmpty());
		FEvoTimeline Resumed;
		if (TestTrue(TEXT("La partie reprise avance"), Resumed.Live(*Game, 12, GetInterval(), { EEvoTimeSpeed::Fast, 60.f })))
		{
			ExpectSame(TEXT("Première divergence"), Continued, Resumed);
		}
	});

	It(TEXT("La vitesse et le nombre d'images ne changent ni le vivant, ni les règles, ni le récit"), [this]()
	{
		// In the sandbox the energy of the player comes back with the clock on the wall, on purpose. Here it follows the planet, as in the challenges.
		const TStrongObjectPtr<UEvoLevelDefinition> Level(DuplicateObject<UEvoLevelDefinition>(EvoTest::FindLevel(EvoTest::Sandbox), GetTransientPackage()));
		Level->bEnergyFollowsPlanetTime = true;
		const FEvoTimeline::FPace Paces[] = { { EEvoTimeSpeed::Fast, 60.f }, { EEvoTimeSpeed::VeryFast, 30.f }, { EEvoTimeSpeed::VeryFast, 144.f }, { EEvoTimeSpeed::Fast, 11.f } };
		TOptional<FEvoTimeline> Reference;
		for (const FEvoTimeline::FPace& Pace : Paces)
		{
			Game.Reset();
			Game = MakeUnique<FEvoTestGame>();
			StartUnderIce(Level.Get());
			FEvoTimeline Lived;
			if (!TestTrue(TEXT("La partie avance"), Lived.Live(*Game, 15, GetInterval(), Pace)))
			{
				return;
			}
			if (!Reference)
			{
				Reference = MoveTemp(Lived);
				continue;
			}
			ExpectSame(*FString::Printf(TEXT("x%d à %.0f images par seconde, première divergence"), Pace.Speed == EEvoTimeSpeed::VeryFast ? 100 : 10, Pace.ImagesPerSecond), *Reference, Lived);
		}
	});

	It(TEXT("Un écart qui a disparu avant la fin est trouvé quand même, avec l'intervalle, l'animal et la valeur"), [this]()
	{
		const FEvoTimeline::FPace Pace = { EEvoTimeSpeed::Fast, 60.f };
		StartSame();
		const int64 Second = FMath::RoundToInt64(1.f / Game->Simulation().GetStepDuration());
		FEvoTimeline Reference;
		TestTrue(TEXT("La partie de référence avance"), Reference.Live(*Game, 20, Second, Pace));

		Game.Reset();
		Game = MakeUnique<FEvoTestGame>();
		StartSame();
		FEvoTimeline Disturbed;
		TestTrue(TEXT("L'autre partie avance"), Disturbed.Live(*Game, 8, Second, Pace));
		// A scratch: it heals within a few seconds.
		const int32 Hurt = Game->Simulation().GetCreatures()[5].Id;
		TestTrue(TEXT("Un animal est égratigné"), FEvoSimulationLab(Game->Simulation()).Hurt(Hurt, 0.1f));
		TestTrue(TEXT("Elle continue"), Disturbed.Live(*Game, 12, Second, Pace));

		TestEqual(TEXT("À l'arrivée, les deux mondes sont les mêmes"), Reference.FindDifferenceAtEnd(Disturbed), FString());
		const TOptional<FEvoDivergence> Found = Reference.FindFirstDivergence(Disturbed);
		if (!TestTrue(TEXT("L'écart est pourtant trouvé"), Found.IsSet()))
		{
			return;
		}
		TestEqual(TEXT("Dernier pas où les parties étaient les mêmes"), Found->SameAtStep, 8 * Second);
		TestEqual(TEXT("Pas où l'écart est vu"), Found->DifferentAtStep, 9 * Second);
		TestTrue(FString::Printf(TEXT("L'animal et la valeur sont nommés : %s"), *Found->ToString()), Found->What.Contains(FString::Printf(TEXT("Id %d"), Hurt)) && Found->What.Contains(TEXT("Health")));
	});

	AfterEach([this]()
	{
		Game.Reset();
		Profile.Reset();
	});
}

#endif
