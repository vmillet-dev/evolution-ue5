// Evolution — species statistics, history curves, names and save snapshots.

#include "Simulation/EvoSimulationSubsystem.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Simulation/EvoLevelDefinition.h"
#include "Simulation/EvoHexGrid.h"
#include "Environment/EvoEnvironmentFactor.h"
#include "Simulation/EvoSpeciesArchetype.h"
#include "Ecology/EvoFoodResource.h"

void UEvoSimulationSubsystem::UpdateStatistics(bool bRecordHistory)
{
	struct FAccumulator
	{
		int32 Count = 0;
		double Sum[EvoMaxGenes] = {};
		double SumSq[EvoMaxGenes] = {};
		float Min[EvoMaxGenes];
		float Max[EvoMaxGenes];
		double ModuleSum[EvoMaxModules] = {};
		double TraitSum[EvoMaxTraits] = {};
		double HueX = 0.0;
		double HueY = 0.0;
		double Cold = 0.0;
		double Heat = 0.0;
		float BestCold = MAX_flt;
		float BestHeat = -MAX_flt;
		double Litter = 0.0;
		double Low[EvoMaxFactors] = {};
		double High[EvoMaxFactors] = {};
		int32 Canopy = 0;

		FAccumulator()
		{
			for (int32 G = 0; G < EvoMaxGenes; ++G) { Min[G] = 1.f; Max[G] = 0.f; }
		}
	};

	const int32 NumGenes = GenomeConfig->NumGenes();
	const int32 NumModules = GenomeConfig->NumModules();
	const int32 LegsModule = GenomeConfig->GetLegsModuleIndex();
	const int32 NumTraits = GenomeConfig->NumTraits();
	TArray<FAccumulator> Acc;
	Acc.SetNum(Species.Num());
	for (const FEvoCreature& C : Creatures)
	{
		if (!C.bAlive || !Acc.IsValidIndex(C.SpeciesId))
		{
			continue;
		}
		FAccumulator& A = Acc[C.SpeciesId];
		++A.Count;
		A.Canopy += C.Layer == static_cast<uint8>(EEvoHabitatLayer::Canopy) ? 1 : 0;
		for (int32 G = 0; G < NumGenes; ++G)
		{
			const float V = C.Genome.Genes[G];
			A.Sum[G] += V;
			A.SumSq[G] += V * V;
			A.Min[G] = FMath::Min(A.Min[G], V);
			A.Max[G] = FMath::Max(A.Max[G], V);
		}
		for (int32 M = 0; M < NumModules; ++M)
		{
			A.ModuleSum[M] += C.Genome.GetModule(M);
		}
		for (int32 T = 0; T < NumTraits; ++T)
		{
			A.TraitSum[T] += C.Phenotype.Traits[T];
		}
		A.HueX += FMath::Cos(C.Genome.Hue * 2.f * PI);
		A.HueY += FMath::Sin(C.Genome.Hue * 2.f * PI);
		A.Litter += C.Phenotype.LitterSize;
		for (int32 F = 0; F < Factors.Num(); ++F)
		{
			A.Low[F] += C.Phenotype.Tolerance[F].Low;
			A.High[F] += C.Phenotype.Tolerance[F].High;
		}
		if (TemperatureFactor != INDEX_NONE)
		{
			const FEvoToleranceWindow& Range = C.Phenotype.Tolerance[TemperatureFactor];
			A.Cold += Range.Low;
			A.Heat += Range.High;
			A.BestCold = FMath::Min(A.BestCold, Range.Low);
			A.BestHeat = FMath::Max(A.BestHeat, Range.High);
		}
	}

	TArray<int32> NewlyExtinct;
	for (int32 Id = 0; Id < Species.Num(); ++Id)
	{
		FEvoSpecies& S = Species[Id];
		const FAccumulator& A = Acc[Id];
		S.Population = A.Count;
		S.PeakPopulation = FMath::Max(S.PeakPopulation, A.Count);
		S.CanopyPopulation = A.Canopy;

		if (A.Count > 0)
		{
			const double InvCount = 1.0 / A.Count;
			for (int32 G = 0; G < NumGenes; ++G)
			{
				const double Mean = A.Sum[G] * InvCount;
				S.GeneMean.Values[G] = static_cast<float>(Mean);
				S.GeneStdDev.Values[G] = static_cast<float>(FMath::Sqrt(FMath::Max(0.0, A.SumSq[G] * InvCount - Mean * Mean)));
				S.GeneMin.Values[G] = A.Min[G];
				S.GeneMax.Values[G] = A.Max[G];
			}
			S.ModuleMean.SetNum(NumModules);
			for (int32 M = 0; M < NumModules; ++M)
			{
				S.ModuleMean[M] = static_cast<float>(A.ModuleSum[M] * InvCount);
			}
			S.MeanLegPairs = S.ModuleMean.IsValidIndex(LegsModule) ? S.ModuleMean[LegsModule] : 2.f;
			S.TraitMean.SetNum(NumTraits);
			for (int32 T = 0; T < NumTraits; ++T)
			{
				S.TraitMean[T] = static_cast<float>(A.TraitSum[T] * InvCount);
			}
			S.MeanHue = FMath::Frac(static_cast<float>(FMath::Atan2(A.HueY, A.HueX) / (2.0 * PI)) + 1.f);
			S.MeanColdLimit = static_cast<float>(A.Cold * InvCount);
			S.MeanHeatLimit = static_cast<float>(A.Heat * InvCount);
			S.BestColdLimit = A.BestCold;
			S.BestHeatLimit = A.BestHeat;
			S.MeanLitterSize = static_cast<float>(A.Litter * InvCount);
			S.MeanToleranceLow.SetNum(Factors.Num());
			S.MeanToleranceHigh.SetNum(Factors.Num());
			for (int32 F = 0; F < Factors.Num(); ++F)
			{
				S.MeanToleranceLow[F] = static_cast<float>(A.Low[F] * InvCount);
				S.MeanToleranceHigh[F] = static_cast<float>(A.High[F] * InvCount);
			}

			// Lineage records: first time at each population milestone, average form every so often.
			const TArray<int32>& Milestones = Config->PopulationMilestones;
			while (Milestones.IsValidIndex(S.PopulationMilestonesReached) && A.Count >= Milestones[S.PopulationMilestonesReached])
			{
				AddLineageEvent(S, EEvoLineageEventType::PopulationMilestone, INDEX_NONE, INDEX_NONE, Milestones[S.PopulationMilestonesReached]);
				// A daughter species born with its members is not a milestone (FoundedTime is a float).
				if (static_cast<float>(SimTime) > S.FoundedTime)
				{
					RecordMilestoneEvent(S, EEvoEventType::PopulationMilestone, Milestones[S.PopulationMilestonesReached]);
				}
				++S.PopulationMilestonesReached;
			}
			// Event detection starts with the first individuals (a collapse is measured from them).
			InitializeEventWatch(S);
			DetectMilestoneEvents(S);
			if (S.AncestorForms.Num() == 0 || SimTime - S.AncestorForms.Last().Time >= FMath::Max(S.AncestorFormInterval, 1.f))
			{
				RecordAncestorForm(S);
			}
		}
		else if (!S.bExtinct && S.TotalBirths > 0)
		{
			S.bExtinct = true;
			S.ExtinctTime = static_cast<float>(SimTime);
			NewlyExtinct.Add(Id);
			// The means still describe the last living individuals: keep that last form.
			AddLineageEvent(S, EEvoLineageEventType::Extinct);
			RecordAncestorForm(S);
		}
	}

	if (bRecordHistory)
	{
				bool bNeedsCompaction = false;
		for (FEvoSpecies& S : Species)
		{
			if (S.bExtinct && S.PopulationHistory.Num() > 0 && S.PopulationHistory.Last() == 0.f)
			{
				continue;
			}
			S.PopulationHistory.Add(static_cast<float>(S.Population));
			S.GeneHistory.Add(S.GeneMean);
			bNeedsCompaction |= S.PopulationHistory.Num() > Config->MaxHistorySamples;
		}

		// Keep curves bounded: halve the resolution of every species at once so they stay aligned.
		if (bNeedsCompaction)
		{
			for (FEvoSpecies& S : Species)
			{
				const int32 Half = S.PopulationHistory.Num() / 2;
				for (int32 I = 0; I < Half; ++I)
				{
					S.PopulationHistory[I] = 0.5f * (S.PopulationHistory[2 * I] + S.PopulationHistory[2 * I + 1]);
					for (int32 G = 0; G < NumGenes; ++G)
					{
						S.GeneHistory[I].Values[G] = 0.5f * (S.GeneHistory[2 * I].Values[G] + S.GeneHistory[2 * I + 1].Values[G]);
					}
				}
				S.PopulationHistory.SetNum(Half);
				S.GeneHistory.SetNum(Half);
				S.HistorySampleInterval *= 2.f;
			}
			CurrentHistoryInterval *= 2.f;
		}
		NextHistoryTime = SimTime + CurrentHistoryInterval;
	}

	for (const int32 Id : NewlyExtinct)
	{
		UE_LOG(LogEvolution, Log, TEXT("Species %s is extinct"), *Species[Id].Name.ToString());
		RecordExtinctionEvent(Species[Id]);
		OnSpeciesExtinct.Broadcast(Id);
	}
	OnStatisticsUpdated.Broadcast();
}

