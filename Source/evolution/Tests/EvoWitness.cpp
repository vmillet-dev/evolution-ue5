// Evolution — the games written down in Tools/Fixtures/Witness.

#include "Tests/EvoWitness.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/Csv/CsvParser.h"
#include "Simulation/EvoSimulation.h"

namespace
{
	/** A column of numbers, and what a message calls it. */
	struct FWitnessColumn
	{
		const TCHAR* Name;
		const TCHAR* Words;
		int32 EvoWitness::FGameNumbers::* Value;
	};
	const FWitnessColumn WitnessColumns[] = {
		{ TEXT("population"), TEXT("Animaux"), &EvoWitness::FGameNumbers::Population },
		{ TEXT("living_species"), TEXT("Espèces vivantes"), &EvoWitness::FGameNumbers::LivingSpecies },
		{ TEXT("species_total"), TEXT("Espèces depuis le début"), &EvoWitness::FGameNumbers::Species },
		{ TEXT("speciations"), TEXT("Séparations"), &EvoWitness::FGameNumbers::Speciations },
		{ TEXT("extinctions"), TEXT("Extinctions"), &EvoWitness::FGameNumbers::Extinctions },
		{ TEXT("max_generation"), TEXT("Générations"), &EvoWitness::FGameNumbers::Generations } };
	const TCHAR* const WitnessSeed = TEXT("seed");
	const TCHAR* const WitnessMinutes = TEXT("minutes");
	const TCHAR* const WitnessHunters = TEXT("predator_minute");
	const TCHAR* const WitnessChecksum = TEXT("checksum");
	const TCHAR* const WitnessSenses = TEXT("checksum_senses_v1");

	/** A whole number that is not negative, and nothing else. */
	bool ReadWitnessCount(const FString& Text, int32& Out)
	{
		int32 Digits = 0;
		for (const TCHAR One : Text)
		{
			if (!FChar::IsDigit(One))
			{
				return false;
			}
			++Digits;
		}
		return Digits > 0 && Digits < 10 && LexTryParseString(Out, *Text);
	}

	/** Eight hexadecimal digits: one less, and the file was cut. */
	bool ReadWitnessChecksum(const FString& Text, uint32& Out)
	{
		if (Text.Len() != 8)
		{
			return false;
		}
		for (const TCHAR One : Text)
		{
			if (!FChar::IsHexDigit(One))
			{
				return false;
			}
		}
		Out = FParse::HexNumber(*Text);
		return true;
	}

	bool IsDeclaredSeed(int32 Seed)
	{
		for (int32 Index = 0; Index < EvoWitness::SeedsPerBench; ++Index)
		{
			if (EvoWitness::GetSeed(Index) == Seed)
			{
				return true;
			}
		}
		return false;
	}
}

const EvoWitness::FBench* EvoWitness::FindBench(const FString& Name)
{
	for (const FBench& Bench : Benches)
	{
		if (Name == Bench.Name)
		{
			return &Bench;
		}
	}
	return nullptr;
}

// ------------------------------------------------------------------------------------------------ The numbers of a game

EvoWitness::FGameNumbers EvoWitness::FGameNumbers::Read(const UEvoSimulation& Simulation)
{
	FGameNumbers Out;
	Out.Population = Simulation.GetTotalPopulation();
	Out.LivingSpecies = Simulation.GetLivingSpeciesCount();
	Out.Species = Simulation.GetAllSpecies().Num();
	for (const FEvoSpecies& One : Simulation.GetAllSpecies())
	{
		Out.Speciations += One.ParentSpeciesId != INDEX_NONE ? 1 : 0;
		Out.Extinctions += One.bExtinct ? 1 : 0;
		Out.Generations = FMath::Max(Out.Generations, One.MaxGeneration);
	}
	Out.Checksum = Simulation.ComputeStateChecksum(UEvoSimulation::EChecksum::V20);
	Out.WithSenseSlots = Simulation.ComputeStateChecksum();
	return Out;
}

