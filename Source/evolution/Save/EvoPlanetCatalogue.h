// Evolution — the list of the planets of a player, and what their folders really hold.

#pragma once

#include "CoreMinimal.h"
#include "Save/EvoPlanets.h"

/**
 * One folder per planet, one file per moment, and a list that saves reading them all. The files decide: a moment the list forgot is found again from its card, one whose
 * file is gone leaves it. This is the memory of it: who writes the list to the disk, and when, is the business of UEvoPlanetSubsystem.
 */
class EVOLUTION_API FEvoPlanetCatalogue
{
public:
	/** ListBytes: the last list written (empty: none can be read). True: the folders said something else, and the list must be written again. */
	bool Open(const FString& InRoot, const TArray<uint8>& ListBytes);
	/** The list, as Open takes it. */
	TArray<uint8> Pack() const;

	// ---- What is there
	/** Last played first. */
	TArray<const FEvoPlanetEntry*> List(bool bTrashed) const;
	const FEvoPlanetEntry* Find(uint32 Planet) const;
	FEvoPlanetEntry* FindMutable(uint32 Planet);
	TConstArrayView<FEvoPlanetEntry> GetAll() const { return Index.Planets; }
	/** Chosen, or read out of its seed; two planets of the same name are told apart. */
	FText GetName(const FEvoPlanetEntry& Planet) const;
	/** Files that could not be read (they are left where they are). */
	const TArray<FString>& GetDamaged() const { return Damaged; }
	FString GetPath(uint32 Planet, int32 Number) const { return Root / GetFile(Planet, Number); }

	// ---- Changes
	/** Never used before, by a planet that left either. */
	uint32 MakePlanetId() const;
	int32 TakeNumber(uint32 Planet) { return ++LastNumbers.FindOrAdd(Planet); }
	/** Adds a moment that is on the disk; its planet is made from the card if the list does not have it. */
	FEvoPlanetEntry& Add(const FEvoMomentCard& Moment);
	/** The moment leaves its planet. Its files are named among those that must be removed once the list that says so is written. */
	void Retire(uint32 Planet, int32 Number);
	/** Files that must leave, from the folder of the planets. Those that are gone are no longer named. */
	const TArray<FString>& ListLeaving();

	// ---- The last game
	/** This planet is being played: until it is closed, its end is not on the disk. 0: it was kept as it was left. */
	void SetPlayed(uint32 Planet) { Index.Playing = Planet; }
	/** Did the last game on that planet stop before it could be kept as it was left? Yes once: whoever asks tells the player. */
	bool TakeInterruption(uint32 Planet);

	// ---- Saves of the former versions
	/** Print: of its bytes. WrittenAt, Bytes: enough to know it again without reading it. */
	bool IsImported(const FString& Slot, int64 Bytes, const FDateTime& WrittenAt) const;
	FEvoSlotImport* FindImport(const FString& Slot, uint32 Print);
	void AddImport(const FEvoSlotImport& Import);
	/** The planet that slot was copied to (0: it was not). */
	uint32 FindImportedPlanet(const FString& Slot) const;
	/** The planet a moment of the former versions belongs to: the same relief and the same first animals. Null: one of its own. */
	const FEvoPlanetEntry* FindSamePlanet(const FEvoMomentCard& Moment) const;

private:
	static FString GetFile(uint32 Planet, int32 Number) { return FString::Printf(TEXT("%08x/%06d.evo"), Planet, Number); }
	/** Reads a folder; what the list did not know is added. True: something was. */
	bool ReadFolder(const FString& Folder, uint32 Planet, TSet<FString>& OutThere);
	/** Forgets the moments without a file and the planets taken away long ago. True: something left. */
	bool ForgetGone(const TSet<FString>& There);

	FString Root;
	FEvoPlanetIndex Index;
	/** The greatest number seen in the folder of each planet: never given twice. */
	TMap<uint32, int32> LastNumbers;
	TArray<FString> Damaged;
	uint32 Interrupted = 0;
};
