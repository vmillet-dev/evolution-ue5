// Evolution — when a species parts in two, and the names of the new ones.

#include "Simulation/EvoSimulation.h"
#include "Ecology/EvoFoodResource.h"
#include "Environment/EvoEnvironmentFactor.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Simulation/EvoHexGrid.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoSpeciesArchetype.h"
#include "Simulation/EvoSplit.h"

void UEvoSimulation::UpdateSpeciation()
{
	if (!GenomeConfig || GetLivingSpeciesCount(1) >= Config->MaxLivingSpecies)
	{
		return;
	}
	const TArray<TArray<int32>> Members = GatherSpecies();
	// Where an animal can go on foot. A small land mass apart is an island; a valley behind a ridge is not.
	TOptional<FEvoRegions> Walk;
	for (int32 SpeciesId = 0; SpeciesId < Members.Num(); ++SpeciesId)
	{
		if (Members[SpeciesId].Num() < Config->MinSpeciationPopulation)
		{
			continue;
		}
		if (!Walk.IsSet())
		{
			Walk = FEvoRegions::Find(*Grid, [this](int32 Cell) { return IsWalkable(Cell); });
			if (bLandsDirty)
			{
				RefreshLands();
			}
		}
		++SpeciationDiagnostics.Checks;
		// One split per check keeps the journal readable.
		if (PartSpecies(SpeciesId, Members[SpeciesId], *Walk))
		{
			return;
		}
	}
}

TArray<TArray<int32>> UEvoSimulation::GatherSpecies()
{
	TArray<TArray<int32>> Out;
	Out.SetNum(Species.Num());
	TSet<int32> Parents;
	for (int32 Index = 0; Index < Creatures.Num(); ++Index)
	{
		const FEvoCreature& C = Creatures[Index];
		if (!C.bAlive)
		{
			continue;
		}
		Parents.Add(C.ParentId);
		Parents.Add(C.OtherParentId);
		if (Out.IsValidIndex(C.SpeciesId))
		{
			Out[C.SpeciesId].Add(Index);
		}
	}
	// The dead without a living young have nothing left to tell.
	LostParents.KeepOnly(Parents);
	return Out;
}

bool UEvoSimulation::PartSpecies(int32 SpeciesId, const TArray<int32>& Members, const FEvoRegions& Walk)
{
	const int32 NumGenes = GenomeConfig->NumGenes();
	const int32 Fewest = FMath::Max(4, FMath::CeilToInt(Members.Num() * Config->MinSplitFraction));
	TArray<const float*> Genes;
	Genes.Reserve(Members.Num());
	for (const int32 Index : Members)
	{
		Genes.Add(Creatures[Index].Genome.Genes);
	}

	// Populations kept apart by the relief are compared as they stand; elsewhere the genes draw the groups.
	const int32 Apart = FindRegionApart(Members, Fewest, Walk);
	FEvoPartition Groups;
	if (Apart != INDEX_NONE)
	{
		TArray<uint8> Beyond;
		for (const int32 Index : Members)
		{
			Beyond.Add(Walk.Of(Creatures[Index].Cell) == Apart);
		}
		Groups = EvoSplit::Share(Genes, MoveTemp(Beyond), NumGenes);
	}
	else
	{
		Groups = EvoSplit::Cluster(Genes, Species[SpeciesId].GeneMean.Values, NumGenes, [this](const float* A, const float* B) { return GenomeDistance(A, B); });
	}
	if (Groups.Count[0] < Fewest || Groups.Count[1] < Fewest || GenomeDistance(Groups.Centre[0], Groups.Centre[1]) < Config->SpeciationDistance)
	{
		++SpeciationDiagnostics.Close;
		return false;
	}

	FEvoGroupProfile Profiles[2];
	for (int32 Member = 0; Member < Members.Num(); ++Member)
	{
		const int32 Side = Groups.InSecond[Member];
		AddToProfile(Creatures[Members[Member]], 1.f / Groups.Count[Side], Profiles[Side]);
	}
	const FEvoGroupGap Gap = EvoSplit::Compare(Profiles, Groups, FMath::Min(Foods.Num(), EvoMaxFoods), *Config, *GenomeConfig);
	ObserveGap(Gap);
	if (Gap.Shape < Config->MorphologyGap && !Gap.bClimate && !Gap.HasNiche())
	{
		++SpeciationDiagnostics.NoCriterion;
		return false;
	}

	EEvoSplitKind Kind;
	if (Apart != INDEX_NONE)
	{
		const int32 Land = *Profiles[1].Lands.CreateConstIterator();
		const bool bIsland = Land != INDEX_NONE && !Profiles[0].Lands.Contains(Land) && Lands.GetSize(Land) <= Config->IslandSize;
		Kind = bIsland ? EEvoSplitKind::Island : EEvoSplitKind::Geographic;
	}
	else
	{
		// On connected terrain a genetic cluster alone is insufficient: two groups that still exchange genes stay one species.
		if (StillExchangeGenes(Members, Groups, Gap))
		{
			SpeciationDiagnostics.NicheBridged += Gap.HasNiche();
			return false;
		}
		if (Gap.bClimate)
		{
			Kind = EEvoSplitKind::Climatic;
		}
		else if (Gap.HasNiche())
		{
			Kind = EEvoSplitKind::Ecological;
		}
		else if (FMath::Abs(Profiles[0].Temperament - Profiles[1].Temperament) > Config->MateTemperamentGap)
		{
			Kind = EEvoSplitKind::Behavioural;
		}
		else
		{
			++SpeciationDiagnostics.NoKind;
			return false;
		}
	}
	FoundDaughterSpecies(SpeciesId, Members, Groups, Profiles, Gap, Kind);
	return true;
}

