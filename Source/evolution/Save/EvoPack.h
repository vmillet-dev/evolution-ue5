// Evolution — a structure as bytes and back, by the names of its properties (fields can be added later).

#pragma once

#include "CoreMinimal.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "Serialization/ObjectAndNameAsStringProxyArchive.h"

class UEvoSaveGame;

/**
 * In the executable of the editor, the engine writes a note for translators with each text, and expects one when it reads. The delivered game knows nothing of these notes, and
 * nothing in a file says who wrote it: the editor would misread the planet of a player, to the point of stopping. So the game signs what it writes, and it is read without notes.
 * The game cannot be taught the other way: a planet kept by the editor opens there without its texts.
 */
namespace EvoPack
{
	inline constexpr bool bNotesHere = WITH_EDITORONLY_DATA != 0;
	/** Before a structure without notes. No property name is that long: an older structure is never mistaken for one. */
	inline constexpr uint32 NoNotes = 0x4E4E5645u;

	template <typename T> TArray<uint8> Pack(const T& From, bool bNotes = bNotesHere)
	{
		TArray<uint8> Out;
		FMemoryWriter Writer(Out, true);
		if (!bNotes)
		{
			uint32 Mark = NoNotes;
			Writer << Mark;
		}
		FObjectAndNameAsStringProxyArchive Archive(Writer, false);
		Archive.SetFilterEditorOnly(!bNotes);
		T::StaticStruct()->SerializeItem(Archive, const_cast<T*>(&From), nullptr);
		return Out;
	}

	template <typename T> bool Unpack(const TArray<uint8>& Bytes, T& To)
	{
		FMemoryReader Reader(Bytes, true);
		uint32 Mark = 0;
		if (Bytes.Num() >= int32(sizeof(Mark)))
		{
			Reader << Mark;
		}
		if (Mark != NoNotes)
		{
			Reader.Seek(0);
		}
		FObjectAndNameAsStringProxyArchive Archive(Reader, false);
		Archive.SetFilterEditorOnly(Mark == NoNotes);
		T::StaticStruct()->SerializeItem(Archive, &To, nullptr);
		return !Reader.IsError() && !Archive.IsError();
	}

	/** A world written by the engine (UGameplayStatics::SaveGameToMemory), here or in the delivered game. Null: it is not one. Game thread. */
	EVOLUTION_API UEvoSaveGame* LoadWorld(const TArray<uint8>& World);
	/** The same into an object already made, through a reader of the caller on these bytes. On any thread, as long as nothing is collected meanwhile. */
	EVOLUTION_API bool ReadWorld(const TArray<uint8>& World, FMemoryReader& Reader, UEvoSaveGame& Into);
}
