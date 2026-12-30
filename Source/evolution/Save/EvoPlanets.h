// Evolution — the planets of the player and their moments, as they are written on the disk.

#pragma once

#include "CoreMinimal.h"
#include "Simulation/EvoGameSetup.h"
#include "EvoPlanets.generated.h"

/** Why a world was kept. */
UENUM()
enum class EEvoMomentKind : uint8
{
	/** Every two minutes, by itself. */
	Auto,
	/** Asked for by the player. */
	Kept,
	/** On the way to the menu, or out of the game. */
	Left,
	/** Landmarks of its history: a species, a first, an era, the last mild day. */
	Born,
	First,
	Era,
	BeforeCold,
	/** The world of before: a sea or a sky moved as a whole, a new start, an older moment taken up again. */
	BeforeChange,
	BeforeRestart,
	BeforeReturn,
	/** Copied from a slot of the versions that knew one planet only. */
	Imported
};

/** Identity of a moment, written at the head of its file: a lost list is made again from the cards. */
USTRUCT()
struct EVOLUTION_API FEvoMomentCard
{
	GENERATED_BODY()

	UPROPERTY() uint32 Planet = 0;
	/** Never used twice on a planet. */
	UPROPERTY() int32 Number = 0;
	UPROPERTY() EEvoMomentKind Kind = EEvoMomentKind::Auto;
	/** What it is worth when room must be made: the lightest leaves first. */
	UPROPERTY() int32 Weight = 0;
	/** Universal time. */
	UPROPERTY() FDateTime SavedAt;
	/** Of the planet: seconds, year, living species and animals. */
	UPROPERTY() float Seconds = 0.f;
	UPROPERTY() int32 Year = 1;
	UPROPERTY() int32 Species = 0;
	UPROPERTY() int32 Individuals = 0;
	/** What had just happened ("The Brioumis"), and its pictogram. */
	UPROPERTY() FText Word;
	UPROPERTY() FName Sign;
	/** The planet, to make its entry again. */
	UPROPERTY() FSoftObjectPath Level;
	UPROPERTY() FEvoGameSetup Setup;
	UPROPERTY() int32 Seed = 0;
	UPROPERTY() FString PlanetName;
	/** Version of the world inside, and size of the file. */
	UPROPERTY() int32 Version = 0;
	UPROPERTY() int64 Bytes = 0;
	/** Former slot it was copied from, and the print of that file. */
	UPROPERTY() FString From;
	UPROPERTY() uint32 FromPrint = 0;
};

USTRUCT()
struct EVOLUTION_API FEvoPlanetEntry
{
	GENERATED_BODY()

	UPROPERTY() uint32 Id = 0;
	/** Chosen by the player (empty: read out of the seed). */
	UPROPERTY() FString Name;
	UPROPERTY() FSoftObjectPath Level;
	/** How its game started: the same choices give the same planet again. */
	UPROPERTY() FEvoGameSetup Setup;
	UPROPERTY() int32 Seed = 0;
	UPROPERTY() FDateTime CreatedAt;
	UPROPERTY() FDateTime PlayedAt;
	/** Taken away that day (no date: it is not). Its files stay for a while. */
	UPROPERTY() FDateTime TrashedAt;
	/** The oldest first. */
	UPROPERTY() TArray<FEvoMomentCard> Moments;

	bool IsTrashed() const { return TrashedAt.GetTicks() > 0; }
	const FEvoMomentCard* FindMoment(int32 Number) const { return Moments.FindByPredicate([Number](const FEvoMomentCard& M) { return M.Number == Number; }); }
	/** The last one written. */
	const FEvoMomentCard* GetNewest() const { return Moments.IsEmpty() ? nullptr : &Moments.Last(); }
	/** The last world of before. */
	const FEvoMomentCard* GetBefore() const
	{
		const int32 At = Moments.FindLastByPredicate([](const FEvoMomentCard& M) { return IsBefore(M.Kind); });
		return Moments.IsValidIndex(At) ? &Moments[At] : nullptr;
	}
	static bool IsBefore(EEvoMomentKind Kind) { return Kind == EEvoMomentKind::BeforeChange || Kind == EEvoMomentKind::BeforeRestart || Kind == EEvoMomentKind::BeforeReturn; }
};

/** A former slot already copied: its file is never read again unless it changes, and never written. */
USTRUCT()
struct EVOLUTION_API FEvoSlotImport
{
	GENERATED_BODY()

	UPROPERTY() FString Slot;
	UPROPERTY() int64 Bytes = 0;
	UPROPERTY() FDateTime WrittenAt;
	UPROPERTY() uint32 Print = 0;
	UPROPERTY() uint32 Planet = 0;
};

/** What came of reading a moment. */
enum class EEvoReadResult : uint8
{
	Read,
	/** No such file. */
	Missing,
	/** Cut or changed since it was written: it stays where it is, and says so. */
	Damaged,
	/** Written by a later version of the game. */
	TooNew,
	/** Its level no longer exists. */
	NoLevel
};

USTRUCT()
struct EVOLUTION_API FEvoPlanetIndex
{
	GENERATED_BODY()

	UPROPERTY() int32 Version = 1;
	UPROPERTY() TArray<FEvoPlanetEntry> Planets;
	/** Files that must leave, named before they do. */
	UPROPERTY() TArray<FString> ToRemove;
	UPROPERTY() TArray<FEvoSlotImport> Imports;
	/** The planet whose game was going on when this list was written (0: none, it was kept as it was left). Found at the next launch, its end is missing. */
	UPROPERTY() uint32 Playing = 0;
};
