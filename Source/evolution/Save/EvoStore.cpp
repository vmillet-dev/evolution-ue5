// Evolution — files that are written whole, or not at all.

#include "Save/EvoStore.h"
#include "Core/EvoSettings.h"
#include "Core/EvoTypes.h"
#include "HAL/PlatformFileManager.h"
#include "HAL/PlatformProcess.h"
#include "Misc/Crc.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

#include <atomic>

TFunction<EEvoDiskFault(EEvoDiskStep, const FString&, int64)> EvoStore::Fault;

namespace EvoStoreInside
{
	/** Room left to the rest of the computer. */
	constexpr uint64 Spare = 32ull << 20;
	constexpr uint32 TwinMark = 0x4B4F5645u; // "EVOK"

	static std::atomic<bool> bDead = false;

	static IPlatformFile& Disk() { return FPlatformFileManager::Get().GetPlatformFile(); }

	/** Does this step fail? A stop is a refusal after which nothing works any more. */
	static bool Fails(EEvoDiskStep Step, const FString& Path, int64 Bytes, EvoStore::FResult& Out)
	{
		Out.Where = Step;
		if (bDead) { return true; }
		if (!EvoStore::Fault || !UEvoProjectSettings::IsScriptedRun()) { return false; }
		const EEvoDiskFault What = EvoStore::Fault(Step, Path, Bytes);
		if (What == EEvoDiskFault::Stop) { bDead = true; }
		if (What == EEvoDiskFault::Full) { Out.bFull = true; }
		return What != EEvoDiskFault::None;
	}
}

using namespace EvoStoreInside;

bool EvoStore::IsDead() { return bDead; }
void EvoStore::Revive() { bDead = false; }

uint32 EvoStore::Print(TConstArrayView<uint8> Bytes, uint32 From) { return FCrc::MemCrc32(Bytes.GetData(), Bytes.Num(), From); }

bool EvoStore::HasRoom(const FString& Path, int64 Bytes)
{
	uint64 Total = 0, Free = 0;
	// Unknown: let the writing itself say it.
	return !FPlatformMisc::GetDiskTotalAndFreeSpace(FPaths::ConvertRelativePathToFull(FPaths::GetPath(Path)), Total, Free) || Total == 0 || int64(Free) > Bytes + int64(Spare);
}

bool EvoStore::IsInside(const FString& Root, const FString& Path)
{
	FString Whole = FPaths::ConvertRelativePathToFull(Path), Folder = FPaths::ConvertRelativePathToFull(Root);
	FPaths::NormalizeDirectoryName(Folder);
	return !Root.IsEmpty() && FPaths::CollapseRelativeDirectories(Whole) && !Whole.Contains(TEXT("..")) && Whole.StartsWith(Folder + TEXT("/"));
}

EvoStore::FResult EvoStore::WriteNew(const FString& Root, const FString& Path, TConstArrayView<TConstArrayView<uint8>> Blocks)
{
	FResult Out;
	int64 Size = 0;
	uint32 Good = 0;
	for (const TConstArrayView<uint8>& Block : Blocks) { Size += Block.Num(); Good = Print(Block, Good); }
	const FString Draft = Path + TEXT(".tmp");
	if (bDead || !IsInside(Root, Path) || Disk().FileExists(*Path)) { return Out; }
	if (Fails(EEvoDiskStep::Open, Path, Size, Out)) { return Out; }
	if (!HasRoom(Path, Size)) { Out.bFull = true; return Out; }
	Disk().CreateDirectoryTree(*FPaths::GetPath(Path));

	// Whatever goes wrong before the end, the draft leaves; unless the game itself has died: it is removed at the next start.
	auto GiveUp = [&]() { if (!bDead) { Disk().DeleteFile(*Draft); } return Out; };
	// The draft is closed before it is removed: an open file cannot be.
	auto WriteDraft = [&]()
	{
		const TUniquePtr<IFileHandle> File(Disk().OpenWrite(*Draft));
		if (!File) { return false; }
		int64 Written = 0;
		for (const TConstArrayView<uint8>& Block : Blocks)
		{
			// Large blocks in pieces: a full disk is met in the middle of one.
			for (int64 At = 0; At < Block.Num();)
			{
				const int64 Part = FMath::Min<int64>(Block.Num() - At, 1 << 20);
				if (Fails(EEvoDiskStep::Write, Path, Written + Part, Out)) { if (bDead) { File->Write(Block.GetData() + At, Part / 2); } return false; }
				if (!File->Write(Block.GetData() + At, Part)) { Out.bFull = !HasRoom(Path, Size - Written); return false; }
				At += Part;
				Written += Part;
			}
		}
		return !Fails(EEvoDiskStep::Flush, Path, Size, Out) && File->Flush(true);
	};
	if (!WriteDraft()) { return GiveUp(); }
	{
		TArray<uint8> Again;
		if (Fails(EEvoDiskStep::Check, Path, Size, Out) || !Read(Draft, Again) || Again.Num() != Size || Print(Again) != Good) { return GiveUp(); }
	}
	if (Fails(EEvoDiskStep::Rename, Path, Size, Out)) { return GiveUp(); }
	// Something may still hold the file just written (an antivirus): a few more tries.
	for (int32 Try = 0; Try < 8 && !Out.bDone; ++Try)
	{
		if (Try > 0) { FPlatformProcess::Sleep(0.02f * Try); }
		Out.bDone = Disk().MoveFile(*Path, *Draft);
	}
	return Out.bDone ? Out : GiveUp();
}

