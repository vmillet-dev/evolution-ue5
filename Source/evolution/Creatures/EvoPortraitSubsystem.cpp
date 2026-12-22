// Evolution — portraits of the animals.

#include "Creatures/EvoPortraitSubsystem.h"
#include "Creatures/EvoCreatureRendererComponent.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Planet/EvoPlanet.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "UI/EvoUIStyle.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Misc/App.h"
#include "PreviewScene.h"

UEvoPortraitSubsystem::UEvoPortraitSubsystem() = default;
UEvoPortraitSubsystem::~UEvoPortraitSubsystem() = default;

UEvoPortraitSubsystem* UEvoPortraitSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	return World ? World->GetSubsystem<UEvoPortraitSubsystem>() : nullptr;
}

void UEvoPortraitSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	// Another planet: the same numbers name other species.
	if (auto* Simulation = InWorld.GetSubsystem<UEvoSimulationSubsystem>()) { Simulation->OnSimulationStarted.AddUniqueDynamic(this, &ThisClass::Clear); }
}

void UEvoPortraitSubsystem::Deinitialize()
{
	Portraits.Reset();
	StageMeshes.Reset();
	Camera = nullptr;
	Stage.Reset();
	Super::Deinitialize();
}

void UEvoPortraitSubsystem::Clear()
{
	for (const TPair<int64, FPortrait>& Item : Portraits) { if (Item.Value.Texture.IsValid()) { FreeTextures[KindOf(Item.Key)].Add(Item.Value.Texture); } }
	Portraits.Reset();
}

const AEvoPlanet* UEvoPortraitSubsystem::GetPlanet() const
{
	if (!CachedPlanet.IsValid())
	{
		for (TActorIterator<AEvoPlanet> It(GetWorld()); It; ++It) { CachedPlanet = *It; break; }
	}
	return CachedPlanet.Get();
}

UTexture* UEvoPortraitSubsystem::GetSpeciesPortrait(int32 SpeciesId) { return SpeciesId == INDEX_NONE ? nullptr : Ask(SpeciesId); }
UTexture* UEvoPortraitSubsystem::GetCreaturePortrait(int32 CreatureId) { return CreatureId == INDEX_NONE ? nullptr : Ask(CreatureKeys + CreatureId); }
UTexture* UEvoPortraitSubsystem::GetSpeciesFigure(int32 SpeciesId) { return SpeciesId == INDEX_NONE ? nullptr : Ask(FigureKeys + SpeciesId); }
UTexture* UEvoPortraitSubsystem::GetCreatureFigure(int32 CreatureId) { return CreatureId == INDEX_NONE ? nullptr : Ask(FigureKeys + CreatureKeys + CreatureId); }

UTexture* UEvoPortraitSubsystem::Ask(int64 Key)
{
	const double Now = FPlatformTime::Seconds();
	FPortrait* Portrait = Portraits.Find(Key);
	if (!Portrait)
	{
		Portrait = &Portraits.Add(Key);
		Portrait->FirstAsked = Now;
	}
	Portrait->LastAsked = Now;
	return Portrait->bTaken ? Portrait->Texture.Get() : nullptr;
}

// ------------------------------------------------------------------------------------------------
// Who poses

void UEvoPortraitSubsystem::ReadLooks(const FEvoSpecies& Species, TArray<float>& Out) const
{
	Out.Reset();
	const AEvoPlanet* Planet = GetPlanet();
	TArray<int32> Genes;
	if (Planet && Planet->GetCreatureRenderer()) { Planet->GetCreatureRenderer()->GetVisibleGenes(Species.Archetype, Genes); }
	for (const int32 Gene : Genes) { Out.Add(Species.GeneMean.Values[Gene]); }
	// The hue is a circle, and shows more than any gene.
	Out.Add(0.8f * FMath::Cos(Species.MeanHue * UE_TWO_PI));
	Out.Add(0.8f * FMath::Sin(Species.MeanHue * UE_TWO_PI));
	for (const float Level : Species.ModuleMean) { Out.Add(0.2f * FMath::RoundToFloat(Level)); }
}

