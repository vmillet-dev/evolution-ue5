// Evolution — what is left to eat in a cell can be seen in it: its plants, whole or eaten, its insects, and what the player has planted.

#include "Tests/EvoTestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Algo/MaxElement.h"
#include "AssetRegistry/AssetData.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Planet/EvoCellParticlesComponent.h"
#include "Planet/EvoFloraSet.h"
#include "Planet/EvoInstancedMeshComponent.h"
#include "Planet/EvoOrbitCameraPawn.h"
#include "Planet/EvoPlanet.h"
#include "Planet/EvoVegetationComponent.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationLab.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "UObject/Package.h"

BEGIN_DEFINE_SPEC(FEvoFoodDisplaySpec, "Evolution.Environnement.Aliments", EvoTest::Quick)
	TUniquePtr<FEvoTestProfile> Profile;
	TUniquePtr<FEvoTestGame> Game;
	AEvoPlanet* Planet = nullptr;
	TArray<int32> Every;

	/** What a flora draws of a food over the whole planet: its whole plants, its eaten ones, and how high they all are put end to end (one that shrinks counts for less). */
	struct FShown
	{
		int32 Whole = 0, Eaten = 0;
		double Height = 0., Scale = 0.;
		/** Those that come out of the water, and the cells where there is one. */
		int32 OutOfWater = 0;
		TSet<int32> Cells;
	};

	UEvoSimulation& Sim() const { return Game->Simulation(); }
	/** The flora of the game, then those on trial, if there are any (Docs/Art/FLORE.md). */
	TArray<UEvoFloraSet*> FindFloras() const
	{
		TArray<UEvoFloraSet*> Out = { Planet->GetVegetation()->Flora };
		TArray<FAssetData> Trials;
		IAssetRegistry::GetChecked().GetAssetsByPath(TEXT("/Game/Foliage"), Trials);
		for (const FAssetData& Trial : Trials)
		{
			if (Trial.AssetClassPath == UEvoFloraSet::StaticClass()->GetClassPathName())
			{
				Out.Add(CastChecked<UEvoFloraSet>(Trial.GetAsset()));
			}
		}
		return Out;
	}
	/** Shows nothing but what follows this food or planting, and the trees it hangs from: a model may also serve another plant. */
	const UEvoFloraSet& ShowOnly(const UEvoFloraSet& Flora, FName Id) const
	{
		UEvoFloraSet* Out = DuplicateObject<UEvoFloraSet>(&Flora, GetTransientPackage());
		const bool bHangs = Out->Types.ContainsByPredicate([Id](const FEvoFloraType& Type) { return Type.FoodResource == Id && Type.Anchor == EEvoFloraAnchor::TreeCrown; });
		Out->Types.RemoveAll([Id, bHangs](const FEvoFloraType& Type) { return Type.FoodResource != Id && !(bHangs && Type.Layer == EEvoFloraLayer::Canopy); });
		Planet->GetVegetation()->SetFlora(Out);
		return *Out;
	}
	FShown Look(const UEvoFloraSet& Flora, FName Id) const
	{
		// Long enough for a plant to grow, or to wither.
		Game->Frames(15, 0.1f);
		FShown Out;
		TInlineComponentArray<UEvoInstancedMeshComponent*> Meshes(Planet);
		for (const UEvoInstancedMeshComponent* Mesh : Meshes)
		{
			UStaticMesh* Model = Mesh->GetStaticMesh();
			const bool bWhole = Flora.Types.ContainsByPredicate([Id, Model](const FEvoFloraType& Type) { return Type.FoodResource == Id && (Type.Mesh == Model || Type.Variants.Contains(Model)); });
			const bool bEaten = Flora.Types.ContainsByPredicate([Id, Model](const FEvoFloraType& Type) { return Type.FoodResource == Id && Type.Eaten.Contains(Model); });
			if (Mesh->GetFamily() != EEvoInstanceFamily::Flora || (!bWhole && !bEaten))
			{
				continue;
			}
			for (int32 Index = 0; Index < Mesh->PerInstanceSMData.Num(); ++Index)
			{
				const FMatrix& Place = Mesh->PerInstanceSMData[Index].Transform;
				if (const double Scale = Place.GetScaleVector().Z; Scale > 0.01)
				{
					const double High = Scale * Model->GetBoundingBox().Max.Z;
					Out.Whole += bWhole;
					Out.Eaten += bEaten;
					Out.Height += High;
					Out.Scale += Scale;
					Out.OutOfWater += Place.GetOrigin().Size() + High > Planet->GetWaterRadius();
					Out.Cells.Add(int32(Mesh->PerInstanceSMCustomData[Index * Mesh->NumCustomDataFloats + 3]));
				}
			}
		}
		return Out;
	}
	/** Leaves this share of what every cell can hold of a food. */
	void Leave(int32 Food, float Share) const
	{
		FEvoSimulationLab Lab(Sim());
		for (const int32 Cell : Every)
		{
			Lab.SetStock(Food, Cell, Share * Sim().GetFoodPotential(Food, Cell));
		}
	}
