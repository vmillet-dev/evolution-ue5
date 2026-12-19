// Evolution — instanced creature rendering.

#include "Creatures/EvoCreatureRendererComponent.h"
#include "Planet/EvoPlanet.h"
#include "Planet/EvoHexGrid.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Components/InstancedStaticMeshComponent.h"

namespace EvoCreaturePrivate
{
	static float Hash01(uint32 X)
	{
		X ^= X >> 16; X *= 0x7feb352dU; X ^= X >> 15; X *= 0x846ca68bU; X ^= X >> 16;
		return float(X & 0xFFFFFF) / float(0xFFFFFF);
	}

	static const FTransform HiddenTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector);

	static void AddColor(TArray<float>& Data, const FLinearColor& Color, float Extra)
	{
		Data.Add(Color.R);
		Data.Add(Color.G);
		Data.Add(Color.B);
		Data.Add(Extra);
	}

	static void MakeTangentBasis(const FVector& Up, FVector& OutT1, FVector& OutT2)
	{
		const FVector Ref = FMath::Abs(Up.Z) < 0.99 ? FVector::UpVector : FVector::ForwardVector;
		OutT1 = FVector::CrossProduct(Ref, Up).GetSafeNormal();
		OutT2 = FVector::CrossProduct(Up, OutT1);
	}
}

UEvoCreatureRendererComponent::UEvoCreatureRendererComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
}

void UEvoCreatureRendererComponent::SetPartMeshes(const FEvoCreaturePartMeshes& InParts)
{
	Parts = InParts;
}

AEvoPlanet* UEvoCreatureRendererComponent::GetPlanet() const
{
	return Cast<AEvoPlanet>(GetOwner());
}

FVector UEvoCreatureRendererComponent::CellPosition(int32 Cell, int32 CreatureId, float Spacing) const
{
	const AEvoPlanet* Planet = GetPlanet();
	const FEvoHexGrid& Grid = *Planet->GetGrid();
	const FVector Dir = FVector(Grid.GetCellCenter(Cell));
	const float Radius = Planet->AltitudeToRadius(FMath::Max(Planet->GetAltitudes()[Cell], 0.f));

	FVector T1, T2;
	EvoCreaturePrivate::MakeTangentBasis(Dir, T1, T2);
	const float Angle = EvoCreaturePrivate::Hash01(uint32(CreatureId) * 2654435761u) * 2.f * PI;
	const float Distance = CellScatter * Spacing * (0.25f + 0.75f * EvoCreaturePrivate::Hash01(uint32(CreatureId) * 40503u + 17u));
	const FVector Offset = (T1 * FMath::Cos(Angle) + T2 * FMath::Sin(Angle)) * Distance;
	return (Dir * Radius + Offset).GetSafeNormal() * Radius;
}

void UEvoCreatureRendererComponent::ComputeGroundAndForward(int32 Cell, int32 TargetCell, int32 FacingCell, float Progress, int32 Id, FVector& OutGround, FVector& OutForward, FVector& OutUp) const
{
	const FEvoHexGrid& Grid = *GetPlanet()->GetGrid();
	const FVector P0 = CellPosition(Cell, Id, CachedSpacing);
	FVector Forward;
	if (Grid.IsValidCell(TargetCell))
	{
		const FVector P1 = CellPosition(TargetCell, Id, CachedSpacing);
		const FVector Mid = FMath::Lerp(P0, P1, Progress);
		OutGround = Mid.GetSafeNormal() * FMath::Lerp(P0.Size(), P1.Size(), Progress);
		Forward = P1 - P0;
	}
	else
	{
		OutGround = P0;
		const int32 Facing = Grid.IsValidCell(FacingCell) ? FacingCell : Grid.GetNeighbors(Cell)[0];
		Forward = FVector(Grid.GetCellCenter(Facing)) - FVector(Grid.GetCellCenter(Cell));
	}
	OutUp = OutGround.GetSafeNormal();
	OutForward = (Forward - OutUp * (Forward | OutUp)).GetSafeNormal();
	if (OutForward.IsNearlyZero())
	{
		FVector T2;
		EvoCreaturePrivate::MakeTangentBasis(OutUp, OutForward, T2);
	}
}

