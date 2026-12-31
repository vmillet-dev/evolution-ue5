// Evolution — places the camera and the sun for a picture, shows another flora, and tells what the living world draws and what it costs.

#include "Core/EvoTypes.h"
#include "Creatures/EvoCreatureRendererComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Planet/EvoSelectionComponent.h"
#include "HAL/IConsoleManager.h"
#include "Planet/EvoAmbientLifeComponent.h"
#include "Planet/EvoCellParticlesComponent.h"
#include "Planet/EvoFloraSet.h"
#include "Planet/EvoGroundCoverComponent.h"
#include "Planet/EvoOrbitCameraPawn.h"
#include "Planet/EvoPlanet.h"
#include "Planet/EvoSkyEnvironment.h"
#include "Planet/EvoVegetationComponent.h"
#include "UI/EvoHerdSubsystem.h"
#include "UI/EvoPortraitSubsystem.h"
#if WITH_EDITOR
#include "AssetCompilingManager.h"
#endif

#if !UE_BUILD_SHIPPING
namespace EvoViewCommands
{
	static FVector GetDirection(const TArray<FString>& Args, int32 First, float Latitude, float Longitude)
	{
		const float Lat = FMath::DegreesToRadians(Args.IsValidIndex(First) ? FCString::Atof(*Args[First]) : Latitude), Lon = FMath::DegreesToRadians(Args.IsValidIndex(First + 1) ? FCString::Atof(*Args[First + 1]) : Longitude);
		return FVector(FMath::Cos(Lat) * FMath::Cos(Lon), FMath::Cos(Lat) * FMath::Sin(Lon), FMath::Sin(Lat));
	}

	static void PlaceCamera(const TArray<FString>& Args, UWorld* World)
	{
		const UEvoSelectionComponent* Selection = UEvoSelectionComponent::Get(World);
		if (AEvoOrbitCameraPawn* Camera = Selection ? Selection->GetCamera() : nullptr)
		{
			Camera->JumpTo(GetDirection(Args, 1, 25.f, 30.f), Args.IsEmpty() ? 2.f : FCString::Atof(*Args[0]));
		}
	}

	static void PlaceSun(const TArray<FString>& Args, UWorld* World)
	{
		const TActorIterator<AEvoSkyEnvironment> Sky(World);
		const APlayerController* Player = World->GetFirstPlayerController();
		if (!Sky || !Player || !Player->PlayerCameraManager) { return; }
		// Light from behind the camera, raised and shifted to the left: soft relief, no flat front lighting.
		const FRotationMatrix Eye(Player->PlayerCameraManager->GetCameraRotation());
		const FVector Behind = (Player->PlayerCameraManager->GetCameraLocation().GetSafeNormal() + Eye.GetScaledAxis(EAxis::Z) * 0.55 - Eye.GetScaledAxis(EAxis::Y) * 0.6).GetSafeNormal();
		Sky->PointSunAt(Args.Num() >= 2 ? GetDirection(Args, 0, 0.f, 0.f) : Behind);
	}

	static void Visuals(UWorld* World)
	{
		const AEvoPlanet* Planet = AEvoPlanet::Find(World);
		const UEvoVegetationComponent* Plants = Planet ? Planet->GetVegetation() : nullptr;
		if (!Plants || !Plants->Flora) { return; }
		const UEvoFloraSet& Flora = *Plants->Flora;
		FString Line;
		int32 Total = 0;
		for (int32 I = 0; I < Flora.Types.Num(); ++I) { if (const int32 Drawn = Plants->GetDrawnInstances(I)) { Total += Drawn; Line += FString::Printf(TEXT(" %s=%d"), *Flora.Types[I].Name.ToString(), Drawn); } }
		UE_LOG(LogEvolution, Display, TEXT("evo.Visuals: %d plants over %d places, updated in %.2f ms:%s"), Total, Plants->GetSlotCount(), Plants->GetLastUpdateMs(), *Line);
		if (const UEvoGroundCoverComponent* Cover = Planet->GetGroundCover())
		{
			Line.Reset();
			for (int32 I = 0; I < Flora.GroundCover.Num(); ++I) { if (const int32 Drawn = Cover->GetDrawnItems(I)) { Line += FString::Printf(TEXT(" %s=%d"), *Flora.GroundCover[I].Name.ToString(), Drawn); } }
			UE_LOG(LogEvolution, Display, TEXT("  ground cover: %d items, rebuilt in %.2f ms:%s"), Cover->GetDrawnItems(), Cover->GetLastUpdateMs(), *Line);
		}
		if (const UEvoCellParticlesComponent* Particles = Planet->GetCellParticles())
		{
			Line.Reset();
			for (int32 I = 0; I < Flora.Particles.Num(); ++I) { Line += FString::Printf(TEXT(" %s=%d/%d (%d cells)"), *Flora.Particles[I].Name.ToString(), Particles->GetEffectParticles(I), Particles->GetEffectCapacity(I), Particles->GetDrawnCells(I)); }
			UE_LOG(LogEvolution, Display, TEXT("  particles: %d drawn:%s"), Particles->GetDrawnParticles(), *Line);
		}
		if (const UEvoCreatureRendererComponent* Animals = Planet->GetCreatureRenderer())
		{
			UE_LOG(LogEvolution, Display, TEXT("  animals: %d drawn, %d of them in detail, %d pieces of bodies, updated in %.2f ms (assembly %.2f, buffers %.2f; skeletons %.2f summed over the threads); %d particles, %d signs of a migration"),
				Animals->GetDrawnCreatures(), Animals->GetDetailedCreatures(), Animals->GetSkeletonBeads(), Animals->GetLastUpdateMs(), Animals->GetLastAppendMs(), Animals->GetLastFlushMs(), Animals->GetLastBuildMs(), Animals->GetBehaviourParticles(), Animals->GetRouteMarkers());
		}
		if (const UEvoAmbientLifeComponent* Ambient = Planet->GetAmbientLife()) { UE_LOG(LogEvolution, Display, TEXT("  birds and insects of the decor: visibility %.2f"), Ambient->GetVisibility()); }
		if (const auto* Herds = World->GetSubsystem<UEvoHerdSubsystem>()) { UE_LOG(LogEvolution, Display, TEXT("  herds: %d species grouped, the last one in %.3f ms"), Herds->GetAll().Num(), Herds->GetLastMs()); }
		if (const auto* Portraits = World->GetSubsystem<UEvoPortraitSubsystem>())
		{
			UE_LOG(LogEvolution, Display, TEXT("  portraits: %d kept in %.0f MB, %d taken, the last one held the game for %.2f ms"), Portraits->GetNumPortraits(), Portraits->GetMemoryMb(), Portraits->GetPicturesTaken(), Portraits->GetLastPictureMs());
		}
	}

