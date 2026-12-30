// Evolution — the saves of the versions that knew one planet only.

#include "Save/EvoFormerSlots.h"
#include "Core/EvoSettings.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "Save/EvoRetention.h"
#include "Save/EvoSaveGame.h"

TArray<FString> EvoFormerSlots::List()
{
	const FString Sandbox = UEvoProjectSettings::Get().SaveSlotName;
	const FString Challenge = Sandbox + TEXT("Challenge");
	TArray<FString> Out = { TEXT("EvolutionBeforeSwap"), TEXT("EvolutionBefore") };
	// The later of the two games is the one the player would have resumed.
	const bool bChallengeLast = IFileManager::Get().GetTimeStamp(*GetPath(Challenge)) > IFileManager::Get().GetTimeStamp(*GetPath(Sandbox));
	Out.Add(bChallengeLast ? Sandbox : Challenge);
	Out.Add(bChallengeLast ? Challenge : Sandbox);
	return Out;
}

FString EvoFormerSlots::GetPath(const FString& Slot)
{
	return FPaths::ProjectSavedDir() / TEXT("SaveGames") / Slot + TEXT(".sav");
}

FEvoMomentCard EvoFormerSlots::MakeCard(const UEvoSaveGame& Save, const FString& Slot, uint32 Print, const FDateTime& WrittenAt)
{
	/** Length of a year in the versions that had no calendar to change. */
	constexpr double FormerYearSeconds = 1800.;
	const FEvoSimulationSnapshot& World = Save.Simulation;
	FEvoMomentCard Out;
	Out.Kind = EEvoMomentKind::Imported;
	Out.Weight = EvoRetention::GetWeight(Out.Kind);
	Out.SavedAt = WrittenAt;
	Out.Seconds = static_cast<float>(World.SimTime);
	Out.Year = 1 + FMath::FloorToInt32(World.SimTime / FormerYearSeconds);
	TSet<int32> Alive;
	for (const FEvoCreatureSave& One : World.Creatures)
	{
		Alive.Add(One.SpeciesId);
	}
	Out.Species = Alive.Num();
	Out.Individuals = World.Creatures.Num();
	Out.Level = Save.LevelAsset;
	Out.Setup = World.Setup;
	Out.Seed = World.Seed;
	if (Out.Setup.Seed == 0)
	{
		Out.Setup.Seed = World.Seed;
	}
	Out.Version = World.Version;
	Out.From = Slot;
	Out.FromPrint = Print;
	return Out;
}
