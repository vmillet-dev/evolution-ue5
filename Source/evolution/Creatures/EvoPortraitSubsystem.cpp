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
#include "Serialization/MemoryWriter.h"
#include "Serialization/ObjectAndNameAsStringProxyArchive.h"

UEvoPortraitSubsystem::UEvoPortraitSubsystem() = default;
UEvoPortraitSubsystem::~UEvoPortraitSubsystem() = default;

UEvoPortraitSubsystem* UEvoPortraitSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	return World ? World->GetSubsystem<UEvoPortraitSubsystem>() : nullptr;
}

void UEvoPortraitSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	// Other colours for the species: every picture is taken again.
	UEvoOptions::Get().OnChanged.AddWeakLambda(this, [this]() { if (Seen != UEvoOptions::Values().Palette) { Seen = UEvoOptions::Values().Palette; Clear(); } });
	Seen = UEvoOptions::Values().Palette;
	Super::OnWorldBeginPlay(InWorld);
	// Another planet: the same numbers name other species.
	if (auto* Simulation = InWorld.GetSubsystem<UEvoSimulationSubsystem>()) { Simulation->OnSimulationStarted.AddUniqueDynamic(this, &ThisClass::HandleNewWorld); }
}

void UEvoPortraitSubsystem::Deinitialize()
{
	for (const TUniquePtr<FShoot>& Shoot : Shoots) { Shoot->Work.Wait(); }
	Shoots.Reset();
	Portraits.Reset();
	StageMeshes.Reset();
	Camera = nullptr;
	Stage.Reset();
	Super::Deinitialize();
}

void UEvoPortraitSubsystem::Clear() { Drop(false); }

// The same numbers name other species, but a body is a body: the forms stay (a planet being made changes many times a second behind its first inhabitants).
void UEvoPortraitSubsystem::HandleNewWorld() { Drop(true); }

void UEvoPortraitSubsystem::Drop(bool bKeepForms)
{
	auto Stays = [bKeepForms](int64 Key) { return bKeepForms && Key % KindKeys >= FormKeys; };
	// A picture on its way is of the world before.
	for (const TUniquePtr<FShoot>& Shoot : Shoots) { if (Shoot->Key != INDEX_NONE && !Stays(Shoot->Key)) { Shoot->Key = INDEX_NONE; } }
	for (auto It = Portraits.CreateIterator(); It; ++It)
	{
		if (Stays(It->Key)) { continue; }
		if (It->Value.Texture.IsValid()) { FreeTextures[KindOf(It->Key)].Add(It->Value.Texture); }
		It.RemoveCurrent();
	}
}

const AEvoPlanet* UEvoPortraitSubsystem::GetPlanet() const
{
	if (!CachedPlanet.IsValid())
	{
		for (TActorIterator<AEvoPlanet> It(GetWorld()); It; ++It) { CachedPlanet = *It; break; }
	}
	return CachedPlanet.Get();
}

uint32 FEvoForm::GetKey() const
{
	TArray<uint8> Bytes;
	FMemoryWriter Writer(Bytes);
	FObjectAndNameAsStringProxyArchive Archive(Writer, false);
	int32 Kind = Archetype;
	Archive << Kind;
	FEvoGenome::StaticStruct()->SerializeItem(Archive, const_cast<FEvoGenome*>(&Genome), nullptr);
	return FCrc::MemCrc32(Bytes.GetData(), Bytes.Num());
}

UTexture* UEvoPortraitSubsystem::GetSpeciesPortrait(int32 SpeciesId) { return GetPicture(EEvoPicture::Head, SpeciesId); }
UTexture* UEvoPortraitSubsystem::GetCreaturePortrait(int32 CreatureId) { return GetPicture(EEvoPicture::Head, INDEX_NONE, CreatureId); }
UTexture* UEvoPortraitSubsystem::GetSpeciesFigure(int32 SpeciesId) { return GetPicture(EEvoPicture::Figure, SpeciesId); }
UTexture* UEvoPortraitSubsystem::GetCreatureFigure(int32 CreatureId) { return GetPicture(EEvoPicture::Figure, INDEX_NONE, CreatureId); }