int32 UEvoSimulation::FindRegionApart(const TArray<int32>& Members, int32 Fewest, const FEvoRegions& Walk) const
{
	TArray<int32> Counts;
	Counts.SetNumZeroed(Walk.Num());
	for (const int32 Index : Members)
	{
		const int32 Region = Walk.Of(Creatures[Index].Cell);
		if (Region == INDEX_NONE)
		{
			// One of them is where nobody walks: the barrier is actually crossed, and the same gene-flow test is required as on continuous terrain.
			return INDEX_NONE;
		}
		++Counts[Region];
	}
	// The smallest one that holds enough of them, and leaves enough elsewhere.
	int32 Out = INDEX_NONE;
	for (int32 Region = 0; Region < Counts.Num(); ++Region)
	{
		const bool bEnough = Counts[Region] >= Fewest && Members.Num() - Counts[Region] >= Fewest;
		if (bEnough && (Out == INDEX_NONE || Counts[Region] < Counts[Out]))
		{
			Out = Region;
		}
	}
	return Out;
}

void UEvoSimulation::AddToProfile(const FEvoCreature& C, float Weight, FEvoGroupProfile& Profile) const
{
	Profile.Lands.Add(Lands.Of(C.Cell));
	const bool bInCanopy = Config->bNicheFromAccess ? CanClimb(C.Phenotype) && HasCanopy(C.Cell) : C.Layer == EvoCanopyLayer;
	Profile.Canopy += bInCanopy ? Weight : 0.f;
	for (uint8 Layer = 0; Layer < EvoLayerCount; ++Layer)
	{
		const bool bAccess = Layer == EvoCanopyLayer ? bInCanopy : Config->bNicheFromAccess ? CanOccupy(C, C.Cell, Layer) : C.Layer == Layer;
		Profile.Access[Layer] += bAccess ? Weight : 0.f;
	}
	// What this body would eat here: the energy of each food within its reach, as shares.
	const int32 NumFoods = FMath::Min(Foods.Num(), EvoMaxFoods);
	float Values[EvoMaxFoods] = {};
	float Total = 0.f;
	for (int32 Food = 0; Food < NumFoods; ++Food)
	{
		if (GetFoodStock(Food)[C.Cell] > 0.f && CanOccupy(C, C.Cell, static_cast<uint8>(Foods[Food]->Layer)))
		{
			Values[Food] = GetFoodValue(C.Phenotype, C.Archetype, Food);
			Total += Values[Food];
		}
	}
	for (int32 Food = 0; Food < NumFoods && Total > 0.f; ++Food)
	{
		Profile.Diet[Food] += Values[Food] / Total * Weight;
	}
	Profile.Climbers += CanClimb(C.Phenotype) ? Weight : 0.f;
	Profile.Climate += Temperature[C.Cell] * Weight;
	Profile.Temperament += C.Phenotype.Sociability * Weight;
	if (TemperatureFactor != INDEX_NONE)
	{
		const FEvoToleranceWindow& Window = C.Phenotype.Tolerance[TemperatureFactor];
		Profile.Comfort += 0.5f * (Window.Low + Window.High) * Weight;
	}
	for (int32 Module = 0; Module < GenomeConfig->NumModules(); ++Module)
	{
		Profile.Modules[Module] += C.Genome.GetModule(Module) * Weight;
	}
	const FEvoDevelopedBody& Body = C.Phenotype.Developed;
	Profile.Bearing += Body.BearingPairs * Weight;
	Profile.Traction += Body.Traction * Weight;
	Profile.Upright += Body.Uprightness * Weight;
	Profile.Expressed += Body.ExpressedPairs * Weight;
}