void UEvoSimulationSubsystem::UpdateSpeciation()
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

FText UEvoSimulationSubsystem::GenerateSpeciesName(int32 ArchetypeIndex)
{
	return FText::AsCultureInvariant(ComposeSpeciesName(GetArchetype(ArchetypeIndex), [this](int32 Count) { return Rng.RandRange(0, Count - 1); }));
}

FString UEvoSimulationSubsystem::ComposeSpeciesName(const UEvoSpeciesArchetype* Archetype, TFunctionRef<int32(int32)> Draw)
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

void UEvoSimulationSubsystem::ResetSelectionTally(FEvoSpecies& S) const
{
	S.SelectionTally = FEvoSelectionTally();
	S.SelectionTally.StartTime = SimTime;
	S.SelectionTally.Deaths.Init(0, EvoDeath::NumCauses());
}

void UEvoSimulationSubsystem::UpdateSelectionReports()
{
	// Individuals per species and biome (colonisations).
	TArray<int32> BiomeCounts;
	BiomeCounts.SetNumZeroed(Species.Num() * EvoBiomeCount);
	for (const FEvoCreature& C : Creatures)
	{
		if (C.bAlive && Species.IsValidIndex(C.SpeciesId) && Biome.IsValidIndex(C.Cell) && Biome[C.Cell] < EvoBiomeCount)
		{
			++BiomeCounts[C.SpeciesId * EvoBiomeCount + Biome[C.Cell]];
		}
	}
	for (FEvoSpecies& S : Species)
	{
		// Extinct species keep their last report.
		if (S.SelectionTally.CreatureSeconds > 0.0)
		{
			const FEvoSelectionReport Previous = MoveTemp(S.SelectionReport);
			S.SelectionReport = BuildSelectionReport(S);
			// Before the tally is reset: the events read the window's kills.
			DetectReportEvents(S, Previous, BiomeCounts);
		}
		ResetSelectionTally(S);
	}
}

FEvoSelectionReport UEvoSimulationSubsystem::BuildSelectionReport(const FEvoSpecies& S) const
{
	const FEvoSelectionTally& T = S.SelectionTally;
	FEvoSelectionReport R;
	const double Lived = FMath::Max(T.CreatureSeconds, 1e-6);
	auto DeathsOf = [&T](int32 Cause) { return T.Deaths.IsValidIndex(Cause) ? T.Deaths[Cause] : 0; };
	// Deaths of those born only: a conception that did not develop changes no population (its own pressure below).
	for (int32 Cause = 0; Cause < T.Deaths.Num(); ++Cause)
	{
		R.Deaths += Cause == EvoDeath::Development() ? 0 : T.Deaths[Cause];
	}
	R.StartTime = static_cast<float>(T.StartTime);
	R.WindowSeconds = static_cast<float>(SimTime - T.StartTime);
	R.MeanPopulation = static_cast<float>(Lived / FMath::Max(SimTime - T.StartTime, 1e-6));
	R.Births = T.Births;
	R.SampleEvents = R.Births + R.Deaths;
	R.GrowthPerMinute = static_cast<float>((R.Births - R.Deaths) / FMath::Max(R.MeanPopulation, 1.f) / FMath::Max(R.WindowSeconds, 1e-3f) * 60.0);
	R.MeanLifespan = static_cast<float>(T.LifespanSeconds / Lived);
	// Lifetime risk: death rate per individual and per second, over a natural lifespan.
	auto Risk = [&R, Lived](int32 Deaths) { return static_cast<float>(Deaths / Lived * R.MeanLifespan); };
	R.OldAgeRisk = Risk(DeathsOf(EvoDeath::Fixed(EEvoDeathCause::OldAge)));

	R.FoodEnergy = static_cast<float>(T.FoodEnergy / Lived);
	static_assert(sizeof(R.LocalDiet) == sizeof(T.LocalDiet));
	FMemory::Memcpy(R.LocalDiet, T.LocalDiet, sizeof(R.LocalDiet));
	R.FruitEnergy = static_cast<float>(T.FruitEnergy / Lived);
	R.MeatEnergy = static_cast<float>(T.MeatEnergy / Lived);
	R.Hunts = T.Hunts;
	R.Kills = T.Kills;
	R.AttacksSuffered = T.AttacksSuffered;
	R.Escapes = T.Escapes;
	for (int32 F = 0; F < Foods.Num(); ++F)
	{
		R.FoodSources.Add(static_cast<float>(T.FoodSources[F] / Lived));
	}
	R.BasalBurn = static_cast<float>(T.BasalBurn / Lived);
	R.MoveBurn = static_cast<float>(T.MoveBurn / Lived);
	R.ReproductionCost = static_cast<float>(T.ReproductionCost / Lived);
	double EnvironmentBurn = 0.0;
	for (const double Burn : T.FactorBurn)
	{
		EnvironmentBurn += Burn;
	}
	R.EnvironmentBurn = static_cast<float>(EnvironmentBurn / Lived);

	auto Classify = [this](FEvoSelectionPressure& P, bool bCanBeFavorable)
	{
		P.Impact = P.Severity >= Config->VeryUnfavorableSeverity ? EEvoPressureImpact::VeryUnfavorable
			: P.Severity >= Config->UnfavorableSeverity ? EEvoPressureImpact::Unfavorable
			: (bCanBeFavorable && P.Severity <= Config->FavorableSeverity) ? EEvoPressureImpact::Favorable
			: EEvoPressureImpact::Neutral;
	};
	auto Add = [&R](EEvoSelectionPressure Kind, const FText& Name) -> FEvoSelectionPressure&
	{
		FEvoSelectionPressure& P = R.Pressures.AddDefaulted_GetRef();
		P.Kind = Kind;
		P.DisplayName = Name;
		return P;
	};

	// Environment factors: deaths from stress on both sides, plus the energy burnt away from comfort.
	for (int32 F = 0; F < FMath::Min(Factors.Num(), EvoMaxFactors); ++F)
	{
		FEvoSelectionPressure& P = Add(EEvoSelectionPressure::Environment, Factors[F] ? Factors[F]->DisplayName : FText::GetEmpty());
		P.FactorIndex = F;
		P.Deaths = DeathsOf(EvoDeath::Environment(F, false)) + DeathsOf(EvoDeath::Environment(F, true));
		P.LifetimeRisk = Risk(P.Deaths);
		P.EnergyCost = static_cast<float>(T.FactorBurn[F] / FMath::Max(T.BasalBurn, 1e-6));
		P.Severity = P.LifetimeRisk + P.EnergyCost;
		Classify(P, true);
	}

	FEvoSelectionPressure& Food = Add(EEvoSelectionPressure::Food, NSLOCTEXT("EvoSelection", "Food", "Food"));
	Food.Deaths = DeathsOf(EvoDeath::Fixed(EEvoDeathCause::Starvation));
	Food.LifetimeRisk = Risk(Food.Deaths);
	Food.Severity = Food.LifetimeRisk;
	Classify(Food, true);

	// Predation: favourable only when the species is attacked and escapes most attacks.
	FEvoSelectionPressure& Predation = Add(EEvoSelectionPressure::Predation, NSLOCTEXT("EvoSelection", "Predation", "Predation"));
	Predation.Deaths = DeathsOf(EvoDeath::Fixed(EEvoDeathCause::Predation));
	Predation.LifetimeRisk = Risk(Predation.Deaths);
	Predation.EscapeRate = T.AttacksSuffered > 0 ? static_cast<float>(T.Escapes) / T.AttacksSuffered : -1.f;
	Predation.Severity = Predation.LifetimeRisk;
	Classify(Predation, Predation.EscapeRate >= 0.5f);

	// Competition: food lost to bigger grazers, births prevented by crowded cells; favourable for the dominant.
	FEvoSelectionPressure& Competition = Add(EEvoSelectionPressure::Competition, NSLOCTEXT("EvoSelection", "Competition", "Competition"));
	Competition.EnergyCost = T.FoodEnergy > 0.0 ? static_cast<float>(-T.CompetitionEnergy / T.FoodEnergy) : 0.f;
	Competition.BlockedBirthShare = static_cast<float>(T.BlockedReproductions) / FMath::Max(1, T.Reproductions + T.BlockedReproductions);
	Competition.Severity = FMath::Max(0.f, Competition.EnergyCost) + Competition.BlockedBirthShare;
	Classify(Competition, false);
	if (Competition.Impact == EEvoPressureImpact::Neutral && Competition.EnergyCost <= -Config->FavorableSeverity && Competition.BlockedBirthShare <= Config->FavorableSeverity)
	{
		Competition.Impact = EEvoPressureImpact::Favorable;
	}

	// Reproduction: below one offspring per lifetime a population cannot replace itself.
	FEvoSelectionPressure& Reproduction = Add(EEvoSelectionPressure::Reproduction, NSLOCTEXT("EvoSelection", "Reproduction", "Reproduction"));
	Reproduction.LifetimeOffspring = static_cast<float>(T.Births / Lived * R.MeanLifespan);
	Reproduction.Severity = FMath::Max(0.f, 1.f - Reproduction.LifetimeOffspring);
	Classify(Reproduction, false);
	if (Reproduction.Impact == EEvoPressureImpact::Neutral && Reproduction.LifetimeOffspring >= Config->FavorableOffspring)
	{
		Reproduction.Impact = EEvoPressureImpact::Favorable;
	}

	FEvoSelectionPressure& Disease = Add(EEvoSelectionPressure::Disease, NSLOCTEXT("EvoSelection", "Disease", "Disease"));
	Disease.Deaths = DeathsOf(EvoDeath::Fixed(EEvoDeathCause::Disease));
	Disease.LifetimeRisk = Risk(Disease.Deaths);
	Disease.Severity = Disease.LifetimeRisk;
	Classify(Disease, false);

	FEvoSelectionPressure& Catastrophe = Add(EEvoSelectionPressure::Catastrophe, NSLOCTEXT("EvoSelection", "Catastrophes", "Catastrophes"));
	Catastrophe.Deaths = DeathsOf(EvoDeath::Fixed(EEvoDeathCause::Catastrophe));
	Catastrophe.LifetimeRisk = Risk(Catastrophe.Deaths);
	Catastrophe.Severity = Catastrophe.LifetimeRisk;
	Classify(Catastrophe, false);

	// Development: young paid for whose body did not develop (phase 7B). Only shown once it has happened.
	if (DeathsOf(EvoDeath::Development()) > 0)
	{
		FEvoSelectionPressure& Development = Add(EEvoSelectionPressure::Development, NSLOCTEXT("EvoSelection", "Development", "Development"));
		Development.Deaths = DeathsOf(EvoDeath::Development());
		Development.FailedConceptionShare = static_cast<float>(Development.Deaths) / FMath::Max(1, T.Conceptions);
		Development.Severity = Development.FailedConceptionShare;
		Classify(Development, false);
	}

	for (int32 Index = 0; Index < R.Pressures.Num(); ++Index)
	{
		const FEvoSelectionPressure& P = R.Pressures[Index];
		const bool bHarmful = P.Impact == EEvoPressureImpact::Unfavorable || P.Impact == EEvoPressureImpact::VeryUnfavorable;
		if (bHarmful && (R.MainPressure == INDEX_NONE || P.Severity > R.Pressures[R.MainPressure].Severity))
		{
			R.MainPressure = Index;
		}
	}
	return R;
}

