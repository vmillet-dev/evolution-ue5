// Evolution — how the animals are drawn: a body from its genome, and the herd on the planet, without a screen.

#include "Tests/EvoTestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Creatures/EvoCreatureAssembly.h"
#include "Creatures/EvoCreatureLook.h"
#include "Creatures/EvoCreatureRendererComponent.h"
#include "Creatures/EvoSkinCrowd.h"
#include "Debug/EvoPodium.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Genetics/EvoGenomeConfig.h"
#include "HAL/IConsoleManager.h"
#include "Misc/Crc.h"
#include "Planet/EvoFloraSet.h"
#include "Planet/EvoOrbitCameraPawn.h"
#include "Planet/EvoPlanet.h"
#include "Simulation/EvoHexGrid.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoSimulationLab.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Simulation/EvoSpeciesArchetype.h"

BEGIN_DEFINE_SPEC(FEvoDrawingSpec, "Evolution.Rapide.Dessin", EvoTest::Quick)
	TUniquePtr<FEvoTestProfile> Profile;
	TUniquePtr<FEvoTestGame> Game;
	AEvoPlanet* Planet = nullptr;
	AEvoOrbitCameraPawn* Camera = nullptr;

	UEvoSimulation& Sim() const { return Game->Simulation(); }
	const UEvoCreatureRendererComponent& Animals() const { return *Planet->GetCreatureRenderer(); }
	/** The planet as the game shows it, and the camera of the player over a cell. The time of the animals stands still. */
	bool ShowPlanet(int32 Cell, float Altitude)
	{
		UWorld* World = Game->GetWorld();
		Planet = World->SpawnActor<AEvoPlanet>(LoadClass<AEvoPlanet>(nullptr, TEXT("/Game/Blueprints/BP_Planet.BP_Planet_C")));
		Camera = World->SpawnActor<AEvoOrbitCameraPawn>(LoadClass<AEvoOrbitCameraPawn>(nullptr, TEXT("/Game/Blueprints/BP_OrbitCamera.BP_OrbitCamera_C")));
		Game->AddPlayer();
		if (!TestNotNull(TEXT("La planète"), Planet) || !TestNotNull(TEXT("La caméra"), Camera))
		{
			return false;
		}
		World->GetFirstPlayerController()->Possess(Camera);
		Camera->JumpTo(Planet->GetCellNormal(Cell), Altitude);
		Game->Clock().SetTimeSpeed(EEvoTimeSpeed::Paused);
		Game->Frames(3);
		return true;
	}
	/** Everything a body sends to its meshes. */
	uint32 Draw(const FEvoCreatureLook& Look, const FEvoGenome& Genome, const FEvoBodyPlan& Body) const
	{
		FEvoCreaturePose Pose;
		Pose.WalkAmount = 0.5f;
		FEvoDrawChunk Chunk;
		Chunk.Reset(Look.CountBuffers());
		EvoAssembly::Append(Look, Genome, Body, Pose, FEvoCreaturePlacement(), Chunk);
		uint32 Out = 0;
		for (const FEvoInstanceBuffer& Buffer : Chunk.Buffers)
		{
			Out = FCrc::MemCrc32(Buffer.Instances.GetData(), Buffer.Instances.Num() * sizeof(FInstancedStaticMeshInstanceData), Out);
			Out = FCrc::MemCrc32(Buffer.Data.GetData(), Buffer.Data.Num() * sizeof(float), Out);
		}
		return Out;
	}
	double GetTurnTo(int32 Animal, const FVector& Ahead) const
	{
		FVector Heading;
		Animals().GetCreatureHeading(Animal, Heading);
		return FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Heading | Ahead, -1., 1.)));
	}
END_DEFINE_SPEC(FEvoDrawingSpec)