	static void ShowFlora(const TArray<FString>& Args, UWorld* World)
	{
		const TActorIterator<AEvoPlanet> Planet(World);
		UEvoVegetationComponent* Plants = Planet ? Planet->GetVegetation() : nullptr;
		if (!Plants) { return; }
		const FString Name = Args.IsEmpty() ? FString() : Args[0];
		// Without a name: the one of the planet's Blueprint.
		UEvoFloraSet* Flora = Name.IsEmpty() ? CastChecked<UEvoVegetationComponent>(Plants->GetArchetype())->Flora.Get()
			: LoadObject<UEvoFloraSet>(nullptr, *FString::Printf(TEXT("/Game/Foliage/DA_Flora%s.DA_Flora%s"), *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Flora)
		{
			UE_LOG(LogEvolution, Warning, TEXT("evo.FloraSet: no flora of that name in /Game/Foliage: %s"), *Name);
			return;
		}
		Plants->SetFlora(Flora);
#if WITH_EDITOR
		// Its models and materials are ready before the first picture.
		FAssetCompilingManager::Get().FinishAllCompilation();
#endif
		UE_LOG(LogEvolution, Display, TEXT("evo.FloraSet: %s, %d types of plants"), *Flora->GetPathName(), Flora->Types.Num());
	}

	static void ClearPortraits(UWorld* World)
	{
		if (auto* Portraits = World ? World->GetSubsystem<UEvoPortraitSubsystem>() : nullptr) { Portraits->Clear(); }
	}

	static FAutoConsoleCommandWithWorldAndArgs CameraCommand(TEXT("evo.Camera"), TEXT("evo.Camera <altitude> [latitude longitude]: places the camera (altitude in radii of the planet: 2 shows it whole, 0.06 is close to the ground)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&PlaceCamera));
	static FAutoConsoleCommandWithWorldAndArgs SunCommand(TEXT("evo.Sun"), TEXT("evo.Sun [latitude longitude]: turns the sun towards that point; without one, behind the camera. While the time is stopped: it goes on with the time"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&PlaceSun));
	static FAutoConsoleCommandWithWorldAndArgs FloraCommand(TEXT("evo.FloraSet"), TEXT("evo.FloraSet [Leafy|Nanite|LeafyStill|LeafyLive]: shows another flora on this planet, to compare it with that of the game (sets of /Game/Foliage, Docs/Art/UNIVERS.md); without a name, that of the game. Changes the look only"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&ShowFlora));
	static FAutoConsoleCommandWithWorld VisualsCommand(TEXT("evo.Visuals"), TEXT("evo.Visuals: plants, ground cover, particles, animals, herds and portraits drawn now, and the time each took"), FConsoleCommandWithWorldDelegate::CreateStatic(&Visuals));
	static FAutoConsoleCommandWithWorld PortraitsCommand(TEXT("evo.ClearPortraits"), TEXT("evo.ClearPortraits: takes every picture of an animal again, after a change in the style or in the bodies"), FConsoleCommandWithWorldDelegate::CreateStatic(&ClearPortraits));
}
#endif
