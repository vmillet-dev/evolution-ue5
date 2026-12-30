// Evolution — reads the kept planets in the log, and brings a save of another folder among them.

#include "Core/EvoTypes.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Misc/Paths.h"
#include "Save/EvoPlanetSubsystem.h"

#if !UE_BUILD_SHIPPING
namespace EvoSaveCommands
{
	static void List(UWorld* World)
	{
		const UEvoPlanetSubsystem* Planets = UEvoPlanetSubsystem::Get(World);
		if (!Planets) { return; }
		for (const bool bTrashed : { false, true })
		{
			for (const FEvoPlanetEntry* P : Planets->GetPlanets(bTrashed))
			{
				UE_LOG(LogEvolution, Display, TEXT("%s%08x %s, seed %d, played %s%s"), bTrashed ? TEXT("(taken away) ") : TEXT(""), P->Id, *Planets->GetName(*P).ToString(), P->Seed, *P->PlayedAt.ToString(), P == Planets->GetCurrent() ? TEXT(", this one") : TEXT(""));
				for (const FEvoMomentCard& M : P->Moments)
				{
					UE_LOG(LogEvolution, Display, TEXT("  %06d %s \"%s\" minute %.0f, %d species, %d animals, version %d, %.1f MB%s"), M.Number, *StaticEnum<EEvoMomentKind>()->GetNameStringByValue(int64(M.Kind)), *M.Word.ToString(), M.Seconds / 60.f,
						M.Species, M.Individuals, M.Version, M.Bytes / 1048576., M.Number == Planets->GetCurrentMoment() && P == Planets->GetCurrent() ? TEXT(", the world of now") : TEXT(""));
				}
			}
		}
		for (const FString& One : Planets->GetDamaged()) { UE_LOG(LogEvolution, Display, TEXT("damaged: %s"), *One); }
	}

	static void Import(const TArray<FString>& Args, UWorld* World)
	{
		UEvoPlanetSubsystem* Planets = UEvoPlanetSubsystem::Get(World);
		if (!Planets || Args.IsEmpty()) { return; }
		const FString Given = FString::Join(Args, TEXT(" ")).TrimQuotes(), File = FPaths::IsRelative(Given) ? FPaths::ProjectDir() / Given : Given;
		FString Why;
		const bool bDone = Planets->Import(File, FPaths::ConvertRelativePathToFull(File), &Why);
		UE_LOG(LogEvolution, Display, TEXT("evo.ImportSave: %s"), bDone ? TEXT("copied, it is in your planets") : *(TEXT("not copied: ") + Why));
	}

	static FAutoConsoleCommandWithWorld ListCommand(TEXT("evo.Planets"), TEXT("evo.Planets: the planets kept, their moments, the files that cannot be read"), FConsoleCommandWithWorldDelegate::CreateStatic(&List));

	static FAutoConsoleCommandWithWorldAndArgs ImportCommand(TEXT("evo.ImportSave"), TEXT("evo.ImportSave <file.sav>: adds a planet made from a save of any folder (a relative path starts at the project). The file itself is only read"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Import));
}
#endif