const FEvoCreature* UEvoPortraitSubsystem::ChooseModel(const FEvoSpecies& Species) const
{
	const UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(this);
	const AEvoPlanet* Planet = GetPlanet();
	TArray<int32> Genes;
	if (Planet && Planet->GetCreatureRenderer()) { Planet->GetCreatureRenderer()->GetVisibleGenes(Species.Archetype, Genes); }
	const FEvoCreature* Best = nullptr;
	float BestGap = MAX_flt;
	for (const FEvoCreature& C : Simulation->GetCreatures())
	{
		if (C.SpeciesId != Species.Id || !C.bAlive) { continue; }
		// A young one only if there is nobody else.
		float Gap = C.Age < C.Phenotype.MaturityAge ? 1000.f : 0.f;
		for (const int32 Gene : Genes) { Gap += FMath::Abs(C.Genome.Genes[Gene] - Species.GeneMean.Values[Gene]); }
		const float Hue = FMath::Abs(FMath::Frac(C.Genome.Hue - Species.MeanHue + 0.5f) - 0.5f);
		Gap += 4.f * Hue;
		for (int32 Module = 0; Module < Species.ModuleMean.Num(); ++Module) { Gap += 0.5f * FMath::Abs(C.Genome.GetModule(Module) - Species.ModuleMean[Module]); }
		if (Gap < BestGap) { BestGap = Gap; Best = &C; }
	}
	return Best;
}

// ------------------------------------------------------------------------------------------------
// One picture at a time

void UEvoPortraitSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	const UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(this);
	if (Portraits.IsEmpty() || !FApp::CanEverRender() || !Simulation || !Simulation->HasWorld() || !GetPlanet() || !GetPlanet()->GetCreatureRenderer()) { return; }
	const FEvoPortraitLook& Look = UEvoUIStyle::Get().Portrait;
	const double Now = FPlatformTime::Seconds();
	// What the screen no longer shows waits.
	auto Wanted = [Now](const FPortrait& P) { return Now - P.LastAsked < 2.; };
	int64 Next = INDEX_NONE;
	double Oldest = Now + 1.;
	for (const TPair<int64, FPortrait>& Item : Portraits)
	{
		if (!Item.Value.bTaken && Wanted(Item.Value) && Item.Value.FirstAsked < Oldest) { Next = Item.Key; Oldest = Item.Value.FirstAsked; }
	}
	for (const TPair<int64, FPortrait>& Item : Portraits)
	{
		if (Next == INDEX_NONE && Item.Value.Again > 0. && Now > Item.Value.Again && Wanted(Item.Value)) { Next = Item.Key; }
	}
	if (Next == INDEX_NONE)
	{
		// Everyone has a picture: one species a frame is looked at again, each every few seconds.
		for (const TPair<int64, FPortrait>& Item : Portraits)
		{
			if (Item.Key < CreatureKeys && Wanted(Item.Value) && Now - Item.Value.LastChecked > Look.CheckInterval && Item.Value.LastChecked < Oldest) { Next = Item.Key; Oldest = Item.Value.LastChecked; }
		}
		if (Next == INDEX_NONE) { return; }
		FPortrait& Portrait = Portraits[Next];
		Portrait.LastChecked = Now;
		const FEvoSpecies* Species = Simulation->FindSpecies(int32(Next));
		TArray<float> Looks;
		if (Species && !Species->bExtinct) { ReadLooks(*Species, Looks); }
		// Photographed before its averages were measured (released during a pause): changed as soon as they are.
		float Drift = !Looks.IsEmpty() && Looks.Num() != Portrait.Looks.Num() ? 1.f : 0.f;
		for (int32 I = 0; I < Looks.Num() && Looks.Num() == Portrait.Looks.Num(); ++I) { Drift = FMath::Max(Drift, FMath::Abs(Looks[I] - Portrait.Looks[I])); }
		if (Drift < Look.RetakeDrift) { return; }
	}
	FPortrait& Portrait = Portraits[Next];
	Portrait.LastChecked = Now;
	if (!Take(Next, Portrait))
	{
		// Nothing to photograph (an animal that just died): the next ones go first.
		Portrait.FirstAsked = Now;
	}
}

