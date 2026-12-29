// Evolution — what a gesture can do to the planet, and the arrival of animals.

#include "Simulation/EvoSimulation.h"
#include "Ecology/EvoFoodResource.h"
#include "Environment/EvoEnvironmentFactor.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Simulation/EvoHexGrid.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoSpeciesArchetype.h"

void UEvoSimulation::MarkTerrainDirty(TConstArrayView<int32> Cells)
{
	// The ground below the sea level of the game follows the gesture (empty until the sea level first moves).
	for (const int32 Cell : Cells)
	{
		if (Ground.IsValidIndex(Cell)) { Ground[Cell] = Altitude[Cell] + SeaLevel; }
	}
	RefreshTerrain(Cells);
}

void UEvoSimulation::RefreshTerrain(TConstArrayView<int32> Cells)
{
	bLandsDirty = true;
	uint32 ChunkMask = 0;
	for (const int32 Cell : Cells)
	{
		ChunkMask |= 1u << Grid->GetChunk(Cell);
		for (const int32 Neighbor : Grid->GetNeighbors(Cell))
		{
			ChunkMask |= 1u << Grid->GetChunk(Neighbor);
		}
	}
	for (int32 Chunk = 0; Chunk < FEvoHexGrid::NumChunks; ++Chunk)
	{
		if (ChunkMask & (1u << Chunk))
		{
			++ChunkVersions[Chunk];
		}
	}
	++TerrainVersion;

	RecomputeWaterInfluence();
	for (const int32 Cell : Cells)
	{
		if (Altitude[Cell] < 0.f)
		{
			Biomass[Cell] = 0.f;
			TreeCover[Cell] = 0.f;
			Fruit[Cell] = 0.f;
		}
	}
	// Maps, shores and passages are right at once, even while the game is paused.
	RefreshLands();
	ClassifyBiomes();
	UpdateFactors(0.f);
	InvalidateTerrainFields();
}

void UEvoSimulation::ApplyAltitudeDelta(TConstArrayView<int32> Cells, TConstArrayView<float> Weights, float Delta, TArray<float>* OutPreviousAltitudes)
{
	if (!Grid.IsValid())
	{
		return;
	}
	if (OutPreviousAltitudes)
	{
		OutPreviousAltitudes->Reset(Cells.Num());
	}
	for (int32 Index = 0; Index < Cells.Num(); ++Index)
	{
		const int32 Cell = Cells[Index];
		if (OutPreviousAltitudes)
		{
			OutPreviousAltitudes->Add(Altitude[Cell]);
		}
		const float Weight = Weights.IsValidIndex(Index) ? Weights[Index] : 1.f;
		float NewAltitude = FMath::Clamp(Altitude[Cell] + Delta * Weight, -1.f, 1.f);
		// Avoid razor-thin land exactly at sea level (z-fighting with the water).
		if (FMath::Abs(NewAltitude) < 0.01f)
		{
			NewAltitude = Delta > 0.f ? 0.012f : -0.012f;
		}
		Altitude[Cell] = NewAltitude;
	}
	MarkTerrainDirty(Cells);
}

void UEvoSimulation::SetAltitudes(TConstArrayView<int32> Cells, TConstArrayView<float> Altitudes)
{
	if (!Grid.IsValid())
	{
		return;
	}
	for (int32 Index = 0; Index < Cells.Num() && Index < Altitudes.Num(); ++Index)
	{
		Altitude[Cells[Index]] = FMath::Clamp(Altitudes[Index], -1.f, 1.f);
	}
	MarkTerrainDirty(Cells);
}

void UEvoSimulation::AddTemperatureOffset(TConstArrayView<int32> Cells, TConstArrayView<float> Weights, float DeltaCelsius, bool bTransient)
{
	TArray<float>& Layer = bTransient ? TransientTemperature : TemperatureOffset;
	for (int32 Index = 0; Index < Cells.Num(); ++Index)
	{
		const float Weight = Weights.IsValidIndex(Index) ? Weights[Index] : 1.f;
		Layer[Cells[Index]] = FMath::Clamp(Layer[Cells[Index]] + DeltaCelsius * Weight, -45.f, 45.f);
	}
}

