// Evolution — the rules of life have not moved by accident: fixed bodies and whole games compared with what was written down (Tools/Fixtures/Witness).

#include "Tests/EvoTestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Creatures/EvoCreatureVisualSet.h"
#include "Charter/EvoBodyQuantities.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/Csv/CsvParser.h"
#include "Simulation/EvoLevelDefinition.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSpeciesArchetype.h"
#include "Tests/EvoTestPose.h"

namespace EvoWitness
{
	/** The references in force. A rule changed on purpose: Tools/Fixtures/Witness/LISEZMOI.md says how to write the next ones. */
	static const TCHAR* const Bodies = TEXT("7E2");
	static const TCHAR* const Games = TEXT("V20");
	static const TCHAR* const Benches[] = { TEXT("bench_s10_m10_p0"), TEXT("bench_s10_m12_p3"), TEXT("bench_s10_m30_p5") };

	static FString Read(const TCHAR* Witness, const TCHAR* Name)
	{
		FString Text;
		FFileHelper::LoadFileToString(Text, *(FPaths::ProjectDir() / TEXT("Tools/Fixtures/Witness") / Witness / Name + TEXT(".csv")));
		return Text.Replace(TEXT("\r\n"), TEXT("\n"));
	}

	/** The founders, every level of every module, and the four lengths at their limits for each number of legs. */
	static TArray<TPair<FString, FEvoGenome>> MakeCases(const UEvoSimulation& Sim, int32 ArchetypeIndex)
	{
		const UEvoGenomeConfig& Config = *Sim.GetGenomeConfig();
		const UEvoSpeciesArchetype& Archetype = *Sim.GetArchetype(ArchetypeIndex);
		const FEvoGenome Default = Config.MakeDefaultGenome();
		TArray<TPair<FString, FEvoGenome>> Out = { { TEXT("default"), Default }, { TEXT("founder"), Config.MakeGenome(Archetype.FounderGenes, Archetype.FounderLegPairs) } };
		for (int32 I = 0; I < Sim.GetLevel()->InitialSpecies.Num(); ++I)
		{
			const FEvoSpeciesSpawn& Spawn = Sim.GetLevel()->InitialSpecies[I];
			if (Spawn.Archetype && Spawn.Archetype != &Archetype) { continue; }
			FEvoGenome Genome = Spawn.Genome;
			Config.Sanitize(Genome);
			Out.Emplace(FString::Printf(TEXT("level_species_%d"), I), Genome);
		}
		for (int32 M = 0; M < Config.NumModules(); ++M)
		{
			for (int32 Level = Config.Modules[M].MinLevel; Level <= Config.Modules[M].MaxLevel; ++Level)
			{
				FEvoGenome Genome = Default;
				Genome.SetModule(M, Level);
				Out.Emplace(FString::Printf(TEXT("%s_%d"), *Config.Modules[M].Id.ToString(), Level), Genome);
			}
		}
		const int32 Legs = Config.FindModule(Config.LegsModule);
		for (int32 Pairs = 0; Pairs <= Config.Modules[Legs].MaxLevel; ++Pairs)
		{
			for (const FName Length : { Config.BodyPlan.BodyLengthTrait, Config.BodyPlan.NeckLengthTrait, Config.BodyPlan.TailLengthTrait, Config.BodyPlan.LegLengthTrait })
			{
				for (const float Value : { 0.f, 1.f })
				{
					FEvoGenome Genome = Default;
					Genome.SetModule(Legs, Pairs);
					Genome.Set(Config.FindGene(Length), Value);
					Out.Emplace(FString::Printf(TEXT("legs%d_%s_%s"), Pairs, *Length.ToString(), Value > 0.5f ? TEXT("max") : TEXT("min")), Genome);
				}
			}
		}
		return Out;
	}

