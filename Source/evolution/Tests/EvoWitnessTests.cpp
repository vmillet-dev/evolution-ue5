// Evolution — the rules of life have not moved by accident: fixed bodies and whole games compared with what was written down (Tools/Fixtures/Witness).

#include "Tests/EvoTestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Creatures/EvoCreatureVisualSet.h"
#include "Charter/EvoBodyQuantities.h"
#include "Core/EvoProfile.h"
#include "Genetics/EvoGenomeConfig.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/Csv/CsvParser.h"
#include "Simulation/EvoLevelDefinition.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSpeciesArchetype.h"
#include "Tests/EvoTestPose.h"
#include "Tests/EvoWitness.h"

namespace EvoWitness
{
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
			if (X[Row].Num() != X[0].Num())
			{
				Out.Add(FString::Printf(TEXT("la référence est abîmée : sa ligne %d a %d valeurs pour %d colonnes"), Row + 1, X[Row].Num(), X[0].Num()));
				continue;
			}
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

}

BEGIN_DEFINE_SPEC(FEvoBodiesWitnessSpec, "Evolution.Regression.Corps", EvoTest::Quick)
	void TestSame(const TCHAR* Name, const FString& Actual, int32 Keys)
	{
		const TArray<FString> Differences = EvoWitness::Compare(EvoWitness::ReadTable(EvoWitness::GetFolder(EvoWitness::Bodies), Name), Actual, Keys);
		if (Differences.IsEmpty())
		{
			return;
		}
		for (int32 I = 0; I < FMath::Min(Differences.Num(), 10); ++I)
		{
			AddError(Differences[I]);
		}
		const FString File = EvoWitness::MakeSessionFolder(FPaths::AutomationDir() / TEXT("Temoins")) / Name + TEXT(".csv");
		const bool bWritten = FFileHelper::SaveStringToFile(Actual, *File, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
		AddError(FString::Printf(TEXT("%d lignes différentes. %s %s"), Differences.Num(), bWritten ? TEXT("Le nouveau relevé est dans") : TEXT("Le nouveau relevé n'a pas pu être écrit dans"), *File));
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
	for (const EvoWitness::FBench& Bench : EvoWitness::Benches)
	{
		for (int32 Index = 0; Index < EvoWitness::SeedsPerBench; ++Index)
		{
			OutNames.Add(FString::Printf(TEXT("%d minutes.Graine %d"), Bench.Minutes, EvoWitness::GetSeed(Index)));
			OutCommands.Add(FString::Printf(TEXT("%s %d"), Bench.Name, EvoWitness::GetSeed(Index)));
		}
	}
}

bool FEvoGamesWitnessTest::RunTest(const FString& Command)
{
	FString BenchName;
	FString SeedText;
	Command.Split(TEXT(" "), &BenchName, &SeedText);
	const EvoWitness::FBench* Bench = EvoWitness::FindBench(BenchName);
	if (!TestNotNull(TEXT("Le banc demandé"), Bench))
	{
		return false;
	}
	const int32 Seed = FCString::Atoi(*SeedText);
	TArray<FString> Faults;
	const TMap<int32, EvoWitness::FGameNumbers> References = EvoWitness::ReadReference(*Bench, Faults);
	for (const FString& Fault : Faults)
	{
		AddError(FString::Printf(TEXT("Témoin %s inutilisable, %s"), EvoWitness::Games, *Fault));
	}

	// Played twice whatever the reference says: whether a game can be reproduced does not depend on it.
	const FEvoTestProfile Profile;
	EvoWitness::FGameNumbers Played[2];
	for (EvoWitness::FGameNumbers& Numbers : Played)
	{
		FEvoTestGame Game;
		Game.StartAlone(Seed);
		Game.PlayMinutes(Bench->Minutes, Bench->HunterMinute);
		Numbers = EvoWitness::FGameNumbers::Read(Game.Simulation());
	}

	const TArray<FString> Twice = Played[1].FindDifferences(Played[0]);
	EvoWitness::FRecord& Record = EvoWitness::FRecord::Get();
	if (Twice.IsEmpty() && References.Contains(Seed))
	{
		Record.Add(*Bench, Seed, Played[0]);
	}
	else if (!Twice.IsEmpty())
	{
		Record.Spoil(*Bench, Seed);
		AddError(FString::Printf(TEXT("La même partie rejouée n'est pas la même : %s. Ce n'est pas un changement du vivant, c'est un défaut de reproduction."), *Twice[0]));
	}
	if (const EvoWitness::FGameNumbers* Reference = References.Find(Seed))
	{
		const TArray<FString> Differences = Played[0].FindDifferences(*Reference);
		for (const FString& Difference : Differences)
		{
			AddError(FString::Printf(TEXT("%s, après %d minutes"), *Difference, Bench->Minutes));
		}
		if (!Differences.IsEmpty() && Twice.IsEmpty())
		{
			AddInfo(FString::Printf(TEXT("La partie se reproduit à l'identique : la vie n'est plus celle du témoin %s. Voulu ? Lire Tools/Fixtures/Witness/LISEZMOI.md"), EvoWitness::Games));
		}
	}

	FString Text;
	switch (Record.WriteOnceWhole(Text))
	{
	case EvoWitness::FRecord::EResult::Written:
		AddInfo(FString::Printf(TEXT("Les 30 parties d'aujourd'hui sont dans %s"), *Text));
		break;
	case EvoWitness::FRecord::EResult::Failed:
		AddError(Text);
		break;
	default:
		break;
	}
	return !HasAnyErrors();
}

/** What would let a game be lost without a word: a damaged reference, or a record made of several versions. */
BEGIN_DEFINE_SPEC(FEvoWitnessFilesSpec, "Evolution.Regression.Temoins", EvoTest::Quick)
	TUniquePtr<FEvoTestProfile> Profile;
	FString Folder;

	static const EvoWitness::FBench& GetBench() { return EvoWitness::Benches[2]; }
	FString GetFile() const { return Folder / GetBench().Name + TEXT(".csv"); }

	/** The lines of the copy, header included. */
	TArray<FString> ReadLines() const
	{
		TArray<FString> Lines;
		FFileHelper::LoadFileToStringArray(Lines, *GetFile());
		return Lines;
	}
	void WriteLines(const TArray<FString>& Lines) { TestTrue(TEXT("La copie s'écrit"), FFileHelper::SaveStringToFile(FString::Join(Lines, TEXT("\n")) + TEXT("\n"), *GetFile())); }

	/** The copy is refused as a whole, and one of the reasons holds these words. */
	void ExpectRefused(const TCHAR* Words)
	{
		TArray<FString> Faults;
		TestEqual(TEXT("Parties lues dans un témoin abîmé"), EvoWitness::ReadBench(Folder, GetBench(), Faults).Num(), 0);
		TestTrue(FString::Printf(TEXT("« %s » est dit dans : %s"), Words, *FString::Join(Faults, TEXT(" | "))), Faults.ContainsByPredicate([Words](const FString& One) { return One.Contains(Words); }));
	}

	/** Every game of the three benches, but the last ones. */
	static void Fill(EvoWitness::FRecord& Record, int32 Missing = 0)
	{
		int32 Left = UE_ARRAY_COUNT(EvoWitness::Benches) * EvoWitness::SeedsPerBench - Missing;
		for (const EvoWitness::FBench& Bench : EvoWitness::Benches)
		{
			for (int32 Index = 0; Index < EvoWitness::SeedsPerBench && Left > 0; ++Index, --Left)
			{
				EvoWitness::FGameNumbers Numbers;
				Numbers.Population = 100 + Index;
				Numbers.Species = Numbers.LivingSpecies = 1;
				Numbers.Checksum = 0xABCD0000u + Index;
				Numbers.WithSenseSlots = 0x43210000u + Index;
				Record.Add(Bench, EvoWitness::GetSeed(Index), Numbers);
			}
		}
	}
	TArray<FString> ListRecords() const
	{
		TArray<FString> Files;
		IFileManager::Get().FindFilesRecursive(Files, *Folder, TEXT("*.csv"), true, false);
		return Files;
	}
END_DEFINE_SPEC(FEvoWitnessFilesSpec)

void FEvoWitnessFilesSpec::Define()
{
	It(TEXT("Les trente parties de référence sont toutes là, une fois chacune, avec des valeurs lisibles"), [this]()
	{
		for (const EvoWitness::FBench& Bench : EvoWitness::Benches)
		{
			TArray<FString> Faults;
			TestEqual(FString::Printf(TEXT("Parties de %s"), Bench.Name), EvoWitness::ReadReference(Bench, Faults).Num(), EvoWitness::SeedsPerBench);
			for (const FString& Fault : Faults)
			{
				AddError(Fault);
			}
		}
	});

	Describe(TEXT("Une copie abîmée est refusée tout entière"), [this]()
	{
		BeforeEach([this]()
		{
			Profile = MakeUnique<FEvoTestProfile>();
			Folder = FEvoProfile::GetFolder(TEXT("Temoin"));
			const FString Whole = EvoWitness::ReadTable(EvoWitness::GetFolder(EvoWitness::Games), GetBench().Name);
			TestTrue(TEXT("La copie s'écrit"), FFileHelper::SaveStringToFile(Whole, *GetFile()));
			TArray<FString> Faults;
			TestEqual(TEXT("Parties lues dans la copie intacte"), EvoWitness::ReadBench(Folder, GetBench(), Faults).Num(), EvoWitness::SeedsPerBench);
		});

		It(TEXT("quand une graine manque"), [this]()
		{
			TArray<FString> Lines = ReadLines();
			Lines.RemoveAt(4);
			WriteLines(Lines);
			ExpectRefused(TEXT("manque"));
		});

		It(TEXT("quand une ligne y est deux fois"), [this]()
		{
			TArray<FString> Lines = ReadLines();
			Lines.Insert(FString(Lines[3]), 3);
			WriteLines(Lines);
			ExpectRefused(TEXT("deux fois"));
		});

		It(TEXT("quand une graine en remplace une autre"), [this]()
		{
			TArray<FString> Lines = ReadLines();
			Lines[2] = TEXT("4242") + Lines[2].Mid(Lines[2].Find(TEXT(",")));
			WriteLines(Lines);
			ExpectRefused(TEXT("n'est pas attendue"));
		});

		It(TEXT("quand le fichier est coupé, au milieu d'une ligne comme à sa toute fin"), [this]()
		{
			const FString Whole = EvoWitness::ReadTable(Folder, GetBench().Name);
			for (const int32 Lost : { 1, 3, 60 })
			{
				FFileHelper::SaveStringToFile(Whole.LeftChop(Lost), *GetFile());
				ExpectRefused(TEXT("coupé"));
			}
		});

		It(TEXT("quand il n'en reste que les titres des colonnes, ou rien"), [this]()
		{
			WriteLines({ ReadLines()[0] });
			ExpectRefused(TEXT("manque"));
			WriteLines({ TEXT(""), TEXT("") });
			ExpectRefused(TEXT("en-tête"));
			IFileManager::Get().Delete(*GetFile());
			ExpectRefused(TEXT("absent"));
		});

		It(TEXT("quand une colonne manque, ou qu'une valeur n'est pas un nombre"), [this]()
		{
			TArray<FString> Lines = ReadLines();
			const FString Header = Lines[0];
			Lines[0] = Header.Replace(TEXT("speciations"), TEXT("autre"));
			WriteLines(Lines);
			ExpectRefused(TEXT("speciations"));
			Lines[0] = Header;
			TArray<FString> Cells;
			Lines[1].ParseIntoArray(Cells, TEXT(","), false);
			Cells[3] = TEXT("4x");
			Lines[1] = FString::Join(Cells, TEXT(","));
			WriteLines(Lines);
			ExpectRefused(TEXT("« 4x »"));
		});

		It(TEXT("quand l'empreinte sensorielle manque ou est illisible"), [this]()
		{
			TArray<FString> Lines = ReadLines();
			const FString Header = Lines[0];
			Lines[0] = Header.Replace(TEXT("checksum_senses_v1"), TEXT("autre"));
			WriteLines(Lines);
			ExpectRefused(TEXT("checksum_senses_v1"));
			Lines[0] = Header;
			Lines[1] = Lines[1].LeftChop(1) + TEXT("z");
			WriteLines(Lines);
			ExpectRefused(TEXT("empreinte sensorielle"));
		});

		It(TEXT("quand une partie n'a pas la durée du banc"), [this]()
		{
			TArray<FString> Lines = ReadLines();
			Lines[1] = Lines[1].Replace(TEXT("1000,30,5,"), TEXT("1000,12,5,"));
			WriteLines(Lines);
			ExpectRefused(TEXT("minutes"));
		});

		AfterEach([this]()
		{
			Profile.Reset();
		});
	});

	Describe(TEXT("Le relevé d'aujourd'hui"), [this]()
	{
		BeforeEach([this]()
		{
			Profile = MakeUnique<FEvoTestProfile>();
			Folder = FPaths::ConvertRelativePathToFull(FEvoProfile::GetFolder(TEXT("Releves")));
		});

		It(TEXT("n'est écrit qu'une fois les trente parties jouées, chaque série dans son dossier"), [this]()
		{
			EvoWitness::FRecord Record(Folder);
			FString Text;
			Fill(Record, 1);
			TestTrue(TEXT("Une partie manque : rien n'est écrit"), Record.WriteOnceWhole(Text) == EvoWitness::FRecord::EResult::Incomplete && ListRecords().IsEmpty());
			Fill(Record);
			TestTrue(TEXT("Toutes sont là"), Record.WriteOnceWhole(Text) == EvoWitness::FRecord::EResult::Written);
			TestEqual(TEXT("Fichiers écrits"), ListRecords().Num(), int32(UE_ARRAY_COUNT(EvoWitness::Benches)));
			for (const EvoWitness::FBench& Bench : EvoWitness::Benches)
			{
				TArray<FString> Faults;
				const auto Read = EvoWitness::ReadBench(Text, Bench, Faults);
				if (!TestEqual(TEXT("Le relevé peut servir de témoin"), Read.Num(), EvoWitness::SeedsPerBench)) { return; }
				const auto& First = Read.FindChecked(EvoWitness::GetSeed(0));
				TestTrue(TEXT("L'empreinte sensorielle est relue séparément"), First.WithSenseSlots.IsSet() && First.WithSenseSlots.GetValue() == 0x43210000u);
				auto Changed = First;
				Changed.WithSenseSlots = 0x43210001u;
				TestEqual(TEXT("Une seule place de sens modifiée est signalée"), Changed.FindDifferences(First).Num(), 1);
			}
			FString Again;
			TestTrue(TEXT("Une seconde série n'écrit pas sur la première"), Record.WriteOnceWhole(Again) == EvoWitness::FRecord::EResult::Written && Again != Text);
		});

		It(TEXT("ne mélange pas deux séries"), [this]()
		{
			EvoWitness::FRecord Record(Folder);
			FString Text;
			Fill(Record, 10);
			Record.Reset();
			for (int32 Index = 0; Index < EvoWitness::SeedsPerBench; ++Index)
			{
				EvoWitness::FGameNumbers Numbers;
				Numbers.WithSenseSlots = 0;
				Record.Add(EvoWitness::Benches[2], EvoWitness::GetSeed(Index), Numbers);
			}
			TestTrue(TEXT("Les parties de la série interrompue ne comptent plus"), Record.WriteOnceWhole(Text) == EvoWitness::FRecord::EResult::Incomplete && ListRecords().IsEmpty());
		});

		It(TEXT("n'existe pas si une partie ne se reproduit pas"), [this]()
		{
			EvoWitness::FRecord Record(Folder);
			FString Text;
			Fill(Record);
			Record.Spoil(EvoWitness::Benches[1], EvoWitness::GetSeed(3));
			TestTrue(TEXT("Rien n'est écrit"), Record.WriteOnceWhole(Text) == EvoWitness::FRecord::EResult::Spoiled && ListRecords().IsEmpty());
			TestTrue(TEXT("La partie en cause est nommée"), Text.Contains(TEXT("bench_s10_m12_p3 24757")));
		});

		It(TEXT("que le disque refuse est un échec, sans fichier à moitié écrit"), [this]()
		{
			// A file where the folder should be.
			TestTrue(TEXT("Le dossier est barré"), FFileHelper::SaveStringToFile(TEXT("x"), *Folder));
			EvoWitness::FRecord Record(Folder);
			FString Text;
			Fill(Record);
			TestTrue(TEXT("Le refus est dit"), Record.WriteOnceWhole(Text) == EvoWitness::FRecord::EResult::Failed && Text.Contains(TEXT("n'a pas pu être écrit")));
		});

		AfterEach([this]()
		{
			Profile.Reset();
		});
	});
}

#endif
