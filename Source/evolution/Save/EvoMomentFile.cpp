// Evolution — the file of one moment of a planet.

#include "Save/EvoMomentFile.h"
#include "HAL/FileManager.h"
#include "Misc/Compression.h"
#include "Misc/Paths.h"
#include "Save/EvoPack.h"
#include "Save/EvoPlanetFace.h"

namespace
{
	/** What the world went through before it was written. The numbers are in the files. */
	enum class EMomentPacking : uint32
	{
		Plain = 0,
		Zlib = 1,
		Oodle = 2
	};

	/** At the head of a moment: sizes and prints of what follows. */
	struct FMomentHead
	{
		uint32 Mark = 0x4D4F5645u; // "EVOM"
		uint32 Format = 1;
		/** Of the world (EMomentPacking). */
		uint32 Packing = static_cast<uint32>(EMomentPacking::Plain);
		uint32 CardSize = 0;
		uint32 CardPrint = 0;
		uint32 FaceSize = 0;
		uint32 FacePrint = 0;
		uint32 PackedPrint = 0;
		int64 WorldSize = 0;
		int64 PackedSize = 0;
		/** Of the world itself, once unpacked. */
		uint32 WorldPrint = 0;
		uint32 Spare[2] = { 0, 0 };
		/** Of everything above. */
		uint32 HeadPrint = 0;

		int64 GetFileSize() const { return static_cast<int64>(sizeof(FMomentHead)) + CardSize + FaceSize + PackedSize; }
		uint32 ComputePrint() const { return EvoStore::Print(TConstArrayView<uint8>(reinterpret_cast<const uint8*>(this), sizeof(FMomentHead) - sizeof(uint32))); }
	};
	static_assert(sizeof(FMomentHead) == 64, "a head of 64 bytes");

	constexpr uint32 LargestCard = 1u << 20;
	constexpr uint32 LargestFace = 1u << 26;

	bool ReadMomentHead(TConstArrayView<uint8> Bytes, FMomentHead& Out)
	{
		if (Bytes.Num() < static_cast<int32>(sizeof(FMomentHead)))
		{
			return false;
		}
		FMemory::Memcpy(&Out, Bytes.GetData(), sizeof(FMomentHead));
		const bool bSizesHold = Out.WorldSize >= 0 && Out.WorldSize < MAX_int32 && Out.PackedSize >= 0 && Out.PackedSize < MAX_int32;
		return Out.Mark == FMomentHead().Mark && Out.HeadPrint == Out.ComputePrint() && bSizesHold;
	}

	EMomentPacking PackWorld(const TArray<uint8>& World, TArray<uint8>& Out)
	{
		int64 Size = 0;
		if (FCompression::CompressMemoryBound(NAME_Oodle, Size, World.Num()) && Size > 0)
		{
			Out.SetNumUninitialized(Size);
			if (FCompression::CompressMemory(NAME_Oodle, Out.GetData(), Size, World.GetData(), static_cast<int64>(World.Num()), COMPRESS_BiasSpeed) && Size < World.Num())
			{
				Out.SetNum(Size, EAllowShrinking::No);
				return EMomentPacking::Oodle;
			}
		}
		Out = World;
		return EMomentPacking::Plain;
	}

	bool UnpackWorld(TConstArrayView<uint8> Packed, const FMomentHead& Head, TArray<uint8>& Out)
	{
		if (Head.Packing == static_cast<uint32>(EMomentPacking::Plain))
		{
			Out = TArray<uint8>(Packed);
		}
		else
		{
			Out.SetNumUninitialized(Head.WorldSize);
			const FName Method = Head.Packing == static_cast<uint32>(EMomentPacking::Oodle) ? NAME_Oodle : NAME_Zlib;
			if (!FCompression::UncompressMemory(Method, Out.GetData(), Head.WorldSize, Packed.GetData(), static_cast<int64>(Packed.Num())))
			{
				return false;
			}
		}
		return Out.Num() == Head.WorldSize && EvoStore::Print(Out) == Head.WorldPrint;
	}
}

EvoStore::FResult EvoMomentFile::Write(const FString& Root, const FString& Path, const FEvoMomentCard& Card, const TArray<uint8>& Face, const TArray<uint8>& World, int64& OutBytes)
{
	FMomentHead Head;
	TArray<uint8> Packed;
	Head.Packing = static_cast<uint32>(PackWorld(World, Packed));
	const TArray<uint8> CardBytes = EvoPack::Pack(Card);
	Head.CardSize = CardBytes.Num();
	Head.CardPrint = EvoStore::Print(CardBytes);
	Head.FaceSize = Face.Num();
	Head.FacePrint = EvoStore::Print(Face);
	Head.WorldSize = World.Num();
	Head.WorldPrint = EvoStore::Print(World);
	Head.PackedSize = Packed.Num();
	Head.PackedPrint = EvoStore::Print(Packed);
	Head.HeadPrint = Head.ComputePrint();
	OutBytes = Head.GetFileSize();
	const TConstArrayView<uint8> Blocks[] = { TConstArrayView<uint8>(reinterpret_cast<const uint8*>(&Head), sizeof(Head)), CardBytes, Face, Packed };
	return EvoStore::WriteNew(Root, Path, Blocks);
}