bool EvoStore::Read(const FString& Path, TArray<uint8>& Out)
{
	return Disk().FileExists(*Path) && FFileHelper::LoadFileToArray(Out, *Path, FILEREAD_Silent);
}

bool EvoStore::ReadHead(const FString& Path, int64 Bytes, TArray<uint8>& Out)
{
	const TUniquePtr<IFileHandle> File(Disk().OpenRead(*Path));
	if (!File) { return false; }
	Out.SetNumUninitialized(FMath::Min(Bytes, File->Size()));
	return File->Read(Out.GetData(), Out.Num());
}

EvoStore::FResult EvoStore::Remove(const FString& Root, const FString& Path)
{
	FResult Out;
	if (bDead || !IsInside(Root, Path) || Fails(EEvoDiskStep::Remove, Path, 0, Out)) { return Out; }
	Out.bDone = !Disk().FileExists(*Path) || Disk().DeleteFile(*Path);
	return Out;
}

// ------------------------------------------------------------------------------------------------ Two copies, written in turn

namespace EvoStoreInside
{
	struct FTwinHead { uint32 Mark = TwinMark; uint32 Serial = 0; uint32 Size = 0; uint32 Good = 0; };

	static FString TwinPath(const FString& Stem, int32 Which) { return Stem + (Which == 0 ? TEXT("_a.evo") : TEXT("_b.evo")); }

	/** False: missing, cut or damaged. */
	static bool ReadOne(const FString& Path, uint32& Serial, TArray<uint8>& Out)
	{
		TArray<uint8> All;
		FTwinHead Head;
		if (!EvoStore::Read(Path, All) || All.Num() < int32(sizeof(Head))) { return false; }
		FMemory::Memcpy(&Head, All.GetData(), sizeof(Head));
		const TConstArrayView<uint8> Body = TConstArrayView<uint8>(All).RightChop(sizeof(Head));
		if (Head.Mark != TwinMark || Head.Size != uint32(Body.Num()) || Head.Good != EvoStore::Print(Body, Head.Serial)) { return false; }
		Serial = Head.Serial;
		Out = TArray<uint8>(Body);
		return true;
	}
}

bool EvoStore::ReadTwin(const FString& Stem, uint32& Serial, TArray<uint8>& Out)
{
	uint32 Numbers[2] = { 0, 0 };
	TArray<uint8> Bodies[2];
	const bool bA = ReadOne(TwinPath(Stem, 0), Numbers[0], Bodies[0]), bB = ReadOne(TwinPath(Stem, 1), Numbers[1], Bodies[1]);
	if (!bA && !bB) { return false; }
	const int32 Last = bA && (!bB || Numbers[0] > Numbers[1]) ? 0 : 1;
	Serial = Numbers[Last];
	Out = MoveTemp(Bodies[Last]);
	return true;
}

EvoStore::FResult EvoStore::WriteTwin(const FString& Root, const FString& Stem, uint32& Serial, TConstArrayView<uint8> Bytes)
{
	FResult Out;
	if (bDead) { return Out; }
	// Over the copy that is not the last good one.
	uint32 Numbers[2] = { 0, 0 };
	TArray<uint8> Kept;
	const bool bA = ReadOne(TwinPath(Stem, 0), Numbers[0], Kept), bB = ReadOne(TwinPath(Stem, 1), Numbers[1], Kept);
	const int32 Which = !bA ? 0 : !bB ? 1 : Numbers[0] > Numbers[1] ? 1 : 0;
	const FString Path = TwinPath(Stem, Which);
	const uint32 Next = FMath::Max3(Serial, bA ? Numbers[0] : 0u, bB ? Numbers[1] : 0u) + 1;
	FTwinHead Head;
	Head.Serial = Next;
	Head.Size = Bytes.Num();
	Head.Good = Print(Bytes, Next);
	const int64 Size = sizeof(Head) + Bytes.Num();
	if (!IsInside(Root, Path)) { return Out; }
	if (Fails(EEvoDiskStep::Index, Path, Size, Out))
	{
		// The worst moment to die: that copy is cut in the middle.
		if (bDead) { const TUniquePtr<IFileHandle> File(Disk().OpenWrite(*Path)); if (File) { File->Write(reinterpret_cast<const uint8*>(&Head), sizeof(Head)); File->Write(Bytes.GetData(), Bytes.Num() / 2); } }
		return Out;
	}
	if (!HasRoom(Path, Size)) { Out.bFull = true; return Out; }
	Disk().CreateDirectoryTree(*FPaths::GetPath(Path));
	{
		const TUniquePtr<IFileHandle> File(Disk().OpenWrite(*Path));
		if (!File || !File->Write(reinterpret_cast<const uint8*>(&Head), sizeof(Head)) || !File->Write(Bytes.GetData(), Bytes.Num()) || !File->Flush(true)) { return Out; }
	}
	uint32 Again = 0;
	if (!ReadOne(Path, Again, Kept) || Again != Next) { return Out; }
	Serial = Next;
	Out.bDone = true;
	return Out;
}
