// Evolution — a visual set read for the genome of the game.

#include "Creatures/EvoCreatureLook.h"
#include "Core/EvoOptions.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Planet/EvoInstancedMeshComponent.h"
#include "Planet/EvoPlanet.h"
#include "Simulation/EvoSimulation.h"

namespace EvoCreatureLookPrivate
{
	EEvoLookBone FindBone(FName Part)
	{
		return Part == TEXT("Body") || Part == TEXT("Trunk") ? EEvoLookBone::Trunk : Part == TEXT("Head") ? EEvoLookBone::Head : Part == TEXT("Tail") ? EEvoLookBone::Tail : EEvoLookBone::None;
	}

	FVector ApplyDrivers(const TArray<FEvoGeneScaleDriver>& Drivers, TConstArrayView<int32> Genes, const FEvoGenome& Genome)
	{
		FVector Out = FVector::OneVector;
		for (int32 Index = 0; Index < Genes.Num() && Index < Drivers.Num(); ++Index)
		{
			Out *= FMath::Lerp(Drivers[Index].ScaleAtZero, Drivers[Index].ScaleAtOne, Genome.Get(Genes[Index]));
		}
		return Out;
	}
}

void FEvoCreatureLook::Read(const UEvoCreatureVisualSet& InSet, const UEvoGenomeConfig& Config)
{
	using namespace EvoCreatureLookPrivate;
	Set = &InSet;
	SizeGene = Config.FindGene(InSet.SizeGene);
	LegGene = Config.FindGene(InSet.LegLengthGene);
	SaturationGene = Config.FindGene(InSet.SaturationGene);
	BreathRateGene = Config.FindGene(InSet.BreathRateGene);
	BreathDepthGene = Config.FindGene(InSet.BreathDepthGene);
	FurGene = Config.FindGene(InSet.FurGene);
	LegsModule = Config.GetLegsModuleIndex();
	const FEvoSkeletonLook& Skeleton = InSet.Skeleton;
	bSkeleton = Skeleton.bEnabled && Skeleton.BeadMesh != nullptr;
	if (bSkeleton)
	{
		for (const FEvoGeneScaleDriver& Driver : Skeleton.TrunkScale)
		{
			TrunkDrivers.Add(Config.FindGene(Driver.Gene));
		}
		for (const FEvoGeneScaleDriver& Driver : Skeleton.HeadScale)
		{
			HeadDrivers.Add(Config.FindGene(Driver.Gene));
		}
	}

	auto IsReplaced = [this, &InSet, &Skeleton](FName Name)
	{
		const int32 Index = InSet.FindPart(Name);
		return bSkeleton && (Skeleton.ReplacedParts.Contains(Name) || (Index != INDEX_NONE && InSet.Parts[Index].Layout == EEvoPartLayout::LegPairs));
	};
	const int32 NumParts = InSet.Parts.Num();
	Parts.SetNum(NumParts);
	for (int32 Index = 0; Index < NumParts; ++Index)
	{
		const FEvoCreaturePart& Part = InSet.Parts[Index];
		FEvoPartLook& Out = Parts[Index];
		Out.Parent = InSet.FindPart(Part.Parent);
		if (Out.Parent == Index)
		{
			Out.Parent = INDEX_NONE;
		}
		// With a skeleton, the body, head, neck, tail and legs are its own: parts hung on them ride on its bones.
		Out.bReplaced = IsReplaced(Part.Name) || (Part.Layout == EEvoPartLayout::LegPairs && bSkeleton);
		if (bSkeleton && (Out.Parent == INDEX_NONE || IsReplaced(Part.Parent)))
		{
			Out.Bone = FindBone(Part.Parent);
			Out.Parent = INDEX_NONE;
		}
		Out.VisibilityGene = Config.FindGene(Part.VisibilityGene);
		Out.OffsetGene = Config.FindGene(Part.OffsetGene);
		Out.Module = Config.FindModule(Part.Module);
		for (const FEvoGeneScaleDriver& Driver : Part.GeneScale)
		{
			Out.DriverGenes.Add(Config.FindGene(Driver.Gene));
		}
		Out.NumCustomFloats = Part.ColorMode == EEvoPartColor::Material ? 0 : 4;
		Out.bHasMesh = Part.Mesh && !Out.bReplaced;
	}

	// Parents before children (a few passes are enough for shallow hierarchies).
	TArray<bool> Placed;
	Placed.Init(false, NumParts);
	for (int32 Pass = 0; Pass < NumParts && Order.Num() < NumParts; ++Pass)
	{
		for (int32 Index = 0; Index < NumParts; ++Index)
		{
			const int32 Parent = Parts[Index].Parent;
			if (!Placed[Index] && (Parent == INDEX_NONE || Placed[Parent]))
			{
				Placed[Index] = true;
				Order.Add(Index);
			}
		}
	}
}