void UEvoSimulation::ObserveGap(const FEvoGroupGap& Gap)
{
	FEvoSpeciationDiagnostics& Diagnostics = SpeciationDiagnostics;
	Diagnostics.LayerNiche += Gap.bLayerNiche && !Gap.bCanopyNiche;
	Diagnostics.DietNiche += Gap.bDietNiche && !Gap.bCanopyNiche && !Gap.bLayerNiche;
	Diagnostics.CanopyGapSum += Gap.Canopy;
	Diagnostics.ClimberGapSum += Gap.Climbers;
	Diagnostics.MaxCanopyGap = FMath::Max(Diagnostics.MaxCanopyGap, Gap.Canopy);
	Diagnostics.MaxClimberGap = FMath::Max(Diagnostics.MaxClimberGap, Gap.Climbers);
	Diagnostics.Niche += Gap.HasNiche();
	Diagnostics.NicheClimatic += Gap.HasNiche() && Gap.bClimate;
	Diagnostics.ClimberNiche += Gap.Climbers >= Config->CanopyGap;
}

// ------------------------------------------------------------------------------------------------ Gene flow

bool UEvoSimulation::StillExchangeGenes(const TArray<int32>& Members, const FEvoPartition& Groups, const FEvoGroupGap& Gap)
{
	FEvoSpeciationDiagnostics& Diagnostics = SpeciationDiagnostics;
	TMap<int32, uint8> Sides;
	for (int32 Member = 0; Member < Members.Num(); ++Member)
	{
		Sides.Add(Creatures[Members[Member]].Id, Groups.InSecond[Member]);
	}
	// Realized gene flow: the share of the members with both parents alive whose parents belong to different groups.
	int32 Families = 0, Hybrids = 0;
	for (const int32 Index : Members)
	{
		const uint8* First = Sides.Find(Creatures[Index].ParentId);
		const uint8* Second = Sides.Find(Creatures[Index].OtherParentId);
		if (First && Second)
		{
			++Families;
			Hybrids += *First != *Second;
		}
	}
	if (Families > 0)
	{
		const float Share = static_cast<float>(Hybrids) / Families;
		Diagnostics.HybridShareSum += Share;
		// Under random mating between the two groups: 2 pA pB.
		Diagnostics.RandomHybridShareSum += 2.f * Groups.Count[0] * Groups.Count[1] / FMath::Square(static_cast<float>(Members.Num()));
		++Diagnostics.HybridSamples;
		if (Gap.Climbers >= Config->CanopyGap)
		{
			Diagnostics.ClimberHybridShareSum += Share;
			++Diagnostics.ClimberHybridSamples;
		}
	}
	if (Config->MaxHybridShare >= 0.f)
	{
		const bool bExchange = Families < Config->MinHybridFamilies || Hybrids > Config->MaxHybridShare * Families;
		Diagnostics.HybridVeto += bExchange;
		return bExchange;
	}
	return HasBridge(Members, Groups, Sides);
}