void UEvoSimulation::AddHumidityOffset(TConstArrayView<int32> Cells, TConstArrayView<float> Weights, float Delta)
{
	for (int32 Index = 0; Index < Cells.Num(); ++Index)
	{
		const float Weight = Weights.IsValidIndex(Index) ? Weights[Index] : 1.f;
		const int32 Cell = Cells[Index];
		HumidityOffset[Cell] = FMath::Clamp(HumidityOffset[Cell] + Delta * Weight, -1.f, 1.f);
		// Rain is felt immediately, the offset keeps it going for a while.
		Humidity[Cell] = FMath::Clamp(Humidity[Cell] + Delta * Weight * 0.5f, 0.f, 1.f);
	}
}

void UEvoSimulation::AddBiomass(TConstArrayView<int32> Cells, TConstArrayView<float> Weights, float CapacityFraction, float MaxFraction)
{
	const float MaxB = GetMaxBiomass();
	for (int32 Index = 0; Index < Cells.Num(); ++Index)
	{
		const int32 Cell = Cells[Index];
		if (Altitude[Cell] < 0.f)
		{
			continue;
		}
		const float Weight = Weights.IsValidIndex(Index) ? Weights[Index] : 1.f;
		Biomass[Cell] = FMath::Max(Biomass[Cell], FMath::Min(Biomass[Cell] + CapacityFraction * MaxB * Weight, MaxB * MaxFraction));
		Fertility[Cell] = FMath::Min(Fertility[Cell] + 0.08f * Weight, 1.f);
	}
}

void UEvoSimulation::AddFertility(TConstArrayView<int32> Cells, TConstArrayView<float> Weights, float Delta)
{
	for (int32 Index = 0; Index < Cells.Num(); ++Index)
	{
		const float Weight = Weights.IsValidIndex(Index) ? Weights[Index] : 1.f;
		Fertility[Cells[Index]] = FMath::Clamp(Fertility[Cells[Index]] + Delta * Weight, 0.f, 1.f);
	}
}

void UEvoSimulation::GrowTrees(TConstArrayView<int32> Cells, TConstArrayView<float> Weights, float Amount, float MaxCover)
{
	++ExperimentVersion;
	for (int32 Index = 0; Index < Cells.Num(); ++Index)
	{
		const int32 Cell = Cells[Index];
		if (TreeCover.IsValidIndex(Cell) && Altitude[Cell] >= 0.f)
		{
			const float Weight = Weights.IsValidIndex(Index) ? Weights[Index] : 1.f;
			TreeCover[Cell] = FMath::Max(TreeCover[Cell], FMath::Clamp(TreeCover[Cell] + Amount * Weight, 0.f, MaxCover));
		}
	}
	ClassifyBiomes();
}

void UEvoSimulation::BurnPlants(TConstArrayView<int32> Cells, TConstArrayView<float> Weights, float Fraction)
{
	for (int32 Index = 0; Index < Cells.Num(); ++Index)
	{
		const float Weight = Weights.IsValidIndex(Index) ? Weights[Index] : 1.f;
		const float Kept = FMath::Clamp(1.f - Fraction * Weight, 0.f, 1.f);
		Biomass[Cells[Index]] *= Kept;
		// Fire takes the trees and their fruit too.
		TreeCover[Cells[Index]] *= Kept;
		Fruit[Cells[Index]] *= Kept;
	}
}

void UEvoSimulation::AddFactorOffset(int32 FactorIndex, TConstArrayView<int32> Cells, TConstArrayView<float> Weights, float Delta)
{
	if (!FactorOffsets.IsValidIndex(FactorIndex))
	{
		return;
	}
	TArray<float>& Offsets = FactorOffsets[FactorIndex];
	TArray<float>& Values = FactorValues[FactorIndex];
	for (int32 Index = 0; Index < Cells.Num(); ++Index)
	{
		const float Weight = Weights.IsValidIndex(Index) ? Weights[Index] : 1.f;
		Offsets[Cells[Index]] += Delta * Weight;
		Values[Cells[Index]] += Delta * Weight;
	}
}

void UEvoSimulation::AddMutationBoost(TConstArrayView<int32> Cells, TConstArrayView<float> Weights, float Boost)
{
	for (int32 Index = 0; Index < Cells.Num(); ++Index)
	{
		const float Weight = Weights.IsValidIndex(Index) ? Weights[Index] : 1.f;
		MutationBoost[Cells[Index]] = FMath::Clamp(MutationBoost[Cells[Index]] + Boost * Weight, 0.f, 8.f);
	}
}

