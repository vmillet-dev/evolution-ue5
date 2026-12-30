// Evolution — the tool in the hand of the player, and what they look at: without a screen, a planet to draw on, nor a mouse.

#include "Tests/EvoTestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Planet/EvoSelectionComponent.h"
#include "Powers/EvoPowerDefinition.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Powers/EvoToolComponent.h"
#include "Simulation/EvoHexGrid.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationSubsystem.h"

BEGIN_DEFINE_SPEC(FEvoHandSpec, "Evolution.Gameplay.Main", EvoTest::Quick)
	TUniquePtr<FEvoTestProfile> Profile;
	TUniquePtr<FEvoTestGame> Game;
	UEvoSelectionComponent* Selection = nullptr;
	UEvoToolComponent* Tools = nullptr;
	/** The last answer of the tool to the player. */
	FText Said;

	UEvoSimulation& Sim() const { return Game->Simulation(); }
	bool Take(const TCHAR* Tool)
	{
		Tools->PutDown();
		Tools->Select(Game->Powers().GetAvailablePowers().IndexOfByKey(Game->FindTool(Tool)));
		return TestTrue(FString::Printf(TEXT("%s est en main"), Tool), Tools->GetTool() && Tools->GetTool() == Game->FindTool(Tool));
	}
	/** A land cell with land all around, that far (INDEX_NONE: this planet has none). */
	int32 FindInland(int32 Rings) const
	{
		const TArray<float>& Altitudes = Sim().GetAltitudes();
		for (int32 Cell = 0; Cell < Altitudes.Num(); ++Cell)
		{
			TArray<int32> Around;
			TArray<float> Weights;
			Sim().GetGrid().GatherCellsInRadius(Cell, Rings, Around, Weights, 0.f);
			if (!Around.ContainsByPredicate([&Altitudes](int32 Near) { return Altitudes[Near] < 0.f; }))
			{
				return Cell;
			}
		}
		return INDEX_NONE;
	}
END_DEFINE_SPEC(FEvoHandSpec)