	/** What the reference calls the numbers of a body, in its order. */
	static FString WriteBodies(const UEvoSimulation& Sim)
	{
		const TConstArrayView<FName> Lists[] = { TConstArrayView<FName>(EvoBody::GetBodyPlanNames()), EvoBody::GetPhysiologyNames() };
		FString Out = TEXT("archetype,case,abilities");
		for (const TConstArrayView<FName>& Names : Lists) { for (const FName Name : Names) { Out += TEXT(",") + Name.ToString(); } }
		Out += TEXT("\n");
		for (int32 A = 0; A < Sim.GetNumArchetypes(); ++A)
		{
			for (const TPair<FString, FEvoGenome>& Case : MakeCases(Sim, A))
			{
				FEvoCreature C;
				C.Genome = Case.Value;
				C.Archetype = static_cast<uint8>(A);
				C.Phenotype = Sim.ComputePhenotype(C.Genome, A);
				Out += FString::Printf(TEXT("%s,%s,%d"), *Sim.GetArchetype(A)->Id.ToString(), *Case.Key, Sim.AbilitiesOf(C));
				for (const TConstArrayView<FName>& Names : Lists)
				{
					for (const FName Name : Names)
					{
						float Value = 0.f;
						EvoBody::Read(Name, *Sim.GetGenomeConfig(), C.Genome, C.Phenotype, Value);
						// Enough digits to tell two floats apart.
						Out += FString::Printf(TEXT(",%.9g"), Value);
					}
				}
				Out += TEXT("\n");
			}
		}
		return Out;
	}

	/** The bones, the feet and the head at rest on flat ground, with the two ends and the middle of the spine. */
	static FString WriteJoints(const UEvoSimulation& Sim)
	{
		FString Out = TEXT("archetype,case,piece,index,x,y,z,extent_x,extent_y,extent_z\n");
		for (int32 A = 0; A < Sim.GetNumArchetypes(); ++A)
		{
			const UEvoCreatureVisualSet& Look = *Sim.GetArchetype(A)->Visuals;
			for (const TPair<FString, FEvoGenome>& Case : MakeCases(Sim, A))
			{
				FEvoSkeletonPose Pose;
				EvoSkeleton::Build(Look.Skeleton, EvoProbe::MakeInput(Look, *Sim.GetGenomeConfig(), Case.Value, Sim.ComputePhenotype(Case.Value, A), EvoProbe::EAction::Rest, 0.f, true), Pose);
				auto Write = [&](const FString& Piece, int32 Index, const FEvoSkeletonBead& B)
				{
					Out += FString::Printf(TEXT("%s,%s,%s,%d,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f\n"), *Sim.GetArchetype(A)->Id.ToString(), *Case.Key, *Piece, Index, B.Center.X, B.Center.Y, B.Center.Z, B.Extent.X, B.Extent.Y, B.Extent.Z);
				};
				TArray<const FEvoSkeletonBead*> Spine;
				int32 Index[int32(EEvoSkeletonPiece::Count)] = {};
				for (const FEvoSkeletonBead& B : Pose.Beads)
				{
					if (B.Piece == EEvoSkeletonPiece::Segment) { if (B.Tube != 0.4f) { Spine.Add(&B); } continue; }
					Write(StaticEnum<EEvoSkeletonPiece>()->GetNameStringByValue(int64(B.Piece)), Index[int32(B.Piece)]++, B);
				}
				if (Spine.Num() > 2) { for (const int32 I : { 0, Spine.Num() / 2, Spine.Num() - 1 }) { Write(TEXT("Spine"), I, *Spine[I]); } }
			}
		}
		return Out;
	}

	/** The first values that differ between two tables whose first Keys columns name the line (empty: none). Costs are not compared. */
	static TArray<FString> Compare(const FString& Expected, const FString& Actual, int32 Keys)
	{
		const FCsvParser A(Expected), B(Actual);
		const FCsvParser::FRows &X = A.GetRows(), &Y = B.GetRows();
		TArray<FString> Out;
		if (X.Num() < 2) { return { TEXT("la référence est absente ou vide") }; }
		if (X.Num() != Y.Num()) { Out.Add(FString::Printf(TEXT("%d lignes attendues, %d obtenues"), X.Num() - 1, Y.Num() - 1)); }
		for (int32 Row = 1; Row < FMath::Min(X.Num(), Y.Num()); ++Row)
		{
			for (int32 Column = 0; Column < X[0].Num(); ++Column)
			{
				const int32 Same = Y[0].IndexOfByPredicate([&](const TCHAR* Name) { return FCString::Strcmp(Name, X[0][Column]) == 0; });
				const TCHAR* Got = Y[Row].IsValidIndex(Same) ? Y[Row][Same] : TEXT("rien");
				if (FCString::Strcmp(X[Row][Column], Got) == 0) { continue; }
				FString Where;
				for (int32 K = 0; K < Keys; ++K) { Where += FString(X[Row][K]) + TEXT(" "); }
				Out.Add(FString::Printf(TEXT("%s%s : attendu %s, obtenu %s"), *Where, X[0][Column], X[Row][Column], Got));
				break;
			}
		}
		return Out;
	}

