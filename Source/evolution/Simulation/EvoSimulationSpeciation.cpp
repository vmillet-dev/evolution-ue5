// Evolution — when a species parts in two, and the names of the new ones.

#include "Simulation/EvoSimulation.h"
#include "Ecology/EvoFoodResource.h"
#include "Environment/EvoEnvironmentFactor.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Simulation/EvoHexGrid.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoSpeciesArchetype.h"

void UEvoSimulation::UpdateSpeciation()
{
	if (!GenomeConfig || GetLivingSpeciesCount(1) >= Config->MaxLivingSpecies)
	{
		return;
	}
	const int32 NumGenes = GenomeConfig->NumGenes();
	const int32 NumSpecies = Species.Num();

	// Flood fill the actual movement graph, then the dry land (including impassable ridges).
	// A small disconnected land mass is an island. A valley behind a ridge is not.
	TArray<int32> Region, Land, RegionSizes, LandSizes;
	auto Label = [&](bool bIncludePeaks, TArray<int32>& Labels, TArray<int32>& Sizes)
	{
		Labels.Init(INDEX_NONE, Grid->Num());
		TArray<int32> Queue;
		auto Visit = [&](int32 Cell)
		{
			if (Labels[Cell] == INDEX_NONE && (bIncludePeaks ? Altitude[Cell] >= 0.f : IsWalkable(Cell)))
			{
				Labels[Cell] = Sizes.Num();
				Queue.Add(Cell);
			}
		};
		for (int32 Cell = 0; Cell < Grid->Num(); ++Cell)
		{
			Queue.Reset();
			Visit(Cell);
			for (int32 I = 0; I < Queue.Num(); ++I)
			{
				for (int32 N : Grid->GetNeighbors(Queue[I])) { Visit(N); }
			}
			if (!Queue.IsEmpty()) { Sizes.Add(Queue.Num()); }
		}
	};

	// Members of each species. The dead without a living young have nothing left to tell.
	TArray<TArray<int32>> Members;
	Members.SetNum(NumSpecies);
	TSet<int32> Parents;
	for (int32 Index = 0; Index < Creatures.Num(); ++Index)
	{
		const FEvoCreature& C = Creatures[Index];
		if (!C.bAlive) { continue; }
		Parents.Add(C.ParentId);
		Parents.Add(C.OtherParentId);
		if (Members.IsValidIndex(C.SpeciesId))
		{
			Members[C.SpeciesId].Add(Index);
		}
	}
	LostParents.KeepOnly(Parents);

	for (int32 SpeciesId = 0; SpeciesId < NumSpecies; ++SpeciesId)
	{
		const TArray<int32>& Group = Members[SpeciesId];
		if (Group.Num() < Config->MinSpeciationPopulation)
		{
			continue;
		}
		FEvoSpeciationDiagnostics& Diagnostics = SpeciationDiagnostics;
		++Diagnostics.Checks;

		if (Region.IsEmpty())
		{
			Label(false, Region, RegionSizes);
			Label(true, Land, LandSizes);
		}
		const int32 MinCount = FMath::Max(4, FMath::CeilToInt(Group.Num() * Config->MinSplitFraction));
		TArray<int32> Counts;
		Counts.SetNumZeroed(RegionSizes.Num());
		int32 LandResidents = 0;
		for (int32 I : Group)
		{
			const int32 R = Region[Creatures[I].Cell];
			if (Counts.IsValidIndex(R)) { ++Counts[R]; ++LandResidents; }
		}
		int32 Separate = INDEX_NONE;
		for (int32 R = 0; R < Counts.Num(); ++R)
		{
			if (Counts[R] >= MinCount && LandResidents - Counts[R] >= MinCount
				&& (Separate == INDEX_NONE || Counts[R] < Counts[Separate])) { Separate = R; }
		}

		// Once the barrier is actually used, require the same gene-flow test as on continuous terrain.
		if (LandResidents < Group.Num()) { Separate = INDEX_NONE; }

		// Two-means clustering on the genes: seeds are the individual farthest from the mean and
		// the one farthest from that first seed. Separated populations drift apart and split here.
		const FEvoGeneVector& Mean = Species[SpeciesId].GeneMean;
		int32 SeedA = Group[0];
		float Far = -1.f;
		for (const int32 Index : Group)
		{
			const float D = GenomeDistance(Creatures[Index].Genome.Genes, Mean.Values);
			if (D > Far) { Far = D; SeedA = Index; }
		}
		int32 SeedB = Group[0];
		Far = -1.f;
		for (const int32 Index : Group)
		{
			const float D = GenomeDistance(Creatures[Index].Genome, Creatures[SeedA].Genome);
			if (D > Far) { Far = D; SeedB = Index; }
		}

		float CenterA[EvoMaxGenes], CenterB[EvoMaxGenes];
		FMemory::Memcpy(CenterA, Creatures[SeedA].Genome.Genes, sizeof(CenterA));
		FMemory::Memcpy(CenterB, Creatures[SeedB].Genome.Genes, sizeof(CenterB));
		TArray<uint8> InB;
		InB.Init(0, Group.Num());
		int32 CountB = 0;
		for (int32 Iteration = 0; Iteration < (Separate == INDEX_NONE ? 4 : 1); ++Iteration)
		{
			double SumA[EvoMaxGenes] = {}, SumB[EvoMaxGenes] = {};
			CountB = 0;
			for (int32 K = 0; K < Group.Num(); ++K)
			{
				const float* Genes = Creatures[Group[K]].Genome.Genes;
				InB[K] = Separate != INDEX_NONE ? Region[Creatures[Group[K]].Cell] == Separate
					: GenomeDistance(Genes, CenterB) < GenomeDistance(Genes, CenterA);
				CountB += InB[K];
				double* Sum = InB[K] ? SumB : SumA;
				for (int32 G = 0; G < NumGenes; ++G) { Sum[G] += Genes[G]; }
			}
			const int32 CountA = Group.Num() - CountB;
			if (CountA == 0 || CountB == 0)
			{
				break;
			}
			for (int32 G = 0; G < NumGenes; ++G)
			{
				CenterA[G] = static_cast<float>(SumA[G] / CountA);
				CenterB[G] = static_cast<float>(SumB[G] / CountB);
			}
		}

		const int32 CountA = Group.Num() - CountB;
		if (CountA < MinCount || CountB < MinCount || GenomeDistance(CenterA, CenterB) < Config->SpeciationDistance)
		{
			++Diagnostics.Close;
			continue;
		}

		struct FProfile
		{
			float Modules[EvoMaxModules] = {};
			float Canopy = 0.f, Climbers = 0.f, Climate = 0.f, Comfort = 0.f, Temperament = 0.f;
			/** Developed body (phase 7B): bearing pairs, traction, uprightness, expressed pairs. */
			float Bearing = 0.f, Traction = 0.f, Upright = 0.f, Expressed = 0.f;
			/** Share of the members with access to each layer where they stand, and their diet on the foods within reach. */
			float Access[EvoLayerCount] = {};
			float Diet[EvoMaxFoods] = {};
			TSet<int32> Lands;
		} Profile[2];
		const int32 NumFoods = FMath::Min(Foods.Num(), EvoMaxFoods);
		for (int32 K = 0; K < Group.Num(); ++K)
		{
			const FEvoCreature& C = Creatures[Group[K]];
			FProfile& P = Profile[InB[K]];
			const float Weight = 1.f / (InB[K] ? CountB : CountA);
			P.Lands.Add(Land[C.Cell]);
			const bool bCanopyNiche = Config->bNicheFromAccess ? CanClimb(C.Phenotype) && HasCanopy(C.Cell)
				: C.Layer == static_cast<uint8>(EEvoHabitatLayer::Canopy);
			P.Canopy += bCanopyNiche ? Weight : 0.f;
			for (uint8 L = 0; L < EvoLayerCount; ++L)
			{
				const bool bAccess = L == static_cast<uint8>(EEvoHabitatLayer::Canopy) ? bCanopyNiche
					: (Config->bNicheFromAccess ? CanOccupy(C, C.Cell, L) : C.Layer == L);
				P.Access[L] += bAccess ? Weight : 0.f;
			}
			// What this body would eat here: the energy of each food within its reach, as shares.
			float Values[EvoMaxFoods] = {};
			float Total = 0.f;
			for (int32 F = 0; F < NumFoods; ++F)
			{
				if (GetFoodLayer(F)[C.Cell] > 0.f && CanOccupy(C, C.Cell, static_cast<uint8>(Foods[F]->Layer)))
				{
					Values[F] = GetFoodValue(C.Phenotype, C.Archetype, F);
					Total += Values[F];
				}
			}
			for (int32 F = 0; F < NumFoods && Total > 0.f; ++F) { P.Diet[F] += Values[F] / Total * Weight; }
			P.Climbers += CanClimb(C.Phenotype) ? Weight : 0.f;
			P.Climate += Temperature[C.Cell] * Weight;
			P.Temperament += C.Phenotype.Sociability * Weight;
			if (TemperatureFactor != INDEX_NONE)
			{
				const FEvoToleranceWindow& Window = C.Phenotype.Tolerance[TemperatureFactor];
				P.Comfort += 0.5f * (Window.Low + Window.High) * Weight;
			}
			for (int32 M = 0; M < GenomeConfig->NumModules(); ++M) { P.Modules[M] += C.Genome.GetModule(M) * Weight; }
			const FEvoDevelopedBody& D = C.Phenotype.Developed;
			P.Bearing += D.BearingPairs * Weight;
			P.Traction += D.Traction * Weight;
			P.Upright += D.Uprightness * Weight;
			P.Expressed += D.ExpressedPairs * Weight;
		}
		const FProfile& A = Profile[0];
		const FProfile& B = Profile[1];
		float Shape = 0.f;
		// Visible body: size, coat, and the body plan's segment lengths (legs, trunk, neck, tail).
		const FEvoBodyPlanTuning& Plan = GenomeConfig->BodyPlan;
		for (FName Id : { GenomeConfig->SizeGene, FName("Fur"), Plan.LegLengthTrait, FName("Pigment"), Plan.BodyLengthTrait, Plan.NeckLengthTrait, Plan.TailLengthTrait })
		{
			const int32 G = GenomeConfig->FindGene(Id);
			if (G != INDEX_NONE) { Shape = FMath::Max(Shape, FMath::Abs(CenterA[G] - CenterB[G])); }
		}
		for (int32 M = 0; M < GenomeConfig->NumModules(); ++M)
		{
			const FEvoModuleDefinition& Def = GenomeConfig->Modules[M];
			Shape = FMath::Max(Shape, FMath::Abs(A.Modules[M] - B.Modules[M]) / FMath::Max(1, Def.MaxLevel - Def.MinLevel));
		}
		// Divergence of the developed bodies, measured apart (it does not decide a split yet: instruction 7B, B4.4).
		const float BodyGap = FMath::Max(FMath::Max(FMath::Abs(A.Bearing - B.Bearing) / 4.f, FMath::Abs(A.Traction - B.Traction)),
			FMath::Max(FMath::Abs(A.Upright - B.Upright), FMath::Abs(A.Expressed - B.Expressed) / 8.f));
		const bool bClimate = FMath::Abs(A.Climate - B.Climate) >= Config->ThermalGap
			&& (A.Comfort - B.Comfort) * FMath::Sign(A.Climate - B.Climate) >= Config->ThermalGap * 0.5f;
		bool bNiche = FMath::Abs(A.Canopy - B.Canopy) >= Config->CanopyGap;
		// Every layer counts like the canopy (burrows, water, seabed, air, undergrowth), and so does a local diet apart.
		bool bLayerNiche = false;
		for (int32 L = 0; L < EvoLayerCount && Config->bNicheAllLayers; ++L)
		{
			bLayerNiche |= L != static_cast<int32>(EEvoHabitatLayer::Canopy) && FMath::Abs(A.Access[L] - B.Access[L]) >= Config->CanopyGap;
		}
		double Dot = 0.0, NormA = 0.0, NormB = 0.0;
		for (int32 F = 0; F < NumFoods; ++F) { Dot += A.Diet[F] * B.Diet[F]; NormA += A.Diet[F] * A.Diet[F]; NormB += B.Diet[F] * B.Diet[F]; }
		const float Overlap = NormA > 0.0 && NormB > 0.0 ? static_cast<float>(Dot / FMath::Sqrt(NormA * NormB)) : 1.f;
		const bool bDietNiche = Config->NicheDietOverlap > 0.f && Overlap < Config->NicheDietOverlap;
		Diagnostics.LayerNiche += bLayerNiche && !bNiche;
		Diagnostics.DietNiche += bDietNiche && !bNiche && !bLayerNiche;
		bNiche |= bLayerNiche || bDietNiche;
		const float CanopyGap = FMath::Abs(A.Canopy - B.Canopy), ClimberGap = FMath::Abs(A.Climbers - B.Climbers);
		Diagnostics.CanopyGapSum += CanopyGap;
		Diagnostics.ClimberGapSum += ClimberGap;
		Diagnostics.MaxCanopyGap = FMath::Max(Diagnostics.MaxCanopyGap, CanopyGap);
		Diagnostics.MaxClimberGap = FMath::Max(Diagnostics.MaxClimberGap, ClimberGap);
		Diagnostics.Niche += bNiche;
		Diagnostics.NicheClimatic += bNiche && bClimate;
		Diagnostics.ClimberNiche += ClimberGap >= Config->CanopyGap;
		if (Shape < Config->MorphologyGap && !bClimate && !bNiche) { ++Diagnostics.NoCriterion; continue; }

		EEvoSplitKind Kind;
		if (Separate != INDEX_NONE)
		{
			const int32 Island = *B.Lands.CreateConstIterator();
			Kind = LandSizes.IsValidIndex(Island) && !A.Lands.Contains(Island) && LandSizes[Island] <= Config->IslandSize
				? EEvoSplitKind::Island : EEvoSplitKind::Geographic;
		}
		else
		{
			// On connected terrain a genetic cluster alone is insufficient. Veto a split if the groups
			// exchange genes: realized hybrids above MaxHybridShare, or else any hybrid or any compatible
			// neighbouring pair.
			TMap<int32, uint8> ById;
			for (int32 K = 0; K < Group.Num(); ++K) { ById.Add(Creatures[Group[K]].Id, InB[K]); }
			// Realized gene flow: the share of the members with both parents alive whose parents belong to
			// different groups.
			int32 Families = 0, Hybrids = 0;
			for (int32 K = 0; K < Group.Num(); ++K)
			{
				const uint8* First = ById.Find(Creatures[Group[K]].ParentId);
				const uint8* Second = ById.Find(Creatures[Group[K]].OtherParentId);
				if (First && Second) { ++Families; Hybrids += *First != *Second; }
			}
			if (Families > 0)
			{
				const float Share = static_cast<float>(Hybrids) / Families;
				Diagnostics.HybridShareSum += Share;
				// Under random mating between the two groups: 2 pA pB.
				Diagnostics.RandomHybridShareSum += 2.f * CountA * CountB / FMath::Square(static_cast<float>(Group.Num()));
				++Diagnostics.HybridSamples;
				if (ClimberGap >= Config->CanopyGap) { Diagnostics.ClimberHybridShareSum += Share; ++Diagnostics.ClimberHybridSamples; }
			}
			bool bExchange = false;
			if (Config->MaxHybridShare >= 0.f)
			{
				bExchange = Families < Config->MinHybridFamilies || Hybrids > Config->MaxHybridShare * Families;
				Diagnostics.HybridVeto += bExchange;
			}
			// The group of a parent: its own while it lives here, that of its genes once it is dead (INDEX_NONE: not known, or gone with another species).
			TMap<int32, int32> LostSides;
			for (const int32 Id : LostParents.Ids)
			{
				const float* Genes = LostParents.Find(Id);
				LostSides.Add(Id, GenomeDistance(Genes, CenterB) < GenomeDistance(Genes, CenterA) ? 1 : 0);
			}
			auto SideOf = [&ById, &LostSides](int32 ParentId)
			{
				const uint8* Living = ById.Find(ParentId);
				const int32* Lost = Living ? nullptr : LostSides.Find(ParentId);
				return Living ? static_cast<int32>(*Living) : Lost ? *Lost : INDEX_NONE;
			};
			for (int32 K = 0; K < Group.Num() && !bExchange && Config->MaxHybridShare < 0.f; ++K)
			{
				const FEvoCreature& C = Creatures[Group[K]];
				const int32 First = SideOf(C.ParentId), Second = SideOf(C.OtherParentId);
				if (First != INDEX_NONE && Second != INDEX_NONE && First != Second)
				{
					bExchange = true;
					++Diagnostics.ParentBridge;
					Diagnostics.LostParentBridge += !ById.Contains(C.ParentId) || !ById.Contains(C.OtherParentId);
					break;
				}
				if (InB[K]) { continue; }
				const auto Adjacent = Grid->GetNeighbors(C.Cell);
				for (int32 J = 0; J < Group.Num(); ++J)
				{
					if (!InB[J]) { continue; }
					const FEvoCreature& Peer = Creatures[Group[J]];
					if (Peer.Layer == C.Layer && (Peer.Cell == C.Cell || Adjacent.Contains(Peer.Cell)) && Compatible(C, Peer))
					{
						bExchange = true;
						++(C.Layer == static_cast<uint8>(EEvoHabitatLayer::Canopy) ? Diagnostics.CanopyBridge : Diagnostics.GroundBridge);
						break;
					}
				}
			}
			if (bExchange) { Diagnostics.NicheBridged += bNiche; continue; }
			if (bClimate) { Kind = EEvoSplitKind::Climatic; }
			else if (bNiche) { Kind = EEvoSplitKind::Ecological; }
			else if (FMath::Abs(A.Temperament - B.Temperament) > Config->MateTemperamentGap) { Kind = EEvoSplitKind::Behavioural; }
			else { ++Diagnostics.NoKind; continue; }
		}

		// The group farther from the founders becomes the daughter species.
		const FEvoGenome& Founder = Species[SpeciesId].FounderGenome;
		const bool bDaughterIsB = Separate != INDEX_NONE || GenomeDistance(CenterB, Founder.Genes) >= GenomeDistance(CenterA, Founder.Genes);
		FEvoGenome DaughterFounder = Founder;
		FMemory::Memcpy(DaughterFounder.Genes, bDaughterIsB ? CenterB : CenterA, sizeof(float) * EvoMaxGenes);
		for (int32 M = 0; M < GenomeConfig->NumModules(); ++M)
		{
			DaughterFounder.SetModule(M, FMath::RoundToInt(Profile[bDaughterIsB].Modules[M]));
		}
		const float HueShift = (Rng.FRand() < 0.5f ? -1.f : 1.f) * Config->DaughterHueShift * Rng.FRandRange(0.8f, 1.3f);
		DaughterFounder.Hue = FMath::Frac(Species[SpeciesId].MeanHue + HueShift + 1.f);

		const int32 DaughterId = CreateSpecies(FText::GetEmpty(), DaughterFounder, Species[SpeciesId].Archetype, SpeciesId);
		Species[DaughterId].SplitKind = Kind;
		Species[DaughterId].SplitDistance = GenomeDistance(CenterA, CenterB);
		Species[DaughterId].SplitMorphology = Shape;
		Species[DaughterId].SplitBodyGap = BodyGap;
		const float* DaughterCenter = bDaughterIsB ? CenterB : CenterA;
		int32 TypeIndex = INDEX_NONE;
		float TypeDistance = MAX_flt;
		for (int32 K = 0; K < Group.Num(); ++K)
		{
			if ((InB[K] != 0) == bDaughterIsB)
			{
				FEvoCreature& C = Creatures[Group[K]];
				C.SpeciesId = DaughterId;
				C.Genome.Hue = FMath::Frac(DaughterFounder.Hue + Rng.FRandRange(-0.01f, 0.01f) + 1.f);
				// Type specimen: the member closest to the centre of the daughter group.
				const float Distance = GenomeDistance(C.Genome.Genes, DaughterCenter);
				if (Distance < TypeDistance)
				{
					TypeDistance = Distance;
					TypeIndex = Group[K];
				}
			}
		}
		if (TypeIndex != INDEX_NONE)
		{
			Species[DaughterId].TypeSpecimen = MakeSpecimen(Creatures[TypeIndex]);
			// The founder's body is a real one: rounded means of shapes could make a body that never lived.
			FEvoGenome& Founded = Species[DaughterId].FounderGenome;
			Founded.BodyGraph = Creatures[TypeIndex].Genome.BodyGraph;
			GenomeConfig->SyncBodyProjection(Founded);
		}
		const float Distance = GenomeDistance(CenterA, CenterB);
		UE_LOG(LogEvolution, Log, TEXT("Speciation: %s splits from %s (%d individuals, distance %.2f, %s; daughter / parent: canopy niche %.2f / %.2f, climbers %.2f / %.2f, climate %.1f / %.1f, temperament %.2f / %.2f, shape gap %.2f, body gap %.2f)"),
			*Species[DaughterId].Name.ToString(), *Species[SpeciesId].Name.ToString(), bDaughterIsB ? CountB : CountA, Distance,
			*StaticEnum<EEvoSplitKind>()->GetNameStringByValue(static_cast<int64>(Kind)),
			Profile[bDaughterIsB].Canopy, Profile[!bDaughterIsB].Canopy, Profile[bDaughterIsB].Climbers, Profile[!bDaughterIsB].Climbers,
			Profile[bDaughterIsB].Climate, Profile[!bDaughterIsB].Climate, Profile[bDaughterIsB].Temperament, Profile[!bDaughterIsB].Temperament, Shape, BodyGap);
		UpdateStatistics(false);
		// The parent lost part of its population: keep its form at the moment of the split, and do not
		// count the members that left as a collapse.
		RecordAncestorForm(Species[SpeciesId]);
		FEvoSpecies& Parent = Species[SpeciesId];
		Parent.RecentHighPopulation = FMath::Max(Parent.Population, Parent.RecentHighPopulation - Species[DaughterId].Population);
		RecordSpeciationEvent(DaughterId, SpeciesId, Group.Num(), Distance, bDaughterIsB ? CenterA : CenterB, DaughterCenter);
		++Diagnostics.Splits;
		OnSpeciation.Broadcast(DaughterId);

		// One split per check keeps the journal readable.
		return;
	}
}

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
