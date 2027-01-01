// Evolution — the planets kept by the player: what is announced is on the disk.

#include "Tests/EvoTestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "Objectives/EvoObjective.h"
#include "Objectives/EvoObjectiveSubsystem.h"
#include "Save/EvoPlanetSubsystem.h"
#include "Save/EvoSaveGame.h"
#include "Save/EvoSaveSubsystem.h"
#include "Save/EvoStore.h"
#include "Simulation/EvoLevelDefinition.h"
#include "Simulation/EvoSimulation.h"

BEGIN_DEFINE_SPEC(FEvoPlanetsSpec, "Evolution.Sauvegardes.Planetes", EvoTest::Quick)
	TUniquePtr<FEvoTestProfile> Profile;
	TUniquePtr<FEvoTestGame> Game;
	uint32 Id = 0;

	/** The disk refuses the list of the planets, and nothing else. */
	void RefuseList(int32 Times)
	{
		AddExpectedMessage(TEXT("the list could not be written"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, Times);
		EvoStore::Fault = [](EEvoDiskStep Step, const FString&, int64) { return Step == EEvoDiskStep::Index ? EEvoDiskFault::Refuse : EEvoDiskFault::None; };
	}
	void Reopen()
	{
		Game.Reset();
		Game = MakeUnique<FEvoTestGame>();
	}
	const FEvoPlanetEntry* Kept() const { return Game->Planets().Find(Id); }
	/** The world of a moment, put on the planet: its checksum (0: it could not be read). */
	uint32 Load(uint32 Planet, int32 Number)
	{
		EEvoReadResult Result = EEvoReadResult::Missing;
		const UEvoSaveGame* Save = Game->Planets().Open(Planet, Number, Result);
		return Save && Game->Saves().Restore(Game->GetWorld(), *Save) ? Game->Simulation().ComputeStateChecksum() : 0;
	}
END_DEFINE_SPEC(FEvoPlanetsSpec)

void FEvoPlanetsSpec::Define()
{
	BeforeEach([this]()
	{
		Profile = MakeUnique<FEvoTestProfile>();
		Game = MakeUnique<FEvoTestGame>();
		Game->Start();
		if (TestTrue(TEXT("La planète est gardée"), Game->Planets().KeepNow(Game->GetWorld(), EEvoMomentKind::Kept))) { Id = Game->Planets().GetCurrent()->Id; }
	});

	It(TEXT("Une planète restaurée est encore là au lancement suivant"), [this]()
	{
		TestTrue(TEXT("Suppression annoncée"), Game->Planets().Trash(Id));
		TestTrue(TEXT("Restauration annoncée"), Game->Planets().Restore(Id));
		Reopen();
		TestTrue(TEXT("Après relance, la planète est hors de la corbeille"), Kept() && !Kept()->IsTrashed());
	});

	It(TEXT("Une restauration refusée par le disque n'est pas annoncée comme réussie"), [this]()
	{
		TestTrue(TEXT("Suppression annoncée"), Game->Planets().Trash(Id));
		RefuseList(1);
		TestFalse(TEXT("Restauration annoncée alors que la liste n'est pas écrite"), Game->Planets().Restore(Id));
		TestTrue(TEXT("La planète reste dans la corbeille"), Kept() && Kept()->IsTrashed());
		TestFalse(TEXT("Le refus est sans explication"), Game->Planets().GetRefusal().IsEmpty());
		EvoStore::Fault = nullptr;
		TestTrue(TEXT("Restauration dès que le disque écrit de nouveau"), Game->Planets().Restore(Id));
		Reopen();
		TestTrue(TEXT("Après relance, la planète est hors de la corbeille"), Kept() && !Kept()->IsTrashed());
	});

	It(TEXT("Une suppression ou un nom refusé par le disque laisse la planète comme elle était"), [this]()
	{
		const FString Before = Kept()->Name;
		RefuseList(2);
		TestFalse(TEXT("Suppression annoncée alors que la liste n'est pas écrite"), Game->Planets().Trash(Id));
		TestFalse(TEXT("Nom annoncé alors que la liste n'est pas écrite"), Game->Planets().NamePlanet(Id, TEXT("Selthoire")));
		TestFalse(TEXT("La planète est dans la corbeille"), Kept()->IsTrashed());
		TestEqual(TEXT("Nom de la planète"), Kept()->Name, Before);
	});

	It(TEXT("Une planète supprimée garde ses fichiers un mois, revient entière, puis part seule"), [this]()
	{
		const uint32 Good = Game->Simulation().ComputeStateChecksum();
		const int32 Number = Kept()->GetNewest()->Number;
		const uint32 Copy = Game->Planets().Copy(Id, Number);
		if (!TestTrue(TEXT("Une copie est une autre planète"), Copy != 0 && Copy != Id && Game->Planets().GetPlanets().Num() == 2)) { return; }
		TestEqual(TEXT("Monde de la copie"), Load(Copy, Game->Planets().Find(Copy)->GetNewest()->Number), Good);
		Game->Planets().NamePlanet(Copy, TEXT("  L'autre  "));
		TestTrue(TEXT("Suppression annoncée"), Game->Planets().Trash(Id));
		Reopen();
		TestEqual(TEXT("Nom de la copie après relance"), Game->Planets().GetName(*Game->Planets().Find(Copy)).ToString(), FString(TEXT("L'autre")));
		TestTrue(TEXT("Dans la corbeille, ses fichiers sont là"), Game->Planets().GetPlanets(true).Num() == 1 && IFileManager::Get().FileExists(*Game->Planets().GetPath(Id, Number)));
		TestTrue(TEXT("Elle revient entière"), Game->Planets().Restore(Id) && Load(Id, Number) == Good);

		Game->Planets().Trash(Id);
		const_cast<FEvoPlanetEntry*>(Kept())->TrashedAt = FDateTime::UtcNow() - FTimespan::FromDays(EvoRetention::TrashDays + 1);
		Game->Planets().NamePlanet(Copy, TEXT("Toujours là"));
		const FString Path = Game->Planets().GetPath(Id, Number);
		Reopen();
		Game->Planets().Settle();
		TestTrue(TEXT("Un mois plus tard, elle est partie avec ses fichiers, sans l'autre"), !Kept() && !IFileManager::Get().FileExists(*Path) && Game->Planets().Find(Copy));
	});

	It(TEXT("Quarante moments gardés tiennent en huit fichiers : le dernier, le dernier d'avant un changement et ceux que le joueur a demandés restent"), [this]()
	{
		const EEvoMomentKind Kinds[] = { EEvoMomentKind::Auto, EEvoMomentKind::Auto, EEvoMomentKind::Born, EEvoMomentKind::Auto, EEvoMomentKind::BeforeChange, EEvoMomentKind::Era, EEvoMomentKind::Auto, EEvoMomentKind::Kept,
			EEvoMomentKind::First, EEvoMomentKind::Left };
		int32 LastBefore = 0;
		for (int32 I = 0; I < 40; ++I)
		{
			Game->Simulation().RunFor(0.5f);
			const EEvoMomentKind Kind = Kinds[I % UE_ARRAY_COUNT(Kinds)];
			if (!TestTrue(FString::Printf(TEXT("Moment %d gardé"), I + 1), Game->Planets().KeepNow(Game->GetWorld(), Kind))) { return; }
			if (Kind == EEvoMomentKind::BeforeChange) { LastBefore = Kept()->GetNewest()->Number; }
			int32 Turning = 0;
			for (const FEvoMomentCard& M : Kept()->Moments) { Turning += M.Weight <= 1; }
			TestTrue(FString::Printf(TEXT("Après %d : %d moments, dont %d qui tournent"), I + 1, Kept()->Moments.Num(), Turning),
				Kept()->Moments.Num() <= EvoRetention::MaxMoments && Turning <= EvoRetention::MaxTurning && Kept()->GetNewest()->Kind == Kind);
			TestTrue(TEXT("Le dernier monde d'avant un changement est là"), LastBefore == 0 || (Kept()->GetBefore() && Kept()->GetBefore()->Number == LastBefore));
		}
		TestGreaterEqual(TEXT("Moments demandés par le joueur encore là"), Kept()->Moments.FilterByPredicate([](const FEvoMomentCard& M) { return M.Kind == EEvoMomentKind::Kept; }).Num(), 4);
	});

	It(TEXT("Une nouvelle partie sur la même graine est une autre planète, avec un autre nom"), [this]()
	{
		Game->Start();
		TestTrue(TEXT("Elle est gardée"), Game->Planets().KeepNow(Game->GetWorld(), EEvoMomentKind::Auto));
		const FEvoPlanetEntry* Now = Game->Planets().GetCurrent();
		if (!TestTrue(TEXT("Deux planètes distinctes"), Now && Kept() && Now->Id != Id && Kept()->Moments.Num() == 1)) { return; }
		TestNotEqual(TEXT("Nom de la nouvelle"), Game->Planets().GetName(*Now).ToString(), Game->Planets().GetName(*Kept()).ToString());
	});

	It(TEXT("Naissance d'une espèce, première, ère et veille d'un grand froid se gardent seules, avec un titre, au pas dont elles parlent"), [this]()
	{
		Game->Planets().bLandmarks = true;
		Game->Planets().LandmarkEvery = 0.;
		TSet<EEvoMomentKind> Seen;
		auto Look = [&](const FString& When)
		{
			const FEvoPlanetEntry* Now = Game->Planets().GetCurrent();
			const int32 Last = Now ? Now->GetNewest()->Number : 0;
			const uint32 World = Game->Simulation().ComputeStateChecksum();
			Game->Planets().Tick(0.f);
			Game->Planets().Settle();
			Now = Game->Planets().GetCurrent();
			if (!Now || Now->GetNewest()->Number == Last) { return; }
			const FEvoMomentCard Card = *Now->GetNewest();
			Seen.Add(Card.Kind);
			TestTrue(When + TEXT(" : un titre, un signe, la bonne heure"), !Card.Word.IsEmpty() && !Card.Sign.IsNone() && FMath::IsNearlyEqual(Card.Seconds, Game->Simulation().GetSimTime(), 0.01f));
			TestEqual(When + TEXT(" : monde gardé"), Load(Now->Id, Card.Number), World);
		};
		// A planet that enters an era within its first twenty minutes.
		Game->Start(EvoTest::Sandbox, 56433);
		for (int32 I = 0; I < 120; ++I) { Game->Simulation().RunFor(10.f); Look(FString::Printf(TEXT("À %.0f s"), Game->Simulation().GetSimTime())); }
		// A birth is rare in twenty minutes: the event is written as the simulation writes it.
		FEvoEvent Birth;
		Birth.Type = EEvoEventType::Speciation;
		Birth.Importance = EEvoEventImportance::Major;
		FEvoEventSpecies& Subject = Birth.Species.AddDefaulted_GetRef();
		Subject.SpeciesId = Game->Simulation().GetAllSpecies().Last().Id;
		Subject.Role = EEvoEventRole::Subject;
		Game->Simulation().RecordEvent(Birth);
		Look(TEXT("Naissance"));
		// The eve of the great cold: when the goal that brings it arrives.
		UEvoLevelDefinition* Level = Game->Simulation().GetLevel();
		const int32 Cold = Level->Objectives.IndexOfByPredicate([](const UEvoObjective* One) { return One && One->ClimateDriftPerMinute != 0.f; });
		if (TestNotEqual(TEXT("Rang de l'objectif qui refroidit"), Cold, int32(INDEX_NONE)))
		{
			Game->Planets().Tick(0.f);
			Game->Objectives().StartLevel(Level, Cold, Game->Simulation().GetSimTime());
			Look(TEXT("Veille du froid"));
		}
		for (const EEvoMomentKind Kind : { EEvoMomentKind::Born, EEvoMomentKind::First, EEvoMomentKind::Era, EEvoMomentKind::BeforeCold }) { TestTrue(UEnum::GetValueAsString(Kind) + TEXT(" s'est gardé"), Seen.Contains(Kind)); }
	});

	It(TEXT("Une bousculade d'événements fait un seul moment par minute réelle"), [this]()
	{
		Game->Planets().bLandmarks = true;
		Game->Start(EvoTest::Sandbox, 64352);
		int32 Landmarks = 0;
		for (int32 I = 0; I < 120; ++I)
		{
			auto Count = [this]() { return Game->Planets().GetCurrent() ? Game->Planets().GetCurrent()->Moments.Num() : 0; };
			Game->Simulation().RunFor(10.f);
			const int32 Before = Count();
			Game->Planets().Tick(0.f);
			Game->Planets().Settle();
			Landmarks += Count() > Before;
		}
		TestEqual(TEXT("Moments gardés en quelques secondes"), Landmarks, 1);
	});

	AfterEach([this]()
	{
		Game.Reset();
		Profile.Reset();
	});
}

#endif