void FEvoHandSpec::Define()
{
	BeforeEach([this]()
	{
		Profile = MakeUnique<FEvoTestProfile>();
		Game = MakeUnique<FEvoTestGame>();
		Game->StartFree(1000);
		APlayerController* Player = Game->GetWorld()->SpawnActor<APlayerController>();
		Selection = NewObject<UEvoSelectionComponent>(Player);
		Tools = NewObject<UEvoToolComponent>(Player);
		Tools->OnSaid.BindLambda([this](const FText& Text, float) { Said = Text; });
		Said = FText::GetEmpty();
	});

	It(TEXT("Échap défait un pas à la fois : la confirmation, la zone posée, l'outil"), [this]()
	{
		const int32 Cell = Game->GetCrowdedCell();
		if (!Take(TEXT("DA_Power_Meteor")))
		{
			return;
		}
		const uint32 World = Sim().ComputeStateChecksum();
		Tools->Press(Cell, false);
		TestTrue(TEXT("Une météorite attend un second clic"), Tools->IsAwaitingConfirmation() && !Tools->GetWarning().IsEmpty());
		TestEqual(TEXT("La zone annoncée"), Tools->GetAimCell(), Cell);
		TestTrue(TEXT("Échap retire la confirmation"), Tools->GiveUp() && !Tools->IsAwaitingConfirmation() && Tools->GetTool());
		TestEqual(TEXT("État du monde, rien n'est tombé"), Sim().ComputeStateChecksum(), World);
		TestTrue(TEXT("Puis l'outil"), Tools->GiveUp() && !Tools->GetTool());
		TestFalse(TEXT("La main vide n'a rien à rendre"), Tools->GiveUp());

		if (!Take(TEXT("DA_Power_Lab")))
		{
			return;
		}
		Tools->Press(Cell, false);
		TestEqual(TEXT("La zone du laboratoire est posée"), Tools->GetPlacedCell(), Cell);
		TestTrue(TEXT("Échap la retire, l'outil reste"), Tools->GiveUp() && Tools->GetPlacedCell() == INDEX_NONE && Tools->GetTool());
	});

	It(TEXT("Le second clic frappe là où le premier l'avait annoncé ; oublié, il ne frappe plus"), [this]()
	{
		const int32 Cell = Game->GetCrowdedCell(), Beside = Sim().GetGrid().GetNeighbors(Cell)[0];
		if (!Take(TEXT("DA_Power_Meteor")))
		{
			return;
		}
		Tools->Press(Cell, false);
		// Four seconds and a little: nobody answered.
		Game->Clock().SetTimeSpeed(EEvoTimeSpeed::Paused);
		const double Asked = Game->GetWorld()->GetTimeSeconds();
		while (Game->GetWorld()->GetTimeSeconds() < Asked + 4.2)
		{
			Game->Frame(0.2f);
			Tools->Follow(INDEX_NONE, true, 0.2f);
		}
		TestFalse(TEXT("La confirmation est encore attendue"), Tools->IsAwaitingConfirmation());
		Tools->Press(Cell, false);
		TestEqual(TEXT("Météorites en route après un premier clic"), Game->Powers().GetPendingImpacts().Num(), 0);
		Tools->Press(Beside, false);
		const TArray<FEvoPendingImpact>& Falling = Game->Powers().GetPendingImpacts();
		if (TestEqual(TEXT("Météorites en route après le second"), Falling.Num(), 1))
		{
			TestEqual(TEXT("Elle tombe là où le premier clic l'annonçait"), Falling[0].Cell, Cell);
		}
		TestFalse(TEXT("Une autre météorite est déjà annoncée"), Tools->IsAwaitingConfirmation());
	});

	It(TEXT("Un geste rapide ne laisse aucun trou, et s'annule d'un seul coup"), [this]()
	{
		if (!Take(TEXT("DA_Power_Raise")))
		{
			return;
		}
		FEvoBrush Brush;
		Brush.Radius = 0.f;
		Brush.Strength = 1.f;
		Brush.Softness = 0.f;
		Game->Powers().SetBrush(Brush);
		const int32 From = FindInland(4);
		if (!TestNotEqual(TEXT("Une terre assez large"), From, int32(INDEX_NONE)))
		{
			return;
		}
		// Four cells further, in one frame.
		int32 To = From;
		for (int32 Step = 0; Step < 4; ++Step)
		{
			To = Sim().GetGrid().GetNeighbors(To)[0];
		}
		const TArray<float> Before(Sim().GetAltitudes());
		Tools->Press(From, false);
		Tools->Follow(To, true, 1.f / 60.f);
		Tools->Release();
		int32 Raised = 0;
		for (int32 Cell = 0; Cell < Before.Num(); ++Cell)
		{
			Raised += Sim().GetAltitudes()[Cell] > Before[Cell];
		}
		const FVector3f A = Sim().GetGrid().GetCellCenter(From), B = Sim().GetGrid().GetCellCenter(To);
		int32 Holes = 0;
		for (int32 Step = 0; Step <= 100; ++Step)
		{
			const int32 Cell = Sim().GetGrid().FindNearestCell(FMath::Lerp(A, B, Step / 100.f).GetSafeNormal(), From);
			Holes += Sim().GetAltitudes()[Cell] <= Before[Cell];
		}
		TestTrue(TEXT("Le trait couvre plusieurs cases"), Raised >= 5);
		TestEqual(TEXT("Cases oubliées sur la ligne"), Holes, 0);
		TestEqual(TEXT("Traits à annuler"), Game->Powers().GetUndoCount(), 1);
		Tools->Undo();
		TestTrue(TEXT("Le relief d'avant"), Sim().GetAltitudes() == Before);
		TestFalse(TEXT("Le joueur en est averti"), Said.IsEmpty());
	});

	It(TEXT("Un trait s'arrête au bord d'un panneau, et sa zone reste en vue pendant qu'on règle l'outil"), [this]()
	{
		if (!Take(TEXT("DA_Power_Raise")))
		{
			return;
		}
		const int32 Cell = FindInland(3);
		Tools->Follow(Cell, true, 0.1f);
		Tools->Press(Cell, false);
		Tools->Follow(INDEX_NONE, false, 1.f);
		const TArray<float> Then(Sim().GetAltitudes());
		TestEqual(TEXT("La dernière case visée reste le sujet"), Tools->GetAimCell(), Cell);
		TestTrue(TEXT("Ses conséquences aussi"), Tools->HasStakes());
		Tools->Follow(Cell, true, 1.f);
		TestTrue(TEXT("De retour sur la planète, le trait ne reprend pas seul"), Sim().GetAltitudes() == Then);
		Tools->Follow(INDEX_NONE, true, 0.1f);
		TestEqual(TEXT("Case visée, souris dans le ciel"), Tools->GetAimCell(), int32(INDEX_NONE));
	});

	It(TEXT("Un outil que la recherche n'a pas ouvert reste à sa place, et dit pourquoi"), [this]()
	{
		Game->Start();
		const TArray<UEvoPowerDefinition*>& All = Game->Powers().GetAvailablePowers();
		const int32 Closed = All.IndexOfByPredicate([this](const UEvoPowerDefinition* Tool) { return Game->Powers().IsToolLocked(Tool); });
		if (!TestNotEqual(TEXT("Un outil fermé au premier jour"), Closed, int32(INDEX_NONE)) || !Take(TEXT("DA_Power_Raise")))
		{
			return;
		}
		const int32 Held = Tools->GetIndex();
		Tools->Select(Closed);
		TestEqual(TEXT("L'outil en main"), Tools->GetIndex(), Held);
		TestTrue(TEXT("La raison nomme l'outil"), Said.ToString().Contains(All[Closed]->DisplayName.ToString()));
	});

	It(TEXT("Deux colonies partent de l'espèce regardée, qui reste sous les yeux du joueur"), [this]()
	{
		Selection->StartOver();
		const FEvoSpecies* Most = Sim().FindSpecies(Selection->GetInspectedSpecies());
		if (!TestTrue(TEXT("L'espèce la plus nombreuse est regardée d'abord"), Most && Most->Population > 0) || !Take(TEXT("DA_Power_Pair")))
		{
			return;
		}
		const int32 Animals = Sim().GetTotalPopulation(), A = Game->GetCrowdedCell(), B = FindInland(1);
		Tools->Press(A, false);
		TestEqual(TEXT("Animaux après le premier site"), Sim().GetTotalPopulation(), Animals);
		TestFalse(TEXT("Le second site est demandé"), Said.IsEmpty());
		// The player looks at another species meanwhile: the colonies stay those announced.
		Selection->SetInspectedSpecies(INDEX_NONE);
		Tools->Press(B, false);
		TestGreaterThan(TEXT("Animaux après le second"), Sim().GetTotalPopulation(), Animals);
		TestEqual(TEXT("L'espèce regardée"), Selection->GetInspectedSpecies(), Most->Id);
		TestNull(TEXT("L'outil est posé"), Tools->GetTool());
	});

	It(TEXT("Une autre planète ne garde rien de ce qui était choisi"), [this]()
	{
		const int32 Animal = Sim().GetCreatures()[0].Id;
		Selection->SelectCreature(Animal);
		TestEqual(TEXT("L'animal choisi"), Selection->GetSelectedCreature(), Animal);
		TestEqual(TEXT("Son espèce est regardée"), Selection->GetInspectedSpecies(), Sim().FindCreature(Animal)->SpeciesId);
		if (!Take(TEXT("DA_Power_Meteor")))
		{
			return;
		}
		Tools->Press(Game->GetCrowdedCell(), false);
		Tools->StartOver();
		Selection->StartOver();
		TestTrue(TEXT("Main vide, rien d'annoncé, rien de visé"), !Tools->GetTool() && !Tools->IsAwaitingConfirmation() && Tools->GetAimCell() == INDEX_NONE);
		TestEqual(TEXT("Animal choisi"), Selection->GetSelectedCreature(), int32(INDEX_NONE));
		Selection->SelectCreature(1 << 30);
		TestEqual(TEXT("Un animal qui n'existe pas"), Selection->GetSelectedCreature(), int32(INDEX_NONE));
	});

	AfterEach([this]()
	{
		Selection = nullptr;
		Tools = nullptr;
		Game.Reset();
		Profile.Reset();
	});
}

#endif