bool UEvoCreatureRendererComponent::GetCreatureLocation(int32 CreatureId, FVector& OutLocation) const
{
	const AEvoPlanet* Planet = GetPlanet();
	const UEvoSimulationSubsystem* Simulation = Planet ? Planet->GetSimulation() : nullptr;
	if (!Simulation || !Simulation->HasWorld())
	{
		return false;
	}
	const FEvoCreature* C = Simulation->FindCreature(CreatureId);
	if (!C)
	{
		return false;
	}
	const float Alpha = Simulation->GetInterpolationAlpha();
	const float Progress = C->TargetCell != INDEX_NONE ? FMath::Min(1.f, C->MoveProgress + C->Stats.Speed * Simulation->GetStepDuration() * Alpha) : 0.f;
	FVector Ground, Forward, Up;
	ComputeGroundAndForward(C->Cell, C->TargetCell, C->FacingCell, Progress, C->Id, Ground, Forward, Up);
	OutLocation = Planet->GetActorTransform().TransformPosition(Ground);
	return true;
}

void UEvoCreatureRendererComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	for (TArray<FTransform>* Buffer : { &BodyT, &HeadT, &EyeT, &PupilT, &EarT, &LegT, &TailT }) { Buffer->Reset(); }
	for (TArray<float>* Buffer : { &BodyC, &HeadC, &EarC, &LegC, &TailC }) { Buffer->Reset(); }

	AEvoPlanet* Planet = GetPlanet();
	UEvoSimulationSubsystem* Simulation = Planet ? Planet->GetSimulation() : nullptr;
	if (!Simulation || !Simulation->HasWorld() || !Parts.Bodies)
	{
		Flush();
		return;
	}

	CachedSpacing = Planet->GetCellSpacing();
	++FrameCounter;

	const float Alpha = Simulation->GetInterpolationAlpha();
	const float StepDt = Simulation->GetStepDuration();
	const float TimeScale = Simulation->GetTimeScale();
	const float AnimScale = FMath::Min(TimeScale, 4.f);
	const float RealTime = GetWorld()->GetTimeSeconds();
	const float TurnAlpha = 1.f - FMath::Exp(-TurnSpeed * DeltaTime * FMath::Max(AnimScale, 0.25f));

	for (const FEvoCreature& C : Simulation->GetCreatures())
	{
		if (!C.bAlive)
		{
			continue;
		}

		const bool bWalking = C.TargetCell != INDEX_NONE;
		const float Progress = bWalking ? FMath::Min(1.f, C.MoveProgress + C.Stats.Speed * StepDt * Alpha) : 0.f;

		FPose Pose;
		FVector TargetForward;
		ComputeGroundAndForward(C.Cell, C.TargetCell, C.FacingCell, Progress, C.Id, Pose.Ground, TargetForward, Pose.Up);

		FRenderState& State = States.FindOrAdd(C.Id);
		if (State.Frame == 0)
		{
			State.Forward = TargetForward;
		}
		FVector Smoothed = State.Forward - Pose.Up * (State.Forward | Pose.Up);
		Smoothed = FMath::Lerp(Smoothed.GetSafeNormal(), TargetForward, TurnAlpha).GetSafeNormal();
		State.Forward = Smoothed.IsNearlyZero() ? TargetForward : Smoothed;
		if (bWalking)
		{
			State.WalkPhase += 2.f * PI * StridesPerCell * C.Stats.Speed * AnimScale * DeltaTime;
		}
		State.Frame = FrameCounter;

		Pose.Forward = State.Forward;
		Pose.WalkPhase = State.WalkPhase;
		Pose.WalkAmount = bWalking ? 1.f : 0.f;
		Pose.EatAmount = C.State == EEvoCreatureState::Eating ? 1.f : 0.f;
		Pose.Time = RealTime;
		Pose.Growth = FMath::Lerp(NewbornScale, 1.f, FMath::Clamp(C.Age / FMath::Max(C.Stats.MaturityAge, 0.1f), 0.f, 1.f));
		Pose.Id = C.Id;
		AppendCreature(C.Genome, Pose);
	}

	// Forget creatures that disappeared.
	if (FrameCounter % 30 == 0)
	{
		for (auto It = States.CreateIterator(); It; ++It)
		{
			if (It->Value.Frame != FrameCounter)
			{
				It.RemoveCurrent();
			}
		}
	}

	// Death: discreet shrink-and-sink fade.
	TArray<FEvoDeathRecord> NewDeaths;
	Simulation->ConsumeDeathRecords(NewDeaths);
	for (const FEvoDeathRecord& Record : NewDeaths)
	{
		FGhost& Ghost = Ghosts.AddDefaulted_GetRef();
		Ghost.Record = Record;
		if (const FRenderState* State = States.Find(Record.CreatureId))
		{
			Ghost.Forward = State->Forward;
		}
	}
	for (int32 Index = Ghosts.Num() - 1; Index >= 0; --Index)
	{
		FGhost& Ghost = Ghosts[Index];
		Ghost.Age += DeltaTime;
		const float T = Ghost.Age / FMath::Max(DeathFadeDuration, 0.05f);
		if (T >= 1.f || !Planet->GetGrid()->IsValidCell(Ghost.Record.Cell))
		{
			Ghosts.RemoveAtSwap(Index);
			continue;
		}
		FPose Pose;
		FVector Forward;
		ComputeGroundAndForward(Ghost.Record.Cell, Ghost.Record.TargetCell, Ghost.Record.FacingCell, Ghost.Record.MoveProgress, Ghost.Record.CreatureId, Pose.Ground, Forward, Pose.Up);
		Pose.Forward = Ghost.Forward.IsNearlyZero() ? Forward : (Ghost.Forward - Pose.Up * (Ghost.Forward | Pose.Up)).GetSafeNormal();
		Pose.Time = RealTime;
		Pose.Growth = FMath::Lerp(NewbornScale, 1.f, Ghost.Record.GrowthRatio);
		Pose.Fade = 1.f - T;
		Pose.Id = Ghost.Record.CreatureId;
		AppendCreature(Ghost.Record.Genome, Pose);
	}

	Flush();
}

