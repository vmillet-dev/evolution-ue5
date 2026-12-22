// Evolution — the small planet.

#include "UI/EvoMiniPlanetWidget.h"
#include "UI/EvoHerdSubsystem.h"
#include "UI/EvoUIStyle.h"
#include "Core/EvoOrbitCameraPawn.h"
#include "Core/EvoPlayerController.h"
#include "Creatures/EvoCreatureRendererComponent.h"
#include "Planet/EvoHexGrid.h"
#include "Planet/EvoPlanet.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/Image.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Rendering/DrawElements.h"

void UEvoMiniPlanetWidget::NativeConstruct()
{
	if (GlobeMaterial && !Skin)
	{
		Skin = UMaterialInstanceDynamic::Create(GlobeMaterial, this);
		Skin->SetScalarParameterValue(TEXT("Size"), Diameter);
		Skin->SetScalarParameterValue(TEXT("Radius"), GlobeRadius);
		const UEvoUIStyle& Style = UEvoUIStyle::Get();
		Skin->SetVectorParameterValue(TEXT("Back"), UEvoUIStyle::WithAlpha(Style.Night, Style.GlassOpacity));
		Skin->SetVectorParameterValue(TEXT("Ring"), Style.PortraitRing);
		FSlateBrush Brush = Globe->GetBrush();
		Brush.SetResourceObject(Skin);
		Brush.ImageSize = FVector2D(Diameter, Diameter);
		Globe->SetBrush(Brush);
	}
	if (!Map)
	{
		Map = UTexture2D::CreateTransient(FEvoGlobePainter::Width, FEvoGlobePainter::Height, PF_B8G8R8A8);
		Map->SRGB = true;
		Map->Filter = TF_Bilinear;
		Map->AddressX = TA_Wrap;
		Map->AddressY = TA_Clamp;
		Map->UpdateResource();
		if (Skin) { Skin->SetTextureParameterValue(TEXT("Map"), Map); }
	}
	Super::NativeConstruct();
}

void UEvoMiniPlanetWidget::NativeDestruct()
{
	Painter.Wait();
	Super::NativeDestruct();
}

const AEvoPlanet* UEvoMiniPlanetWidget::GetPlanet() const
{
	const AEvoPlayerController* Controller = GetEvoController();
	return Controller ? Controller->GetPlanet() : nullptr;
}

void UEvoMiniPlanetWidget::Refresh()
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	const AEvoPlanet* Planet = GetPlanet();
	const UEvoHerdSubsystem* Herds = UEvoHerdSubsystem::Get(this);
	Dots.Reset();
	if (!FApp::CanEverRender() || !Simulation || !Simulation->HasWorld() || !Planet || !Herds) { return; }

	const bool bWorld = PaintedWorld != Simulation->GetWorldGeneration(), bRelief = PaintedRelief != Planet->GetSurfaceVersion();
	PaintTimer -= RefreshInterval;
	if (!Painter.IsBusy() && Planet->GetSurfaceVersion() > 0 && (bWorld || bRelief || PaintTimer <= 0.f))
	{
		Painter.Start(*Planet, Woods);
		if (Painter.IsBusy())
		{
			PaintTimer = PaintInterval;
			PaintedRelief = Planet->GetSurfaceVersion();
			PaintedWorld = Simulation->GetWorldGeneration();
		}
	}

	for (const TPair<int32, TArray<FEvoHerd>>& Item : Herds->GetAll())
	{
		const FEvoSpecies* Species = Simulation->FindSpecies(Item.Key);
		if (!Species || Item.Value.IsEmpty()) { continue; }
		FEvoGenome Mean = Species->FounderGenome;
		// Just released, during a pause: its averages are not measured yet.
		if (Species->Population > 0)
		{
			FMemory::Memcpy(Mean.Genes, Species->GeneMean.Values, sizeof(Mean.Genes));
			Mean.Hue = Species->MeanHue;
		}
		const FLinearColor Colour = Planet->GetCreatureRenderer()->GetBodyColour(Species->Archetype, Mean);
		for (const FEvoHerd& Herd : Item.Value) { Dots.Add({ Herd.Middle, Colour, Herd.SpeciesId, Herd.Cell, Herd.Count }); }
	}
	// The largest herds are painted last, over the others.
	Dots.StableSort([](const FDot& A, const FDot& B) { return A.Count < B.Count; });
}

