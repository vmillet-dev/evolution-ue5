// Evolution — another flora in the same game, to compare its look and its cost (trial of the 3D overhaul, Docs/Art/UNIVERS.md).

#include "Core/EvoTypes.h"
#include "Planet/EvoFloraSet.h"
#include "Planet/EvoPlanet.h"
#include "Planet/EvoVegetationComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#if WITH_EDITOR
#include "AssetCompilingManager.h"
#endif

#if !UE_BUILD_SHIPPING
namespace EvoFloraTrial
{
	static void Show(const TArray<FString>& Args, UWorld* World)
	{
		TActorIterator<AEvoPlanet> Planet(World);
		UEvoVegetationComponent* Vegetation = Planet ? Planet->GetVegetation() : nullptr;
		if (!Vegetation) { return; }
		const FString Name = Args.IsEmpty() ? FString(TEXT("Current")) : Args[0];
		UEvoFloraSet* Flora = nullptr;
		if (Name == TEXT("Current"))
		{
			// The one set on the planet's Blueprint.
			const UEvoVegetationComponent* Template = Cast<UEvoVegetationComponent>(Vegetation->GetArchetype());
			Flora = Template ? Template->Flora.Get() : nullptr;
		}
		else
		{
			Flora = LoadObject<UEvoFloraSet>(nullptr, *FString::Printf(TEXT("/Game/Foliage/DA_Flora%s.DA_Flora%s"), *Name, *Name));
		}
		if (!Flora)
		{
			UE_LOG(LogEvolution, Error, TEXT("evo.FloraSet %s: no such flora set (Tools\\BuildContent.ps1 \"-Only=Foliage\" makes those of the trial)"), *Name);
			return;
		}
		Vegetation->SetFlora(Flora);
#if WITH_EDITOR
		// What this flora has asked for so far (models, texture, shaders) is ready before the next command: nothing left to compile during a measure.
		FAssetCompilingManager::Get().FinishAllCompilation();
#endif
		UE_LOG(LogEvolution, Display, TEXT("evo.FloraSet %s: %s, %d types"), *Name, *Flora->GetPathName(), Flora->Types.Num());
	}

	static FAutoConsoleCommandWithWorldAndArgs Command(TEXT("evo.FloraSet"),
		TEXT("evo.FloraSet [Current|Leafy|Painted|Nanite]: shows another flora in the same game (Current: the one of the planet's Blueprint; the others: /Game/Foliage)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Show));
}
#endif