bool UEvoSimulation::HasBridge(const TArray<int32>& Members, const FEvoPartition& Groups, const TMap<int32, uint8>& Sides)
{
	// The group of a parent: its own while it lives here, that of its genes once it is dead (INDEX_NONE: not known, or gone with another species).
	TMap<int32, int32> LostSides;
	for (const int32 Id : LostParents.Ids)
	{
		const float* Genes = LostParents.Find(Id);
		LostSides.Add(Id, GenomeDistance(Genes, Groups.Centre[1]) < GenomeDistance(Genes, Groups.Centre[0]) ? 1 : 0);
	}
	auto SideOf = [&Sides, &LostSides](int32 ParentId)
	{
		const uint8* Living = Sides.Find(ParentId);
		const int32* Lost = Living ? nullptr : LostSides.Find(ParentId);
		return Living ? static_cast<int32>(*Living) : Lost ? *Lost : INDEX_NONE;
	};
	for (int32 Member = 0; Member < Members.Num(); ++Member)
	{
		// A hybrid that lives, whatever has become of its parents.
		const FEvoCreature& C = Creatures[Members[Member]];
		const int32 First = SideOf(C.ParentId), Second = SideOf(C.OtherParentId);
		if (First != INDEX_NONE && Second != INDEX_NONE && First != Second)
		{
			++SpeciationDiagnostics.ParentBridge;
			SpeciationDiagnostics.LostParentBridge += !Sides.Contains(C.ParentId) || !Sides.Contains(C.OtherParentId);
			return true;
		}
		if (Groups.InSecond[Member])
		{
			continue;
		}
		// Two that could mate, within reach of each other.
		const TConstArrayView<int32> Around = Grid->GetNeighbors(C.Cell);
		for (int32 Other = 0; Other < Members.Num(); ++Other)
		{
			const FEvoCreature& Peer = Creatures[Members[Other]];
			if (Groups.InSecond[Other] && Peer.Layer == C.Layer && (Peer.Cell == C.Cell || Around.Contains(Peer.Cell)) && Compatible(C, Peer))
			{
				++(C.Layer == EvoCanopyLayer ? SpeciationDiagnostics.CanopyBridge : SpeciationDiagnostics.GroundBridge);
				return true;
			}
		}
	}
	return false;
}

// ------------------------------------------------------------------------------------------------ A new species

void UEvoSimulation::FoundDaughterSpecies(int32 SpeciesId, const TArray<int32>& Members, const FEvoPartition& Groups, const FEvoGroupProfile (&Profiles)[2], const FEvoGroupGap& Gap, EEvoSplitKind Kind)
{
	// The group farther from the founders becomes the daughter species; the one beyond a barrier does in any case.
	const FEvoGenome& Founder = Species[SpeciesId].FounderGenome;
	const bool bByRelief = Kind == EEvoSplitKind::Geographic || Kind == EEvoSplitKind::Island;
	const int32 Side = bByRelief || GenomeDistance(Groups.Centre[1], Founder.Genes) >= GenomeDistance(Groups.Centre[0], Founder.Genes) ? 1 : 0;
	const float* Centre = Groups.Centre[Side];
	const float* ParentCentre = Groups.Centre[1 - Side];
	FEvoGenome DaughterFounder = Founder;
	FMemory::Memcpy(DaughterFounder.Genes, Centre, sizeof(float) * EvoMaxGenes);
	for (int32 Module = 0; Module < GenomeConfig->NumModules(); ++Module)
	{
		DaughterFounder.SetModule(Module, FMath::RoundToInt(Profiles[Side].Modules[Module]));
	}
	const float HueShift = (Rng.FRand() < 0.5f ? -1.f : 1.f) * Config->DaughterHueShift * Rng.FRandRange(0.8f, 1.3f);
	DaughterFounder.Hue = FMath::Frac(Species[SpeciesId].MeanHue + HueShift + 1.f);

	const float Distance = GenomeDistance(Groups.Centre[0], Groups.Centre[1]);
	const int32 DaughterId = CreateSpecies(FText::GetEmpty(), DaughterFounder, Species[SpeciesId].Archetype, SpeciesId);
	Species[DaughterId].SplitKind = Kind;
	Species[DaughterId].SplitDistance = Distance;
	Species[DaughterId].SplitMorphology = Gap.Shape;
	Species[DaughterId].SplitBodyGap = Gap.Body;
	// Type specimen: the member closest to the centre of the daughter group.
	int32 Type = INDEX_NONE;
	float Closest = MAX_flt;
	for (int32 Member = 0; Member < Members.Num(); ++Member)
	{
		if (Groups.InSecond[Member] != Side)
		{
			continue;
		}
		FEvoCreature& C = Creatures[Members[Member]];
		C.SpeciesId = DaughterId;
		C.Genome.Hue = FMath::Frac(DaughterFounder.Hue + Rng.FRandRange(-0.01f, 0.01f) + 1.f);
		const float Away = GenomeDistance(C.Genome.Genes, Centre);
		if (Away < Closest)
		{
			Closest = Away;
			Type = Members[Member];
		}
	}
	if (Type != INDEX_NONE)
	{
		Species[DaughterId].TypeSpecimen = MakeSpecimen(Creatures[Type]);
		// The founder's body is a real one: rounded means of shapes could make a body that never lived.
		FEvoGenome& Founded = Species[DaughterId].FounderGenome;
		Founded.BodyGraph = Creatures[Type].Genome.BodyGraph;
		GenomeConfig->SyncBodyProjection(Founded);
	}
	const FEvoGroupProfile& Daughter = Profiles[Side];
	const FEvoGroupProfile& Mother = Profiles[1 - Side];
	UE_LOG(LogEvolution, Log, TEXT("Speciation: %s splits from %s (%d individuals, distance %.2f, %s; daughter / parent: canopy niche %.2f / %.2f, climbers %.2f / %.2f, climate %.1f / %.1f, temperament %.2f / %.2f, shape gap %.2f, body gap %.2f)"),
		*Species[DaughterId].Name.ToString(), *Species[SpeciesId].Name.ToString(), Groups.Count[Side], Distance,
		*StaticEnum<EEvoSplitKind>()->GetNameStringByValue(static_cast<int64>(Kind)),
		Daughter.Canopy, Mother.Canopy, Daughter.Climbers, Mother.Climbers, Daughter.Climate, Mother.Climate, Daughter.Temperament, Mother.Temperament, Gap.Shape, Gap.Body);
	UpdateStatistics(false);
	// The parent lost part of its population: keep its form at the moment of the split, and do not count the members that left as a collapse.
	RecordAncestorForm(Species[SpeciesId]);
	FEvoSpecies& Parent = Species[SpeciesId];
	Parent.RecentHighPopulation = FMath::Max(Parent.Population, Parent.RecentHighPopulation - Species[DaughterId].Population);
	RecordSpeciationEvent(DaughterId, SpeciesId, Members.Num(), Distance, ParentCentre, Centre);
	++SpeciationDiagnostics.Splits;
	OnSpeciation.Broadcast(DaughterId);
}