void UEvoMiniPlanetWidget::ReadCamera()
{
	const APlayerController* Player = GetOwningPlayer();
	const AEvoPlanet* Planet = GetPlanet();
	const AEvoOrbitCameraPawn* Orbit = Player ? Cast<AEvoOrbitCameraPawn>(Player->GetPawn()) : nullptr;
	if (!Orbit || !Player->PlayerCameraManager || !Planet) { return; }
	// The middle of the globe is the ground in the middle of the screen: close to it the camera stands back and leans towards the horizon.
	const FTransform& Place = Planet->GetActorTransform();
	const FVector Middle = Place.InverseTransformVectorNoScale(Orbit->GetFocusDirection()), Top = Place.InverseTransformVectorNoScale(Orbit->GetScreenUp());
	Front = FVector3f(Middle);
	Up = FVector3f(Top);
	Right = FVector3f(FVector::CrossProduct(Middle, Top));

	// The ground met through the middle of each side of the screen; the horizon when it passes beside the planet.
	int32 Width = 0, Height = 0;
	Player->GetViewportSize(Width, Height);
	const FVector Eye = Place.InverseTransformPosition(Player->PlayerCameraManager->GetCameraLocation()) / Planet->PlanetRadius;
	const FRotationMatrix View(Player->PlayerCameraManager->GetCameraRotation());
	const FVector Ahead = Place.InverseTransformVectorNoScale(View.GetUnitAxis(EAxis::X)), Side = Place.InverseTransformVectorNoScale(View.GetUnitAxis(EAxis::Y)), Over = Place.InverseTransformVectorNoScale(View.GetUnitAxis(EAxis::Z));
	const double Wide = FMath::Tan(FMath::DegreesToRadians(Player->PlayerCameraManager->GetFOVAngle() * 0.5)), Tall = Wide * Height / FMath::Max(Width, 1);
	auto Ground = [&](const FVector& Towards)
	{
		const FVector Ray = Towards.GetSafeNormal();
		const double Along = -(Eye | Ray), Miss = Eye.SizeSquared() - Along * Along;
		const FVector Hit = (Eye + Ray * (Miss < 1. ? Along - FMath::Sqrt(1. - Miss) : Along)).GetSafeNormal();
		return FVector2D(Hit | FVector(Right), -(Hit | Top));
	};
	Seen = FBox2D(FVector2D(Ground(Ahead - Side * Wide).X, Ground(Ahead + Over * Tall).Y), FVector2D(Ground(Ahead + Side * Wide).X, Ground(Ahead - Over * Tall).Y));
}

void UEvoMiniPlanetWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	ReadCamera();
	if (!Skin) { return; }
	Skin->SetVectorParameterValue(TEXT("Front"), FLinearColor(Front.X, Front.Y, Front.Z));
	Skin->SetVectorParameterValue(TEXT("Right"), FLinearColor(Right.X, Right.Y, Right.Z));
	Skin->SetVectorParameterValue(TEXT("Up"), FLinearColor(Up.X, Up.Y, Up.Z));

	TArray<FColor> Pixels;
	if (Painter.Collect(Pixels) && Map)
	{
		// The copy sent to the graphics card frees itself once read.
		auto* Region = new FUpdateTextureRegion2D(0, 0, 0, 0, FEvoGlobePainter::Width, FEvoGlobePainter::Height);
		uint8* Data = static_cast<uint8*>(FMemory::Malloc(Pixels.Num() * sizeof(FColor)));
		FMemory::Memcpy(Data, Pixels.GetData(), Pixels.Num() * sizeof(FColor));
		Map->UpdateTextureRegions(0, 1, Region, FEvoGlobePainter::Width * sizeof(FColor), sizeof(FColor), Data, [](uint8* SourceData, const FUpdateTextureRegion2D* Regions) { FMemory::Free(SourceData); delete Regions; });
		if (!bPainted) { Skin->SetScalarParameterValue(TEXT("Ready"), 1.f); }
		bPainted = true;
	}
}

FVector2D UEvoMiniPlanetWidget::Project(const FVector3f& Direction, bool& bOutInFront) const
{
	bOutInFront = (Direction | Front) > 0.f;
	FVector2D Flat(Direction | Right, -(Direction | Up));
	// Those of the other side stand on the rim, in their direction.
	if (!bOutInFront) { Flat = Flat.IsNearlyZero() ? FVector2D(0., -1.) : Flat.GetSafeNormal(); }
	return FVector2D(Diameter * 0.5) + Flat * GlobeRadius;
}

bool UEvoMiniPlanetWidget::Unproject(const FVector2D& Point, FVector3f& OutDirection) const
{
	const FVector2D Flat = (Point - FVector2D(Diameter * 0.5)) / GlobeRadius;
	const double Rest = 1. - Flat.SizeSquared();
	if (Rest <= 0.) { return false; }
	OutDirection = (Right * float(Flat.X) - Up * float(Flat.Y) + Front * float(FMath::Sqrt(Rest))).GetSafeNormal();
	return true;
}

int32 UEvoMiniPlanetWidget::FindDot(const FVector2D& Point) const
{
	for (int32 I = Dots.Num() - 1; I >= 0; --I)
	{
		bool bFront = false;
		if (FVector2D::Distance(Project(Dots[I].Middle, bFront), Point) < DotSize * 0.5 + 3.) { return I; }
	}
	return INDEX_NONE;
}

int32 UEvoMiniPlanetWidget::GetCellAt(const FVector2D& Point) const
{
	const int32 Dot = FindDot(Point);
	if (Dot != INDEX_NONE) { return Dots[Dot].Cell; }
	FVector3f Direction;
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	return Simulation && Simulation->HasWorld() && Unproject(Point, Direction) ? Simulation->GetGrid().FindNearestCell(Direction) : INDEX_NONE;
}