void UEvoCreatureRendererComponent::AppendCreature(const FEvoGenome& Genome, const FPose& Pose)
{
	using namespace EvoCreaturePrivate;

	const float Size = Genome.Get(EEvoGene::Size);
	const float SpeedGene = Genome.Get(EEvoGene::Speed);
	const float Vision = Genome.Get(EEvoGene::Vision);
	const float Cold = Genome.Get(EEvoGene::ColdTolerance);
	const float Heat = Genome.Get(EEvoGene::HeatTolerance);
	const float Metabolism = Genome.Get(EEvoGene::Metabolism);
	const float IdHash = Hash01(uint32(Pose.Id) * 9781u + 3u);

	const float FadeScale = 0.35f + 0.65f * Pose.Fade;
	const float S = BodyRadius * CachedSpacing * FMath::Lerp(SizeScaleRange.X, SizeScaleRange.Y, Size) * Pose.Growth * FadeScale;
	const float LegLength = S * FMath::Lerp(LegLengthRange.X, LegLengthRange.Y, SpeedGene);
	const float Fluff = 1.f + 0.14f * Cold;
	const float BodyLength = S * 1.25f * Fluff;
	const float BodyWidth = S * 0.92f * Fluff;
	const float BodyHeight = S * 0.85f * Fluff;

	const float Breath = 1.f + 0.035f * FMath::Sin(Pose.Time * (2.f + Metabolism * 1.6f) + IdHash * 10.f);
	const float Bob = Pose.WalkAmount * FMath::Abs(FMath::Sin(Pose.WalkPhase)) * 0.09f * S;
	const float EatDip = Pose.EatAmount * (0.55f + 0.45f * FMath::Sin(Pose.Time * 6.5f + IdHash * 20.f));
	const float Sink = (1.f - Pose.Fade) * (LegLength + BodyHeight) * 0.9f;

	const FVector F = Pose.Forward;
	const FVector U = Pose.Up;
	const FVector R = FVector::CrossProduct(U, F);
	const FQuat BaseQuat = FRotationMatrix::MakeFromXZ(F, U).ToQuat();
	const FVector Ground = Pose.Ground - U * Sink;
	auto ToWorld = [&](float X, float Y, float Z) { return Ground + F * X + R * Y + U * Z; };

	// Colours: lineage hue, saturation from metabolism, paler fur in the cold.
	const FLinearColor Hsv(Genome.Hue * 360.f, FMath::Lerp(SaturationRange.X, SaturationRange.Y, Metabolism), FMath::Lerp(ValueRange.X, ValueRange.Y, 1.f - Size * 0.35f));
	FLinearColor Base = Hsv.HSVToLinearRGB();
	Base = FMath::Lerp(Base, FurColor, Cold * FurBlend);
	const float Fade = Pose.Fade;

	// Body
	const float BodyZ = LegLength + BodyHeight * 0.5f + Bob;
	BodyT.Add(FTransform(BaseQuat, ToWorld(0.f, 0.f, BodyZ), FVector(BodyLength, BodyWidth, BodyHeight * Breath) / SphereMeshRadius));
	AddColor(BodyC, Base, Fade);

	// Head (dips when grazing)
	const float HeadR = S * HeadScale;
	const FQuat HeadQuat = BaseQuat * FQuat(FVector::RightVector, FMath::DegreesToRadians(28.f * EatDip));
	const FVector HeadPos = ToWorld(BodyLength * 0.82f, 0.f, BodyZ + BodyHeight * 0.42f - EatDip * BodyHeight * 0.85f);
	HeadT.Add(FTransform(HeadQuat, HeadPos, FVector(1.f, 1.05f, 0.95f) * (HeadR / SphereMeshRadius)));
	AddColor(HeadC, Base * 1.06f, Fade);

	// Eyes and pupils (blink now and then)
	const float EyeR = HeadR * FMath::Lerp(EyeSizeRange.X, EyeSizeRange.Y, Vision);
	const float BlinkPhase = FMath::Frac(Pose.Time * 0.23f + IdHash);
	const float Blink = BlinkPhase > 0.965f ? 0.12f : 1.f;
	const FVector HF = HeadQuat.GetForwardVector();
	const FVector HR = HeadQuat.GetRightVector();
	const FVector HU = HeadQuat.GetUpVector();
	for (const float Side : { -1.f, 1.f })
	{
		const FVector EyePos = HeadPos + HF * HeadR * 0.62f + HR * Side * HeadR * 0.48f + HU * HeadR * 0.28f;
		EyeT.Add(FTransform(HeadQuat, EyePos, FVector(1.f, 1.f, Blink) * (EyeR / SphereMeshRadius)));
		PupilT.Add(FTransform(HeadQuat, EyePos + HF * EyeR * 0.62f, FVector(0.6f, 0.6f, 0.6f * Blink) * (EyeR / SphereMeshRadius)));
	}

	// Ears: radiators, bigger with heat tolerance
	const float EarSize = HeadR * FMath::Lerp(EarSizeRange.X, EarSizeRange.Y, Heat);
	for (const float Side : { -1.f, 1.f })
	{
		const FVector EarDir = (HU + HR * Side * 0.6f - HF * 0.2f).GetSafeNormal();
		const FQuat EarQuat = FRotationMatrix::MakeFromZX(EarDir, HF).ToQuat();
		const FVector EarPos = HeadPos + HU * HeadR * 0.55f + HR * Side * HeadR * 0.45f - HF * HeadR * 0.1f;
		EarT.Add(FTransform(EarQuat, EarPos, FVector(EarSize * 0.45f / ConeMeshRadius, EarSize * 0.22f / ConeMeshRadius, EarSize / ConeMeshHeight)));
		AddColor(EarC, Base * 1.12f, Fade);
	}

	// Legs: 1 to 3 pairs, alternate gait
	const int32 Pairs = FMath::Clamp(Genome.LegPairs, 1, 3);
	const float LegRadius = S * LegThickness * (0.8f + 0.4f * Size);
	for (int32 Pair = 0; Pair < Pairs; ++Pair)
	{
		const float X = Pairs == 1 ? 0.f : FMath::Lerp(0.55f, -0.55f, float(Pair) / (Pairs - 1)) * BodyLength;
		for (const float Side : { -1.f, 1.f })
		{
			const float Phase = Pose.WalkPhase + PI * (Pair % 2) + (Side > 0.f ? PI : 0.f);
			const float Swing = FMath::DegreesToRadians(LegSwingDegrees) * Pose.WalkAmount * FMath::Sin(Phase);
			const FQuat LegQuat = BaseQuat * FQuat(FVector::RightVector, Swing);
			const FVector Hip = ToWorld(X, Side * BodyWidth * 0.55f, LegLength + Bob * 0.5f);
			LegT.Add(FTransform(LegQuat, Hip, FVector(LegRadius / LegMeshRadius, LegRadius / LegMeshRadius, LegLength / LegMeshLength)));
			AddColor(LegC, Base * 0.72f, Fade);
		}
	}

	// Tail (wags while walking)
	const float Wag = FMath::Sin(Pose.Time * 9.f + IdHash * 6.f) * (0.15f + 0.35f * Pose.WalkAmount);
	const FVector TailDir = (-F * 0.75f + U * 0.6f + R * Wag).GetSafeNormal();
	TailT.Add(FTransform(FRotationMatrix::MakeFromZX(TailDir, F).ToQuat(), ToWorld(-BodyLength * 0.85f, 0.f, BodyZ + BodyHeight * 0.1f),
		FVector(S * 0.2f / ConeMeshRadius, S * 0.2f / ConeMeshRadius, S * 0.75f / ConeMeshHeight)));
	AddColor(TailC, Base * 0.88f, Fade);
}

