// Evolution — a planet that is not played yet.

#include "Planet/EvoPlanetPreview.h"
#include "Objectives/EvoLevelDefinition.h"
#include "Planet/EvoPlanet.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Engine/Texture2D.h"
#include "Misc/App.h"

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
	if (Quick.Collect(Pixels) && QuickSerial >= FineSerial) { Show(Pixels, Quick.GetWidth(), Quick.GetHeight()); bNew = true; }
	if (Fine.Collect(Pixels))
	{
		if (FineSerial == Serial && !bAsked) { Show(Pixels, Fine.GetWidth(), Fine.GetHeight()); bNew = true; }
	}
	if (!Like || !FApp::CanEverRender()) { return bNew; }
	if (bAsked && !Quick.IsBusy())
	{
		const double Start = FPlatformTime::Seconds();
		if (!World)
		{
			World = NewObject<UEvoSimulationSubsystem>(GetTransientPackage(), NAME_None, RF_Transient);
			World->SetPreview();
		}
		World->StartGame(AskedLevel, AskedSetup, &AskedModel);
		ShapeMs = float((FPlatformTime::Seconds() - Start) * 1000.);
		bAsked = false;
		bShaped = bFineWanted = true;
		QuickSerial = ++Serial;
		Quick.StartFrom(*World, *Like, Woods);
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
		Map = UTexture2D::CreateTransient(Width, Height, PF_B8G8R8A8);
		Map->SRGB = true;
		Map->Filter = TF_Bilinear;
		Map->AddressX = TA_Wrap;
		Map->AddressY = TA_Clamp;
		Map->NeverStream = true;
		FMemory::Memcpy(Map->GetPlatformData()->Mips[0].BulkData.Lock(LOCK_READ_WRITE), Pixels.GetData(), Pixels.Num() * sizeof(FColor));
		Map->GetPlatformData()->Mips[0].BulkData.Unlock();
		Map->UpdateResource();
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
	Fine.Wait();
	Super::BeginDestroy();
}