bool UEvoMiniPlanetWidget::CoversPoint(const FVector2D& ScreenPoint) const
{
	return FVector2D::Distance(GetCachedGeometry().AbsoluteToLocal(ScreenPoint), FVector2D(Diameter * 0.5)) < Diameter * 0.5;
}

FReply UEvoMiniPlanetWidget::NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	const int32 Cell = Event.GetEffectingButton() == EKeys::LeftMouseButton ? GetCellAt(Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition())) : INDEX_NONE;
	AEvoPlayerController* Controller = GetEvoController();
	if (Cell == INDEX_NONE || !Controller) { return Super::NativeOnMouseButtonDown(Geometry, Event); }
	Controller->FocusCell(Cell);
	return FReply::Handled();
}

FCursorReply UEvoMiniPlanetWidget::NativeOnCursorQuery(const FGeometry& Geometry, const FPointerEvent& Event)
{
	return GetCellAt(Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition())) != INDEX_NONE ? FCursorReply::Cursor(EMouseCursor::Hand) : Super::NativeOnCursorQuery(Geometry, Event);
}

int32 UEvoMiniPlanetWidget::NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Cull, FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const
{
	int32 Z = Super::NativePaint(Args, Geometry, Cull, Elements, Layer, Style, bEnabled);
	if (!bPainted || bBare) { return Z; }
	const UEvoUIStyle& Look = UEvoUIStyle::Get();
	static const FSlateRoundedBoxBrush Round(FLinearColor::White);
	const FVector2D Middle(Diameter * 0.5);
	auto Disc = [&](const FVector2D& Centre, double Size, const FLinearColor& Colour)
	{
		FSlateDrawElement::MakeBox(Elements, Z, Geometry.ToPaintGeometry(FVector2f(Size, Size), FSlateLayoutTransform(FVector2f(Centre - FVector2D(Size * 0.5)))), &Round, ESlateDrawEffect::None, Colour);
	};
	// What the screen shows. Seen from far away it is the whole side: no frame then.
	if (Seen.Max.Y - Seen.Min.Y < 1.7)
	{
		const FVector2D A = Middle + Seen.Min * GlobeRadius, B = Middle + Seen.Max * GlobeRadius;
		const TArray<FVector2D> Corners = { A, FVector2D(B.X, A.Y), B, FVector2D(A.X, B.Y), A };
		FSlateDrawElement::MakeLines(Elements, ++Z, Geometry.ToPaintGeometry(), Corners, ESlateDrawEffect::None, Look.Ivory, true, 2.f);
	}
	// Three layers for all the dots (outline, colour, hole of the far ones): drawn together.
	TArray<TPair<FVector2D, bool>> Places;
	for (const FDot& Dot : Dots) { bool bFront = false; const FVector2D P = Project(Dot.Middle, bFront); Places.Emplace(P, bFront); }
	auto Shade = [&](int32 I, const FLinearColor& Colour) { return Chosen == INDEX_NONE || Dots[I].SpeciesId == Chosen ? Colour : UEvoUIStyle::WithAlpha(Colour, 0.3f); };
	++Z;
	for (int32 I = 0; I < Dots.Num(); ++I) { Disc(Places[I].Key, Places[I].Value ? DotSize : DotSize * 0.72, Shade(I, Places[I].Value ? Look.Ivory : Dots[I].Colour)); }
	++Z;
	for (int32 I = 0; I < Dots.Num(); ++I) { Disc(Places[I].Key, Places[I].Value ? DotSize - 3.f : DotSize * 0.72 - 3.f, Shade(I, Places[I].Value ? Dots[I].Colour : Look.Night)); }
	return Z;
}

#if !UE_BUILD_SHIPPING
#include "HAL/IConsoleManager.h"
#include "UObject/UObjectIterator.h"

static FAutoConsoleCommandWithWorld GEvoMiniPlanetCommand(TEXT("evo.MiniPlanet"), TEXT("evo.MiniPlanet: what the small planet and the herds cost"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
	{
		const UEvoHerdSubsystem* Herds = World ? World->GetSubsystem<UEvoHerdSubsystem>() : nullptr;
		if (!Herds) { return; }
		int32 Count = 0;
		for (const TPair<int32, TArray<FEvoHerd>>& Item : Herds->GetAll()) { Count += Item.Value.Num(); }
		UE_LOG(LogEvolution, Display, TEXT("evo.MiniPlanet: %d herds of %d species, the last grouping in %.3f ms"), Count, Herds->GetAll().Num(), Herds->GetLastMs());
		for (TObjectIterator<UEvoMiniPlanetWidget> It; It; ++It)
		{
			if (It->GetWorld() != World || It->IsTemplate() || !It->IsReady()) { continue; }
			UE_LOG(LogEvolution, Display, TEXT("  %s: painted in %.0f ms on a worker thread, started in %.2f ms of the game thread"), *It->GetName(), It->GetPainter().GetPaintMs(), It->GetPainter().GetStartMs());
		}
	}));
#endif