int32 UEvoSimulation::ApplyEpidemic(TConstArrayView<int32> Cells, TConstArrayView<float> Weights, float Severity)
{
	TMap<int32, float> CellWeight;
	for (int32 Index = 0; Index < Cells.Num(); ++Index)
	{
		CellWeight.Add(Cells[Index], Weights.IsValidIndex(Index) ? Weights[Index] : 1.f);
	}

	// Genetically uniform species are more vulnerable: one disease fits them all.
	TArray<float> Vulnerability;
	Vulnerability.Init(1.f, Species.Num());
	for (const FEvoSpecies& S : Species)
	{
		float Spread = 0.f;
		const int32 NumGenes = GenomeConfig ? GenomeConfig->NumGenes() : 0;
		for (int32 G = 0; G < NumGenes; ++G)
		{
			Spread += S.GeneStdDev.Values[G];
		}
		const float Diversity = NumGenes > 0 ? FMath::Clamp(Spread / NumGenes * 6.f, 0.f, 1.f) : 0.5f;
		Vulnerability[S.Id] = 1.f - 0.6f * Diversity;
	}

	int32 Victims = 0;
	for (FEvoCreature& C : Creatures)
	{
		const float* Weight = C.bAlive ? CellWeight.Find(C.Cell) : nullptr;
		if (!Weight)
		{
			continue;
		}
		// Crowded cells spread the disease.
		const float Crowding = FMath::Clamp(float(CreatureCount[C.Cell]) / FMath::Max(1, GetTuning(C.Archetype).MaxCreaturesPerCell), 0.25f, 1.f);
		const float Chance = Severity * *Weight * Crowding * (Vulnerability.IsValidIndex(C.SpeciesId) ? Vulnerability[C.SpeciesId] : 1.f);
		if (Rng.FRand() < Chance)
		{
			Infect(C, false);
			C.Health -= Severity * (1.f - C.Phenotype.Resistance);
			if (C.Health > 0.f) { continue; }
			KillCreature(C, EEvoDeathCause::Disease);
			++Victims;
		}
	}
	return Victims;
}

int32 UEvoSimulation::KillCreaturesInArea(TConstArrayView<int32> Cells, TConstArrayView<float> Weights, float Fraction, EEvoDeathCause Cause, bool bOnlyPredators)
{
	TMap<int32, float> CellWeight;
	for (int32 Index = 0; Index < Cells.Num(); ++Index)
	{
		CellWeight.Add(Cells[Index], Weights.IsValidIndex(Index) ? Weights[Index] : 1.f);
	}
	int32 Victims = 0;
	for (FEvoCreature& C : Creatures)
	{
		const float* Weight = C.bAlive ? CellWeight.Find(C.Cell) : nullptr;
		if (Weight && (!bOnlyPredators || C.Diet != EEvoDiet::Herbivore) && Rng.FRand() < Fraction * *Weight)
		{
			KillCreature(C, Cause);
			++Victims;
		}
	}
	return Victims;
}

void UEvoSimulation::FeedCreaturesInArea(TConstArrayView<int32> Cells, TConstArrayView<float> Weights, float EnergyFraction)
{
	TMap<int32, float> CellWeight;
	for (int32 Index = 0; Index < Cells.Num(); ++Index)
	{
		CellWeight.Add(Cells[Index], Weights.IsValidIndex(Index) ? Weights[Index] : 1.f);
	}
	for (FEvoCreature& C : Creatures)
	{
		if (const float* Weight = C.bAlive ? CellWeight.Find(C.Cell) : nullptr)
		{
			C.Energy = FMath::Min(C.Phenotype.MaxEnergy, C.Energy + C.Phenotype.MaxEnergy * EnergyFraction * *Weight);
		}
	}
}

void UEvoSimulation::SetClimateDrift(float DegreesPerMinute, float MaxDrift)
{
	ClimateDriftRate = DegreesPerMinute;
	ClimateDriftMax = FMath::Max(0.f, MaxDrift);
}

void UEvoSimulation::ComputeImpact(int32 CenterCell, float RadiusCells, float CraterDepth, TArray<int32>& OutCells, TArray<float>& OutAltitudes, TArray<float>& OutReach) const
{
	OutCells.Reset();
	OutAltitudes.Reset();
	OutReach.Reset();
	if (!Grid.IsValid() || !Grid->IsValidCell(CenterCell)) { return; }
	TArray<float> Weights;
	Grid->GatherCellsInRadius(CenterCell, RadiusCells * ImpactSpread, OutCells, Weights);
	const FVector3f Center = Grid->GetCellCenter(CenterCell);
	const float CraterAngle = RadiusCells * Grid->GetMeanCellAngle();
	for (const int32 Cell : OutCells)
	{
		const float Angle = FMath::Acos(FMath::Clamp(Center | Grid->GetCellCenter(Cell), -1.f, 1.f));
		const float T = Angle / FMath::Max(CraterAngle, KINDA_SMALL_NUMBER);
		// Bowl inside, raised rim around it.
		const float Delta = T < 1.f ? -CraterDepth * (1.f - T * T) : CraterDepth * 0.35f * FMath::Max(0.f, 1.f - FMath::Abs(T - 1.2f) / 0.4f);
		OutAltitudes.Add(FMath::Clamp(Altitude[Cell] + Delta, -1.f, 1.f));
		OutReach.Add(T);
	}
}

