// Evolution — whose data this process works on.

#include "Core/EvoProfile.h"
#include "Core/EvoSettings.h"
#include "HAL/FileManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Crc.h"
#include "Misc/Paths.h"

namespace
{
	FString& CurrentName()
	{
		// Several scripts may run at the same time, sometimes the same one on several shapes of screen: one profile per command line.
		static FString Name = UEvoProjectSettings::IsScriptedRun() ? FString::Printf(TEXT("EvoScript%08x"), FCrc::StrCrc32(FCommandLine::Get())) : FString();
		return Name;
	}
}

const FString& FEvoProfile::GetName() { return CurrentName(); }

FString FEvoProfile::GetFolder(const TCHAR* Kind) { return FPaths::ProjectSavedDir() / TEXT("SaveGames") / GetName() + Kind; }

/** A name too short to be one of ours removes nothing either. */
static bool MayRemove() { return FEvoProfile::GetName().Len() >= 8; }

void FEvoProfile::RemoveFolder(const TCHAR* Kind)
{
	if (MayRemove() && FCString::Strlen(Kind) > 0) { IFileManager::Get().DeleteDirectory(*GetFolder(Kind), false, true); }
}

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
