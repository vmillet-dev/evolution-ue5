// Evolution — the games written down in Tools/Fixtures/Witness: which ones must be there, how they are read, and how the next ones are written.

#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

class UEvoSimulation;

namespace EvoWitness
{
	/** The references in force. A rule changed on purpose: Tools/Fixtures/Witness/LISEZMOI.md says how to write the next ones. */
	inline const TCHAR* const Bodies = TEXT("7E2");
	inline constexpr const TCHAR* FirstWithSenses = TEXT("V20-Sens-v1");
	inline constexpr const TCHAR* Games = FirstWithSenses;

	/** Ten games of the same length. Written here and not read from the files: a file that loses a game cannot take its test away with it. */
	struct FBench
	{
		const TCHAR* Name;
		int32 Minutes;
		/** Hunters are released from that minute on (0: never). */
		int32 HunterMinute;
	};
	inline constexpr FBench Benches[] = { { TEXT("bench_s10_m10_p0"), 10, 0 }, { TEXT("bench_s10_m12_p3"), 12, 3 }, { TEXT("bench_s10_m30_p5"), 30, 5 } };
	inline constexpr int32 SeedsPerBench = 10;
	constexpr int32 GetSeed(int32 Index) { return 1000 + 7919 * Index; }
	const FBench* FindBench(const FString& Name);

	/** What is compared of a game at its last minute. */
	struct FGameNumbers
	{
		int32 Population = 0;
		int32 LivingSpecies = 0;
		int32 Species = 0;
		int32 Speciations = 0;
		int32 Extinctions = 0;
		int32 Generations = 0;
		uint32 Checksum = 0;
		/** Both runs today use the full checksum. Historical V20 CSVs have only Checksum. */
		TOptional<uint32> WithSenseSlots;

		static FGameNumbers Read(const UEvoSimulation& Simulation);
		/** Every number that differs from the reference: "Animaux : attendu 41, obtenu 42". */
		TArray<FString> FindDifferences(const FGameNumbers& Reference) const;
	};

	/** Folder of a reference. */
	FString GetFolder(const TCHAR* Witness);
	/** A whole table, with the same end of line whatever wrote it. Empty: no such file. */
	FString ReadTable(const FString& Folder, const TCHAR* Name);

	/** The current reference, checked against V20 as well while both describe the same games. */
	TMap<int32, FGameNumbers> ReadReference(const FBench& Bench, TArray<FString>& OutFaults);

	enum class EFormat { V20, WithSenseSlotsV1 };

	/**
	 * The ten games of a bench, by seed. OutFaults: everything that is wrong with the file (missing, cut, a game missing, twice there or of another length, a value that
	 * is no number). A file with one fault proves nothing: no game is given.
	 */
	TMap<int32, FGameNumbers> ReadBench(const FString& Folder, const FBench& Bench, TArray<FString>& OutFaults, EFormat Format = EFormat::WithSenseSlotsV1);

	/**
	 * What the games give today, kept until all of them have been played in the same session of tests, each of them twice alike. Only then are they written, in a folder of
	 * their own: a session that stops, a game that fails or that never gives the same thing twice leaves nothing that could be taken for a reference.
	 */
	class FRecord
	{
	public:
		/** Root: the folder in which each whole session gets its own. */
		explicit FRecord(const FString& InRoot) : Root(InRoot) {}

		/** Of the tests: begins again with each session. */
		static FRecord& Get();

		void Reset();
		void Add(const FBench& Bench, int32 Seed, const FGameNumbers& Numbers);
		/** That game is not the same twice: this session writes nothing. */
		void Spoil(const FBench& Bench, int32 Seed);
		int32 Num() const { return Lines.Num(); }

		enum class EResult : uint8 { Incomplete, Spoiled, Written, Failed };
		/** Writes the tables once nothing is missing, then reads them again. OutText: their folder, or what went wrong. */
		EResult WriteOnceWhole(FString& OutText);

	private:
		static FString MakeKey(const FBench& Bench, int32 Seed) { return FString::Printf(TEXT("%s %d"), Bench.Name, Seed); }

		FString Root;
		TMap<FString, FGameNumbers> Lines;
		FString SpoiledBy;
	};

	/** A folder no other session writes in, under Saved/Automation/Temoins. */
	FString MakeSessionFolder(const FString& Root);
}

#endif
