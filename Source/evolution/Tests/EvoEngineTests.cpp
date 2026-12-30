// Evolution — where the game leans on the inside of the engine: what would break silently with another version of Unreal.

#include "Misc/AutomationTest.h"
#include "Tests/EvoTestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Creatures/EvoStillBody.h"
#include "Engine/StaticMesh.h"
#include "Planet/EvoSphereMeshComponent.h"
#include "Serialization/MemoryWriter.h"
#include "Serialization/ObjectAndNameAsStringProxyArchive.h"
#include "StaticMeshResources.h"
#include "UObject/Package.h"

BEGIN_DEFINE_SPEC(FEvoEngineSpec, "Evolution.Rapide.Moteur", EvoTest::Quick)
END_DEFINE_SPEC(FEvoEngineSpec)

void FEvoEngineSpec::Define()
{
	It(TEXT("Une géométrie procédurale reste hors des cartes enregistrées, et reste affichée"), [this]()
	{
		UEvoSphereMeshComponent* Mesh = NewObject<UEvoSphereMeshComponent>();
		TArray<FVector> Points;
		TArray<int32> Triangles;
		for (int32 I = 0; I < 9000; ++I) { Points.Add(FVector(I, I % 7, I % 11)); Triangles.Add(I); }
		Mesh->CreateMeshSection(0, Points, Triangles, {}, {}, TArray<FColor>(), {}, false);
		TArray<uint8> Bytes;
		FMemoryWriter Writer(Bytes, true);
		FObjectAndNameAsStringProxyArchive Archive(Writer, false);
		Mesh->Serialize(Archive);
		TestTrue(FString::Printf(TEXT("Le composant s'écrit en moins de 8 Ko (%d octets)"), Bytes.Num()), Bytes.Num() < 8192);
		const FProcMeshSection* Section = Mesh->GetProcMeshSection(0);
		TestEqual(TEXT("Sommets après l'enregistrement"), Section ? Section->ProcVertexBuffer.Num() : 0, 9000);
		TestEqual(TEXT("Indices après l'enregistrement"), Section ? Section->ProcIndexBuffer.Num() : 0, 9000);
	});

	It(TEXT("Le corps d'un portrait donne au moteur un maillage complet"), [this]()
	{
		FEvoStillShape Shape;
		for (int32 I = 0; I < 12; ++I)
		{
			FEvoSpineRing& Ring = Shape.Spine.AddDefaulted_GetRef();
			Ring.Centre = FVector3f(12.f * I, 0.f, 60.f);
			Ring.RadiusSide = Ring.RadiusUp = 18.f;
		}
		FEvoStillSkin Skin;
		if (!TestTrue(TEXT("La peau se construit"), EvoStillBody::BuildSkin(Shape, 64, Skin))) { return; }
		const UStaticMesh* Mesh = EvoStillBody::MakeMesh(Skin, nullptr, GetTransientPackage());
		if (!TestNotNull(TEXT("Le maillage"), Mesh) || !TestTrue(TEXT("Ses données de rendu sont valides"), Mesh->HasValidRenderData())) { return; }
		TestEqual(TEXT("Sommets"), Mesh->GetNumVertices(0), Skin.Positions.Num());
		TestEqual(TEXT("Triangles"), Mesh->GetNumTriangles(0), Skin.Indices.Num() / 3);
		TestEqual(TEXT("Matériaux"), Mesh->GetStaticMaterials().Num(), 1);
		TestTrue(TEXT("Ses limites contiennent la peau"), Mesh->GetBounds().GetBox().ExpandBy(0.1).IsInside(FBox(Skin.Bounds)));
		TestTrue(TEXT("Les couleurs de la peau sont transmises"), Mesh->GetLODForExport(0).VertexBuffers.ColorVertexBuffer.GetNumVertices() == Skin.Positions.Num());
	});
}

#endif