void UEvoPortraitSubsystem::FreeOldest(int32 Kind)
{
	int64 Oldest = INDEX_NONE;
	double Time = MAX_dbl;
	for (const TPair<int64, FPortrait>& Item : Portraits)
	{
		if (KindOf(Item.Key) == Kind && Item.Value.Texture.IsValid() && Item.Value.LastAsked < Time) { Time = Item.Value.LastAsked; Oldest = Item.Key; }
	}
	if (Oldest != INDEX_NONE)
	{
		FreeTextures[Kind].Add(Portraits[Oldest].Texture);
		Portraits.Remove(Oldest);
	}
}

void UEvoPortraitSubsystem::BuildStage()
{
	if (Stage) { return; }
	const FEvoPortraitLook& Look = UEvoUIStyle::Get().Portrait;
	Stage = MakeUnique<FPreviewScene>(FPreviewScene::ConstructionValues().SetEditor(false).SetTransactional(false).SetCreatePhysicsScene(false)
		.SetForceMipsResident(false).SetCreateDefaultLighting(false));

	// The camera stands on the right of an animal that looks along X: it looks to the right of the picture.
	const FVector ToCamera = FRotator(Look.Height, 90.f - Look.Turn, 0.f).Vector();
	const FRotator View = (-ToCamera).Rotation();
	auto Light = [&](float Intensity, const FLinearColor& Colour, const FRotator& FromView)
	{
		auto* Sun = NewObject<UDirectionalLightComponent>(GetTransientPackage(), NAME_None, RF_Transient);
		Sun->SetMobility(EComponentMobility::Movable);
		Sun->Intensity = Intensity;
		Sun->LightColor = Colour.ToFColor(true);
		Sun->CastShadows = false;
		Stage->AddComponent(Sun, FTransform((View.Quaternion() * FromView.Quaternion()).Rotator()));
	};
	// Over the left shoulder of the photographer, a softer answer from the right, and an edge from behind.
	Light(Look.KeyLight, Look.KeyColour, FRotator(-38.f, 38.f, 0.f));
	Light(Look.FillLight, Look.FillColour, FRotator(8.f, -55.f, 0.f));
	Light(Look.EdgeLight, Look.KeyColour, FRotator(-25.f, -150.f, 0.f));

	Camera = NewObject<USceneCaptureComponent2D>(GetTransientPackage(), NAME_None, RF_Transient);
	Camera->bCaptureEveryFrame = false;
	Camera->bCaptureOnMovement = false;
	Camera->bAlwaysPersistRenderingState = false;
	// Light as it reaches the lens, and in alpha what the animal leaves free: the disc of the portrait shows there.
	Camera->CaptureSource = SCS_SceneColorHDR;
	Camera->FOVAngle = Look.Fov;
	FEngineShowFlags& Show = Camera->ShowFlags;
	Show.SetAtmosphere(false);
	Show.SetFog(false);
	Show.SetVolumetricFog(false);
	Show.SetBloom(false);
	Show.SetEyeAdaptation(false);
	Show.SetMotionBlur(false);
	Show.SetTemporalAA(false);
	Show.SetAmbientOcclusion(false);
	Show.SetDistanceFieldAO(false);
	Show.SetLumenGlobalIllumination(false);
	Show.SetLumenReflections(false);
	Show.SetScreenSpaceReflections(false);
	Show.SetContactShadows(false);
	Show.SetDynamicShadows(false);
	Show.SetSkyLighting(false);
	Camera->PostProcessBlendWeight = 1.f;
	Camera->PostProcessSettings.bOverride_DynamicGlobalIlluminationMethod = true;
	Camera->PostProcessSettings.DynamicGlobalIlluminationMethod = EDynamicGlobalIlluminationMethod::None;
	Camera->PostProcessSettings.bOverride_ReflectionMethod = true;
	Camera->PostProcessSettings.ReflectionMethod = EReflectionMethod::None;
	Stage->AddComponent(Camera, FTransform::Identity);
	StageTime = FPlatformTime::Seconds();
}