TArray<FString> EvoWitness::FGameNumbers::FindDifferences(const FGameNumbers& Reference) const
{
	TArray<FString> Out;
	for (const FWitnessColumn& Column : WitnessColumns)
	{
		if (this->*Column.Value != Reference.*Column.Value)
		{
			Out.Add(FString::Printf(TEXT("%s : attendu %d, obtenu %d"), Column.Words, Reference.*Column.Value, this->*Column.Value));
		}
	}
	if (Reference.WithSenseSlots.IsSet() && WithSenseSlots != Reference.WithSenseSlots)
	{
		Out.Add(TEXT("La somme de contrôle incluant les organes sensoriels diffère entre les deux parties"));
	}
	if (Checksum != Reference.Checksum)
	{
		Out.Add(FString::Printf(TEXT("Somme de contrôle du monde : attendu %08x, obtenu %08x"), Reference.Checksum, Checksum));
	}
	return Out;
}

// ------------------------------------------------------------------------------------------------ Reading a reference

FString EvoWitness::GetFolder(const TCHAR* Witness)
{
	return FPaths::ProjectDir() / TEXT("Tools/Fixtures/Witness") / Witness;
}

FString EvoWitness::ReadTable(const FString& Folder, const TCHAR* Name)
{
	FString Text;
	FFileHelper::LoadFileToString(Text, *(Folder / Name + TEXT(".csv")), FFileHelper::EHashOptions::None, FILEREAD_Silent);
	return Text.Replace(TEXT("\r\n"), TEXT("\n"));
}

TMap<int32, EvoWitness::FGameNumbers> EvoWitness::ReadReference(const FBench& Bench, TArray<FString>& OutFaults)
{
	auto Current = ReadBench(GetFolder(Games), Bench, OutFaults);
	if (FStringView(Games) == FirstWithSenses)
	{
		// Adding the sensory fingerprint must never replace a missing or different V20 game.
		const auto Original = ReadBench(GetFolder(TEXT("V20")), Bench, OutFaults, EFormat::V20);
		for (const auto& Pair : Original)
		{
			if (const FGameNumbers* Game = Current.Find(Pair.Key))
			{
				for (const FString& Difference : Game->FindDifferences(Pair.Value))
				{
					OutFaults.Add(FString::Printf(TEXT("%s, graine %d, écart avec V20 : %s"), Bench.Name, Pair.Key, *Difference));
				}
			}
		}
	}
	return OutFaults.IsEmpty() ? MoveTemp(Current) : TMap<int32, FGameNumbers>();
}