void UEvoSimulationSubsystem::MarkSeenModules(FEvoSpecies& S, const FEvoGenome& Genome) const
{
	S.SeenModuleLevels.SetNumZeroed(GenomeConfig->NumModules());
	for (int32 Module = 0; Module < S.SeenModuleLevels.Num(); ++Module)
	{
		S.SeenModuleLevels[Module] |= 1 << FMath::Clamp(Genome.GetModule(Module), 0, 30);
	}
}

void UEvoSimulationSubsystem::AddLineageEvent(FEvoSpecies& S, EEvoLineageEventType Type, int32 OtherSpeciesId, int32 CreatureId, int32 Value, FName Trait)
{
	if (S.KeyEvents.Num() >= FMath::Max(4, Config->MaxLineageEvents))
	{
		// Keep the founding moment, drop the oldest after it.
		S.KeyEvents.RemoveAt(1);
	}
	FEvoLineageEvent& Event = S.KeyEvents.AddDefaulted_GetRef();
	Event.Type = Type;
	Event.Time = static_cast<float>(SimTime);
	Event.Generation = S.MaxGeneration;
	Event.OtherSpeciesId = OtherSpeciesId;
	Event.CreatureId = CreatureId;
	Event.Value = Value;
	Event.Trait = Trait;
}

void UEvoSimulationSubsystem::RecordAncestorForm(FEvoSpecies& S)
{
	FEvoAncestorForm Form;
	Form.Time = static_cast<float>(SimTime);
	Form.Generation = S.MaxGeneration;
	Form.Population = S.Population;
	Form.MeanGenome = S.FounderGenome;
	FMemory::Memcpy(Form.MeanGenome.Genes, S.GeneMean.Values, sizeof(Form.MeanGenome.Genes));
	for (int32 Module = 0; Module < S.ModuleMean.Num() && Module < EvoMaxModules; ++Module)
	{
		Form.MeanGenome.SetModule(Module, FMath::RoundToInt(S.ModuleMean[Module]));
	}
	Form.MeanGenome.Hue = S.MeanHue;
	// The body of a real member near the centre (equal distances: the lowest Id), the numbers stay the means.
	const FEvoCreature* Representative = nullptr;
	float Nearest = MAX_flt;
	for (const FEvoCreature& C : Creatures)
	{
		if (!C.bAlive || C.SpeciesId != S.Id) { continue; }
		const float Distance = GenomeDistance(C.Genome.Genes, S.GeneMean.Values);
		if (Distance < Nearest || (Distance == Nearest && Representative && C.Id < Representative->Id))
		{
			Nearest = Distance;
			Representative = &C;
		}
	}
	if (Representative)
	{
		Form.MeanGenome.BodyGraph = Representative->Genome.BodyGraph;
		Form.RepresentativeId = Representative->Id;
		GenomeConfig->SyncBodyProjection(Form.MeanGenome);
	}

	if (S.AncestorForms.Num() > 0 && S.AncestorForms.Last().Time >= Form.Time)
	{
		S.AncestorForms.Last() = Form;
		return;
	}
	S.AncestorForms.Add(Form);

	// Bounded history: drop every other form (the first and the last stay) and space the next ones further apart.
	if (S.AncestorForms.Num() > FMath::Max(4, Config->MaxAncestorForms))
	{
		const int32 Last = S.AncestorForms.Num() - 1;
		TArray<FEvoAncestorForm> Kept;
		Kept.Reserve(Last / 2 + 2);
		for (int32 Index = 0; Index <= Last; ++Index)
		{
			if (Index % 2 == 0 || Index == Last)
			{
				Kept.Add(S.AncestorForms[Index]);
			}
		}
		S.AncestorForms = MoveTemp(Kept);
		S.AncestorFormInterval = FMath::Max(S.AncestorFormInterval, 1.f) * 2.f;
	}
}