int32 UEvoSimulation::ApplyImpact(int32 CenterCell, float RadiusCells, float CraterDepth)
{
	TArray<int32> Cells;
	TArray<float> Heights, Reach;
	ComputeImpact(CenterCell, RadiusCells, CraterDepth, Cells, Heights, Reach);
	if (Cells.IsEmpty()) { return 0; }
	TSet<int32> DeadlyCells;

	for (int32 Index = 0; Index < Cells.Num(); ++Index)
	{
		const int32 Cell = Cells[Index];
		const float T = Reach[Index];
		if (T < 1.f) { DeadlyCells.Add(Cell); }
		Altitude[Cell] = Heights[Index];

		const float Heat = FMath::Max(0.f, 1.f - T / ImpactSpread);
		const float Kept = FMath::Clamp(T - 0.6f, 0.f, 1.f);
		Biomass[Cell] *= Kept;
		TreeCover[Cell] *= Kept;
		Fruit[Cell] *= Kept;
		TransientTemperature[Cell] = FMath::Clamp(TransientTemperature[Cell] + ImpactHeat * Heat, -45.f, 45.f);
		Fertility[Cell] = FMath::Min(1.f, Fertility[Cell] + 0.45f * Heat);
	}

	int32 Victims = 0;
	for (FEvoCreature& C : Creatures)
	{
		if (C.bAlive && DeadlyCells.Contains(C.Cell))
		{
			KillCreature(C, EEvoDeathCause::Catastrophe);
			++Victims;
		}
	}
	MarkTerrainDirty(Cells);
	return Victims;
}

int32 UEvoSimulation::CreateSpecies(const FText& Name, const FEvoGenome& Founder, int32 ArchetypeIndex, int32 ParentSpeciesId)
{
	ArchetypeIndex = Archetypes.IsValidIndex(ArchetypeIndex) ? ArchetypeIndex : 0;
	const UEvoSpeciesArchetype* Archetype = GetArchetype(ArchetypeIndex);
	// Genomes from data (levels, powers) may predate some modules.
	FEvoGenome CleanFounder = Founder;
	GenomeConfig->Sanitize(CleanFounder);

	FEvoSpecies& NewSpecies = Species.AddDefaulted_GetRef();
	NewSpecies.Id = Species.Num() - 1;
	NewSpecies.KnownFoods = 0;
	NewSpecies.Name = Name.IsEmptyOrWhitespace() ? GenerateSpeciesName(ArchetypeIndex) : Name;
	NewSpecies.FounderGenome = CleanFounder;
	NewSpecies.Archetype = ArchetypeIndex;
	NewSpecies.ArchetypeId = Archetype ? Archetype->Id : NAME_None;
	NewSpecies.Diet = Archetype ? Archetype->Diet : EEvoDiet::Herbivore;
	NewSpecies.ParentSpeciesId = ParentSpeciesId;
	NewSpecies.FoundedTime = static_cast<float>(SimTime);
	NewSpecies.MeanHue = Founder.Hue;
	NewSpecies.DeathsByCause.Init(0, EvoDeath::NumCauses());
	NewSpecies.HistorySampleInterval = CurrentHistoryInterval;
	NewSpecies.AncestorFormInterval = Config->AncestorFormInterval;
	// Event detection starts from the founders: the first adaptation is measured from them.
	FMemory::Memcpy(NewSpecies.AdaptationReference.Values, CleanFounder.Genes, sizeof(NewSpecies.AdaptationReference.Values));
	NewSpecies.AdaptationReferenceTime = static_cast<float>(SimTime);
	NewSpecies.AdaptationReferenceGeneration = NewSpecies.MaxGeneration;
	NewSpecies.GenerationMilestonesReached = 0;
	ResetSelectionTally(NewSpecies);
	MarkSeenModules(NewSpecies, CleanFounder);

	const int32 Id = NewSpecies.Id;
	if (Species.IsValidIndex(ParentSpeciesId) && ParentSpeciesId != Id)
	{
		// Born by speciation: same lineage, one level deeper, continues the generation count.
		FEvoSpecies& Parent = Species[ParentSpeciesId];
		FEvoSpecies& Daughter = Species[Id];
		Daughter.LineageId = Parent.LineageId != INDEX_NONE ? Parent.LineageId : Parent.Id;
		Daughter.LineageDepth = Parent.LineageDepth + 1;
		Daughter.KnownFoods = Parent.KnownFoods;
		Daughter.FoundedGeneration = Parent.MaxGeneration;
		Daughter.MaxGeneration = Parent.MaxGeneration;
		// It lives where its parent lived, and inherits the generation count: no milestones already passed.
		Daughter.ColonizedBiomes = Parent.ColonizedBiomes;
		while (Config->GenerationMilestones.IsValidIndex(Daughter.GenerationMilestonesReached) && Daughter.MaxGeneration >= Config->GenerationMilestones[Daughter.GenerationMilestonesReached])
		{
			++Daughter.GenerationMilestonesReached;
		}
		for (int32 Module = 0; Module < Daughter.SeenModuleLevels.Num() && Module < Parent.SeenModuleLevels.Num(); ++Module)
		{
			Daughter.SeenModuleLevels[Module] |= Parent.SeenModuleLevels[Module];
		}
		AddLineageEvent(Daughter, EEvoLineageEventType::SplitFrom, ParentSpeciesId);
		AddLineageEvent(Parent, EEvoLineageEventType::DaughterSpecies, Id);
	}
	else
	{
		Species[Id].LineageId = Id;
		Species[Id].FoundedGeneration = 1;
		AddLineageEvent(Species[Id], EEvoLineageEventType::Introduced);
	}
	OnSpeciesAppeared.Broadcast(Id);
	return Id;
}

