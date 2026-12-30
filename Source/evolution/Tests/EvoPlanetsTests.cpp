// Evolution — the planets kept by the player: what is announced is on the disk.

#include "Tests/EvoTestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Save/EvoPlanetSubsystem.h"
#include "Save/EvoStore.h"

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

	AfterEach([this]()
	{
		Game.Reset();
		Profile.Reset();
	});
}

#endif
