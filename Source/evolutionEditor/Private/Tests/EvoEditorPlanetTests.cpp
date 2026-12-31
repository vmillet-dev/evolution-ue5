// Evolution — what the editor shows of the planet before anybody plays.

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/InstancedStaticMeshComponent.h"
#include "Editor.h"
#include "FileHelpers.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Planet/EvoPlanet.h"
#include "Simulation/EvoGameSetup.h"
#include "Simulation/EvoSimulation.h"
#include "UObject/StrongObjectPtr.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvoEditorPlanetTest, "Evolution.Rapide.PlaneteDeLEditeur", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FEvoEditorPlanetTest::RunTest(const FString&)
{
	const UWorld* World = UEditorLoadingAndSavingUtils::LoadMap(TEXT("/Game/Maps/L_Planet"));
	ON_SCOPE_EXIT { GEditor->CreateNewMapForEditing(false); };
	const AEvoPlanet* Planet = AEvoPlanet::Find(World);
	const UEvoSimulation* Shown = Planet ? Planet->GetSimulation() : nullptr;
	if (!TestTrue(TEXT("La carte du jeu montre une planète sans que l'on joue"), Shown && Shown->HasWorld())) { return false; }

	const TStrongObjectPtr<UEvoSimulation> Played(NewObject<UEvoSimulation>());
	Played->StartGame(Planet->PreviewLevel, Shown->GetSetup());
	TestEqual(TEXT("C'est celle qu'une partie ouvrirait"), Shown->ComputeStateChecksum(), Played->ComputeStateChecksum());

	int32 Trees = 0;
	for (const UInstancedStaticMeshComponent* Mesh : TInlineComponentArray<UInstancedStaticMeshComponent*>(Planet))
	{
		TestTrue(Mesh->GetName() + TEXT(" : rien n'en reste dans la carte enregistrée"), Mesh->HasAnyFlags(RF_Transient) || Mesh->GetInstanceCount() == 0);
		if (Mesh->GetStaticMesh() && Mesh->GetStaticMesh()->GetPathName().StartsWith(TEXT("/Game/Meshes/Trees/"))) { Trees += Mesh->GetInstanceCount(); }
	}
	TestTrue(FString::Printf(TEXT("%d arbres y sont dessinés"), Trees), Trees > 500);
	TestTrue(TEXT("La vue de départ est hors de la planète"), World->EditorViews[LVT_Perspective].CamPosition.Size() > 1.5 * Planet->PlanetRadius);
	return true;
}

#endif