FEvoSpecimen UEvoSimulationSubsystem::MakeSpecimen(const FEvoCreature& C) const
{
	FEvoSpecimen Specimen;
	Specimen.CreatureId = C.Id;
	Specimen.ParentId = C.ParentId;
	Specimen.OtherParentId = C.OtherParentId;
	Specimen.Generation = C.Generation;
	Specimen.BirthTime = static_cast<float>(SimTime) - C.Age;
	Specimen.Genome = C.Genome;
	return Specimen;
}

void UEvoSimulationSubsystem::UpgradeLineageRecords()
{
	auto MakeEvent = [](EEvoLineageEventType Type, float Time, int32 Generation, int32 Other = INDEX_NONE)
	{
		FEvoLineageEvent Event;
		Event.Type = Type;
		Event.Time = Time;
		Event.Generation = Generation;
		Event.OtherSpeciesId = Other;
		return Event;
	};

	// Species ids grow with time: a parent is always processed before its daughters.
	for (FEvoSpecies& S : Species)
	{
		const bool bHasParent = Species.IsValidIndex(S.ParentSpeciesId) && S.ParentSpeciesId < S.Id;
		FEvoSpecies* Parent = bHasParent ? &Species[S.ParentSpeciesId] : nullptr;
		S.LineageId = Parent ? Parent->LineageId : S.Id;
		S.LineageDepth = Parent ? Parent->LineageDepth + 1 : 0;
		// The generation of a split was not recorded before version 3.
		S.FoundedGeneration = Parent ? 0 : 1;
		S.AncestorFormInterval = Config->AncestorFormInterval;
		S.KeyEvents.Reset();
		S.KeyEvents.Add(MakeEvent(Parent ? EEvoLineageEventType::SplitFrom : EEvoLineageEventType::Introduced, S.FoundedTime, S.FoundedGeneration, S.ParentSpeciesId));
		if (Parent)
		{
			Parent->KeyEvents.Add(MakeEvent(EEvoLineageEventType::DaughterSpecies, S.FoundedTime, 0, S.Id));
		}
		if (S.bExtinct)
		{
			S.KeyEvents.Add(MakeEvent(EEvoLineageEventType::Extinct, S.ExtinctTime, S.MaxGeneration));
		}
		S.PopulationMilestonesReached = 0;
		while (Config->PopulationMilestones.IsValidIndex(S.PopulationMilestonesReached) && S.PeakPopulation >= Config->PopulationMilestones[S.PopulationMilestonesReached])
		{
			++S.PopulationMilestonesReached;
		}

		// Only the founders' genome is known: it stands for the first form and the type specimen.
		S.AncestorForms.Reset();
		FEvoAncestorForm& Founding = S.AncestorForms.AddDefaulted_GetRef();
		Founding.Time = S.FoundedTime;
		Founding.Generation = S.FoundedGeneration;
		Founding.MeanGenome = S.FounderGenome;
		S.TypeSpecimen = FEvoSpecimen();
		S.TypeSpecimen.Generation = S.FoundedGeneration;
		S.TypeSpecimen.BirthTime = S.FoundedTime;
		S.TypeSpecimen.Genome = S.FounderGenome;
	}
	for (FEvoSpecies& S : Species)
	{
		S.KeyEvents.StableSort([](const FEvoLineageEvent& A, const FEvoLineageEvent& B) { return A.Time < B.Time; });
	}
}

void UEvoSimulationSubsystem::UpgradeModuleRecords()
{
	const int32 LegsModule = GenomeConfig->GetLegsModuleIndex();
	const FName LegsId = LegsModule != INDEX_NONE ? GenomeConfig->Modules[LegsModule].Id : NAME_None;
	for (FEvoSpecies& S : Species)
	{
		S.SeenModuleLevels.SetNumZeroed(GenomeConfig->NumModules());
		// Version 3 tracked the leg pairs seen in the whole history of the species.
		if (S.SeenModuleLevels.IsValidIndex(LegsModule))
		{
			S.SeenModuleLevels[LegsModule] |= S.SeenLegPairsMask;
		}
		S.SeenLegPairsMask = 0;
		for (FEvoLineageEvent& Event : S.KeyEvents)
		{
			if (Event.Type == EEvoLineageEventType::NewTrait && Event.Trait.IsNone())
			{
				Event.Trait = LegsId;
			}
		}
	}
}

void UEvoSimulationSubsystem::RemapSnapshot(FEvoSimulationSnapshot& Snapshot, const FEvoGenomeRemap& Remap)
{
	if (Remap.bIdentity)
	{
		return;
	}
	// Per-module arrays follow the module layout (missing modules: zero, recomputed or filled later).
	auto RemapModuleArray = [&Remap](auto& Values)
	{
		auto Source = Values;
		Values.SetNumZeroed(Remap.ModuleSource.Num());
		for (int32 Index = 0; Index < Values.Num(); ++Index)
		{
			const int32 From = Remap.ModuleSource[Index];
			Values[Index] = Source.IsValidIndex(From) ? Source[From] : 0;
		}
	};
	for (FEvoSpecies& S : Snapshot.Species)
	{
		Remap.Apply(S.FounderGenome);
		Remap.Apply(S.TypeSpecimen.Genome);
		for (FEvoSpecimenRecord& Specimen : S.Specimens) { Remap.Apply(Specimen.Genome); }
		for (FEvoAncestorForm& Form : S.AncestorForms)
		{
			Remap.Apply(Form.MeanGenome);
		}
		Remap.Apply(S.GeneMean, false);
		Remap.Apply(S.GeneMin, false);
		Remap.Apply(S.GeneMax, false);
		Remap.Apply(S.GeneStdDev, true);
		for (FEvoGeneVector& Sample : S.GeneHistory)
		{
			Remap.Apply(Sample, false);
		}
		RemapModuleArray(S.ModuleMean);
		RemapModuleArray(S.SeenModuleLevels);
		Remap.Apply(S.AdaptationReference, false);
	}
	// The witnesses of the registry of lives keep a whole genome too.
	for (FEvoBodyChange& Change : Snapshot.Life.BodyChanges) { Remap.Apply(Change.Genome); }
	for (FEvoBodyMilestone& Milestone : Snapshot.Life.Milestones) { Remap.Apply(Milestone.Genome); }
	FEvoLostParents Lost;
	for (const int32 Id : Snapshot.LostParents.Ids)
	{
		FEvoGeneVector Values;
		FMemory::Memcpy(Values.Values, Snapshot.LostParents.Find(Id), sizeof(float) * FMath::Min<int32>(Snapshot.LostParents.GetStride(), EvoMaxGenes));
		Remap.Apply(Values, false);
		Lost.Add(Id, MakeArrayView(Values.Values, Remap.GeneSource.Num()));
	}
	Snapshot.LostParents = MoveTemp(Lost);
	for (FEvoCreatureSave& Save : Snapshot.Creatures)
	{
		Remap.Apply(Save.Genome);
		// The origins are bits per slot: they follow their genes.
		auto Move = [](uint64 Bits, const TArray<int32>& Source)
		{
			uint64 Out = 0;
			for (int32 I = 0; I < Source.Num() && I < 64; ++I) { if (Source[I] != INDEX_NONE && ((Bits >> Source[I]) & 1)) { Out |= 1ull << I; } }
			return Out;
		};
		Save.Origins.Father = static_cast<int64>(Move(static_cast<uint64>(Save.Origins.Father), Remap.GeneSource));
		Save.Origins.Mutated = static_cast<int64>(Move(static_cast<uint64>(Save.Origins.Mutated), Remap.GeneSource));
		Save.Origins.ModulesFather = static_cast<int32>(Move(static_cast<uint32>(Save.Origins.ModulesFather), Remap.ModuleSource));
		Save.Origins.ModulesMutated = static_cast<int32>(Move(static_cast<uint32>(Save.Origins.ModulesMutated), Remap.ModuleSource));
	}
}

