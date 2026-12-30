// Evolution — the list of the planets of a player.

#include "Save/EvoPlanetCatalogue.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "Misc/Paths.h"
#include "Narrative/EvoNames.h"
#include "Save/EvoMomentFile.h"
#include "Save/EvoPack.h"
#include "Save/EvoRetention.h"
#include "Save/EvoStore.h"

#define LOCTEXT_NAMESPACE "EvoPlanets"

bool FEvoPlanetCatalogue::Open(const FString& InRoot, const TArray<uint8>& ListBytes)
{
	*this = FEvoPlanetCatalogue();
	Root = InRoot;
	if (!ListBytes.IsEmpty() && !EvoPack::Unpack(ListBytes, Index))
	{
		Index = FEvoPlanetIndex();
	}
	bool bChanged = !Index.ToRemove.IsEmpty();
	for (const FString& File : Index.ToRemove)
	{
		EvoStore::Remove(Root, Root / File);
	}
	ListLeaving();

	TArray<FString> Folders;
	IFileManager::Get().FindFiles(Folders, *(Root / TEXT("*")), false, true);
	TSet<FString> There;
	for (const FString& Folder : Folders)
	{
		const uint32 Planet = FParse::HexNumber(*Folder);
		if (Planet != 0 && Folder == FString::Printf(TEXT("%08x"), Planet))
		{
			bChanged |= ReadFolder(Folder, Planet, There);
		}
	}
	bChanged |= ForgetGone(There);

	Interrupted = Find(Index.Playing) ? Index.Playing : 0;
	Index.Playing = 0;
	return bChanged;
}

bool FEvoPlanetCatalogue::ReadFolder(const FString& Folder, uint32 Planet, TSet<FString>& OutThere)
{
	TArray<FString> Names;
	IFileManager::Get().FindFiles(Names, *(Root / Folder / TEXT("*")), true, false);
	Names.Sort();
	bool bChanged = false;
	for (const FString& Name : Names)
	{
		const FString Path = Root / Folder / Name;
		if (Name.EndsWith(TEXT(".tmp")))
		{
			// A draft: the game stopped while it was being written.
			EvoStore::Remove(Root, Path);
			continue;
		}
		const int32 Number = FCString::Atoi(*Name);
		if (Name != FString::Printf(TEXT("%06d.evo"), Number))
		{
			continue;
		}
		int32& Last = LastNumbers.FindOrAdd(Planet);
		Last = FMath::Max(Last, Number);
		OutThere.Add(Folder / Name);
		const FEvoPlanetEntry* Known = Find(Planet);
		if ((Known && Known->FindMoment(Number)) || Index.ToRemove.Contains(Folder / Name))
		{
			continue;
		}
		// Written, but the game stopped before the list knew it.
		FEvoMomentCard Card;
		if (!EvoMomentFile::ReadCard(Path, Card) || Card.Planet != Planet || Card.Number != Number)
		{
			Damaged.Add(Folder / Name);
			continue;
		}
		FEvoPlanetEntry& Entry = Add(Card);
		Entry.Moments.Sort([](const FEvoMomentCard& A, const FEvoMomentCard& B) { return A.Number < B.Number; });
		Entry.PlayedAt = FMath::Max(Entry.PlayedAt, Card.SavedAt);
		if (!Card.From.IsEmpty() && !FindImport(Card.From, Card.FromPrint))
		{
			// A former save already copied: known by its print, not to be copied twice.
			FEvoSlotImport& Copied = Index.Imports.AddDefaulted_GetRef();
			Copied.Slot = Card.From;
			Copied.Print = Card.FromPrint;
			Copied.Planet = Planet;
		}
		bChanged = true;
	}
	return bChanged;
}

bool FEvoPlanetCatalogue::ForgetGone(const TSet<FString>& There)
{
	bool bChanged = false;
	for (FEvoPlanetEntry& Planet : Index.Planets)
	{
		bChanged |= Planet.Moments.RemoveAll([&Planet, &There](const FEvoMomentCard& One) { return !There.Contains(GetFile(Planet.Id, One.Number)); }) > 0;
		if (Planet.IsTrashed() && FDateTime::UtcNow() - Planet.TrashedAt > FTimespan::FromDays(EvoRetention::TrashDays))
		{
			// The list first, the files after.
			while (!Planet.Moments.IsEmpty())
			{
				Retire(Planet.Id, Planet.Moments[0].Number);
			}
			bChanged = true;
		}
	}
	return Index.Planets.RemoveAll([](const FEvoPlanetEntry& Planet) { return Planet.Moments.IsEmpty(); }) > 0 || bChanged;
}

TArray<uint8> FEvoPlanetCatalogue::Pack() const
{
	return EvoPack::Pack(Index);
}

// ------------------------------------------------------------------------------------------------ What is there

TArray<const FEvoPlanetEntry*> FEvoPlanetCatalogue::List(bool bTrashed) const
{
	TArray<const FEvoPlanetEntry*> Out;
	for (const FEvoPlanetEntry& Planet : Index.Planets)
	{
		if (Planet.IsTrashed() == bTrashed && !Planet.Moments.IsEmpty())
		{
			Out.Add(&Planet);
		}
	}
	Out.StableSort([](const FEvoPlanetEntry& A, const FEvoPlanetEntry& B) { return A.PlayedAt > B.PlayedAt; });
	return Out;
}

const FEvoPlanetEntry* FEvoPlanetCatalogue::Find(uint32 Planet) const
{
	return Planet == 0 ? nullptr : Index.Planets.FindByPredicate([Planet](const FEvoPlanetEntry& One) { return One.Id == Planet; });
}

