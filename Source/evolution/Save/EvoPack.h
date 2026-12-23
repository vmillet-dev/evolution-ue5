// Evolution — a structure as bytes and back, by the names of its properties (fields can be added later).

#pragma once

#include "CoreMinimal.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "Serialization/ObjectAndNameAsStringProxyArchive.h"

namespace EvoPack
{
	template <typename T> TArray<uint8> Pack(const T& From)
	{
		TArray<uint8> Out;
		FMemoryWriter Writer(Out, true);
		FObjectAndNameAsStringProxyArchive Archive(Writer, false);
		T::StaticStruct()->SerializeItem(Archive, const_cast<T*>(&From), nullptr);
		return Out;
	}

	template <typename T> bool Unpack(const TArray<uint8>& Bytes, T& To)
	{
		FMemoryReader Reader(Bytes, true);
		FObjectAndNameAsStringProxyArchive Archive(Reader, false);
		T::StaticStruct()->SerializeItem(Archive, &To, nullptr);
		return !Reader.IsError() && !Archive.IsError();
	}
}