uint32 UEvoSimulationSubsystem::ComputeStateChecksum() const
{
	uint32 Hash = GetTypeHash(StepCount);
	auto MixFloats = [&Hash](const TArray<float>& Values)
	{
		Hash = FCrc::MemCrc32(Values.GetData(), Values.Num() * sizeof(float), Hash);
	};
	Hash = HashCombine(Hash, GetTypeHash(Rng.GetCurrentSeed()));
	Hash = HashCombine(Hash, GetTypeHash(NextCreatureId));
	MixFloats(Altitude);
	MixFloats(Temperature);
	MixFloats(Humidity);
	MixFloats(Biomass);
	MixFloats(Fertility);
	MixFloats(TreeCover);
	MixFloats(HuntRemains);
	MixFloats(Fruit);
	if (SeaLevel != 0.f) { MixFloats(Ground); }
	MixFloats(HumiditySetting);
	// Levers of the world (phase 7E-3): only once touched, so that a game without them keeps its checksum.
	if (SkyLevers.IsSet())
	{
		Hash = HashCombine(Hash, GetTypeHash(SkyLevers.SeasonTilt));
		Hash = HashCombine(Hash, GetTypeHash(SkyLevers.DaySeconds));
		Hash = HashCombine(Hash, GetTypeHash(SkyLevers.YearSeconds));
		Hash = HashCombine(Hash, GetTypeHash(SkyLevers.DayShift));
		Hash = HashCombine(Hash, GetTypeHash(SkyLevers.YearShift));
	}
	MixFloats(WindSetting);
	MixFloats(WeatherSetting);
	for (const TArray<float>& Paint : GroundPaint) { MixFloats(Paint); }
	if (Research.bActive)
	{
		for (const FName Node : Research.Nodes) { Hash = HashCombine(Hash, GetTypeHash(Node.ToString())); }
		Hash = HashCombine(Hash, GetTypeHash(Research.Milestones.Num()));
	}
	for (const FEvoPlanting& Planting : Plantings) { MixFloats(Planting.Cover); }
	for (const TArray<float>& Stock : FoodStocks)
	{
		MixFloats(Stock);
	}
	for (const FEvoCreature& C : Creatures)
	{
		Hash = HashCombine(Hash, GetTypeHash(C.Id));
		Hash = HashCombine(Hash, GetTypeHash(C.ParentId));
		Hash = HashCombine(Hash, GetTypeHash(C.OtherParentId));
		Hash = HashCombine(Hash, GetTypeHash(C.SpeciesId));
		Hash = FCrc::MemCrc32(C.Genome.Latent, sizeof(C.Genome.Latent), Hash);
		Hash = HashCombine(Hash, GetTypeHash(C.Cell));
		Hash = HashCombine(Hash, GetTypeHash(C.Energy));
		const FEvoEcologyState& E = C.Ecology;
		for (float Value : {C.Health, E.Fever, E.Immunity, E.Parasite, E.SeedLife}) { Hash = HashCombine(Hash, GetTypeHash(Value)); }
		Hash = HashCombine(Hash, GetTypeHash(E.ParasiteHost));
		Hash = HashCombine(Hash, GetTypeHash(E.SeedOrigin));
		Hash = FCrc::MemCrc32(E.Trail.GetData(), E.Trail.Num() * sizeof(int32), Hash);
		Hash = HashCombine(Hash, GetTypeHash(C.Layer));
		Hash = HashCombine(Hash, GetTypeHash(C.TargetCell));
		Hash = HashCombine(Hash, GetTypeHash(C.TargetLayer));
		Hash = HashCombine(Hash, GetTypeHash(C.MoveProgress));
		Hash = HashCombine(Hash, GetTypeHash(static_cast<uint8>(C.State)));
		Hash = FCrc::MemCrc32(C.Genome.Genes, sizeof(C.Genome.Genes), Hash);
		Hash = FCrc::MemCrc32(C.Genome.Modules, sizeof(C.Genome.Modules), Hash);
		// Free limbs (phase 7D-2), only when busy: empty hands hash as before.
		if (C.Action.IsBusy() || C.CarrierId != INDEX_NONE)
		{
			const FEvoAction& A = C.Action;
			Hash = HashCombine(Hash, GetTypeHash(static_cast<uint8>(A.Kind) | (static_cast<uint8>(A.Phase) << 4)));
			for (const float Value : { A.Timer, A.Amount }) { Hash = HashCombine(Hash, GetTypeHash(Value)); }
			for (const int32 Value : { static_cast<int32>(A.Food), A.Target, A.Origin, C.CarrierId }) { Hash = HashCombine(Hash, GetTypeHash(Value)); }
		}
		// Body graph field by field (never padding), only when present: genomes without one hash as before.
		const FEvoBodyGenome& Body = C.Genome.BodyGraph;
		if (Body.IsPresent())
		{
			for (uint8 Value : { Body.Version, Body.NumSegments, Body.NumPairs, Body.NumSenses }) { Hash = HashCombine(Hash, GetTypeHash(Value)); }
			for (int32 I = 0; I < Body.NumSegments; ++I)
			{
				Hash = HashCombine(Hash, GetTypeHash(Body.Segments[I].Key));
				Hash = HashCombine(Hash, GetTypeHash(Body.Segments[I].Weight));
			}
			for (int32 I = 0; I < Body.NumPairs; ++I)
			{
				const FEvoAppendageGene& P = Body.Pairs[I];
				for (uint8 Value : { P.Key, P.Anchor, static_cast<uint8>(P.Identity), static_cast<uint8>(P.Ancestral), static_cast<uint8>(P.Origin) }) { Hash = HashCombine(Hash, GetTypeHash(Value)); }
				for (float Value : { P.Position, P.Growth, P.Robustness }) { Hash = HashCombine(Hash, GetTypeHash(Value)); }
				Hash = HashCombine(Hash, GetTypeHash(P.OriginCarrier));
				// Tips of the limbs (phase 7D), only when set: plain paws hash as before.
				if (!P.HasPlainTip())
				{
					Hash = HashCombine(Hash, GetTypeHash(P.Digits));
					for (float Value : { P.Claw, P.Opposition, P.Dexterity }) { Hash = HashCombine(Hash, GetTypeHash(Value)); }
				}
				// Wing membranes and webbing, only when set.
				if (P.HasSurface())
				{
					for (float Value : { P.Vane, P.Webbing }) { Hash = HashCombine(Hash, GetTypeHash(Value)); }
				}
			}
		}
	}
	for (const FEvoSpecies& S : Species)
	{
		Hash = HashCombine(Hash, GetTypeHash(S.Population));
		Hash = HashCombine(Hash, GetTypeHash(S.TotalBirths));
		Hash = HashCombine(Hash, GetTypeHash(static_cast<uint8>(S.SplitKind)));
		Hash = HashCombine(Hash, GetTypeHash(S.Glides));
		Hash = HashCombine(Hash, GetTypeHash(S.Ecology.Discoveries));
		Hash = HashCombine(Hash, GetTypeHash(S.Ecology.Cases));
		Hash = HashCombine(Hash, GetTypeHash(S.Ecology.Dispersals));
		for (const FEvoRoute& Route : S.Ecology.Routes)
		{
			Hash = FCrc::MemCrc32(Route.Cells.GetData(), Route.Cells.Num() * sizeof(int32), Hash);
		}
		Hash = HashCombine(Hash, GetTypeHash(S.KeyEvents.Num()));
		Hash = HashCombine(Hash, GetTypeHash(S.AncestorForms.Num()));
	}
	Hash = HashCombine(Hash, GetTypeHash(NextEventId));
	Hash = HashCombine(Hash, GetTypeHash(Events.Num()));
	return Hash;
}

