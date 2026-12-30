// Evolution — worlds written by the editor and by the delivered game.

#include "Save/EvoPack.h"
#include "Kismet/GameplayStatics.h"
#include "Save/EvoSaveGame.h"
#include "Serialization/CustomVersion.h"
#include "UObject/Package.h"

namespace EvoPackPrivate
{
	/** The engine writes every version registered at the head of a save: this one is there when the delivered game wrote it. */
	const FGuid GameTexts(0x5E1D3A70, 0x4C6B4F2D, 0x9A7E1C05, 0xB83F62D1);
#if !WITH_EDITORONLY_DATA
	const FCustomVersionRegistration RegisterGameTexts(GameTexts, 1, TEXT("EvoGameTexts"));
#endif

	bool HasNotes(const FArchive& Header)
	{
		return EvoPack::bNotesHere && Header.CustomVer(GameTexts) < 0;
	}
}

UEvoSaveGame* EvoPack::LoadWorld(const TArray<uint8>& World)
{
	const FMemoryReader Header = UGameplayStatics::StripSaveGameHeader(World);
	if (Header.IsError() || EvoPackPrivate::HasNotes(Header) == bNotesHere)
	{
		return Cast<UEvoSaveGame>(UGameplayStatics::LoadGameFromMemory(World));
	}
	UEvoSaveGame* Out = NewObject<UEvoSaveGame>(GetTransientPackage());
	FMemoryReader Reader(World, true);
	return ReadWorld(World, Reader, *Out) ? Out : nullptr;
}

bool EvoPack::ReadWorld(const TArray<uint8>& World, FMemoryReader& Reader, UEvoSaveGame& Into)
{
	// As UGameplayStatics::LoadGameFromMemory, and a file cut short is noticed.
	FMemoryReader Header = UGameplayStatics::StripSaveGameHeader(World);
	if (Header.IsError())
	{
		return false;
	}
	Reader.SetUEVer(Header.UEVer());
	Reader.SetLicenseeUEVer(Header.LicenseeUEVer());
	Reader.SetEngineVer(Header.EngineVer());
	Reader.SetCustomVersions(Header.GetCustomVersions());
	Reader.Seek(Header.Tell());
	FObjectAndNameAsStringProxyArchive Archive(Reader, true);
	Archive.SetFilterEditorOnly(!EvoPackPrivate::HasNotes(Header));
	Into.Serialize(Archive);
	return !Reader.IsError();
}
