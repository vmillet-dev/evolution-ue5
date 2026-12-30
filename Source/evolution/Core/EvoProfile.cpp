// Evolution — whose data this process works on.

#include "Core/EvoProfile.h"
#include "Misc/Paths.h"

namespace
{
	FString& CurrentName()
	{
		static FString Name;
		return Name;
	}
}

const FString& FEvoProfile::GetName()
{
	return CurrentName();
}

FString FEvoProfile::GetFolder(const TCHAR* Kind)
{
	return FPaths::ProjectSavedDir() / TEXT("SaveGames") / GetName() + Kind;
}

#if WITH_DEV_AUTOMATION_TESTS
void FEvoProfile::SetName(const FString& Name)
{
	check(IsInGameThread());
	CurrentName() = Name;
}
#endif