void UEvoSimulationSubsystem::CaptureSnapshot(FEvoSimulationSnapshot& Out) const
{
	Out = FEvoSimulationSnapshot();
	Out.Version = FEvoSimulationSnapshot::CurrentVersion;
	if (!Grid.IsValid())
	{
		return;
	}

	Out.Seed = Seed;
	Out.RandomState = Rng.GetCurrentSeed();
	Out.GridSubdivisions = Grid->GetSubdivisions();
	Out.SimTime = SimTime;
	Out.NextStatsTime = NextStatsTime;
	Out.NextHistoryTime = NextHistoryTime;
	Out.NextSpeciationTime = NextSpeciationTime;
	Out.NextSelectionReportTime = NextSelectionReportTime;
	Out.EstablishedSpeciesSeconds = EstablishedSpeciesSeconds;
	Out.FactorLayout = MakeFactorLayout();
	Out.FoodLayout = MakeFoodLayout();
	Out.StepCount = StepCount;
	Out.NextCreatureId = NextCreatureId;
	Out.GlobalTemperatureDrift = GlobalTemperatureDrift;
	Out.GeneLayout = GenomeConfig->MakeGeneLayout();
	Out.ModuleLayout = GenomeConfig->MakeModuleLayout();
	Out.Altitude = Altitude;
	Out.Temperature = Temperature;
	Out.TemperatureOffset = TemperatureOffset;
	Out.TransientTemperature = TransientTemperature;
	Out.Humidity = Humidity;
	Out.HumidityOffset = HumidityOffset;
	Out.Fertility = Fertility;
	Out.Biomass = Biomass;
	Out.PlantCapacity = BiomassCapacity;
	Out.Biome = Biome;
	Out.MutationBoost = MutationBoost;
	Out.TreeCover = TreeCover;
	Out.HuntRemains = HuntRemains;
	Out.Fruit = Fruit;
	for (int32 F = 0; F < Foods.Num(); ++F)
	{
		if (FoodStocks.IsValidIndex(F) && FoodStocks[F].Num() > 0)
		{
			FEvoFoodStockSave& Stock = Out.FoodStocks.AddDefaulted_GetRef();
			Stock.Id = Foods[F]->Id;
			Stock.Amounts = FoodStocks[F];
		}
	}
	Out.Species = Species;
	Out.Events = Events;
	Out.NextEventId = NextEventId;
	Out.ClimateEventDrift = ClimateEventDrift;
	Out.Zones = Zones;
	Out.Blessings = Blessings;
	Out.NextZoneId = NextZoneId;
	Out.BlessingsGranted = BlessingsGranted;
	Out.Colonies = Colonies;
	Out.SeaLevel = SeaLevel;
	Out.Ground = Ground;
	Out.HumiditySetting = HumiditySetting;
	Out.Sky = SkyLevers;
	CaptureCellLevers(Out.CellLevers);
	Out.Research = Research;
	Out.Chronicle = Chronicle;
	Out.Life = Life;
	Out.LostParents = LostParents;
	Out.Setup = Setup;
	Out.StartModel = StartModel;
	SaveFields(Out.Fields);
	for (const FEvoPlanting& Planting : Plantings)
	{
		if (!Planting.Cover.IsEmpty())
		{
			FEvoFoodStockSave& Saved = Out.Plantings.AddDefaulted_GetRef();
			Saved.Id = Planting.Id;
			Saved.Amounts = Planting.Cover;
		}
	}
	for (int32 F = 0; F < Factors.Num(); ++F)
	{
		if (Factors[F] && Factors[F]->UsesOffsetLayer())
		{
			FEvoFactorLayerSave& Layer = Out.FactorOffsets.AddDefaulted_GetRef();
			Layer.Id = Factors[F]->Id;
			Layer.Offsets = FactorOffsets[F];
		}
	}

	Out.Creatures.Reserve(Creatures.Num());
	for (const FEvoCreature& C : Creatures)
	{
		if (!C.bAlive)
		{
			continue;
		}
		FEvoCreatureSave& Save = Out.Creatures.AddDefaulted_GetRef();
		Save.Id = C.Id;
		Save.SpeciesId = C.SpeciesId;
		Save.Generation = C.Generation;
		Save.Genome = C.Genome;
		Save.Cell = C.Cell;
		Save.Energy = C.Energy;
		Save.Health = C.Health;
		Save.Age = C.Age;
		Save.ReproCooldown = C.ReproCooldown;
		Save.LifespanScale = C.LifespanScale;
		Save.ParentId = C.ParentId;
		Save.OtherParentId = C.OtherParentId;
		Save.MutationDistance = C.MutationDistance;
		Save.Layer = C.Layer;
		Save.Ecology = C.Ecology;
		Save.TargetCell = C.TargetCell;
		Save.FacingCell = C.FacingCell;
		Save.TargetLayer = C.TargetLayer;
		Save.MoveProgress = C.MoveProgress;
		Save.State = C.State;
		Save.ThinkTimer = C.ThinkTimer;
		Save.HuntTimer = C.HuntTimer;
		Save.FeedTimer = C.FeedTimer;
		Save.Origins = C.Origins;
		Save.Offspring = C.Offspring;
		// Version 16: free limbs (empty hands write nothing).
		if (C.Action.IsBusy())
		{
			Save.ActionKind = static_cast<uint8>(C.Action.Kind);
			Save.ActionPhase = static_cast<uint8>(C.Action.Phase);
			Save.ActionTimer = C.Action.Timer;
			Save.ActionFood = Foods.IsValidIndex(C.Action.Food) ? Foods[C.Action.Food]->Id : NAME_None;
			Save.ActionAmount = C.Action.Amount;
			Save.ActionTarget = C.Action.Target;
			Save.ActionOrigin = C.Action.Origin;
			Save.ActionPairKey = C.Action.PairKey;
		}
		Save.CarrierId = C.CarrierId;
	}
}