FEvoPlanetEntry* FEvoPlanetCatalogue::FindMutable(uint32 Planet)
{
	return const_cast<FEvoPlanetEntry*>(Find(Planet));
}

FText FEvoPlanetCatalogue::GetName(const FEvoPlanetEntry& Planet) const
{
	if (!Planet.Name.IsEmpty())
	{
		return FText::AsCultureInvariant(Planet.Name);
	}
	auto ReadFromSeed = [](const FEvoPlanetEntry& One) { return EvoNames::OfPlanet(One.Seed, One.Setup.World, One.Setup.GetPrint()); };
	const FText Name = ReadFromSeed(Planet);
	// The same seed played twice: "Selthoire", "Selthoire 2".
	int32 Rank = 1;
	for (const FEvoPlanetEntry& Other : Index.Planets)
	{
		const bool bOlder = Other.CreatedAt < Planet.CreatedAt || (Other.CreatedAt == Planet.CreatedAt && Other.Id < Planet.Id);
		if (&Other != &Planet && !Other.IsTrashed() && Other.Name.IsEmpty() && bOlder && ReadFromSeed(Other).EqualTo(Name))
		{
			++Rank;
		}
	}
	return Rank > 1 ? FText::Format(LOCTEXT("NameAgain", "{0} {1}"), Name, Rank) : Name;
}

// ------------------------------------------------------------------------------------------------ Changes

uint32 FEvoPlanetCatalogue::MakePlanetId() const
{
	// Out of the clock: never the random stream of the simulation.
	uint32 Id = HashCombine(GetTypeHash(FDateTime::UtcNow().GetTicks()), GetTypeHash(FPlatformTime::Cycles64()));
	while (Id == 0 || Find(Id) || LastNumbers.Contains(Id))
	{
		Id = Id * 2654435761u + 1u;
	}
	return Id;
}

FEvoPlanetEntry& FEvoPlanetCatalogue::Add(const FEvoMomentCard& Moment)
{
	FEvoPlanetEntry* Entry = FindMutable(Moment.Planet);
	if (!Entry)
	{
		Entry = &Index.Planets.AddDefaulted_GetRef();
		Entry->Id = Moment.Planet;
		Entry->Name = Moment.PlanetName;
		Entry->Level = Moment.Level;
		Entry->Setup = Moment.Setup;
		// How it started, not how it went.
		Entry->Setup.Outcome = EEvoGameOutcome::Running;
		Entry->Setup.Reason = EEvoLossReason::None;
		Entry->Setup.EndTime = 0.f;
		Entry->Setup.EndSpecies = Entry->Setup.EndIndividuals = -1;
		Entry->Seed = Moment.Seed;
		Entry->CreatedAt = Entry->PlayedAt = Moment.SavedAt;
	}
	Entry->Moments.Add(Moment);
	return *Entry;
}

void FEvoPlanetCatalogue::Retire(uint32 Planet, int32 Number)
{
	const FString File = GetFile(Planet, Number);
	Index.ToRemove.Add(File);
	const FString Face = FPaths::ChangeExtension(File, TEXT("face"));
	if (IFileManager::Get().FileExists(*(Root / Face)))
	{
		Index.ToRemove.Add(Face);
	}
	if (FEvoPlanetEntry* Entry = FindMutable(Planet))
	{
		Entry->Moments.RemoveAll([Number](const FEvoMomentCard& One) { return One.Number == Number; });
	}
}

const TArray<FString>& FEvoPlanetCatalogue::ListLeaving()
{
	Index.ToRemove.RemoveAll([this](const FString& File) { return !IFileManager::Get().FileExists(*(Root / File)); });
	return Index.ToRemove;
}

bool FEvoPlanetCatalogue::TakeInterruption(uint32 Planet)
{
	if (Interrupted == 0 || Interrupted != Planet)
	{
		return false;
	}
	Interrupted = 0;
	return true;
}

// ------------------------------------------------------------------------------------------------ Saves of the former versions

bool FEvoPlanetCatalogue::IsImported(const FString& Slot, int64 Bytes, const FDateTime& WrittenAt) const
{
	return Index.Imports.ContainsByPredicate([&](const FEvoSlotImport& One) { return One.Slot == Slot && One.Bytes == Bytes && One.WrittenAt == WrittenAt; });
}

FEvoSlotImport* FEvoPlanetCatalogue::FindImport(const FString& Slot, uint32 Print)
{
	return Index.Imports.FindByPredicate([&](const FEvoSlotImport& One) { return One.Slot == Slot && One.Print == Print; });
}

void FEvoPlanetCatalogue::AddImport(const FEvoSlotImport& Import)
{
	Index.Imports.RemoveAll([&Import](const FEvoSlotImport& One) { return One.Slot == Import.Slot; });
	Index.Imports.Add(Import);
}

uint32 FEvoPlanetCatalogue::FindImportedPlanet(const FString& Slot) const
{
	const FEvoSlotImport* Import = Index.Imports.FindByPredicate([&Slot](const FEvoSlotImport& One) { return One.Slot == Slot; });
	return Import ? Import->Planet : 0;
}

const FEvoPlanetEntry* FEvoPlanetCatalogue::FindSamePlanet(const FEvoMomentCard& Moment) const
{
	return Index.Planets.FindByPredicate([&Moment](const FEvoPlanetEntry& Planet)
	{
		return !Planet.IsTrashed() && Planet.Level == Moment.Level && Planet.Seed == Moment.Seed && Planet.Setup.World == Moment.Setup.World && Planet.Setup.GetPrint() == Moment.Setup.GetPrint()
			&& Planet.Setup.bFreeEvolution == Moment.Setup.bFreeEvolution && Planet.Setup.bWithLife == Moment.Setup.bWithLife;
	});
}

#undef LOCTEXT_NAMESPACE