TMap<int32, EvoWitness::FGameNumbers> EvoWitness::ReadBench(const FString& Folder, const FBench& Bench, TArray<FString>& OutFaults, EFormat Format)
{
	const int32 FaultsBefore = OutFaults.Num();
	auto Fault = [&OutFaults, &Bench, &Folder](const FString& What) { OutFaults.Add(FString::Printf(TEXT("%s/%s.csv : %s"), *FPaths::GetCleanFilename(Folder), Bench.Name, *What)); };

	const FString Text = ReadTable(Folder, Bench.Name);
	if (Text.IsEmpty())
	{
		Fault(TEXT("le fichier est absent ou vide"));
		return {};
	}
	if (!Text.EndsWith(TEXT("\n")))
	{
		Fault(TEXT("la dernière ligne n'est pas finie, le fichier est coupé"));
	}

	const FCsvParser File(Text);
	const FCsvParser::FRows& Rows = File.GetRows();
	if (Rows.IsEmpty())
	{
		Fault(TEXT("aucun en-tête lisible"));
		return {};
	}
	TArray<FString> Header;
	for (const TCHAR* Cell : Rows[0])
	{
		Header.Add(FString(Cell).TrimStartAndEnd());
	}
	TArray<const TCHAR*> Needed = { WitnessSeed, WitnessMinutes, WitnessHunters, WitnessChecksum };
	const bool bHasSenses = Format == EFormat::WithSenseSlotsV1;
	if (bHasSenses) { Needed.Add(WitnessSenses); }
	for (const FWitnessColumn& Column : WitnessColumns)
	{
		Needed.Add(Column.Name);
	}
	for (const TCHAR* Name : Needed)
	{
		const int32 Times = Header.FilterByPredicate([Name](const FString& One) { return One == Name; }).Num();
		if (Times != 1)
		{
			Fault(FString::Printf(TEXT("la colonne %s y est %d fois"), Name, Times));
		}
	}
	if (OutFaults.Num() > FaultsBefore)
	{
		return {};
	}

	TMap<int32, FGameNumbers> Out;
	for (int32 Row = 1; Row < Rows.Num(); ++Row)
	{
		if (Rows[Row].Num() != Header.Num())
		{
			Fault(FString::Printf(TEXT("la ligne %d a %d valeurs pour %d colonnes"), Row + 1, Rows[Row].Num(), Header.Num()));
			continue;
		}
		auto Cell = [&](const TCHAR* Name) { return FString(Rows[Row][Header.IndexOfByKey(Name)]).TrimStartAndEnd(); };
		auto Count = [&](const TCHAR* Name)
		{
			int32 Value = 0;
			if (!ReadWitnessCount(Cell(Name), Value))
			{
				Fault(FString::Printf(TEXT("ligne %d, %s : « %s » n'est pas un nombre"), Row + 1, Name, *Cell(Name)));
			}
			return Value;
		};
		const int32 Seed = Count(WitnessSeed);
		if (!IsDeclaredSeed(Seed))
		{
			Fault(FString::Printf(TEXT("la graine %d n'est pas attendue"), Seed));
		}
		if (Out.Contains(Seed))
		{
			Fault(FString::Printf(TEXT("la graine %d y est deux fois"), Seed));
		}
		if (Count(WitnessMinutes) != Bench.Minutes || Count(WitnessHunters) != Bench.HunterMinute)
		{
			Fault(FString::Printf(TEXT("la graine %d n'a pas joué %d minutes avec des chasseurs à la minute %d"), Seed, Bench.Minutes, Bench.HunterMinute));
		}
		FGameNumbers& Game = Out.Add(Seed);
		for (const FWitnessColumn& Column : WitnessColumns)
		{
			Game.*Column.Value = Count(Column.Name);
		}
		if (!ReadWitnessChecksum(Cell(WitnessChecksum), Game.Checksum))
		{
			Fault(FString::Printf(TEXT("la somme de contrôle de la graine %d, « %s », n'a pas huit chiffres"), Seed, *Cell(WitnessChecksum)));
		}
		if (bHasSenses)
		{
			uint32 Full = 0;
			if (!ReadWitnessChecksum(Cell(WitnessSenses), Full))
			{
				Fault(FString::Printf(TEXT("empreinte sensorielle illisible pour la graine %d"), Seed));
			}
			Game.WithSenseSlots = Full;
		}
		if (Game.LivingSpecies > Game.Species || Game.Extinctions > Game.Species || Game.Speciations >= FMath::Max(Game.Species, 1))
		{
			Fault(FString::Printf(TEXT("les espèces de la graine %d ne peuvent pas être comptées ainsi"), Seed));
		}
	}
	for (int32 Index = 0; Index < SeedsPerBench; ++Index)
	{
		if (!Out.Contains(GetSeed(Index)))
		{
			Fault(FString::Printf(TEXT("la graine %d manque"), GetSeed(Index)));
		}
	}
	return OutFaults.Num() > FaultsBefore ? TMap<int32, FGameNumbers>() : Out;
}

// ------------------------------------------------------------------------------------------------ Writing the next one

