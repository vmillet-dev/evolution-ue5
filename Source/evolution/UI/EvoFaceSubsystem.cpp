// Evolution — the planets kept, as the pages show them.

#include "UI/EvoFaceSubsystem.h"
#include "Core/EvoTypes.h"
#include "Simulation/EvoSpeciesArchetype.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Simulation/EvoLevelDefinition.h"
#include "Planet/EvoPlanet.h"
#include "Save/EvoPlanetSubsystem.h"
#include "Save/EvoSaveGame.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"
#include "EngineUtils.h"
#include "ImageUtils.h"

UEvoFaceSubsystem* UEvoFaceSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World && World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<UEvoFaceSubsystem>() : nullptr;
}

void UEvoFaceSubsystem::Deinitialize()
{
	Painter.Wait();
	if (Unpacking.IsValid()) { Unpacking.Wait(); }
	Entries.Reset();
	Super::Deinitialize();
}

UEvoFaceSubsystem::FEntry& UEvoFaceSubsystem::Ask(uint32 Planet, int32 Number)
{
	const double Now = FPlatformTime::Seconds();
	for (const TUniquePtr<FEntry>& One : Entries) { if (One->Planet == Planet && One->Number == Number) { One->AskedAt = Now; return *One; } }
	// Those nobody has looked at for a while leave their place, the oldest first. What the page on the screen asks for stays, however many planets it shows: turned out
	// by the next ones at each refresh, none of them would ever be there.
	while (Entries.Num() >= 24)
	{
		int32 Oldest = INDEX_NONE;
		for (int32 I = 0; I < Entries.Num(); ++I)
		{
			const bool bMaking = MakingFor == (uint64(Entries[I]->Planet) << 32 | uint32(Entries[I]->Number));
			if (!bMaking && Now - Entries[I]->AskedAt > 3. && (Oldest == INDEX_NONE || Entries[I]->AskedAt < Entries[Oldest]->AskedAt)) { Oldest = I; }
		}
		if (Oldest == INDEX_NONE) { break; }
		Textures.Remove(Entries[Oldest]->Globe);
		Textures.Remove(Entries[Oldest]->Picture);
		Entries.RemoveAt(Oldest);
	}
	FEntry& New = *Entries.Add_GetRef(MakeUnique<FEntry>());
	New.Planet = Planet;
	New.Number = Number;
	New.AskedAt = Now;
	return New;
}

UTexture2D* UEvoFaceSubsystem::GetGlobe(uint32 Planet, int32 Number)
{
	FEntry& Entry = Ask(Planet, Number);
	Entry.bWantsGlobe = true;
	return Entry.Globe;
}

const TArray<FEvoFaceForm>& UEvoFaceSubsystem::GetAnimals(uint32 Planet, int32 Number) { return Ask(Planet, Number).Animals; }

UTexture2D* UEvoFaceSubsystem::GetPicture(uint32 Planet, int32 Number)
{
	FEntry& Entry = Ask(Planet, Number);
	Entry.bWantsPicture = true;
	return Entry.Picture;
}

bool UEvoFaceSubsystem::HasPicture(uint32 Planet, int32 Number)
{
	const FEntry& Entry = Ask(Planet, Number);
	return Entry.Face && !Entry.Face->Picture.IsEmpty() && !Entry.bNoPicture;
}

bool UEvoFaceSubsystem::IsReady(uint32 Planet, int32 Number)
{
	FEntry& Entry = Ask(Planet, Number);
	Entry.bWantsGlobe = true;
	return Entry.bHopeless || (Entry.Face && (Entry.Globe || Entry.bNoGlobe) && (!Entry.bWantsPicture || Entry.Picture || Entry.bNoPicture));
}

void UEvoFaceSubsystem::ReadForms(FEntry& Entry) const
{
	const UWorld* World = GetGameInstance()->GetWorld();
	const UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(World);
	const UEvoGenomeConfig* Config = Simulation ? Simulation->GetGenomeConfig() : nullptr;
	if (!Config) { return; }
	// Genes added or moved since then: found again by their names, as in a save.
	FEvoGenomeRemap Remap = FEvoGenomeRemap::Make(Entry.Face->GeneLayout, Entry.Face->ModuleLayout, Config->MakeGeneLayout(), Config->MakeModuleLayout());
	for (int32 G = 0; G < Remap.GeneFill.Num(); ++G) { Remap.GeneFill[G] = Config->Genes[G].DefaultValue; }
	for (const FEvoFaceAnimal& One : Entry.Face->Animals)
	{
		FEvoFaceForm& Out = Entry.Animals.AddDefaulted_GetRef();
		Out.Species = One.Species;
		Out.Living = One.Living;
		Out.Form.Genome = One.Genome;
		if (!Remap.bIdentity) { Remap.Apply(Out.Form.Genome); }
		Config->Sanitize(Out.Form.Genome);
		for (int32 I = 0; I < 256; ++I)
		{
			const UEvoSpeciesArchetype* Archetype = Simulation->GetArchetype(I);
			if (!Archetype) { break; }
			if (Archetype->Id == One.Archetype) { Out.Form.Archetype = I; break; }
		}
	}
}