void FEvoDrawingSpec::Define()
{
	BeforeEach([this]()
	{
		Profile = MakeUnique<FEvoTestProfile>();
		Game = MakeUnique<FEvoTestGame>();
		Game->StartFree(1000);
	});

	It(TEXT("Un gène qui change le dessin d'un corps est annoncé visible"), [this]()
	{
		const UEvoGenomeConfig& Config = *Sim().GetGenomeConfig();
		for (int32 Archetype = 0; Archetype < Sim().GetNumArchetypes(); ++Archetype)
		{
			const UEvoCreatureVisualSet* Set = Sim().GetArchetype(Archetype)->Visuals;
			if (!TestNotNull(TEXT("L'apparence"), Set))
			{
				continue;
			}
			FEvoCreatureLook Look;
			Look.Read(*Set, Config);
			TArray<int32> Visible;
			Look.GetVisibleGenes(Visible);
			const FEvoGenome Founder = Sim().MakeFounderGenome(Archetype);
			const FEvoBodyPlan Body = Sim().ComputePhenotype(Founder, Archetype).Body;
			int32 Changing = 0;
			for (int32 Gene = 0; Gene < Config.NumGenes(); ++Gene)
			{
				FEvoGenome Low = Founder, High = Founder;
				Low.Genes[Gene] = 0.1f;
				High.Genes[Gene] = 0.9f;
				// Its breath moves the body, and is not a trait one tells an animal by.
				if (Gene == Look.BreathRateGene || Gene == Look.BreathDepthGene || Draw(Look, Low, Body) == Draw(Look, High, Body))
				{
					continue;
				}
				++Changing;
				TestTrue(FString::Printf(TEXT("%s, le gène %s est annoncé"), *Set->GetName(), *Config.Genes[Gene].Id.ToString()), Visible.Contains(Gene));
			}
			TestGreaterThan(Set->GetName() + TEXT(", gènes qui se voient"), Changing, 3);
		}
	});

	It(TEXT("Une taille double fait un corps deux fois plus long, plus haut et plus loin devant"), [this]()
	{
		const UEvoCreatureVisualSet& Set = *Sim().GetArchetype(0)->Visuals;
		FEvoCreatureLook Look;
		Look.Read(Set, *Sim().GetGenomeConfig());
		const FEvoBodyPlan& Body = Sim().GetCreatures()[0].Phenotype.Body;
		const FEvoBodyExtent One = Look.Measure(Body, 1.f), Two = Look.Measure(Body, 2.f);
		for (const TPair<float, float>& Pair : { MakeTuple(One.HalfLength, Two.HalfLength), MakeTuple(One.Middle, Two.Middle), MakeTuple(One.Ahead, Two.Ahead), MakeTuple(One.Behind, Two.Behind), MakeTuple(One.Top, Two.Top) })
		{
			TestNearlyEqual(TEXT("Mesure"), Pair.Value, 2.f * Pair.Key, 1e-3f * Pair.Key);
		}
		TestTrue(TEXT("La tête levée dépasse le milieu du corps"), One.Top > One.Middle && One.Ahead > 0.f && One.Behind > 0.f);
	});

	It(TEXT("Un adulte ordinaire fait le tiers d'un arbre : ni géant dans la forêt, ni perdu dans l'herbe"), [this]()
	{
		const UEvoFloraSet* Flora = LoadObject<UEvoFloraSet>(nullptr, TEXT("/Game/Data/DA_Flora.DA_Flora"));
		if (!TestNotNull(TEXT("La flore du jeu"), Flora))
		{
			return;
		}
		// Everything is relative to the distance between two cells.
		float Tree = 0.f;
		int32 Kinds = 0;
		for (const FEvoFloraType& Type : Flora->Types)
		{
			if (Type.Layer == EEvoFloraLayer::Canopy)
			{
				Tree += Type.Size;
				++Kinds;
			}
		}
		if (!TestGreaterThan(TEXT("Sortes d'arbres"), Kinds, 0))
		{
			return;
		}
		Tree /= Kinds;
		for (int32 Archetype = 0; Archetype < Sim().GetNumArchetypes(); ++Archetype)
		{
			const UEvoCreatureVisualSet& Set = *Sim().GetArchetype(Archetype)->Visuals;
			FEvoCreatureLook Look;
			Look.Read(Set, *Sim().GetGenomeConfig());
			const FEvoGenome Founder = Sim().MakeFounderGenome(Archetype);
			const float Share = Look.Measure(Sim().ComputePhenotype(Founder, Archetype).Body, Look.GetScale(Founder, 1.f, 1.f, 1.f)).Top / Tree;
			TestTrue(FString::Printf(TEXT("%s : un adulte, tête levée, fait %.0f %% d'un arbre (30 à 40)"), *Set.GetName(), 100.f * Share), Share > 0.3f && Share < 0.4f);
		}
	});

	It(TEXT("Chaque vivant est dessiné, un mort s'efface en un peu plus d'une seconde"), [this]()
	{
		const int32 Cell = Game->GetCrowdedCell();
		if (!ShowPlanet(Cell, 2.f))
		{
			return;
		}
		const int32 Drawn = Animals().GetDrawnCreatures();
		const FEvoCreature* One = Sim().GetCreatures().FindByPredicate([Cell](const FEvoCreature& C) { return C.bAlive && C.Cell == Cell; });
		if (!TestGreaterThan(TEXT("Animaux dessinés"), Drawn, 0) || !TestNotNull(TEXT("Un animal sous la caméra"), One))
		{
			return;
		}
		FEvoSimulationLab(Sim()).Kill(One->Id);
		Game->Frames(6, 0.1f);
		TestEqual(TEXT("Corps dessinés tant que le mort s'efface"), Animals().GetDrawnCreatures(), Drawn);
		Game->Frames(8, 0.1f);
		TestEqual(TEXT("Corps dessinés ensuite"), Animals().GetDrawnCreatures(), Drawn - 1);
	});

	It(TEXT("Une peau entière naît avec l'image de son animal et s'en va avec elle : un mort n'en laisse aucune debout"), [this]()
	{
		const int32 Cell = Game->GetCrowdedCell();
		if (!ShowPlanet(Cell, 2.f))
		{
			return;
		}
		// One of them holds its young, which is drawn after all the others.
		TArray<int32> Here;
		for (const FEvoCreature& Each : Sim().GetCreatures())
		{
			if (Each.bAlive && Each.Cell == Cell && Each.Archetype == 0)
			{
				Here.Add(Each.Id);
			}
		}
		if (!TestGreaterThan(TEXT("Animaux sous la caméra"), Here.Num(), 2))
		{
			return;
		}
		FEvoSimulationLab Lab(Sim());
		const TArray<EvoPodium::FBody> Bodies = EvoPodium::MakeBodies(*Sim().GetGenomeConfig());
		Lab.SetGenome(Here[0], Bodies.FindByPredicate([](const EvoPodium::FBody& Each) { return Each.Name == TEXT("Bipède à mains"); })->Genome);
		for (const int32 Id : { Here[0], Here[1] })
		{
			Lab.Place(Id, Cell, static_cast<uint8>(EEvoHabitatLayer::Ground));
		}
		Lab.MakeYoung(Here[1], Here[0], 0.05f);
		Lab.TakeYoung(Here[0], Here[1]);
		Lab.StepCreatures(Sim().GetConfig()->ApproachSteps + FMath::Max(1, Sim().GetConfig()->GraspSteps));
		const FEvoCreature* Young = Sim().FindCreature(Here[1]);
		TestTrue(TEXT("L'un d'eux porte son petit"), Young && Young->CarrierId == Here[0]);
		Game->Frame();
		auto CountSkins = [this]()
		{
			TSet<const FEvoSkinWearer*> Out;
			for (const FEvoSkinPiece& Piece : Animals().GetSkins().GetPieces())
			{
				for (const FEvoSkinPiece::FRow& Row : Piece.Rows)
				{
					Out.Add(Row.Wearer);
				}
				TestEqual(Piece.Mesh->GetName() + TEXT(", animaux qui la portent"), Piece.Mesh->GetInstanceCount(), Piece.Rows.Num());
			}
			return Out.Num();
		};
		IConsoleVariable& Whole = *IConsoleManager::Get().FindConsoleVariable(TEXT("evo.WholeSkin"));
		const int32 Drawn = Animals().GetDrawnCreatures();
		TestEqual(TEXT("Peaux, éteintes par défaut"), CountSkins(), 0);
		Whole.Set(1, ECVF_SetByCode);
		Game->Frame();
		if (Animals().GetSkins().IsReady())
		{
			TestEqual(TEXT("Peaux, une par animal dessiné"), CountSkins(), Drawn);
			Lab.Kill(Here[2]);
			Game->Frame();
			TestEqual(TEXT("Peaux, dès l'image où l'un d'eux meurt"), CountSkins(), Drawn - 1);
			Camera->JumpTo(-Planet->GetCellNormal(Cell), 2.f);
			Game->Frames(3);
			TestEqual(TEXT("Peaux, de l'autre côté de la planète"), CountSkins(), Animals().GetDrawnCreatures());
		}
		else
		{
			AddInfo(TEXT("Sans pièces d'animaux, rien à regarder : lancer .\\Tools\\Models.ps1 une fois."));
		}
		Whole.Set(0, ECVF_SetByCode);
		Game->Frame();
		TestEqual(TEXT("Peaux, une fois éteintes"), CountSkins(), 0);
	});

	It(TEXT("Un animal se tourne peu à peu vers l'endroit où il va"), [this]()
	{
		const int32 Cell = Game->GetCrowdedCell();
		const FEvoCreature& One = *Sim().GetCreatures().FindByPredicate([Cell](const FEvoCreature& C) { return C.bAlive && C.Cell == Cell; });
		const int32 Id = One.Id;
		FEvoSimulationLab Lab(Sim());
		Lab.Place(Id, Cell, static_cast<uint8>(EEvoHabitatLayer::Ground));
		if (!ShowPlanet(Cell, 0.1f))
		{
			return;
		}
		FVector Before;
		Animals().GetCreatureHeading(Id, Before);
		// Towards the neighbour furthest behind it.
		int32 Behind = INDEX_NONE;
		double Least = 2.;
		for (const int32 Near : Sim().GetGrid().GetNeighbors(Cell))
		{
			const double Ahead = (Planet->GetCellWorldPosition(Near) - Planet->GetCellWorldPosition(Cell)).GetSafeNormal() | Before;
			if (Sim().IsCellLayerOpen(Near, static_cast<int32>(EEvoHabitatLayer::Ground)) && Ahead < Least)
			{
				Least = Ahead;
				Behind = Near;
			}
		}
		if (!TestTrue(TEXT("Il part"), Behind != INDEX_NONE && Lab.StartMove(Id, Behind, static_cast<uint8>(EEvoHabitatLayer::Ground))))
		{
			return;
		}
		Game->Frame();
		const double First = GetTurnTo(Id, Before);
		Game->Frames(300);
		const double Whole = GetTurnTo(Id, Before);
		TestTrue(FString::Printf(TEXT("Il se retourne : %.0f degrés en tout, %.1f à la première image"), Whole, First), Whole > 60. && First > 0. && First < 0.25 * Whole);
	});

	It(TEXT("Ce que font les animaux se montre près de la caméra, dans la réserve prévue, et pas de loin"), [this]()
	{
		if (!ShowPlanet(Game->GetCrowdedCell(), 0.05f))
		{
			return;
		}
		int32 Room = 0;
		for (int32 Archetype = 0; Archetype < Sim().GetNumArchetypes(); ++Archetype)
		{
			const UEvoCreatureVisualSet* Set = Sim().GetArchetype(Archetype)->Visuals;
			Room += Set ? Set->MaxBehaviourParticles * Set->BehaviourEffects.Num() : 0;
		}
		Game->Clock().SetTimeSpeed(EEvoTimeSpeed::Normal);
		int32 Most = 0;
		for (int32 Frame = 0; Frame < 120; ++Frame)
		{
			Game->Frame();
			Most = FMath::Max(Most, Animals().GetBehaviourParticles());
		}
		TestTrue(FString::Printf(TEXT("De près, %d grains pour %d places"), Most, Room), Most > 0 && Most <= Room);
		// They go on living: the last grains fade, and nothing new comes.
		Camera->JumpTo(-Planet->GetCellNormal(Game->GetCrowdedCell()), 3.f);
		Game->Frames(100, 0.1f);
		TestEqual(TEXT("Grains, de l'autre côté de la planète"), Animals().GetBehaviourParticles(), 0);
	});

	AfterEach([this]()
	{
		Planet = nullptr;
		Camera = nullptr;
		Game.Reset();
		Profile.Reset();
	});
}

#endif