void UEvoCreatureRendererComponent::SyncInstances(UInstancedStaticMeshComponent* Ism, const TArray<FTransform>& Transforms, const TArray<float>* CustomData, int32 NumCustomFloats)
{
	if (!Ism)
	{
		return;
	}
	if (Ism->NumCustomDataFloats != NumCustomFloats)
	{
		Ism->SetNumCustomDataFloats(NumCustomFloats);
	}

	const int32 Desired = Transforms.Num();
	int32 Current = Ism->GetInstanceCount();

	// Instances only grow (unused ones are collapsed); shrink when massively oversized.
	if (Current > Desired * 2 + 256)
	{
		Ism->ClearInstances();
		Current = 0;
	}
	if (Current < Desired)
	{
		TArray<FTransform> Extra;
		Extra.Init(EvoCreaturePrivate::HiddenTransform, Desired - Current + 32);
		Ism->AddInstances(Extra, false, false, false);
		Current = Ism->GetInstanceCount();
	}
	if (Current == 0)
	{
		return;
	}

	TArray<FTransform> Full;
	Full.Reserve(Current);
	Full.Append(Transforms);
	while (Full.Num() < Current)
	{
		Full.Add(EvoCreaturePrivate::HiddenTransform);
	}
	Ism->BatchUpdateInstancesTransforms(0, Full, false, false, true);

	if (CustomData && NumCustomFloats > 0)
	{
		TArray<float> Data;
		Data.Reserve(Current * NumCustomFloats);
		Data.Append(*CustomData);
		Data.SetNumZeroed(Current * NumCustomFloats);
		Ism->SetCustomData(0, Current - 1, Data, true);
	}
}

void UEvoCreatureRendererComponent::Flush()
{
	SyncInstances(Parts.Bodies, BodyT, &BodyC, 4);
	SyncInstances(Parts.Heads, HeadT, &HeadC, 4);
	SyncInstances(Parts.Eyes, EyeT, nullptr, 0);
	SyncInstances(Parts.Pupils, PupilT, nullptr, 0);
	SyncInstances(Parts.Ears, EarT, &EarC, 4);
	SyncInstances(Parts.Legs, LegT, &LegC, 4);
	SyncInstances(Parts.Tails, TailT, &TailC, 4);
}
