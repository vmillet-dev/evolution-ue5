// Evolution — files that are written whole, or not at all.

#pragma once

#include "CoreMinimal.h"

/** What was being done when it failed. */
enum class EEvoDiskStep : uint8
{
	/** The folder and the draft. */
	Open,
	Write,
	/** Out of the memory of the system, onto the disk. */
	Flush,
	/** Read again and compared. */
	Check,
	/** The draft takes its name: from there on the file exists. */
	Rename,
	/** One of the two copies of a list. */
	Index,
	Remove
};

/** Breakdowns asked for by the checks (scripted runs only). */
enum class EEvoDiskFault : uint8
{
	None,
	/** The disk says no. */
	Refuse,
	/** The disk is full. */
	Full,
	/** The game dies here: nothing more is written until EvoStore::Revive. */
	Stop
};

/**
 * The engine writes a save over the one before: emptied, then filled. A game that stops in between, or a full disk, loses both. Here nothing that is good is ever
 * written over: a file is a draft (.tmp) until it has been flushed, read again and compared, then it takes a name that was free; a list has two copies written in
 * turn. Any thread. No path outside of the folder given is ever written nor removed.
 */
namespace EvoStore
{
	struct EVOLUTION_API FResult
	{
		bool bDone = false;
		EEvoDiskStep Where = EEvoDiskStep::Open;
		/** No room left. */
		bool bFull = false;
		explicit operator bool() const { return bDone; }
	};

	/** The blocks one after the other. Path must be free. */
	EVOLUTION_API FResult WriteNew(const FString& Root, const FString& Path, TConstArrayView<TConstArrayView<uint8>> Blocks);
	EVOLUTION_API bool Read(const FString& Path, TArray<uint8>& Out);
	/** First bytes only (a card, without the world behind it). */
	EVOLUTION_API bool ReadHead(const FString& Path, int64 Bytes, TArray<uint8>& Out);
	EVOLUTION_API FResult Remove(const FString& Root, const FString& Path);

	/** Two copies, <Stem>_a and <Stem>_b: the last good one is never touched. Serial: of the last one read or written. */
	EVOLUTION_API FResult WriteTwin(const FString& Root, const FString& Stem, uint32& Serial, TConstArrayView<uint8> Bytes);
	/** False: neither copy is good (or none exists). */
	EVOLUTION_API bool ReadTwin(const FString& Stem, uint32& Serial, TArray<uint8>& Out);

	/** Room for that many bytes, and what is left to the rest of the computer. Below zero: what is about to be removed gives back more than what is written. */
	EVOLUTION_API bool HasRoom(const FString& Path, int64 Bytes);

	EVOLUTION_API bool IsInside(const FString& Root, const FString& Path);
	EVOLUTION_API uint32 Print(TConstArrayView<uint8> Bytes, uint32 From = 0);

	/** Checks only: what happens at each step. Ignored outside of a scripted run. */
	extern EVOLUTION_API TFunction<EEvoDiskFault(EEvoDiskStep Step, const FString& Path, int64 Bytes)> Fault;
	/** Did the game "die" (EEvoDiskFault::Stop)? */
	EVOLUTION_API bool IsDead();
	EVOLUTION_API void Revive();
}
