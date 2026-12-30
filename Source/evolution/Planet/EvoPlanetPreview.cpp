// Evolution — a planet that is not played yet.

#include "Planet/EvoPlanetPreview.h"
#include "Simulation/EvoLevelDefinition.h"
#include "Planet/EvoPlanet.h"
#include "Simulation/EvoSimulation.h"
#include "Engine/Texture2D.h"
#include "Misc/App.h"
#include "RHITypes.h"
#include "UObject/Package.h"

void UEvoPlanetPreview::Ask(UEvoLevelDefinition* Level, const FEvoGameSetup& Setup, const FEvoPlanetModel* Model)
{
	AskedLevel = Level;
	AskedSetup = Setup;
	// Seen before anyone lives there.
	AskedSetup.bWithLife = false;
	AskedModel = Model ? *Model : FEvoPlanetModel();
	AskedAt = FPlatformTime::Seconds();
	bAsked = Level != nullptr;
}

bool UEvoPlanetPreview::Update(const AEvoPlanet* Like)
{
	bool bNew = false;
	TArray<FColor> Pixels;
	// A map finished after another planet was asked for is still that planet, a moment ago: shown while sliding, but never over a later one.
	if (Fast().Collect(Pixels) && QuickSerial >= FineSerial) { Show(Pixels, Fast().GetWidth(), Fast().GetHeight()); bNew = true; }
	if (Fine.Collect(Pixels))
	{
		if (FineSerial == Serial && !bAsked) { Show(Pixels, Fine.GetWidth(), Fine.GetHeight()); bNew = true; }
	}
	if (!Like || !FApp::CanEverRender()) { return bNew; }
	if (bAsked && !Fast().IsBusy())
	{
		const double Start = FPlatformTime::Seconds();
		if (!World) { World = NewObject<UEvoSimulation>(GetTransientPackage(), NAME_None, RF_Transient); }
		World->StartGame(AskedLevel, AskedSetup, &AskedModel);
		ShapeMs = float((FPlatformTime::Seconds() - Start) * 1000.);
		bAsked = false;
		bShaped = true;
		bFineWanted = !bSmall;
		QuickSerial = ++Serial;
		Fast().StartFrom(*World, *Like, Woods);
	}
	else if (bFineWanted && !bAsked && !Fine.IsBusy() && FPlatformTime::Seconds() - AskedAt > Rest)
	{
		bFineWanted = false;
		FineSerial = Serial;
		Fine.StartFrom(*World, *Like, Woods);
	}
	return bNew;
}

void UEvoPlanetPreview::Show(const TArray<FColor>& Pixels, int32 Width, int32 Height)
{
	if (!Map || Map->GetSizeX() != Width)
	{
		Map = FEvoGlobePainter::MakeMap(Pixels, Width, Height);
		return;
	}
	auto* Region = new FUpdateTextureRegion2D(0, 0, 0, 0, Width, Height);
	auto* Data = static_cast<uint8*>(FMemory::Malloc(Pixels.Num() * sizeof(FColor)));
	FMemory::Memcpy(Data, Pixels.GetData(), Pixels.Num() * sizeof(FColor));
	Map->UpdateTextureRegions(0, 1, Region, Width * sizeof(FColor), sizeof(FColor), Data, [](uint8* Source, const FUpdateTextureRegion2D* Done) { FMemory::Free(Source); delete Done; });
}

void UEvoPlanetPreview::BeginDestroy()
{
	Quick.Wait();
	Small.Wait();
	Fine.Wait();
	Super::BeginDestroy();
}