void UEvoFaceSubsystem::MakeFace(UEvoPlanetSubsystem& Planets, FEntry& Entry, const AEvoPlanet& Like)
{
	const uint64 Key = uint64(Entry.Planet) << 32 | uint32(Entry.Number);
	if (MakingFor != Key)
	{
		if (MakingFor != 0) { return; }
		MakingFor = Key;
		Planets.Read(Entry.Planet, Entry.Number, EEvoReader::Face);
		return;
	}
	if (Planets.GetReading(EEvoReader::Face) == EEvoReading::Reading) { return; }
	MakingFor = 0;
	EEvoReadResult Result;
	const UEvoSaveGame* Save = Planets.TakeRead(Result, EEvoReader::Face);
	UEvoLevelDefinition* Level = Save ? Cast<UEvoLevelDefinition>(Save->LevelAsset.TryLoad()) : nullptr;
	const double Start = FPlatformTime::Seconds();
	UEvoSimulationSubsystem* Apart = Level ? NewObject<UEvoSimulationSubsystem>(GetTransientPackage(), NAME_None, RF_Transient) : nullptr;
	if (Apart) { Apart->SetPreview(); }
	if (!Apart || !Apart->RestoreSnapshot(Level, Save->Simulation)) { Entry.bHopeless = true; return; }
	FEvoPlanetFace Face;
	FEvoGlobeSource Source;
	if (FEvoGlobePainter::Read(*Apart, Like, FEvoGlobePainter::GetWoods(), Source)) { Face.SetGlobe(Source); }
	UEvoPlanetSubsystem::ReadWorld(*Apart, nullptr, Face);
	Planets.GiveFace(Entry.Planet, Entry.Number, MoveTemp(Face));
	Apart->MarkAsGarbage();
	UE_LOG(LogEvolution, Log, TEXT("Planets: face of %08x/%06d made from its world (%.0f ms)"), Entry.Planet, Entry.Number, 1000. * (FPlatformTime::Seconds() - Start));
}

void UEvoFaceSubsystem::Tick(float DeltaTime)
{
	const double Now = FPlatformTime::Seconds();
	auto KeyOf = [](const FEntry& E) { return uint64(E.Planet) << 32 | uint32(E.Number); };
	auto EntryOf = [this, &KeyOf](uint64 Key) -> FEntry* { const TUniquePtr<FEntry>* Found = Entries.FindByPredicate([&](const TUniquePtr<FEntry>& E) { return KeyOf(*E) == Key; }); return Found ? Found->Get() : nullptr; };
	TArray<FColor> Pixels;
	if (Painter.Collect(Pixels))
	{
		if (FEntry* Entry = EntryOf(Painting)) { Entry->Globe = FEvoGlobePainter::MakeMap(Pixels, Painter.GetWidth(), Painter.GetHeight()); Textures.Add(Entry->Globe); }
	}
	if (Unpacking.IsValid() && Unpacking.IsCompleted())
	{
		const FUnpacked& Done = Unpacking.GetResult();
		if (FEntry* Entry = EntryOf(UnpackingFor))
		{
			Entry->Picture = Done.Width > 0 ? FEvoGlobePainter::MakeMap(Done.Pixels, Done.Width, Done.Height) : nullptr;
			if (Entry->Picture) { Entry->Picture->AddressX = TA_Clamp; Entry->Picture->UpdateResource(); Textures.Add(Entry->Picture); } else { Entry->bNoPicture = true; }
		}
		Unpacking = UE::Tasks::TTask<FUnpacked>();
	}
	UWorld* World = GetGameInstance()->GetWorld();
	UEvoPlanetSubsystem* Planets = UEvoPlanetSubsystem::Get(World);
	const UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(World);
	const TActorIterator<AEvoPlanet> Like(World);
	if (!Planets || !Simulation || !Simulation->HasWorld() || !Like) { return; }
	for (const TUniquePtr<FEntry>& One : Entries)
	{
		FEntry& Entry = *One;
		// Nobody looks at it any more: what was begun is finished, nothing new is.
		if (Entry.bHopeless || (Now - Entry.AskedAt > 2. && MakingFor != KeyOf(Entry))) { continue; }
		if (!Entry.Face)
		{
			Entry.Face = Planets->GetFace(Entry.Planet, Entry.Number);
			if (Entry.Face) { ReadForms(Entry); Entry.bNoGlobe = !Entry.Face->HasGlobe(); Entry.bNoPicture = Entry.Face->Picture.IsEmpty(); }
			else if (Planets->LacksFace(Entry.Planet, Entry.Number)) { MakeFace(*Planets, Entry, **Like); }
			continue;
		}
		if (Entry.bWantsGlobe && !Entry.Globe && !Entry.bNoGlobe && !Painter.IsBusy())
		{
			FEvoGlobeSource Source;
			if (Entry.Face->GetGlobe(Source, Simulation->ShareGrid())) { Painter.StartFrom(MoveTemp(Source), **Like); Painting = KeyOf(Entry); }
			else { Entry.bNoGlobe = true; }
		}
		if (Entry.bWantsPicture && !Entry.Picture && !Entry.bNoPicture && !Unpacking.IsValid())
		{
			UnpackingFor = KeyOf(Entry);
			Unpacking = UE::Tasks::Launch(TEXT("EvoPicture"), [Face = Entry.Face]()
			{
				FUnpacked Out;
				FImage Image;
				if (!FImageUtils::DecompressImage(Face->Picture.GetData(), Face->Picture.Num(), Image)) { return Out; }
				Image.ChangeFormat(ERawImageFormat::BGRA8, EGammaSpace::sRGB);
				Out.Width = Image.SizeX;
				Out.Height = Image.SizeY;
				Out.Pixels = TArray<FColor>(Image.AsBGRA8().GetData(), Image.SizeX * Image.SizeY);
				return Out;
			});
		}
	}
}
