// Evolution — which moments of a planet stay: rules on cards alone, without a file nor a world.

#include "Tests/EvoTestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Save/EvoRetention.h"

BEGIN_DEFINE_SPEC(FEvoRetentionSpec, "Evolution.Rapide.Retention", EvoTest::Quick)
	FEvoPlanetEntry Planet;

	/** A moment kept at that second of the planet, after those that are there. */
	void Add(EEvoMomentKind Kind, float Seconds, int32 Animals = 100)
	{
		FEvoMomentCard& Moment = Planet.Moments.AddDefaulted_GetRef();
		Moment.Planet = Planet.Id;
		Moment.Number = Planet.Moments.Num();
		Moment.Kind = Kind;
		Moment.Weight = EvoRetention::GetWeight(Kind);
		Moment.Seconds = Seconds;
		Moment.Individuals = Animals;
		Moment.Bytes = 10;
		Moment.SavedAt = FDateTime(2026, 1, 1) + FTimespan::FromMinutes(Moment.Number);
		Moment.Setup.GameId = 1;
	}
	void ExpectLeaving(const TCHAR* What, const TArray<int32>& Expected)
	{
		const TArray<int32> Actual = EvoRetention::ChooseLeaving(Planet);
		TestEqual(What, FString::JoinBy(Actual, TEXT(" "), [](int32 One) { return LexToString(One); }), FString::JoinBy(Expected, TEXT(" "), [](int32 One) { return LexToString(One); }));
	}
END_DEFINE_SPEC(FEvoRetentionSpec)

void FEvoRetentionSpec::Define()
{
	BeforeEach([this]()
	{
		Planet = FEvoPlanetEntry();
		Planet.Id = 7;
	});

	It(TEXT("Trois moments automatiques se suivent, le plus ancien laisse sa place"), [this]()
	{
		for (const float Seconds : { 10.f, 20.f, 30.f })
		{
			Add(EEvoMomentKind::Auto, Seconds);
		}
		ExpectLeaving(TEXT("À trois"), {});
		Add(EEvoMomentKind::Auto, 40.f);
		ExpectLeaving(TEXT("À quatre"), { 1 });
	});

	It(TEXT("Temps arrêté ou planète vide, le même monde gardé de nouveau remplace le précédent, pas un jour plus ancien"), [this]()
	{
		Add(EEvoMomentKind::Auto, 10.f);
		Add(EEvoMomentKind::Auto, 20.f);
		Add(EEvoMomentKind::Auto, 30.f);
		Add(EEvoMomentKind::Auto, 30.f);
		ExpectLeaving(TEXT("Temps arrêté"), { 3 });
		Planet.Moments.Reset();
		Add(EEvoMomentKind::Auto, 10.f);
		Add(EEvoMomentKind::Auto, 20.f, 0);
		Add(EEvoMomentKind::Auto, 30.f, 5);
		Add(EEvoMomentKind::Auto, 40.f, 0);
		ExpectLeaving(TEXT("Plus rien ne vit"), { 2 });
	});

	It(TEXT("Au-delà de huit, le plus léger part, puis le plus proche d'un voisin, jamais le dernier ni le monde d'avant"), [this]()
	{
		Add(EEvoMomentKind::BeforeChange, 5.f);
		Add(EEvoMomentKind::Kept, 100.f);
		Add(EEvoMomentKind::Kept, 200.f);
		Add(EEvoMomentKind::Kept, 201.f);
		Add(EEvoMomentKind::Kept, 400.f);
		Add(EEvoMomentKind::Kept, 500.f);
		Add(EEvoMomentKind::Kept, 600.f);
		Add(EEvoMomentKind::Kept, 700.f);
		ExpectLeaving(TEXT("À huit"), {});
		Add(EEvoMomentKind::Kept, 800.f);
		// The world of before weighs less than all of them, and stays: the two that are one second apart are asked first.
		ExpectLeaving(TEXT("À neuf"), { 3 });
		Planet.Moments[4].Kind = EEvoMomentKind::Era;
		Planet.Moments[4].Weight = EvoRetention::GetWeight(EEvoMomentKind::Era);
		ExpectLeaving(TEXT("Une ère pèse moins qu'un moment demandé"), { 5 });
	});

	It(TEXT("Pour faire de la place, les plus anciens moments automatiques partent tous ceux qu'il faut, ou aucun"), [this]()
	{
		Add(EEvoMomentKind::Auto, 10.f);
		Add(EEvoMomentKind::Kept, 20.f);
		Add(EEvoMomentKind::Auto, 30.f);
		Add(EEvoMomentKind::Auto, 40.f);
		const TConstArrayView<FEvoPlanetEntry> All(&Planet, 1);
		TestEqual(TEXT("Un seul suffit"), EvoRetention::ChooseForRoom(All, [](int64 Freed) { return Freed >= 10; }).Num(), 1);
		const TArray<EvoRetention::FPlace> Two = EvoRetention::ChooseForRoom(All, [](int64 Freed) { return Freed >= 20; });
		TestTrue(TEXT("Deux sont nécessaires, du plus ancien au plus récent"), Two.Num() == 2 && Two[0].Number == 1 && Two[1].Number == 3);
		TestTrue(TEXT("Le dernier moment d'une planète ne part jamais, et rien ne part pour rien"), EvoRetention::ChooseForRoom(All, [](int64 Freed) { return Freed >= 30; }).IsEmpty());
	});
}

#endif