END_DEFINE_SPEC(FEvoFoodDisplaySpec)

void FEvoFoodDisplaySpec::Define()
{
	BeforeEach([this]()
	{
		Profile = MakeUnique<FEvoTestProfile>();
		Game = MakeUnique<FEvoTestGame>();
		Game->StartAlone(EvoTest::Seed);
		Game->Clock().SetTimeSpeed(EEvoTimeSpeed::Paused);
		Planet = Game->GetWorld()->SpawnActor<AEvoPlanet>(LoadClass<AEvoPlanet>(nullptr, TEXT("/Game/Blueprints/BP_Planet.BP_Planet_C")));
		Every.Reset();
		for (int32 Cell = 0; Cell < Sim().GetNumCells(); ++Cell)
		{
			Every.Add(Cell);
		}
		Game->Frame();
	});

	It(TEXT("Sur une planète neuve, où rien n'a été mangé, aucune plante ne paraît mangée"), [this]()
	{
		for (const UEvoFloraSet* Flora : FindFloras())
		{
			for (const TCHAR* Name : { TEXT("Fruit"), TEXT("Leaves"), TEXT("Seeds"), TEXT("Tubers"), TEXT("Algae"), TEXT("Kelp") })
			{
				const FShown Seen = Look(ShowOnly(*Flora, Name), Name);
				const FString What = FString::Printf(TEXT("%s, %s"), *Flora->GetName(), Name);
				TestGreaterThan(What + TEXT(", plantes entières"), Seen.Whole, 50);
				TestEqual(What + TEXT(", plantes mangées"), Seen.Eaten, 0);
			}
		}
	});

	It(TEXT("Une laminaire reste sous l'eau, entière ou mangée, et se voit jusque dans les eaux basses où elle nourrit"), [this]()
	{
		const int32 Food = Sim().FindFood(TEXT("Kelp"));
		for (const UEvoFloraSet* Flora : FindFloras())
		{
			const UEvoFloraSet& Only = ShowOnly(*Flora, TEXT("Kelp"));
			Leave(Food, 1.f);
			const FShown Seen = Look(Only, TEXT("Kelp"));
			int32 Shallow = 0, Bare = 0;
			for (const int32 Cell : Every)
			{
				if (Sim().GetAltitudes()[Cell] > -0.1f && Sim().GetFoodPotential(Food, Cell) > 0.4f * Sim().GetFoodDisplayMax(Food))
				{
					++Shallow;
					Bare += !Seen.Cells.Contains(Cell);
				}
			}
			AddInfo(FString::Printf(TEXT("%s : %d laminaires, %d hors de l'eau ; %d cases d'eau basse qui nourrissent, %d sans rien"), *Flora->GetName(), Seen.Whole, Seen.OutOfWater, Shallow, Bare));
			TestGreaterThan(Flora->GetName() + TEXT(", laminaires dessinées"), Seen.Whole, 100);
			TestEqual(Flora->GetName() + TEXT(", laminaires qui sortent de l'eau"), Seen.OutOfWater, 0);
			if (!Only.Types[0].Eaten.IsEmpty())
			{
				TestGreaterThan(Flora->GetName() + TEXT(", cases d'eau basse qui nourrissent"), Shallow, 0);
				TestEqual(Flora->GetName() + TEXT(", dont celles sans une laminaire"), Bare, 0);
				Leave(Food, 0.f);
				const FShown Eaten = Look(Only, TEXT("Kelp"));
				TestEqual(Flora->GetName() + TEXT(", laminaires mangées qui sortent de l'eau"), Eaten.OutOfWater, 0);
				TestNearlyEqual(Flora->GetName() + TEXT(", échelle des laminaires mangées, contre entières"), Eaten.Scale / Seen.Scale, 1., 0.01);
			}
		}
	});

	It(TEXT("Une case montre ce qu'il lui reste d'un aliment : tout entier, à moitié, plus rien, puis de nouveau tout"), [this]()
	{
		for (const TCHAR* Planted : { TEXT("Lichen"), TEXT("Mushrooms"), TEXT("Cacti") })
		{
			Sim().Plant(Planted, Every, {}, 1.f);
		}
		for (const UEvoFloraSet* Flora : FindFloras())
		{
			for (const TCHAR* Name : { TEXT("Fruit"), TEXT("Leaves"), TEXT("Seeds"), TEXT("Tubers"), TEXT("Algae"), TEXT("Kelp"), TEXT("Lichen"), TEXT("Mushrooms"), TEXT("Cacti"), TEXT("Carcass") })
			{
				const FString What = FString::Printf(TEXT("%s, %s"), *Flora->GetName(), Name);
				const int32 Food = Sim().FindFood(Name);
				if (!TestNotEqual(What + TEXT(", rang parmi les aliments"), Food, int32(INDEX_NONE)))
				{
					continue;
				}
				const UEvoFloraSet& Only = ShowOnly(*Flora, Name);
				FShown Seen[5];
				const float Shares[] = { 1.f, 0.5f, 0.6f, 0.f, 1.f };
				for (int32 Step = 0; Step < 5; ++Step)
				{
					Leave(Food, Shares[Step]);
					Seen[Step] = Look(Only, Name);
				}
				const FShown &Full = Seen[0], &Half = Seen[1], &More = Seen[2], &Empty = Seen[3], &Again = Seen[4];
				AddInfo(FString::Printf(TEXT("%s : %d plantes entières, %d à moitié mangé, %d vide"), *What, Full.Whole, Half.Whole, Empty.Whole));
				if (!TestGreaterThan(What + TEXT(", plantes entières sur une planète pleine"), Full.Whole, 50))
				{
					continue;
				}
				TestEqual(What + TEXT(", plantes entières une fois repoussé"), Again.Whole, Full.Whole);
				if (Only.Types.ContainsByPredicate([Name](const FEvoFloraType& Type) { return Type.FoodResource == Name && !Type.Eaten.IsEmpty(); }))
				{
					TestEqual(What + TEXT(", plantes mangées sur une planète pleine"), Full.Eaten, 0);
					TestNearlyEqual(What + TEXT(", part des plantes entières à moitié mangé"), double(Half.Whole) / Full.Whole, 0.5, 0.15);
					TestEqual(What + TEXT(", plantes en tout à moitié mangé"), Half.Whole + Half.Eaten, Full.Whole);
					// Under a herd it does so all the time: a plant that changed each time would flicker.
					TestEqual(What + TEXT(", plantes entières quand il en revient une bouchée"), More.Whole, Half.Whole);
					TestEqual(What + TEXT(", plantes entières quand il n'en reste rien"), Empty.Whole, 0);
					TestEqual(What + TEXT(", plantes mangées quand il n'en reste rien"), Empty.Eaten, Full.Whole);
				}
				else
				{
					// Fewer plants, or smaller ones.
					TestLessThan(What + TEXT(", hauteur à moitié mangé, contre plein"), Half.Height / Full.Height, 0.9);
					TestLessThan(What + TEXT(", hauteur quand il n'en reste rien, contre à moitié"), Empty.Height / Half.Height, 0.9);
				}
			}
		}
	});

	It(TEXT("Un arbre porte le fruit de son essence, entier ou mangé, et aucun autre"), [this]()
	{
		for (const UEvoFloraSet* Flora : FindFloras())
		{
			// What hangs at the top of a model, 29 cm up: the same place for all of them (Docs/Art/PASSAGE.md).
			const FEvoFloraType* Fruit = Flora->Types.FindByPredicate([](const FEvoFloraType& Type) { return Type.Anchor == EEvoFloraAnchor::TreeCrown; });
			if (!TestNotNull(Flora->GetName() + TEXT(", ce qui pend aux arbres"), Fruit) || !Flora->Types.ContainsByPredicate([](const FEvoFloraType& Type) { return Type.Fruit != nullptr; }))
			{
				continue;
			}
			const UEvoFloraSet& Only = ShowOnly(*Flora, TEXT("Fruit"));
			for (const float Share : { 1.f, 0.f })
			{
				Leave(Sim().FindFood(TEXT("Fruit")), Share);
				Game->Frames(15, 0.1f);
				TInlineComponentArray<UEvoInstancedMeshComponent*> Meshes(Planet);
				/** Where each kind of tree bears fruit, and the one it should be. */
				TArray<TPair<FVector, const UStaticMesh*>> Places;
				TArray<TPair<FVector, const UStaticMesh*>> Hanging;
				for (const UEvoInstancedMeshComponent* Mesh : Meshes)
				{
					const UStaticMesh* Model = Mesh->GetStaticMesh();
					const FEvoFloraType* Tree = Only.Types.FindByPredicate([Model](const FEvoFloraType& Type) { return Type.Fruit && (Type.Mesh == Model || Type.Variants.Contains(Model)); });
					const int32 Eaten = Fruit->Eaten.IndexOfByKey(Model);
					const UStaticMesh* Whole = Eaten == INDEX_NONE ? Model : Eaten == 0 ? Fruit->Mesh.Get() : Fruit->Variants[Eaten - 1].Get();
					const bool bFruit = Fruit->Mesh == Whole || Fruit->Variants.Contains(Whole);
					for (const FInstancedStaticMeshInstanceData& Instance : Mesh->PerInstanceSMData)
					{
						const FTransform Place(Instance.Transform);
						if (Place.GetScale3D().Z < 0.01 || (!Tree && !bFruit))
						{
							continue;
						}
						if (bFruit)
						{
							Hanging.Add({ Place.TransformPosition(FVector(0., 0., Fruit->MeshHeight)), Whole });
							continue;
						}
						for (const UStaticMeshSocket* Socket : Model->Sockets)
						{
							if (Socket->SocketName.GetPlainNameString() == TEXT("Fruit"))
							{
								Places.Add({ Place.TransformPosition(Socket->RelativeLocation), Tree->Fruit });
							}
						}
					}
				}
				int32 Wrong = 0, Borne = 0;
				TSet<const UStaticMesh*> Kinds;
				for (const TPair<FVector, const UStaticMesh*>& One : Hanging)
				{
					if (const auto* Place = Places.FindByPredicate([&One](const TPair<FVector, const UStaticMesh*>& Other) { return FVector::DistSquared(Other.Key, One.Key) < 1.; }))
					{
						++Borne;
						Wrong += Place->Value != One.Value;
						Kinds.Add(One.Value);
					}
				}
				const FString What = FString::Printf(TEXT("%s, arbres %s"), *Flora->GetName(), Share > 0.f ? TEXT("chargés") : TEXT("dépouillés"));
				AddInfo(FString::Printf(TEXT("%s : %d fruits, de %d sortes"), *What, Borne, Kinds.Num()));
				TestGreaterThan(What + TEXT(", fruits à leur place"), Borne, 500);
				TestGreaterThan(What + TEXT(", sortes de fruits"), Kinds.Num(), 2);
				TestEqual(What + TEXT(", fruits d'une autre essence"), Wrong, 0);
			}
		}
	});

	It(TEXT("Ce que le joueur plante se voit là où il l'a planté, plus clairsemé sous un couvert de moitié, et plus du tout sans couvert"), [this]()
	{
		for (const UEvoFloraSet* Flora : FindFloras())
		{
			for (const TCHAR* Name : { TEXT("Thicket"), TEXT("HealingHerbs"), TEXT("DwarfWillows"), TEXT("Reef") })
			{
				const FString What = FString::Printf(TEXT("%s, %s"), *Flora->GetName(), Name);
				const UEvoFloraSet& Only = ShowOnly(*Flora, Name);
				const bool bReef = Name == FStringView(TEXT("Reef"));
				if (bReef && Only.Types[0].Layer != EEvoFloraLayer::Aquatic)
				{
					// The flora of the game still keeps its planted reefs among the land plants, and shows none of them (ROADMAP.md, V5).
					continue;
				}
				TestEqual(What + TEXT(", plantes avant d'en planter"), Look(Only, Name).Whole, 0);
				Sim().Plant(Name, Every, {}, 1.f);
				const FShown All = Look(Only, Name);
				const int32 Full = All.Whole;
				if (bReef)
				{
					TestEqual(What + TEXT(", récifs qui sortent de l'eau"), All.OutOfWater, 0);
				}
				Sim().Plant(Name, Every, {}, -0.5f);
				const int32 Half = Look(Only, Name).Whole;
				Sim().Plant(Name, Every, {}, -0.5f);
				AddInfo(FString::Printf(TEXT("%s : %d plantes, %d sous un couvert de moitié"), *What, Full, Half));
				if (TestGreaterThan(What + TEXT(", plantes sous un plein couvert"), Full, 50))
				{
					TestTrue(What + TEXT(", moins de plantes sous un couvert de moitié"), Half > 0 && Half < 0.9 * Full);
				}
				TestEqual(What + TEXT(", plantes sans couvert"), Look(Only, Name).Whole, 0);
			}
		}
	});

	It(TEXT("Un nuage d'insectes s'éclaircit quand on le mange, et s'en va avec le dernier"), [this]()
	{
		AEvoOrbitCameraPawn* Camera = Game->GetWorld()->SpawnActor<AEvoOrbitCameraPawn>(LoadClass<AEvoOrbitCameraPawn>(nullptr, TEXT("/Game/Blueprints/BP_OrbitCamera.BP_OrbitCamera_C")));
		Game->AddPlayer();
		if (!TestNotNull(TEXT("La caméra"), Camera))
		{
			return;
		}
		Game->GetWorld()->GetFirstPlayerController()->Possess(Camera);
		for (UEvoFloraSet* Flora : FindFloras())
		{
			Planet->GetVegetation()->SetFlora(Flora);
			for (const TCHAR* Name : { TEXT("Insects"), TEXT("Swarm") })
			{
				const FString What = FString::Printf(TEXT("%s, %s"), *Flora->GetName(), Name);
				const int32 Food = Sim().FindFood(Name), Cloud = Flora->Particles.IndexOfByPredicate([Name](const FEvoCellParticles& One) { return One.FoodResource == Name; });
				if (!TestNotEqual(What + TEXT(", rang parmi les aliments"), Food, int32(INDEX_NONE)) || !TestNotEqual(What + TEXT(", rang parmi les nuages"), Cloud, int32(INDEX_NONE)))
				{
					continue;
				}
				Leave(Food, 1.f);
				const TArray<float>& Stock = Sim().GetFoodStock(Food);
				Camera->JumpTo(Planet->GetCellNormal(int32(Algo::MaxElement(Stock) - Stock.GetData())), 0.1f);
				int32 Seen[3];
				const float Shares[] = { 1.f, 0.5f, 0.f };
				for (int32 Step = 0; Step < 3; ++Step)
				{
					Leave(Food, Shares[Step]);
					Game->Frames(40, 0.1f);
					Seen[Step] = Planet->GetCellParticles()->GetEffectParticles(Cloud);
				}
				AddInfo(FString::Printf(TEXT("%s : %d insectes, %d à moitié mangé"), *What, Seen[0], Seen[1]));
				TestTrue(What + TEXT(", moins d'insectes à moitié mangé"), Seen[1] > 0 && Seen[1] < Seen[0]);
				TestEqual(What + TEXT(", insectes quand il n'en reste rien"), Seen[2], 0);
			}
		}
	});

	AfterEach([this]()
	{
		Planet = nullptr;
		Game.Reset();
		Profile.Reset();
	});
}

#endif