// ------------------------------------------------------------------------------------------------ Names

FText UEvoSimulation::GenerateSpeciesName(int32 ArchetypeIndex)
{
	return FText::AsCultureInvariant(ComposeSpeciesName(GetArchetype(ArchetypeIndex), [this](int32 Count) { return Rng.RandRange(0, Count - 1); }));
}

FString UEvoSimulation::ComposeSpeciesName(const UEvoSpeciesArchetype* Archetype, TFunctionRef<int32(int32)> Draw)
{
	static const TCHAR* DefaultStarts[] = { TEXT("Vel"), TEXT("Mor"), TEXT("Tal"), TEXT("Quen"), TEXT("Bri"), TEXT("Lum"), TEXT("Ost"), TEXT("Fen"), TEXT("Kar"), TEXT("Ny"), TEXT("Sol"), TEXT("Pim") };
	static const TCHAR* Middles[] = { TEXT("a"), TEXT("u"), TEXT("i"), TEXT("o"), TEXT("ae"), TEXT("ou"), TEXT("e") };
	static const TCHAR* DefaultEnds[] = { TEXT("pi"), TEXT("nok"), TEXT("lis"), TEXT("ran"), TEXT("bu"), TEXT("tel"), TEXT("mi"), TEXT("dor"), TEXT("ssa"), TEXT("ko") };

	// The order of the draws is part of every game already played.
	const FString Start = Archetype && Archetype->NameStarts.Num() > 0 ? Archetype->NameStarts[Draw(Archetype->NameStarts.Num())] : FString(DefaultStarts[Draw(UE_ARRAY_COUNT(DefaultStarts))]);
	const FString End = Archetype && Archetype->NameEnds.Num() > 0 ? Archetype->NameEnds[Draw(Archetype->NameEnds.Num())] : FString(DefaultEnds[Draw(UE_ARRAY_COUNT(DefaultEnds))]);
	const FString Middle = Middles[Draw(UE_ARRAY_COUNT(Middles))];
	return Start + Middle + End;
}