int32 UEvoSimulation::SpawnCreatures(int32 SpeciesId, const FEvoGenome& Genome, int32 CenterCell, int32 Count, float RadiusCells)
{
	if (!Grid.IsValid() || !Species.IsValidIndex(SpeciesId) || !Grid->IsValidCell(CenterCell))
	{
		return 0;
	}

	TArray<int32> Cells;
	TArray<float> Weights;
	Grid->GatherCellsInRadius(CenterCell, FMath::Max(RadiusCells, 1.f), Cells, Weights);
	Cells.RemoveAll([this](int32 Cell) { return !IsWalkable(Cell); });
	if (Cells.Num() == 0)
	{
		return 0;
	}

	FEvoGenome Founder = Genome;
	GenomeConfig->Sanitize(Founder);
	const bool bFirstFounders = Species[SpeciesId].TypeSpecimen.CreatureId == INDEX_NONE;
	int32 Spawned = 0;
	for (int32 Index = 0; Index < Count && Creatures.Num() < Config->MaxCreatures; ++Index)
	{
		const int32 Cell = Cells[Rng.RandRange(0, Cells.Num() - 1)];
		const FEvoGenome Variant = GenomeConfig->Mutate(Founder, Rng, 0.5f, GeneLocks, ModuleLocks, BodyLocks);
		const int32 NewIndex = AddCreature(SpeciesId, Variant, Cell, 1, Rng.FRandRange(0.6f, 0.9f));
		FEvoCreature& C = Creatures[NewIndex];
		C.Age = C.Phenotype.MaturityAge * Rng.FRandRange(0.6f, 1.05f);
		C.ReproCooldown = Rng.FRandRange(0.f, C.Phenotype.ReproCooldown);
		RememberBirth(C);
		FEvoSpecies& S = Species[SpeciesId];
		MarkSeenModules(S, C.Genome);
		if (S.TypeSpecimen.CreatureId == INDEX_NONE)
		{
			S.TypeSpecimen = MakeSpecimen(C);
		}
		S.ColonizedBiomes |= Biome.IsValidIndex(Cell) ? 1 << Biome[Cell] : 0;
		++Spawned;
	}
	if (bFirstFounders && Spawned > 0 && !Species.IsValidIndex(Species[SpeciesId].ParentSpeciesId))
	{
		RecordIntroductionEvent(Species[SpeciesId], CenterCell, Spawned);
	}
	return Spawned;
}

void UEvoSimulation::RenameSpecies(int32 SpeciesId, const FText& NewName)
{
	if (Species.IsValidIndex(SpeciesId) && !NewName.IsEmptyOrWhitespace())
	{
		Species[SpeciesId].Name = NewName;
	}
}