FString EvoWitness::MakeSessionFolder(const FString& Root)
{
	const FString Name = Root / FDateTime::Now().ToString(TEXT("%Y-%m-%d_%Hh%Mm%S"));
	FString Out = Name;
	for (int32 Rank = 2; IFileManager::Get().DirectoryExists(*Out); ++Rank)
	{
		Out = FString::Printf(TEXT("%s_%d"), *Name, Rank);
	}
	return FPaths::ConvertRelativePathToFull(Out);
}

EvoWitness::FRecord& EvoWitness::FRecord::Get()
{
	static FRecord Record(FPaths::AutomationDir() / TEXT("Temoins"));
	// Another session may follow a change of the rules: nothing of the last one is mixed with it.
	static const FDelegateHandle Session = FAutomationTestFramework::Get().OnBeforeAllTestsEvent.AddLambda([]() { Record.Reset(); });
	return Record;
}

void EvoWitness::FRecord::Reset()
{
	Lines.Reset();
	SpoiledBy.Reset();
}

void EvoWitness::FRecord::Add(const FBench& Bench, int32 Seed, const FGameNumbers& Numbers)
{
	// Only newly played games have both fingerprints. An archive alone cannot become a new record.
	if (Numbers.WithSenseSlots.IsSet())
	{
		Lines.Add(MakeKey(Bench, Seed), Numbers);
	}
}

void EvoWitness::FRecord::Spoil(const FBench& Bench, int32 Seed)
{
	SpoiledBy = MakeKey(Bench, Seed);
}

EvoWitness::FRecord::EResult EvoWitness::FRecord::WriteOnceWhole(FString& OutText)
{
	if (!SpoiledBy.IsEmpty())
	{
		OutText = FString::Printf(TEXT("aucun relevé pour cette série : %s ne donne pas deux fois la même partie"), *SpoiledBy);
		return EResult::Spoiled;
	}
	if (Lines.Num() < UE_ARRAY_COUNT(Benches) * SeedsPerBench)
	{
		OutText = FString::Printf(TEXT("%d parties sur %d"), Lines.Num(), int32(UE_ARRAY_COUNT(Benches)) * SeedsPerBench);
		return EResult::Incomplete;
	}
	const FString Folder = MakeSessionFolder(Root);
	for (const FBench& Bench : Benches)
	{
		FString Text = FString::Join(TArray<FString>{ WitnessSeed, WitnessMinutes, WitnessHunters }, TEXT(","));
		for (const FWitnessColumn& Column : WitnessColumns)
		{
			Text += FString(TEXT(",")) + Column.Name;
		}
		Text += FString(TEXT(",")) + WitnessChecksum + TEXT(",") + WitnessSenses + TEXT("\n");
		for (int32 Index = 0; Index < SeedsPerBench; ++Index)
		{
			const FGameNumbers& Game = Lines.FindChecked(MakeKey(Bench, GetSeed(Index)));
			Text += FString::Printf(TEXT("%d,%d,%d"), GetSeed(Index), Bench.Minutes, Bench.HunterMinute);
			for (const FWitnessColumn& Column : WitnessColumns)
			{
				Text += FString::Printf(TEXT(",%d"), Game.*Column.Value);
			}
			Text += FString::Printf(TEXT(",%08x,%08x\n"), Game.Checksum, Game.WithSenseSlots.GetValue());
		}
		TArray<FString> Faults;
		if (!FFileHelper::SaveStringToFile(Text, *(Folder / Bench.Name + TEXT(".csv")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM) || ReadBench(Folder, Bench, Faults).Num() != SeedsPerBench)
		{
			OutText = FString::Printf(TEXT("le relevé n'a pas pu être écrit dans %s : %s"), *Folder, Faults.IsEmpty() ? TEXT("le disque refuse") : *Faults[0]);
			IFileManager::Get().DeleteDirectory(*Folder, false, true);
			return EResult::Failed;
		}
	}
	OutText = Folder;
	return EResult::Written;
}

#endif