UTexture* UEvoPortraitSubsystem::GetPicture(EEvoPicture Picture, int32 SpeciesId, int32 CreatureId)
{
	if (SpeciesId == INDEX_NONE && CreatureId == INDEX_NONE) { return nullptr; }
	return Give(Ask(int64(Picture) * KindKeys + (CreatureId != INDEX_NONE ? CreatureKeys + CreatureId : SpeciesId)));
}

UTexture* UEvoPortraitSubsystem::GetFormPicture(EEvoPicture Picture, const FEvoForm& Form, float Scale)
{
	// The same body at another scale is another picture.
	const uint32 Key = HashCombineFast(Form.GetKey(), GetTypeHash(FMath::RoundToInt(Scale * 10.f)));
	FPortrait& Portrait = Ask(int64(Picture) * KindKeys + FormKeys + Key);
	if (!Portrait.Form) { Portrait.Form = MakeShared<FEvoForm>(Form); Portrait.Scale = Scale; }
	return Give(Portrait);
}

UTexture* UEvoPortraitSubsystem::Give(const FPortrait& Portrait) { return Portrait.bTaken ? Portrait.Texture.Get() : nullptr; }

UEvoPortraitSubsystem::FPortrait& UEvoPortraitSubsystem::Ask(int64 Key)
{
	const double Now = FPlatformTime::Seconds();
	FPortrait* Portrait = Portraits.Find(Key);
	if (!Portrait)
	{
		Portrait = &Portraits.Add(Key);
		Portrait->FirstAsked = Now;
	}
	Portrait->LastAsked = Now;
	return *Portrait;
}

bool UEvoPortraitSubsystem::FindStand(const UTexture* Picture, FEvoPictureStand& Out) const
{
	for (const TPair<int64, FPortrait>& Item : Portraits)
	{
		if (Picture && Item.Value.Texture.Get() == Picture) { Out = Item.Value.Stand; return KindOf(Item.Key) != int32(EEvoPicture::Head); }
	}
	return false;
}

FIntPoint UEvoPortraitSubsystem::GetSize(int32 Kind) const
{
	const FEvoPortraitLook& Look = UEvoUIStyle::Get().Portrait;
	switch (EEvoPicture(Kind))
	{
	case EEvoPicture::Figure: return Look.FigureResolution;
	case EEvoPicture::Large: return Look.LargeResolution;
	case EEvoPicture::Form: return Look.FormResolution;
	case EEvoPicture::Case: return Look.CaseResolution;
	default: return FIntPoint(Look.Resolution, Look.Resolution);
	}
}

int32 UEvoPortraitSubsystem::GetMost(int32 Kind) const
{
	const FEvoPortraitLook& Look = UEvoUIStyle::Get().Portrait;
	const int32 Most[Kinds] = { Look.MaxPortraits, Look.MaxFigures, Look.MaxLarge, Look.MaxForms, Look.MaxCases };
	return Most[Kind];
}