bool EvoMomentFile::ReadCard(const FString& Path, FEvoMomentCard& Out)
{
	TArray<uint8> Bytes;
	FMomentHead Head;
	if (!EvoStore::ReadHead(Path, sizeof(FMomentHead), Bytes) || !ReadMomentHead(Bytes, Head) || Head.CardSize > LargestCard)
	{
		return false;
	}
	const int32 Needed = static_cast<int32>(sizeof(FMomentHead) + Head.CardSize);
	if (!EvoStore::ReadHead(Path, Needed, Bytes) || Bytes.Num() != Needed)
	{
		return false;
	}
	const TArray<uint8> Card(Bytes.GetData() + sizeof(FMomentHead), Head.CardSize);
	// The end of the file is there too: a card in good state does not make a whole world.
	if (EvoStore::Print(Card) != Head.CardPrint || IFileManager::Get().FileSize(*Path) != Head.GetFileSize() || !EvoPack::Unpack(Card, Out))
	{
		return false;
	}
	Out.Bytes = Head.GetFileSize();
	return true;
}

EEvoReadResult EvoMomentFile::ReadWorld(const FString& Path, TArray<uint8>& Out)
{
	TArray<uint8> All;
	if (!EvoStore::Read(Path, All))
	{
		return EEvoReadResult::Missing;
	}
	FMomentHead Head;
	if (!ReadMomentHead(All, Head) || All.Num() != Head.GetFileSize())
	{
		return EEvoReadResult::Damaged;
	}
	const TConstArrayView<uint8> Packed = TConstArrayView<uint8>(All).RightChop(sizeof(FMomentHead) + Head.CardSize + Head.FaceSize);
	return EvoStore::Print(Packed) == Head.PackedPrint && UnpackWorld(Packed, Head, Out) ? EEvoReadResult::Read : EEvoReadResult::Damaged;
}

TSharedPtr<FEvoPlanetFace> EvoMomentFile::ReadFace(const FString& Path)
{
	TArray<uint8> Bytes;
	FMomentHead Head;
	if (!EvoStore::ReadHead(Path, sizeof(FMomentHead), Bytes) || !ReadMomentHead(Bytes, Head))
	{
		return nullptr;
	}
	TArray<uint8> Face;
	uint32 Print = Head.FacePrint;
	if (Head.FaceSize > 0 && Head.FaceSize < LargestFace)
	{
		const int64 From = static_cast<int64>(sizeof(FMomentHead)) + Head.CardSize;
		if (!EvoStore::ReadHead(Path, From + Head.FaceSize, Bytes) || Bytes.Num() != From + Head.FaceSize)
		{
			return nullptr;
		}
		Face = TArray<uint8>(Bytes.GetData() + From, Head.FaceSize);
	}
	else
	{
		// A save of the former versions was copied byte for byte: its face was made afterwards, in a file beside.
		if (!EvoStore::Read(FPaths::ChangeExtension(Path, TEXT("face")), Bytes) || Bytes.Num() < 8)
		{
			return nullptr;
		}
		FMemory::Memcpy(&Print, Bytes.GetData(), sizeof(Print));
		Face = TArray<uint8>(Bytes.GetData() + sizeof(Print), Bytes.Num() - static_cast<int32>(sizeof(Print)));
	}
	const TSharedPtr<FEvoPlanetFace> Out = MakeShared<FEvoPlanetFace>();
	return EvoStore::Print(Face) == Print && EvoPack::Unpack(Face, *Out) ? Out : nullptr;
}

EvoStore::FResult EvoMomentFile::WriteFaceBeside(const FString& Root, const FString& Path, const FEvoPlanetFace& Face)
{
	const TArray<uint8> Bytes = EvoPack::Pack(Face);
	const uint32 Print = EvoStore::Print(Bytes);
	const TConstArrayView<uint8> Blocks[] = { TConstArrayView<uint8>(reinterpret_cast<const uint8*>(&Print), sizeof(Print)), Bytes };
	return EvoStore::WriteNew(Root, FPaths::ChangeExtension(Path, TEXT("face")), Blocks);
}

bool EvoMomentFile::IsWholeSave(TConstArrayView<uint8> World)
{
	static const uint8 Tail[13] = { 5, 0, 0, 0, 'N', 'o', 'n', 'e', 0, 0, 0, 0, 0 };
	return World.Num() >= 64 && FMemory::Memcmp(World.GetData() + World.Num() - sizeof(Tail), Tail, sizeof(Tail)) == 0;
}