bool UEvoPortraitSubsystem::Take(int64 Key, FPortrait& Portrait)
{
	const UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(this);
	const int32 Kind = KindOf(Key);
	if (Kind) { Key -= FigureKeys; }
	const bool bOne = Key >= CreatureKeys;
	const FEvoSpecies* Species = bOne ? nullptr : Simulation->FindSpecies(int32(Key));
	const FEvoCreature* Model = !bOne ? (Species ? ChooseModel(*Species) : nullptr) : Simulation->FindCreature(int32(Key - CreatureKeys));
	UEvoCreatureRendererComponent::FStill Still;
	const UEvoCreatureRendererComponent* Renderer = GetPlanet()->GetCreatureRenderer();
	if (Model)
	{
		const float Regulation = Simulation->EvaluateThermal(Model->Phenotype, Model->Cell, Model->Layer).Regulation;
		if (!Renderer->MakeStill(Model->Archetype, Model->Genome, Model->Phenotype.Body, Regulation, Still)) { return false; }
	}
	else if (Species)
	{
		// Nobody left: the first of the species, kept by its records.
		const FEvoPhenotype First = Simulation->ComputePhenotype(Species->TypeSpecimen.Genome, Species->Archetype);
		if (!Renderer->MakeStill(Species->Archetype, Species->TypeSpecimen.Genome, First.Body, 0.5f, Still)) { return false; }
	}
	else { return false; }

	const double Start = FPlatformTime::Seconds();
	const FEvoPortraitLook& Look = UEvoUIStyle::Get().Portrait;
	BuildStage();

	// The animal takes its place on the stage.
	const FVector ToCamera = FRotator(Look.Height, 90.f - Look.Turn, 0.f).Vector();
	const FRotationMatrix View((-ToCamera).Rotation());
	const FVector Right = View.GetUnitAxis(EAxis::Y), Up = View.GetUnitAxis(EAxis::Z);
	FBox2D Head(ForceInit), Whole(ForceInit);
	FBox Body(ForceInit);
	for (int32 I = 0; I < Still.Meshes.Num(); ++I)
	{
		const UEvoCreatureRendererComponent::FStill::FMesh& From = Still.Meshes[I];
		const UInstancedStaticMeshComponent* Like = From.Like.Get();
		if (!StageMeshes.IsValidIndex(I))
		{
			auto* Added = NewObject<UInstancedStaticMeshComponent>(GetTransientPackage(), NAME_None, RF_Transient);
			Added->SetMobility(EComponentMobility::Movable);
			Added->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Added->SetCastShadow(false);
			Stage->AddComponent(Added, FTransform::Identity);
			StageMeshes.Add(Added);
		}
		UInstancedStaticMeshComponent* Mesh = StageMeshes[I];
		const int32 Floats = Like->NumCustomDataFloats;
		Mesh->ClearInstances();
		Mesh->SetStaticMesh(Like->GetStaticMesh());
		// Seen from close: full detail, whatever the size of the picture.
		Mesh->SetForcedLodModel(1);
		for (int32 Slot = 0; Slot < Like->GetNumMaterials(); ++Slot) { Mesh->SetMaterial(Slot, Like->GetMaterial(Slot)); }
		Mesh->SetNumCustomDataFloats(Floats);
		TArray<FTransform> Places;
		for (const FInstancedStaticMeshInstanceData& Instance : From.Instances) { Places.Add(FTransform(Instance.Transform)); }
		Mesh->AddInstances(Places, false, false, false);
		for (int32 Instance = 0; Floats > 0 && Instance < Places.Num(); ++Instance)
		{
			Mesh->SetCustomData(Instance, MakeArrayView(From.Data.GetData() + Instance * Floats, Floats), false);
		}
		Mesh->MarkRenderStateDirty();
		Mesh->SetVisibility(true);
		if ((From.bHead || Kind) && Like->GetStaticMesh())
		{
			const FBox Bounds = Like->GetStaticMesh()->GetBoundingBox();
			for (const FTransform& Place : Places)
			{
				for (int32 Corner = 0; Corner < 8; ++Corner)
				{
					const FVector P = Place.TransformPosition(FVector(Corner & 1 ? Bounds.Max.X : Bounds.Min.X, Corner & 2 ? Bounds.Max.Y : Bounds.Min.Y, Corner & 4 ? Bounds.Max.Z : Bounds.Min.Z)) - Still.Head;
					if (From.bHead) { Head += FVector2D(P | Right, P | Up); }
					Whole += FVector2D(P | Right, P | Up);
					Body += P;
				}
			}
		}
	}
	for (int32 I = Still.Meshes.Num(); I < StageMeshes.Num(); ++I) { StageMeshes[I]->SetVisibility(false); }

	// Head and what it carries fill their share of the disc; the neck comes in from the side it looks away from.
	const FVector2D Middle = Head.bIsValid ? Head.GetCenter() : FVector2D::ZeroVector;
	const double Half = Head.bIsValid ? Head.GetExtent().GetMax() : Still.HeadExtent.GetMax();
	double Radius = FMath::Max(Half / FMath::Max(Look.HeadShare, 0.1f), 1.);
	FVector Aim = Still.Head + Right * (Middle.X - Look.HeadPlace.X * Radius) + Up * (Middle.Y - Look.HeadPlace.Y * Radius);
	if (Kind && Whole.bIsValid)
	{
		// The whole body in the middle of a wide picture (the field of view of the camera is that of the width).
		const double Shape = double(Look.FigureResolution.X) / FMath::Max(Look.FigureResolution.Y, 1);
		const FVector Centre = Body.GetCenter();
		Radius = FMath::Max(FMath::Max(Whole.GetExtent().X, Whole.GetExtent().Y * Shape) / FMath::Max(Look.FigureShare, 0.3f), 1.);
		Aim = Still.Head + Centre + Right * (Whole.GetCenter().X - (Centre | Right)) + Up * (Whole.GetCenter().Y - (Centre | Up));
	}
	Camera->SetWorldLocationAndRotation(Aim + ToCamera * (Radius / FMath::Tan(FMath::DegreesToRadians(Look.Fov * 0.5f))), View.Rotator());

	if (!Portrait.Texture.IsValid())
	{
		if (FreeTextures[Kind].IsEmpty() && Made[Kind] >= (Kind ? Look.MaxFigures : Look.MaxPortraits)) { FreeOldest(Kind); }
		while (!FreeTextures[Kind].IsEmpty() && !Portrait.Texture.IsValid()) { Portrait.Texture = FreeTextures[Kind].Pop(); }
		if (!Portrait.Texture.IsValid())
		{
			auto* Texture = NewObject<UTextureRenderTarget2D>(this, NAME_None, RF_Transient);
			Texture->RenderTargetFormat = RTF_RGBA16f;
			Texture->ClearColor = FLinearColor(0.f, 0.f, 0.f, 1.f);
			// Shown several times smaller than taken: averaged levels stand for anti-aliasing.
			Texture->bAutoGenerateMips = true;
			Texture->MipsSamplerFilter = TF_Trilinear;
			Texture->Filter = TF_Trilinear;
			Texture->InitAutoFormat(Kind ? Look.FigureResolution.X : Look.Resolution, Kind ? Look.FigureResolution.Y : Look.Resolution);
			Texture->UpdateResourceImmediate(true);
			Textures.Add(Texture);
			++Made[Kind];
			Portrait.Texture = Texture;
		}
	}
	Camera->TextureTarget = Portrait.Texture.Get();
	Camera->CaptureScene();
	Portrait.bTaken = true;
	const double Taken = FPlatformTime::Seconds();
	Portrait.Again = Portrait.Again == 0. ? Taken + 0.7 : Taken - StageTime < 4. ? Taken + 3. : -1.;
	if (Species) { ReadLooks(*Species, Portrait.Looks); }
	++PicturesTaken;
	LastPictureMs = float((FPlatformTime::Seconds() - Start) * 1000.);
	return true;
}

#if !UE_BUILD_SHIPPING
static FAutoConsoleCommandWithWorldAndArgs GEvoPortraitsCommand(TEXT("evo.Portraits"), TEXT("evo.Portraits [clear]: pictures of the animals taken for the interface, and what the last one cost; clear takes them all again"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		UEvoPortraitSubsystem* Portraits = World ? World->GetSubsystem<UEvoPortraitSubsystem>() : nullptr;
		if (!Portraits) { return; }
		if (Args.Contains(TEXT("clear"))) { Portraits->Clear(); }
		UE_LOG(LogEvolution, Display, TEXT("evo.Portraits: %d kept, %d taken, the last one in %.2f ms of the game thread"), Portraits->GetNumPortraits(), Portraits->GetPicturesTaken(), Portraits->GetLastPictureMs());
	}));
#endif