	/** Where the values of today are written, ready to become the next reference. */
	static FString GetNewFile(const FString& Name) { return FPaths::ConvertRelativePathToFull(FPaths::AutomationDir() / TEXT("Temoins") / Name + TEXT(".csv")); }

	/** The numbers of a game that are compared, by the name of their column. */
	static const TCHAR* const Numbers[] = { TEXT("population"), TEXT("living_species"), TEXT("species_total"), TEXT("speciations"), TEXT("extinctions"), TEXT("max_generation"), TEXT("checksum") };

	/** Notes what a game gave today, in place of the line this seed had: a whole run leaves a whole reference. */
	static void Note(const FString& Bench, const FString& Start, const TMap<FString, FString>& Now)
	{
		FString Header = TEXT("seed,minutes,predator_minute"), Line = Start;
		for (const TCHAR* Column : Numbers) { Header += FString(TEXT(",")) + Column; Line += TEXT(",") + Now.FindRef(Column); }
		TArray<FString> Lines;
		FFileHelper::LoadFileToStringArray(Lines, *GetNewFile(Bench));
		if (Lines.IsEmpty() || Lines[0] != Header) { Lines = { Header }; }
		const int32 Same = Lines.IndexOfByPredicate([&](const FString& One) { return One.StartsWith(Start + TEXT(",")); });
		if (Same == INDEX_NONE) { Lines.Add(Line); } else { Lines[Same] = Line; }
		FFileHelper::SaveStringArrayToFile(Lines, *GetNewFile(Bench), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	}

	struct FGame
	{
		int32 Seed = 0;
		int32 Minutes = 0;
		int32 HunterMinute = 0;
		TMap<FString, FString> Numbers;
	};

	/** "bench_s10_m30_p5 8919": the line of that seed in that bench. */
	static bool ReadGame(const FString& Command, FGame& Out)
	{
		FString Bench, Seed;
		if (!Command.Split(TEXT(" "), &Bench, &Seed)) { return false; }
		const FCsvParser File(Read(Games, *Bench));
		const FCsvParser::FRows& Rows = File.GetRows();
		for (int32 Row = 1; Row < Rows.Num(); ++Row)
		{
			TMap<FString, FString> Line;
			for (int32 Column = 0; Column < Rows[0].Num(); ++Column) { Line.Add(FString(Rows[0][Column]).TrimStart(), Rows[Row][Column]); }
			if (Line.FindRef(TEXT("seed")) != Seed) { continue; }
			Out.Seed = FCString::Atoi(*Seed);
			Out.Minutes = FCString::Atoi(*Line.FindRef(TEXT("minutes")));
			Out.HunterMinute = FCString::Atoi(*Line.FindRef(TEXT("predator_minute")));
			Out.Numbers = MoveTemp(Line);
			return true;
		}
		return false;
	}
}

BEGIN_DEFINE_SPEC(FEvoBodiesWitnessSpec, "Evolution.Regression.Corps", EvoTest::Quick)
	void TestSame(const TCHAR* Name, const FString& Actual, int32 Keys)
	{
		const TArray<FString> Differences = EvoWitness::Compare(EvoWitness::Read(EvoWitness::Bodies, Name), Actual, Keys);
		if (Differences.IsEmpty()) { return; }
		const FString File = EvoWitness::GetNewFile(Name);
		FFileHelper::SaveStringToFile(Actual, *File, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
		for (int32 I = 0; I < FMath::Min(Differences.Num(), 10); ++I) { AddError(Differences[I]); }
		AddError(FString::Printf(TEXT("%d lignes différentes. Le nouveau relevé est dans %s."), Differences.Num(), *File));
	}
END_DEFINE_SPEC(FEvoBodiesWitnessSpec)

void FEvoBodiesWitnessSpec::Define()
{
	It(TEXT("Les corps de référence gardent leurs capacités, au dernier chiffre"), [this]()
	{
		FEvoTestProfile Profile;
		FEvoTestGame Game;
		Game.Start();
		TestSame(TEXT("bodies"), EvoWitness::WriteBodies(Game.Simulation()), 2);
	});

	It(TEXT("Leurs os, leurs pieds et leur tête sont à la même place"), [this]()
	{
		FEvoTestProfile Profile;
		FEvoTestGame Game;
		Game.Start();
		TestSame(TEXT("joints"), EvoWitness::WriteJoints(Game.Simulation()), 4);
	});
}

/** Whole games, without a player: ten seeds for ten minutes, for twelve with hunters from the third, and for thirty with hunters from the fifth. */
IMPLEMENT_COMPLEX_AUTOMATION_TEST(FEvoGamesWitnessTest, "Evolution.Regression.Parties", EvoTest::Long)

void FEvoGamesWitnessTest::GetTests(TArray<FString>& OutNames, TArray<FString>& OutCommands) const
{
	for (const TCHAR* Bench : EvoWitness::Benches)
	{
		const FCsvParser File(EvoWitness::Read(EvoWitness::Games, Bench));
		for (int32 Row = 1; Row < File.GetRows().Num(); ++Row)
		{
			const FString Seed = File.GetRows()[Row][0], Minutes = File.GetRows()[Row][1];
			OutNames.Add(FString::Printf(TEXT("%s minutes.Graine %s"), *Minutes, *Seed));
			OutCommands.Add(FString::Printf(TEXT("%s %s"), Bench, *Seed));
		}
	}
}

bool FEvoGamesWitnessTest::RunTest(const FString& Command)
{
	EvoWitness::FGame Expected;
	if (!EvoWitness::ReadGame(Command, Expected)) { AddError(FString::Printf(TEXT("La référence ne contient pas « %s »"), *Command)); return false; }
	FEvoTestProfile Profile;
	uint32 Checksums[2] = {};
	for (uint32& Checksum : Checksums)
	{
		FEvoTestGame Game;
		Game.StartAlone(Expected.Seed);
		Game.PlayMinutes(Expected.Minutes, Expected.HunterMinute);
		const UEvoSimulation& Sim = Game.Simulation();
		Checksum = Sim.ComputeStateChecksum();
		if (&Checksum != &Checksums[0]) { break; }
		int32 Split = 0, Gone = 0, Generation = 0;
		for (const FEvoSpecies& S : Sim.GetAllSpecies()) { Split += S.ParentSpeciesId != INDEX_NONE; Gone += S.bExtinct; Generation = FMath::Max(Generation, S.MaxGeneration); }
		TMap<FString, FString> Today;
		auto Same = [&](const TCHAR* What, const TCHAR* Column, const FString& Now) { Today.Add(Column, Now); TestEqual(FString::Printf(TEXT("%s après %d minutes"), What, Expected.Minutes), Now, Expected.Numbers.FindRef(Column)); };
		Same(TEXT("Animaux"), TEXT("population"), LexToString(Sim.GetTotalPopulation()));
		Same(TEXT("Espèces vivantes"), TEXT("living_species"), LexToString(Sim.GetLivingSpeciesCount()));
		Same(TEXT("Espèces depuis le début"), TEXT("species_total"), LexToString(Sim.GetAllSpecies().Num()));
		Same(TEXT("Séparations"), TEXT("speciations"), LexToString(Split));
		Same(TEXT("Extinctions"), TEXT("extinctions"), LexToString(Gone));
		Same(TEXT("Générations"), TEXT("max_generation"), LexToString(Generation));
		Same(TEXT("Somme de contrôle du monde"), TEXT("checksum"), FString::Printf(TEXT("%08x"), Checksum));
		EvoWitness::Note(Command.Left(Command.Find(TEXT(" "))), FString::Printf(TEXT("%d,%d,%d"), Expected.Seed, Expected.Minutes, Expected.HunterMinute), Today);
		if (HasAnyErrors()) { AddInfo(FString::Printf(TEXT("Les nombres d'aujourd'hui sont dans %s"), *EvoWitness::GetNewFile(Command.Left(Command.Find(TEXT(" ")))))); }
	}
	TestEqual(TEXT("La même partie rejouée"), Checksums[1], Checksums[0]);
	return !HasAnyErrors();
}

#endif