bool UEvoSimulationSubsystem::RestoreSnapshot(UEvoLevelDefinition* InLevel, const FEvoSimulationSnapshot& Snapshot)
{
	if (Snapshot.Version > FEvoSimulationSnapshot::CurrentVersion)
	{
		UE_LOG(LogEvolution, Warning, TEXT("Save version %d is newer than supported %d"), Snapshot.Version, FEvoSimulationSnapshot::CurrentVersion);
		return false;
	}

	LoadConfigs(InLevel);
	Setup = Snapshot.Setup;
	if (Setup.Seed == 0) { Setup.Seed = Snapshot.Seed; }
	StartModel = Snapshot.StartModel;
	ChoosePlanet(Setup.World);
	InitializeLayers(Snapshot.GridSubdivisions);
	const int32 N = Grid->Num();
	auto CopyLayer = [N](TArray<float>& Dest, const TArray<float>& Source)
	{
		if (Source.Num() == N) { Dest = Source; }
	};
	if (Snapshot.Altitude.Num() != N)
	{
		UE_LOG(LogEvolution, Warning, TEXT("Save grid does not match (%d cells, expected %d)"), Snapshot.Altitude.Num(), N);
		return false;
	}

	Seed = Snapshot.Seed;
	Rng.Initialize(Snapshot.RandomState);
	SimTime = Snapshot.SimTime;
	StepCount = Snapshot.StepCount;
	NextCreatureId = Snapshot.NextCreatureId;
	GlobalTemperatureDrift = Snapshot.GlobalTemperatureDrift;
	Accumulator = 0.f;
	NextStatsTime = SimTime;
	NextHistoryTime = SimTime;
	NextSpeciationTime = SimTime + Config->SpeciationInterval;
	NextSelectionReportTime = SimTime + Config->SelectionReportInterval;
	if (Snapshot.Version >= 10)
	{
		NextStatsTime = Snapshot.NextStatsTime;
		NextHistoryTime = Snapshot.NextHistoryTime;
		NextSpeciationTime = Snapshot.NextSpeciationTime;
	}
	// Totals are kept by position: they only make sense with the foods, the factors and the causes of death they were counted with.
	const bool bSameWindow = Snapshot.Version >= 20 && Snapshot.FoodLayout == MakeFoodLayout() && Snapshot.FactorLayout == MakeFactorLayout();
	if (bSameWindow) { NextSelectionReportTime = Snapshot.NextSelectionReportTime; }
	EstablishedSpeciesSeconds = Snapshot.EstablishedSpeciesSeconds;
	CurrentHistoryInterval = Snapshot.Species.Num() > 0 ? Snapshot.Species[0].HistorySampleInterval : Config->HistoryInterval;

	CopyLayer(Altitude, Snapshot.Altitude);
	SeaLevel = Snapshot.SeaLevel;
	CopyLayer(Ground, Snapshot.Ground);
	CopyLayer(HumiditySetting, Snapshot.HumiditySetting);
	// Version 18: levers of the world (older saves: the config's sky, nothing painted nor sheltered).
	SkyLevers = Snapshot.Sky;
	RestoreCellLevers(Snapshot.CellLevers);
	for (const FEvoFoodStockSave& Saved : Snapshot.Plantings)
	{
		if (FEvoPlanting* Planting = const_cast<FEvoPlanting*>(FindPlanting(Saved.Id))) { CopyLayer(Planting->Cover, Saved.Amounts); }
	}
	RefreshFeatureLayers();
	CopyLayer(Temperature, Snapshot.Temperature);
	CopyLayer(TemperatureOffset, Snapshot.TemperatureOffset);
	CopyLayer(TransientTemperature, Snapshot.TransientTemperature);
	CopyLayer(Humidity, Snapshot.Humidity);
	CopyLayer(HumidityOffset, Snapshot.HumidityOffset);
	CopyLayer(Fertility, Snapshot.Fertility);
	CopyLayer(Biomass, Snapshot.Biomass);
	CopyLayer(MutationBoost, Snapshot.MutationBoost);
	CopyLayer(TreeCover, Snapshot.TreeCover);
	CopyLayer(HuntRemains, Snapshot.HuntRemains);
	CopyLayer(Fruit, Snapshot.Fruit);
	// Version 9: food stocks found again by Id (saves before it, or foods added since: carcasses empty,
	// produced foods at their capacity once the climate is restored below).
	TArray<bool> RestoredFoods;
	RestoredFoods.Init(false, Foods.Num());
	for (const FEvoFoodStockSave& Stock : Snapshot.FoodStocks)
	{
		const int32 F = FindFood(Stock.Id);
		if (F != INDEX_NONE && FoodStocks[F].Num() == N && Stock.Amounts.Num() == N)
		{
			CopyLayer(FoodStocks[F], Stock.Amounts);
			RestoredFoods[F] = true;
		}
	}
	for (const FEvoFactorLayerSave& Layer : Snapshot.FactorOffsets)
	{
		const int32 F = FindFactor(Layer.Id);
		if (F != INDEX_NONE)
		{
			CopyLayer(FactorOffsets[F], Layer.Offsets);
		}
	}

	RecomputeWaterInfluence();
	RefreshLands();
	// Saves before version 6 had no trees: they stand where the climate allows them.
	if (Snapshot.TreeCover.Num() != N || Snapshot.Fruit.Num() != N)
	{
		InitializeTrees();
	}
	ClassifyBiomes();
	for (int32 Cell = 0; Cell < N; ++Cell)
	{
		BiomassCapacity[Cell] = ComputePlantCapacity(Cell);
	}
	// Version 19: as the climate last left them, a few steps before the save.
	CopyLayer(BiomassCapacity, Snapshot.PlantCapacity);
	if (Snapshot.Biome.Num() == N) { Biome = Snapshot.Biome; }
	FillProducedFoods(&RestoredFoods);
	UpdateFactors(0.f);

	// Genomes are found again by gene / module Id: the genome config may have changed since the save.
	// Saves before version 4 stored no layout (known gene order, leg pairs in their own field).
	const TArray<FName> SavedGenes = Snapshot.Version >= 4 ? Snapshot.GeneLayout : UEvoGenomeConfig::GetLegacyGeneLayout(Snapshot.Version);
	const TArray<FName> SavedModules = Snapshot.Version >= 4 ? Snapshot.ModuleLayout : TArray<FName>();
	FEvoGenomeRemap Remap = FEvoGenomeRemap::Make(SavedGenes, SavedModules, GenomeConfig->MakeGeneLayout(), GenomeConfig->MakeModuleLayout());
	for (int32 G = 0; G < Remap.GeneFill.Num(); ++G)
	{
		Remap.GeneFill[G] = GenomeConfig->Genes[G].DefaultValue;
	}
	FEvoSimulationSnapshot Upgraded = Snapshot;
	RemapSnapshot(Upgraded, Remap);
	if (!Remap.bIdentity)
	{
		UE_LOG(LogEvolution, Log, TEXT("Save genomes remapped: %d genes / %d modules saved, %d / %d in the genome config"),
			SavedGenes.Num(), SavedModules.Num(), GenomeConfig->NumGenes(), GenomeConfig->NumModules());
	}

	Species = MoveTemp(Upgraded.Species);
	for (FEvoSpecies& S : Species)
	{
		if (!Snapshot.FoodLayout.IsEmpty())
		{
			if (S.KnownFoods >= 0)
			{
				const int32 Old = S.KnownFoods;
				S.KnownFoods = (Old & (1 << Snapshot.FoodLayout.Num())) ? 1 << Foods.Num() : 0;
				for (int32 I = 0; I < Snapshot.FoodLayout.Num(); ++I)
				{
					const int32 Food = FindFood(Snapshot.FoodLayout[I]);
					if (Food != INDEX_NONE && (Old & (1 << I))) { S.KnownFoods |= 1 << Food; }
				}
			}
			const auto Previous = MoveTemp(S.SelectionReport.FoodSources);
			S.SelectionReport.FoodSources.Init(0.f, Foods.Num());
			for (int32 I = 0; I < Snapshot.FoodLayout.Num() && I < Previous.Num(); ++I)
			{
				const int32 Food = FindFood(Snapshot.FoodLayout[I]);
				if (Food != INDEX_NONE) { S.SelectionReport.FoodSources[Food] = Previous[I]; }
			}
		}
		GenomeConfig->Sanitize(S.FounderGenome);
		GenomeConfig->Sanitize(S.TypeSpecimen.Genome);
		for (FEvoSpecimenRecord& Specimen : S.Specimens) { GenomeConfig->Sanitize(Specimen.Genome); }
		for (FEvoAncestorForm& Form : S.AncestorForms)
		{
			GenomeConfig->Sanitize(Form.MeanGenome);
		}
		S.DeathsByCause.SetNumZeroed(EvoDeath::NumCauses());
		if (S.RecentHighDeaths.Num() > 0)
		{
			S.RecentHighDeaths.SetNumZeroed(EvoDeath::NumCauses());
		}
		// Archetypes are found again by Id (the config list may have changed since the save).
		const int32 ArchetypeIndex = Archetypes.IndexOfByPredicate([&S](const UEvoSpeciesArchetype* A) { return A && A->Id == S.ArchetypeId; });
		S.Archetype = ArchetypeIndex != INDEX_NONE ? ArchetypeIndex : 0;
		if (const UEvoSpeciesArchetype* Archetype = GetArchetype(S.Archetype))
		{
			S.Diet = Archetype->Diet;
			S.ArchetypeId = Archetype->Id;
		}
	}

	Creatures.Reset(Upgraded.Creatures.Num());
	for (const FEvoCreatureSave& Save : Upgraded.Creatures)
	{
		if (!Grid->IsValidCell(Save.Cell))
		{
			continue;
		}
		FEvoCreature& C = Creatures.AddDefaulted_GetRef();
		C.Id = Save.Id;
		C.SpeciesId = Save.SpeciesId;
		C.Generation = Save.Generation;
		C.ParentId = Save.ParentId;
		C.OtherParentId = Save.OtherParentId;
		C.MutationDistance = Save.MutationDistance;
		C.Genome = Save.Genome;
		GenomeConfig->Sanitize(C.Genome);
		const int32 ArchetypeIndex = Species.IsValidIndex(Save.SpeciesId) ? Species[Save.SpeciesId].Archetype : 0;
		C.Archetype = static_cast<uint8>(ArchetypeIndex);
		C.Diet = Species.IsValidIndex(Save.SpeciesId) ? Species[Save.SpeciesId].Diet : EEvoDiet::Herbivore;
		C.Phenotype = ComputePhenotype(C.Genome, ArchetypeIndex);
		C.LifespanScale = Save.LifespanScale;
		C.Phenotype.Lifespan *= C.LifespanScale;
		C.Cell = Save.Cell;
		C.FacingCell = Grid->GetNeighbors(Save.Cell)[0];
		C.Energy = Save.Energy;
		C.Health = Save.Health;
		C.Age = Save.Age;
		C.ReproCooldown = Save.ReproCooldown;
		C.Ecology = Save.Ecology;
		C.Origins = Save.Origins;
		C.Offspring = Save.Offspring;
		C.Abilities = AbilitiesOf(C);
		C.Layer = Save.Layer < EvoLayerCount ? Save.Layer : 0;
		C.TargetLayer = C.Layer;
		if (Snapshot.Version >= 7)
		{
			C.ThinkTimer = Save.ThinkTimer;
			C.HuntTimer = Save.HuntTimer;
			C.FeedTimer = Save.FeedTimer;
			C.State = Save.State == EEvoCreatureState::Eating ? Save.State : EEvoCreatureState::Idle;
			if (Grid->IsValidCell(Save.FacingCell))
			{
				C.FacingCell = Save.FacingCell;
			}
			if (Grid->IsValidCell(Save.TargetCell))
			{
				C.TargetCell = Save.TargetCell;
				C.TargetLayer = Save.TargetLayer < EvoLayerCount ? Save.TargetLayer : C.Layer;
				C.MoveProgress = FMath::Clamp(Save.MoveProgress, 0.f, 1.f);
				C.State = Save.State;
			}
		}
		else
		{
			C.ThinkTimer = Rng.FRandRange(0.f, GetTuning(ArchetypeIndex).ThinkInterval);
		}
		if (C.Genome.BodyGraph.IsPresent())
		{
			FEvoMilestoneMeasure Measures[EvoMilestones::Count];
			C.Milestones = EvaluateMilestones(C.Genome, C.Phenotype, Measures);
		}
		// Version 16: what the free limbs hold (food found again by Id: a food gone from the config is lost with it).
		if (Snapshot.Version >= 16 && Save.ActionKind != 0 && Save.ActionKind <= static_cast<uint8>(EEvoActionKind::Young))
		{
			C.Action.Kind = static_cast<EEvoActionKind>(Save.ActionKind);
			C.Action.Phase = static_cast<EEvoActionPhase>(FMath::Min<uint8>(Save.ActionPhase, static_cast<uint8>(EEvoActionPhase::Consume)));
			C.Action.Timer = Save.ActionTimer;
			C.Action.Food = static_cast<int8>(Save.ActionFood.IsNone() ? INDEX_NONE : FindFood(Save.ActionFood));
			C.Action.Amount = Save.ActionAmount;
			C.Action.Target = Save.ActionTarget;
			C.Action.Origin = Grid->IsValidCell(Save.ActionOrigin) ? Save.ActionOrigin : INDEX_NONE;
			C.Action.PairKey = Save.ActionPairKey;
			if (C.Action.Kind == EEvoActionKind::Food && C.Action.Food < 0) { C.Action = FEvoAction(); }
		}
		C.CarrierId = Snapshot.Version >= 16 ? Save.CarrierId : INDEX_NONE;
	}
	// Links between a carrier and its young, by Id whatever the order: both sides must agree, the young stands where it is held.
	for (FEvoCreature& C : Creatures)
	{
		if (C.CarrierId != INDEX_NONE)
		{
			const int32 CarrierIndex = FindCreatureIndex(C.CarrierId);
			const FEvoCreature* Carrier = CarrierIndex != INDEX_NONE ? &Creatures[CarrierIndex] : nullptr;
			if (!Carrier || Carrier->Action.Kind != EEvoActionKind::Young || Carrier->Action.Phase != EEvoActionPhase::Transport || Carrier->Action.Target != C.Id)
			{
				C.CarrierId = INDEX_NONE;
			}
			else
			{
				C.Cell = Carrier->Cell;
				C.Layer = C.TargetLayer = Carrier->Layer;
				C.TargetCell = INDEX_NONE;
				C.MoveProgress = 0.f;
			}
		}
	}
	for (FEvoCreature& C : Creatures)
	{
		if (C.Action.Kind == EEvoActionKind::Young && C.Action.Phase == EEvoActionPhase::Transport)
		{
			const int32 YoungIndex = FindCreatureIndex(C.Action.Target);
			if (YoungIndex == INDEX_NONE || Creatures[YoungIndex].CarrierId != C.Id) { C.Action = FEvoAction(); }
		}
	}
	RebuildOccupancy();
	// Older saves have no lineage records (the second test also catches any species left without one).
	if (Snapshot.Version < 3 || Species.ContainsByPredicate([](const FEvoSpecies& S) { return S.LineageId == INDEX_NONE; }))
	{
		UpgradeLineageRecords();
	}
	if (Snapshot.Version < 4)
	{
		UpgradeModuleRecords();
	}
	// Event history (version 5), or the main events rebuilt from the lineage records.
	ClimateEventDrift = Snapshot.Version >= 5 ? Snapshot.ClimateEventDrift : GlobalTemperatureDrift;
	Chronicle = Snapshot.Chronicle;
	Life = MoveTemp(Upgraded.Life);
	for (FEvoBodyChange& Change : Life.BodyChanges) { GenomeConfig->Sanitize(Change.Genome); }
	for (FEvoBodyMilestone& Milestone : Life.Milestones) { GenomeConfig->Sanitize(Milestone.Genome); }
	LostParents = MoveTemp(Upgraded.LostParents);
	RebuildMilestoneSeen();
	CarryLedger = FEvoCarryLedger();
	if (Life.Num() == 0)
	{
		// Older saves: the families start with the animals alive, in the order of their births.
		TArray<int32> Order;
		for (int32 I = 0; I < Creatures.Num(); ++I) { Order.Add(I); }
		Order.Sort([this](int32 A, int32 B) { return Creatures[A].Id < Creatures[B].Id; });
		for (const int32 I : Order)
		{
			const FEvoCreature& C = Creatures[I];
			Life.Add(C.Id, C.ParentId, C.OtherParentId, C.SpeciesId, C.Generation, GetSimTime() - C.Age);
		}
	}
	Research = Snapshot.Research;
	Research.bActive &= GetResearchTree() != nullptr;
	RefreshResearch();
	if (Snapshot.Version >= 11)
	{
		Zones = Snapshot.Zones;
		Blessings = Snapshot.Blessings;
		NextZoneId = Snapshot.NextZoneId;
		BlessingsGranted = Snapshot.BlessingsGranted;
		Colonies = Snapshot.Colonies;
		RebuildZoneLayers();
	}
	EventCause = FEventCauseScope();
	if (Snapshot.Version >= 5)
	{
		Events = Upgraded.Events;
		NextEventId = FMath::Max(Snapshot.NextEventId, Events.Num() > 0 ? Events.Last().Id + 1 : 0);
	}
	else
	{
		UpgradeEventRecords();
		// Biomes occupied now count as settled (no colonisation event for them).
		for (const FEvoCreature& C : Creatures)
		{
			if (Species.IsValidIndex(C.SpeciesId) && Biome.IsValidIndex(C.Cell))
			{
				Species[C.SpeciesId].ColonizedBiomes |= 1 << Biome[C.Cell];
			}
		}
	}
	// Fields of the world (version 17): older saves start from the state at loading, without traces.
	RestoreFields(Snapshot.Version >= 17 ? Snapshot.Fields : TArray<FEvoFieldSave>());
	// Levels present now count as seen (a module added to the config since the save would otherwise look new).
	// The last complete report stays visible; the window being measured goes on, or starts afresh when its totals cannot be read any more.
	for (FEvoSpecies& S : Species)
	{
		MarkSeenModules(S, S.FounderGenome);
		if (!bSameWindow || S.SelectionTally.Deaths.Num() != EvoDeath::NumCauses()) { ResetSelectionTally(S); }
	}
	for (const FEvoCreature& C : Creatures)
	{
		if (Species.IsValidIndex(C.SpeciesId))
		{
			MarkSeenModules(Species[C.SpeciesId], C.Genome);
		}
	}

	++TerrainVersion;
	++WorldGeneration;
	for (int32& Version : ChunkVersions)
	{
		++Version;
	}

	bRunning = true;
	SplitSeconds = 0.f;
	SpeciationDiagnostics = FEvoSpeciationDiagnostics();
	ConceptionDiagnostics = FEvoConceptionDiagnostics();
	TimeSpeed = EEvoTimeSpeed::Normal;
	SpeedBeforePause = EEvoTimeSpeed::Normal;
	// The last sample may be slightly behind the current population. Sampling here would
	// spuriously trigger lineage events and shift the saved reporting schedule.
	if (Snapshot.Version < 10) { UpdateStatistics(false); }
	else { OnStatisticsUpdated.Broadcast(); }
	// Detection state missing from older saves: measured from now on.
	for (FEvoSpecies& S : Species)
	{
		InitializeEventWatch(S);
	}

	UE_LOG(LogEvolution, Log, TEXT("Simulation restored: t=%.1fs, %d creatures, %d species"), SimTime, Creatures.Num(), Species.Num());
	OnSimulationStarted.Broadcast();
	return true;
}
