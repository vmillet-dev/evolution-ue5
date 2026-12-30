// Evolution — what a planet looks like now.

#include "Save/EvoFaceMaker.h"
#include "Creatures/EvoCreatureRendererComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Genetics/EvoGenomeConfig.h"
#include "ImageUtils.h"
#include "Narrative/EvoStory.h"
#include "Planet/EvoGlobePainter.h"
#include "Planet/EvoOrbitCameraPawn.h"
#include "Planet/EvoPlanet.h"
#include "Save/EvoPlanetFace.h"
#include "Simulation/EvoSimulation.h"

namespace
{
	constexpr int32 MostFaceSpecies = 5;
	constexpr int32 WidestPicture = 1600;
	constexpr int32 PictureQuality = 85;

	/** The mean of the pixels that one of the small picture covers. */
	FColor AveragePicture(const TArray<FColor>& Pixels, int32 Width, const FIntRect& Area)
	{
		int32 Red = 0;
		int32 Green = 0;
		int32 Blue = 0;
		for (int32 Y = Area.Min.Y; Y < Area.Max.Y; ++Y)
		{
			for (int32 X = Area.Min.X; X < Area.Max.X; ++X)
			{
				const FColor& One = Pixels[Y * Width + X];
				Red += One.R;
				Green += One.G;
				Blue += One.B;
			}
		}
		const int32 Count = Area.Area();
		return FColor(static_cast<uint8>(Red / Count), static_cast<uint8>(Green / Count), static_cast<uint8>(Blue / Count), 255);
	}
}

void EvoFaceMaker::Take(const UObject* WorldContextObject, const UEvoSimulation& Simulation, FEvoPlanetFace& Out)
{
	UWorld* World = WorldContextObject->GetWorld();
	const TActorIterator<AEvoPlanet> Planet(World);
	FEvoGlobeSource Source;
	if (Planet && FEvoGlobePainter::Read(Simulation, **Planet, FEvoGlobePainter::GetWoods(), Source))
	{
		Out.SetGlobe(Source);
	}
	ReadLife(Simulation, Planet ? Planet->GetCreatureRenderer() : nullptr, Out);
	const APlayerController* Player = World->GetFirstPlayerController();
	if (const AEvoOrbitCameraPawn* Camera = Player ? Cast<AEvoOrbitCameraPawn>(Player->GetPawn()) : nullptr)
	{
		const AEvoOrbitCameraPawn::FPlace Place = Camera->GetPlace();
		Out.View = Place.Orientation;
		Out.ViewAltitude = Place.Altitude;
	}
}

void EvoFaceMaker::ReadLife(const UEvoSimulation& Simulation, const UEvoCreatureRendererComponent* Renderer, FEvoPlanetFace& Out)
{
	Out.Lines = EvoStory::Tell(Simulation);
	for (const FEvoFirstRecord& First : Simulation.GetChronicle().Firsts)
	{
		Out.Firsts.Add(First.Id);
	}
	const UEvoGenomeConfig* Config = Simulation.GetGenomeConfig();
	if (!Config)
	{
		return;
	}
	Out.GeneLayout = Config->MakeGeneLayout();
	Out.ModuleLayout = Config->MakeModuleLayout();

	TMap<int32, int32> Living;
	for (const FEvoCreature& Creature : Simulation.GetCreatures())
	{
		if (Creature.bAlive)
		{
			++Living.FindOrAdd(Creature.SpeciesId);
		}
	}
	Living.ValueStableSort([](int32 A, int32 B) { return A > B; });
	for (const TPair<int32, int32>& One : Living)
	{
		const FEvoSpecies* Species = Simulation.FindSpecies(One.Key);
		if (!Species || Out.Animals.Num() >= MostFaceSpecies)
		{
			continue;
		}
		FEvoFaceAnimal& Animal = Out.Animals.AddDefaulted_GetRef();
		Animal.Species = Species->Name;
		Animal.Archetype = Species->ArchetypeId;
		Animal.Living = One.Value;
		// The one its portrait shows; in a world nobody sees, the first of its living.
		const FEvoCreature* Model = Renderer ? Renderer->ChooseModel(*Species)
			: Simulation.GetCreatures().FindByPredicate([Species](const FEvoCreature& Creature) { return Creature.bAlive && Creature.SpeciesId == Species->Id; });
		Animal.Genome = Model ? Model->Genome : Species->TypeSpecimen.Genome;
	}
}

TArray<uint8> EvoFaceMaker::MakePicture(const TArray<FColor>& Pixels, int32 Width, int32 Height)
{
	const int32 SmallWidth = FMath::Min(Width, WidestPicture);
	const int32 SmallHeight = FMath::Max(1, FMath::RoundToInt(static_cast<float>(Height) * SmallWidth / FMath::Max(Width, 1)));
	if (Pixels.Num() != Width * Height || SmallWidth < 16)
	{
		return {};
	}
	// Where a line or a column of the small picture begins in the whole one.
	auto Scale = [](int32 Index, int32 From, int32 To) { return static_cast<int32>(static_cast<int64>(Index) * To / From); };
	TArray<FColor> Small;
	Small.SetNumUninitialized(SmallWidth * SmallHeight);
	for (int32 Y = 0; Y < SmallHeight; ++Y)
	{
		const int32 Top = Scale(Y, SmallHeight, Height);
		const int32 Bottom = FMath::Max(Top + 1, Scale(Y + 1, SmallHeight, Height));
		for (int32 X = 0; X < SmallWidth; ++X)
		{
			const int32 Left = Scale(X, SmallWidth, Width);
			const int32 Right = FMath::Max(Left + 1, Scale(X + 1, SmallWidth, Width));
			Small[Y * SmallWidth + X] = AveragePicture(Pixels, Width, FIntRect(Left, Top, Right, Bottom));
		}
	}
	TArray64<uint8> Out;
	if (!FImageUtils::CompressImage(Out, TEXT("jpg"), FImageView(Small.GetData(), SmallWidth, SmallHeight), PictureQuality))
	{
		return {};
	}
	return TArray<uint8>(Out);
}