float UEvoPortraitSubsystem::GetMemoryMb() const
{
	float Out = 0.f;
	// Four halves a pixel, and a third more for the smaller levels.
	for (int32 Kind = 0; Kind < Kinds; ++Kind) { Out += Made[Kind] * float(GetSize(Kind).X) * GetSize(Kind).Y * 8.f * 4.f / 3.f / (1024.f * 1024.f); }
	return Out;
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

bool UEvoPortraitSubsystem::MakeForm(int32 SpeciesId, FEvoForm& Out) const
{
	const UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(this);
	const FEvoSpecies* Species = Simulation ? Simulation->FindSpecies(SpeciesId) : nullptr;
	if (!Species) { return false; }
	const FEvoCreature* Model = ChooseModel(*Species);
	Out = FEvoForm(Species->Archetype, Model ? Model->Genome : Species->TypeSpecimen.Genome);
	return true;
}

bool UEvoPortraitSubsystem::MakeFormStill(const FEvoForm& Form, float Step, UEvoCreatureRendererComponent::FStill& Out) const
{
	const UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(this);
	const AEvoPlanet* Planet = GetPlanet();
	if (!Simulation || !Simulation->HasWorld() || !Planet || !Planet->GetCreatureRenderer()) { return false; }
	const FEvoPhenotype Phenotype = Simulation->ComputePhenotype(Form.Genome, Form.Archetype);
	const float Regulation = Simulation->EvaluateThermalAt(Phenotype, 20.f).Regulation;
	return Planet->GetCreatureRenderer()->MakeStill(Form.Archetype, Form.Genome, Phenotype.Body, Regulation, Step, Out);
}

// ------------------------------------------------------------------------------------------------
// Framing

/** What a body takes on the picture: its pieces seen by the photographer, X to the right, Y up, Z towards the camera, in world units from the point between its soles. */
struct FEvoStillFrame
{
	struct FPiece
	{
		FVector At;
		FVector2D Half;
		bool bHead;
	};
	TArray<FPiece> Pieces;
	/** Seen from far away. */
	FBox2D Head = FBox2D(ForceInit), Whole = FBox2D(ForceInit);
	double Near = 0., Far = 0.;
	/** The floor under it: at its soles, or lower when the body rests on its belly and lets limbs that carry nothing hang below. */
	FVector2D Sole = FVector2D::ZeroVector;

	FEvoStillFrame(const UEvoCreatureRendererComponent::FStill& Still, const FRotationMatrix& View)
	{
		const FVector Right = View.GetUnitAxis(EAxis::Y), Up = View.GetUnitAxis(EAxis::Z), Back = -View.GetUnitAxis(EAxis::X);
		auto Add = [&](const FVector& Centre, const FVector2D& Half, bool bHead) { Pieces.Add({ FVector(Centre | Right, Centre | Up, Centre | Back), Half, bHead }); };
		// Pieces are round: the ellipsoid in their box, not its corners.
		auto Reach = [](const FQuat& Rotation, const FVector& Radius, const FVector& Axis) { return (Rotation.UnrotateVector(Axis) * Radius).Size(); };
		for (const UEvoCreatureRendererComponent::FStill::FMesh& From : Still.Meshes)
		{
			const UStaticMesh* Mesh = From.Like.IsValid() ? From.Like->GetStaticMesh().Get() : nullptr;
			if (!Mesh) { continue; }
			const FBox Bounds = Mesh->GetBoundingBox();
			for (const FInstancedStaticMeshInstanceData& Instance : From.Instances)
			{
				const FTransform Place(Instance.Transform);
				const FVector Radius = Place.GetScale3D().GetAbs() * Bounds.GetExtent();
				Add(Place.TransformPosition(Bounds.GetCenter()), FVector2D(Reach(Place.GetRotation(), Radius, Right), Reach(Place.GetRotation(), Radius, Up)), From.bHead);
			}
		}
		for (const FEvoSpineRing& R : Still.Shape.Spine)
		{
			const FVector Side(R.Side), Over(R.Up);
			Add(FVector(R.Centre), FVector2D(FVector2D((Side | Right) * R.RadiusSide, (Over | Right) * R.RadiusUp).Size(), FVector2D((Side | Up) * R.RadiusSide, (Over | Up) * R.RadiusUp).Size()), false);
		}
		for (const FEvoStillMass& M : Still.Shape.Masses) { Add(FVector(M.Centre), FVector2D(Reach(FQuat(M.Rotation), FVector(M.Radius), Right), Reach(FQuat(M.Rotation), FVector(M.Radius), Up)), false); }
		for (const FEvoStillLimb& L : Still.Shape.Limbs) { Add(FVector(L.A), FVector2D(L.RadiusA), false); Add(FVector(L.B), FVector2D(L.RadiusB), false); }
		Near = -UE_BIG_NUMBER;
		Far = UE_BIG_NUMBER;
		for (const FPiece& P : Pieces)
		{
			const FBox2D Box(FVector2D(P.At) - P.Half, FVector2D(P.At) + P.Half);
			Whole += Box;
			if (P.bHead) { Head += Box; }
			Near = FMath::Max(Near, P.At.Z);
			Far = FMath::Min(Far, P.At.Z);
		}
		double Low = 0.;
		for (const FPiece& P : Pieces) { Low = FMath::Min(Low, P.At.Y * Up.Z + P.At.Z * Back.Z - P.Half.Y); }
		if (Whole.bIsValid && Low < -0.07 * Whole.GetSize().Y) { Sole = FVector2D(Low * Up.Z, Low * Back.Z); }
	}

	/** Depth the camera aims at: the middle of the body. */
	double GetDepth() const { return Pieces.IsEmpty() ? 0. : 0.5 * (Near + Far); }

	/** Seen by the lens of a camera that aims at Middle, Distance away: what is nearer looks larger. */
	FBox2D See(const FVector2D& Middle, double Distance) const
	{
		FBox2D Out(ForceInit);
		for (const FPiece& P : Pieces)
		{
			const double Larger = Distance / FMath::Max(Distance - (P.At.Z - GetDepth()), 0.2 * Distance);
			const FVector2D At = Middle + (FVector2D(P.At) - Middle) * Larger;
			Out += FBox2D(At - P.Half * Larger, At + P.Half * Larger);
		}
		return Out;
	}

	/** Half width of the picture and its middle. Fixed > 0: that half width whatever the body. On the floor, the soles stand at the same height in every picture. */
	void Fit(const FEvoPortraitLook& Look, double Shape, bool bFloor, double Fixed, double& Radius, FVector2D& Middle) const
	{
		Radius = FMath::Max(Fixed, 1.);
		Middle = Whole.bIsValid ? Whole.GetCenter() : FVector2D::ZeroVector;
		if (!Whole.bIsValid) { return; }
		const double Share = FMath::Max(Look.FigureShare, 0.3f), Floor = FMath::Clamp(Look.Floor, 0.01f, 0.4f), Lens = 1. / FMath::Tan(FMath::DegreesToRadians(Look.Fov * 0.5f));
		if (Fixed <= 0.) { Radius = FMath::Max(Whole.GetExtent().X, Whole.GetExtent().Y * Shape) / Share; }
		for (int32 Pass = 0; Pass < 8; ++Pass)
		{
			const FBox2D Seen = See(Middle, Radius * Lens);
			// The point between the soles, at its own depth.
			const double Ground = Middle.Y - (Middle.Y - Sole.X) * (Radius * Lens) / FMath::Max(Radius * Lens + GetDepth() - Sole.Y, 1.);
			if (Fixed <= 0.)
			{
				Radius = bFloor ? FMath::Max3(Seen.GetExtent().X / Share, (Seen.Max.Y - Ground) * Shape / (2. * (1. - Floor) * Share), FMath::Max((Ground - Seen.Min.Y) * Shape / (2. * Floor * Share), 1.))
					: FMath::Max3(Seen.GetExtent().X / Share, Seen.GetExtent().Y * Shape / Share, 1.);
			}
			Middle.X += Seen.GetCenter().X - Middle.X;
			Middle.Y += bFloor ? Ground + (0.5 - Floor) * 2. * Radius / Shape - Middle.Y : Seen.GetCenter().Y - Middle.Y;
		}
	}
};

float UEvoPortraitSubsystem::MeasureForm(const FEvoForm& Form) const
{
	const FEvoPortraitLook& Look = UEvoUIStyle::Get().Portrait;
	UEvoCreatureRendererComponent::FStill Still;
	if (!MakeFormStill(Form, Look.Step, Still)) { return 0.f; }
	const FEvoStillFrame Frame(Still, FRotationMatrix((-FRotator(Look.Height, 90.f - Look.Turn, 0.f).Vector()).Rotation()));
	double Radius = 0.;
	FVector2D Middle;
	Frame.Fit(Look, double(Look.FormResolution.X) / FMath::Max(Look.FormResolution.Y, 1), true, 0., Radius, Middle);
	return float(Radius);
}

// ------------------------------------------------------------------------------------------------
// One picture at a time

void UEvoPortraitSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	const UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(this);
	LetGo();
	if (Portraits.IsEmpty() || !FApp::CanEverRender() || !Simulation || !Simulation->HasWorld() || !GetPlanet() || !GetPlanet()->GetCreatureRenderer()) { return; }
	const FEvoPortraitLook& Look = UEvoUIStyle::Get().Portrait;
	const double Now = FPlatformTime::Seconds();
	const int32 Ready = Shoots.IndexOfByPredicate([](const TUniquePtr<FShoot>& Shoot) { return Shoot->Work.IsCompleted(); });
	if (Ready != INDEX_NONE)
	{
		const TUniquePtr<FShoot> Done = MoveTemp(Shoots[Ready]);
		Shoots.RemoveAt(Ready);
		// Its world is gone: whoever still asks for this picture gets it from the new one.
		if (FPortrait* Portrait = Done->Still.IsLive() ? Portraits.Find(Done->Key) : nullptr) { Finish(*Done, *Portrait); }
		return;
	}
	if (Shoots.Num() >= MaxShoots) { return; }
	auto IsOnItsWay = [this](int64 Key) { return Shoots.ContainsByPredicate([Key](const TUniquePtr<FShoot>& Shoot) { return Shoot->Key == Key; }); };
	// What the screen no longer shows waits.
	auto Wanted = [Now](const FPortrait& P) { return Now - P.LastAsked < 2.; };
	int64 Next = INDEX_NONE;
	double Oldest = Now + 1.;
	for (const TPair<int64, FPortrait>& Item : Portraits)
	{
		if (!Item.Value.bTaken && Wanted(Item.Value) && Item.Value.FirstAsked < Oldest && !IsOnItsWay(Item.Key)) { Next = Item.Key; Oldest = Item.Value.FirstAsked; }
	}
	for (const TPair<int64, FPortrait>& Item : Portraits)
	{
		if (Next == INDEX_NONE && Item.Value.Again > 0. && Now > Item.Value.Again && Wanted(Item.Value) && !IsOnItsWay(Item.Key)) { Next = Item.Key; }
	}
	if (Next == INDEX_NONE)
	{
		// Everyone has a picture: one species a frame is looked at again, each every few seconds.
		for (const TPair<int64, FPortrait>& Item : Portraits)
		{
			if (SubjectOf(Item.Key) < CreatureKeys && Wanted(Item.Value) && !IsOnItsWay(Item.Key) && Now - Item.Value.LastChecked > Look.CheckInterval && Item.Value.LastChecked < Oldest) { Next = Item.Key; Oldest = Item.Value.LastChecked; }
		}
		if (Next == INDEX_NONE) { return; }
		FPortrait& Portrait = Portraits[Next];
		Portrait.LastChecked = Now;
		const FEvoSpecies* Species = Simulation->FindSpecies(int32(SubjectOf(Next)));
		TArray<float> Looks;
		if (Species && !Species->bExtinct) { ReadLooks(*Species, Looks); }
		// Photographed before its averages were measured (released during a pause): changed as soon as they are.
		float Drift = !Looks.IsEmpty() && Looks.Num() != Portrait.Looks.Num() ? 1.f : 0.f;
		for (int32 I = 0; I < Looks.Num() && Looks.Num() == Portrait.Looks.Num(); ++I) { Drift = FMath::Max(Drift, FMath::Abs(Looks[I] - Portrait.Looks[I])); }
		if (Drift < Look.RetakeDrift) { return; }
	}
	FPortrait& Portrait = Portraits[Next];
	Portrait.LastChecked = Now;
	if (!Begin(Next, Portrait))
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

void UEvoPortraitSubsystem::LetGo()
{
	const double Now = FPlatformTime::Seconds();
	if (Now - LastLetGo < 1.) { return; }
	LastLetGo = Now;
	const float Keep = UEvoUIStyle::Get().Portrait.KeepSeconds;
	for (auto It = Portraits.CreateIterator(); It; ++It)
	{
		const int32 Kind = KindOf(It->Key);
		if (Kind < int32(EEvoPicture::Large) || Now - It->Value.LastAsked < Keep) { continue; }
		if (It->Value.Texture.IsValid()) { FreeTextures[Kind].Add(It->Value.Texture); }
		It.RemoveCurrent();
	}
	for (int32 Kind = int32(EEvoPicture::Large); Kind < Kinds; ++Kind)
	{
		for (const TWeakObjectPtr<UTextureRenderTarget2D>& Free : FreeTextures[Kind])
		{
			if (!Free.IsValid()) { continue; }
			Free->ReleaseResource();
			Textures.Remove(Free.Get());
			--Made[Kind];
		}
		FreeTextures[Kind].Reset();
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

bool UEvoPortraitSubsystem::Begin(int64 Key, FPortrait& Portrait)
{
	const double Start = FPlatformTime::Seconds();
	const UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(this);
	const FEvoPortraitLook& Look = UEvoUIStyle::Get().Portrait;
	const int32 Kind = KindOf(Key);
	const int64 Subject = SubjectOf(Key);
	const float Step = Kind >= int32(EEvoPicture::Large) ? Look.Step : 0.f;
	const bool bOne = Subject >= CreatureKeys;
	const FEvoSpecies* Species = bOne ? nullptr : Simulation->FindSpecies(int32(Subject));
	const FEvoCreature* Model = Portrait.Form ? nullptr : !bOne ? (Species ? ChooseModel(*Species) : nullptr) : Simulation->FindCreature(int32(Subject - CreatureKeys));
	TUniquePtr<FShoot> Next = MakeUnique<FShoot>();
	Next->Key = Key;
	if (Model)
	{
		const float Regulation = Simulation->EvaluateThermal(Model->Phenotype, Model->Cell, Model->Layer).Regulation;
		if (!GetPlanet()->GetCreatureRenderer()->MakeStill(Model->Archetype, Model->Genome, Model->Phenotype.Body, Regulation, Step, Next->Still)) { return false; }
	}
	// Nobody left: the first of the species, kept by its records. Or a body asked for by itself.
	else if (Portrait.Form ? !MakeFormStill(*Portrait.Form, Step, Next->Still) : !Species || !MakeFormStill(FEvoForm(Species->Archetype, Species->TypeSpecimen.Genome), Step, Next->Still)) { return false; }
	if (Species) { ReadLooks(*Species, Next->Looks); }
	if (Next->Still.SkinLike.IsValid())
	{
		// Away from the game thread: a few milliseconds of the other cores, none of the frame.
		Next->Work = UE::Tasks::Launch(TEXT("EvoStillSkin"), [Skin = Next->Skin, Shape = Next->Still.Shape, Detail = Kind == int32(EEvoPicture::Head) ? Look.HeadDetail : Look.BodyDetail]()
		{
			const double SkinStart = FPlatformTime::Seconds();
			EvoStillBody::BuildSkin(Shape, Detail, *Skin);
			Skin->Milliseconds = float((FPlatformTime::Seconds() - SkinStart) * 1000.);
		}, UE::Tasks::ETaskPriority::BackgroundNormal);
	}
	Next->GameMs = float((FPlatformTime::Seconds() - Start) * 1000.);
	Shoots.Add(MoveTemp(Next));
	return true;
}

void UEvoPortraitSubsystem::Finish(const FShoot& Done, FPortrait& Portrait)
{
	const double Start = FPlatformTime::Seconds();
	const FEvoPortraitLook& Look = UEvoUIStyle::Get().Portrait;
	const int32 Kind = KindOf(Done.Key);
	const bool bWhole = Kind != int32(EEvoPicture::Head), bFloor = Kind >= int32(EEvoPicture::Large);
	const UEvoCreatureRendererComponent::FStill& Still = Done.Still;
	BuildStage();

	// The animal takes its place on the stage.
	auto Place = [this](int32 Index, UStaticMesh* Shape, const UInstancedStaticMeshComponent* Like, const TArray<FTransform>& Places, TConstArrayView<float> Data)
	{
		while (!StageMeshes.IsValidIndex(Index))
		{
			auto* Added = NewObject<UInstancedStaticMeshComponent>(GetTransientPackage(), NAME_None, RF_Transient);
			Added->SetMobility(EComponentMobility::Movable);
			Added->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Added->SetCastShadow(false);
			Stage->AddComponent(Added, FTransform::Identity);
			StageMeshes.Add(Added);
		}
		UInstancedStaticMeshComponent* Mesh = StageMeshes[Index];
		const int32 Floats = Like->NumCustomDataFloats;
		Mesh->ClearInstances();
		Mesh->SetStaticMesh(Shape);
		// Seen from close: full detail, whatever the size of the picture.
		Mesh->SetForcedLodModel(1);
		for (int32 Slot = 0; Slot < Like->GetNumMaterials(); ++Slot) { Mesh->SetMaterial(Slot, Like->GetMaterial(Slot)); }
		Mesh->SetNumCustomDataFloats(Floats);
		Mesh->AddInstances(Places, false, false, false);
		for (int32 Instance = 0; Floats > 0 && Instance < Places.Num(); ++Instance)
		{
			Mesh->SetCustomData(Instance, Data.Slice(Instance * Floats, Floats), false);
		}
		Mesh->MarkRenderStateDirty();
		Mesh->SetVisibility(true);
	};
	int32 Used = 0;
	for (const UEvoCreatureRendererComponent::FStill::FMesh& From : Still.Meshes)
	{
		const UInstancedStaticMeshComponent* Like = From.Like.Get();
		TArray<FTransform> Places;
		for (const FInstancedStaticMeshInstanceData& Instance : From.Instances) { Places.Add(FTransform(Instance.Transform)); }
		const TObjectPtr<UStaticMesh>* Fine = Look.FineMeshes.Find(Like->GetStaticMesh());
		Place(Used++, Fine && *Fine ? Fine->Get() : Like->GetStaticMesh().Get(), Like, Places, From.Data);
	}
	if (const UInstancedStaticMeshComponent* Like = Still.SkinLike.Get())
	{
		if (UStaticMesh* Skin = EvoStillBody::MakeMesh(*Done.Skin, Like->GetMaterial(0), GetTransientPackage()))
		{
			TArray<float> Data = { Still.SkinColour.R, Still.SkinColour.G, Still.SkinColour.B, 1.f };
			Data.SetNumZeroed(Like->NumCustomDataFloats);
			Place(Used++, Skin, Like, { FTransform::Identity }, Data);
		}
	}
	for (int32 I = Used; I < StageMeshes.Num(); ++I) { StageMeshes[I]->SetVisibility(false); }

	const FVector ToCamera = FRotator(Look.Height, 90.f - Look.Turn, 0.f).Vector();
	const FRotationMatrix View((-ToCamera).Rotation());
	const FVector Right = View.GetUnitAxis(EAxis::Y), Up = View.GetUnitAxis(EAxis::Z);
	const FEvoStillFrame Frame(Still, View);
	const FIntPoint Size = GetSize(Kind);
	const double Shape = double(Size.X) / FMath::Max(Size.Y, 1);
	// Half of the width of the picture, and the point in its middle.
	double Radius = 1., Depth = Frame.GetDepth();
	FVector2D Middle = FVector2D::ZeroVector;
	if (bWhole)
	{
		Frame.Fit(Look, Shape, bFloor, bFloor ? Portrait.Scale : 0., Radius, Middle);
		Portrait.Stand.Sole = FVector2f(float(0.5 - 0.5 * Middle.X / Radius), 1.f - Look.Floor);
		Portrait.Stand.HalfWidth = float(0.5 * Frame.Whole.GetExtent().X / Radius);
	}
	else
	{
		// Head and what it carries fill their share of the disc; the neck comes in from the side it looks away from.
		const double Half = Frame.Head.bIsValid ? Frame.Head.GetExtent().GetMax() : Still.HeadExtent.GetMax();
		Radius = FMath::Max(Half / FMath::Max(Look.HeadShare, 0.1f), 1.);
		Middle = (Frame.Head.bIsValid ? Frame.Head.GetCenter() : FVector2D(Still.Head | Right, Still.Head | Up)) - Look.HeadPlace * Radius;
		Depth = Still.Head | ToCamera;
	}
	Camera->SetWorldLocationAndRotation(Right * Middle.X + Up * Middle.Y + ToCamera * (Depth + Radius / FMath::Tan(FMath::DegreesToRadians(Look.Fov * 0.5f))), View.Rotator());

	if (!Portrait.Texture.IsValid())
	{
		if (FreeTextures[Kind].IsEmpty() && Made[Kind] >= GetMost(Kind)) { FreeOldest(Kind); }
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
			Texture->InitAutoFormat(Size.X, Size.Y);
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
	UE_LOG(LogEvolution, Verbose, TEXT("Picture %d of %s%lld (%s)"), Kind, SubjectOf(Done.Key) >= FormKeys ? TEXT("a form ") : SubjectOf(Done.Key) >= CreatureKeys ? TEXT("animal ") : TEXT("species "),
		SubjectOf(Done.Key) % CreatureKeys, Portrait.Again == 0. ? TEXT("new") : Portrait.Again > 0. ? TEXT("once more") : TEXT("changed"));
	Portrait.Again = Portrait.Again == 0. ? Taken + 0.7 : Taken - StageTime < 4. ? Taken + 3. : -1.;
	Portrait.Looks = Done.Looks;
	++PicturesTaken;
	LastPictureMs = FMath::Max(float((FPlatformTime::Seconds() - Start) * 1000.), Done.GameMs);
	LongestMs[Kind] = FMath::Max(LongestMs[Kind], LastPictureMs);
	SkinMs[Kind] += Done.Skin->Milliseconds;
	++Skins[Kind];
}

#if !UE_BUILD_SHIPPING
static FAutoConsoleCommandWithWorldAndArgs GEvoPortraitsCommand(TEXT("evo.Portraits"), TEXT("evo.Portraits [clear]: pictures of the animals taken for the interface, and what the last one cost; clear takes them all again"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		UEvoPortraitSubsystem* Portraits = World ? World->GetSubsystem<UEvoPortraitSubsystem>() : nullptr;
		if (!Portraits) { return; }
		if (Args.Contains(TEXT("clear"))) { Portraits->Clear(); }
		UE_LOG(LogEvolution, Display, TEXT("evo.Portraits: %d kept in %.0f MB, %d taken, the last one in %.2f ms of the game thread; longest: head %.2f, figure %.2f, large %.2f, form %.2f"), Portraits->GetNumPortraits(), Portraits->GetMemoryMb(),
			Portraits->GetPicturesTaken(), Portraits->GetLastPictureMs(), Portraits->GetLongestPictureMs(EEvoPicture::Head), Portraits->GetLongestPictureMs(EEvoPicture::Figure), Portraits->GetLongestPictureMs(EEvoPicture::Large), Portraits->GetLongestPictureMs(EEvoPicture::Form));
		UE_LOG(LogEvolution, Display, TEXT("evo.Portraits: skins made by the other threads, mean: head %.1f ms, figure %.1f, large %.1f, form %.1f"), Portraits->GetMeanSkinMs(EEvoPicture::Head), Portraits->GetMeanSkinMs(EEvoPicture::Figure),
			Portraits->GetMeanSkinMs(EEvoPicture::Large), Portraits->GetMeanSkinMs(EEvoPicture::Form));
	}));
#endif