void FEvoCreatureLook::MakeMeshes(AEvoPlanet& Planet, bool bIndirectLighting, TArray<TObjectPtr<UInstancedStaticMeshComponent>>& OutMade)
{
	auto Make = [&](UStaticMesh* Mesh, UMaterialInterface* Material, int32 NumCustomFloats, bool bCastShadow)
	{
		UInstancedStaticMeshComponent* Made = UEvoInstancedMeshComponent::Make(Planet, EEvoInstanceFamily::Creatures, Mesh, Material, NumCustomFloats, bCastShadow, bIndirectLighting);
		Made->RegisterComponent();
		OutMade.Add(Made);
		return Made;
	};
	if (bSkeleton)
	{
		const FEvoSkeletonLook& Skeleton = Set->Skeleton;
		UStaticMesh* Models[NumPieces] = { Skeleton.BeadMesh, Skeleton.LimbMesh, Skeleton.HeadMesh, Skeleton.FootMesh };
		for (int32 Piece = 0; Piece < NumPieces; ++Piece)
		{
			PieceMeshes[Piece] = Make(Models[Piece] ? Models[Piece] : Skeleton.BeadMesh.Get(), Skeleton.Material, 6, true);
		}
	}
	for (int32 Index = 0; Index < Parts.Num(); ++Index)
	{
		if (Parts[Index].bHasMesh)
		{
			const FEvoCreaturePart& Part = Set->Parts[Index];
			Parts[Index].Mesh = Make(Part.Mesh, Part.Material, Parts[Index].NumCustomFloats, Part.bCastShadow);
		}
	}
}

// ------------------------------------------------------------------------------------------------ What a genome makes of it

float FEvoCreatureLook::GetGrowth(float Age, float MaturityAge) const
{
	return FMath::Lerp(Set->NewbornScale, 1.f, FMath::Clamp(Age / FMath::Max(MaturityAge, 0.1f), 0.f, 1.f));
}

float FEvoCreatureLook::GetScale(const FEvoGenome& Genome, float Growth, float Fade, float Spacing) const
{
	const FVector2D& Range = Set->SizeScaleRange;
	return Set->BodyRadius * Spacing * FMath::Lerp(Range.X, Range.Y, Genome.Get(SizeGene)) * Growth * GetFadeScale(Fade);
}

FLinearColor FEvoCreatureLook::GetColour(const FEvoGenome& Genome) const
{
	// Lineage hue, saturation from metabolism, slightly darker when big, paler fur in the cold.
	const UEvoCreatureVisualSet& Look = *Set;
	const float Size = Genome.Get(SizeGene);
	const FLinearColor Hsv(Genome.Hue * 360.f, FMath::Lerp(Look.SaturationRange.X, Look.SaturationRange.Y, Genome.Get(SaturationGene)), FMath::Lerp(Look.ValueRange.X, Look.ValueRange.Y, 1.f - Size * 0.35f));
	FLinearColor Base = Hsv.HSVToLinearRGB();
	// Another scale for eyes that see fewer colours: only what is shown changes, the hue of the genome stays. Large bodies stay a little darker.
	if (FLinearColor Seen; UEvoOptions::MapHue(Genome.Hue, Seen))
	{
		Base = (Seen * FMath::Lerp(1.f, 0.72f, Size)).CopyWithNewOpacity(1.f);
	}
	return FurGene == INDEX_NONE ? Base : FMath::Lerp(Base, Look.FurColor, Genome.Get(FurGene) * Look.FurBlend);
}

FVector FEvoCreatureLook::GetTrunkScale(const FEvoGenome& Genome) const
{
	return EvoCreatureLookPrivate::ApplyDrivers(Set->Skeleton.TrunkScale, TrunkDrivers, Genome);
}

FVector FEvoCreatureLook::GetHeadScale(const FEvoGenome& Genome) const
{
	return EvoCreatureLookPrivate::ApplyDrivers(Set->Skeleton.HeadScale, HeadDrivers, Genome);
}

