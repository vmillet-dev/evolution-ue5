// Evolution — whose data this process works on.

#include "Core/EvoProfile.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"

namespace
{
	FString& CurrentName()
	{
		static FString Name;
		return Name;
	}
}

const FString& FEvoProfile::GetName() { return CurrentName(); }

FString FEvoProfile::GetFolder(const TCHAR* Kind) { return FPaths::ProjectSavedDir() / TEXT("SaveGames") / GetName() + Kind; }

/** A name too short to be one of ours removes nothing either. */
static bool MayRemove() { return FEvoProfile::GetName().Len() >= 8; }

void FEvoProfile::Forget()
{
	if (!MayRemove()) { return; }
	IFileManager& Files = IFileManager::Get();
	const FString Saves = FPaths::ProjectSavedDir() / TEXT("SaveGames");
	TArray<FString> Found;
	Files.FindFiles(Found, *(Saves / GetName() + TEXT("*")), true, true);
	for (const FString& One : Found)
	{
		const FString Path = Saves / One;
		if (Files.DirectoryExists(*Path)) { Files.DeleteDirectory(*Path, false, true); } else { Files.Delete(*Path); }
	}
}

FEvoProfile::FScope::FScope(const FString& Name)
	: Before(CurrentName())
{
	check(Name.Len() >= 8);
	CurrentName() = Name;
	Forget();
}

FEvoProfile::FScope::~FScope()
{
	Forget();
	CurrentName() = Before;
}