FEvoBodyExtent FEvoCreatureLook::Measure(const FEvoBodyPlan& Body, float Scale) const
{
	FEvoBodyExtent Out;
	if (!bSkeleton)
	{
		Out.HalfLength = Out.Ahead = Out.Behind = 3.f * Scale;
		Out.Middle = 1.2f * Scale;
		Out.Top = 2.2f * Out.Middle;
		Out.Side = Out.Middle;
		return Out;
	}
	const float G = Set->Skeleton.GirthScale * Scale, Length = FMath::Max(0.3f, Body.TrunkLength), Girth = FMath::Max(0.2f, Body.Girth);
	Out.HalfLength = G * (0.5f * Length + 0.5f * Body.NeckLength + 0.25f * Body.TailLength);
	// As EvoSkeleton::Build stands the trunk on its legs, or lays it on the ground.
	const float Trunk = 0.5f * Girth * G;
	Out.Middle = Body.LegPairs > 0 ? 0.9f * Body.LegLength * Set->Skeleton.LegScale * G + 0.45f * Trunk : Trunk;
	const float Head = 0.7f * Girth;
	Out.Ahead = G * (0.5f * Length + 0.8f * Body.NeckLength + Head);
	Out.Behind = G * (0.5f * Length + 0.9f * Body.TailLength);
	Out.Top = Out.Middle + G * (0.4f * Body.Girth + 0.85f * Body.NeckLength + Head);
	float Limb = Body.LegPairs > 0 ? Body.LegLength : 0.f;
	for (int32 Stub = 0; Stub < FMath::Min(Body.NumStubs, FEvoBodyPlan::MaxStubs); ++Stub)
	{
		Limb = FMath::Max(Limb, Body.StubLength[Stub]);
	}
	Out.Side = Trunk + G * Set->Skeleton.LegScale * Limb;
	return Out;
}

FVector FEvoCreatureLook::MeasureForMoves(const FEvoBodyPlan& Body, float Scale) const
{
	if (!bSkeleton)
	{
		return FVector(3.f, 1.5f, 1.5f) * Scale;
	}
	const float G = Set->Skeleton.GirthScale * Scale, Length = FMath::Max(0.3f, Body.TrunkLength), Girth = FMath::Max(0.2f, Body.Girth);
	return FVector(G * (Length + 0.5f * Body.NeckLength),
		G * (Body.LegPairs > 0 ? Body.LegLength * Set->Skeleton.LegScale : 0.f) + 0.5f * G * Girth,
		G * (0.5f * Length + 0.5f * Body.NeckLength) + 0.25f * G * Girth);
}

// ------------------------------------------------------------------------------------------------ What shows

void FEvoCreatureLook::GetVisibleGenes(TArray<int32>& Out) const
{
	Out.Reset();
	auto Add = [&Out](TConstArrayView<int32> Genes)
	{
		for (const int32 Gene : Genes)
		{
			if (Gene != INDEX_NONE)
			{
				Out.AddUnique(Gene);
			}
		}
	};
	Add({ SizeGene, LegGene, SaturationGene, FurGene });
	Add(TrunkDrivers);
	Add(HeadDrivers);
	for (const FEvoPartLook& Part : Parts)
	{
		Add({ Part.VisibilityGene, Part.OffsetGene });
		Add(Part.DriverGenes);
	}
}

const FEvoCreature* FEvoCreatureLook::ChooseModel(const UEvoSimulation& Simulation, const FEvoSpecies& Species) const
{
	TArray<int32> Genes;
	GetVisibleGenes(Genes);
	const FEvoCreature* Best = nullptr;
	float BestGap = MAX_flt;
	for (const FEvoCreature& C : Simulation.GetCreatures())
	{
		if (C.SpeciesId != Species.Id || !C.bAlive)
		{
			continue;
		}
		// A young one only if there is nobody else.
		float Gap = C.Age < C.Phenotype.MaturityAge ? 1000.f : 0.f;
		for (const int32 Gene : Genes)
		{
			Gap += FMath::Abs(C.Genome.Genes[Gene] - Species.GeneMean.Values[Gene]);
		}
		const float Hue = FMath::Abs(FMath::Frac(C.Genome.Hue - Species.MeanHue + 0.5f) - 0.5f);
		Gap += 4.f * Hue;
		for (int32 Module = 0; Module < Species.ModuleMean.Num(); ++Module)
		{
			Gap += 0.5f * FMath::Abs(C.Genome.GetModule(Module) - Species.ModuleMean[Module]);
		}
		if (Gap < BestGap)
		{
			BestGap = Gap;
			Best = &C;
		}
	}
	return Best;
}
