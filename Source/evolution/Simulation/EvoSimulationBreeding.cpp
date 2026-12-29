// Evolution — mates, litters and what each young inherits.

#include "Simulation/EvoSimulation.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Simulation/EvoHexGrid.h"
#include "Simulation/EvoSimulationCVars.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoSpeciesArchetype.h"

bool UEvoSimulation::Compatible(const FEvoCreature& A, const FEvoCreature& B) const
{
	return A.Id != B.Id && A.SpeciesId == B.SpeciesId
		&& FMath::Abs(A.Phenotype.Sociability - B.Phenotype.Sociability) <= Config->MateTemperamentGap
		&& GenomeDistance(A.Genome, B.Genome) <= Config->MateDistance;
}

const FEvoCreature* UEvoSimulation::FindMate(const FEvoCreature& Parent) const
{
	// Both adults can carry litters. Only the gestating parent pays for and times this litter.
	const FEvoCreature* Mate = nullptr;
	float Best = MAX_flt;
	auto Consider = [&](int32 Cell)
	{
		for (int32 K = CellListStart[Cell]; K < CellListStart[Cell + 1]; ++K)
		{
			const FEvoCreature& Peer = Creatures[CellListItems[K]];
			if (Peer.Cell != Cell || !Peer.IsInHuntingReach(Parent.Layer) || Peer.Age < Peer.Phenotype.MaturityAge
				|| !Compatible(Parent, Peer)) { continue; }
			const float Gap = FMath::Abs(Peer.Phenotype.Sociability - Parent.Phenotype.Sociability);
			if (Gap < Best)
			{
				Best = Gap;
				Mate = &Peer;
			}
		}
	};
	Consider(Parent.Cell);
	if (!Mate)
	{
		for (int32 Cell : Grid->GetNeighbors(Parent.Cell)) { Consider(Cell); }
	}
	return Mate;
}

void UEvoSimulation::TryReproduce(int32 ParentIndex)
{
	if (Creatures.Num() >= Config->MaxCreatures)
	{
		return;
	}

	FEvoCreature& Parent = Creatures[ParentIndex];
	const int32 ArchetypeIndex = Parent.Archetype;
	const FEvoCreatureTuning& T = GetTuning(ArchetypeIndex);

	// Carrying capacity (per layer: the canopy adds room): a crowded cell pushes the birth to a quieter
	// neighbour, or prevents it. Young are born in their parent's layer.
	const uint8 BirthLayer = Parent.Layer;
	int32 BirthCell = Parent.Cell;
	if (GetLayerCount(BirthCell, BirthLayer) >= T.MaxCreaturesPerCell)
	{
		BirthCell = INDEX_NONE;
		for (const int32 Neighbor : Grid->GetNeighbors(Parent.Cell))
		{
			if (IsLayerOpen(Neighbor, BirthLayer) && GetLayerCount(Neighbor, BirthLayer) < T.MaxCreaturesPerCell)
			{
				BirthCell = Neighbor;
				break;
			}
		}
		if (BirthCell == INDEX_NONE)
		{
			Parent.ReproCooldown = Parent.Phenotype.ReproCooldown * 0.5f;
			if (Species.IsValidIndex(Parent.SpeciesId))
			{
				++Species[Parent.SpeciesId].SelectionTally.BlockedReproductions;
			}
			return;
		}
	}

	// Facultative parthenogenesis keeps a lone colonist fertile.
	const FEvoCreature* Mate = FindMate(Parent);
	const int32 OtherId = Mate ? Mate->Id : INDEX_NONE;
	// Islands: parents born on different land masses (one crossed the sea or a new land bridge).
	const bool bIslandMating = Mate && Parent.Ecology.BirthLand != INDEX_NONE && Mate->Ecology.BirthLand != INDEX_NONE && Parent.Ecology.BirthLand != Mate->Ecology.BirthLand;
	TArray<float, TInlineAllocator<4>> MutationDistances;
	const float MutationScale = EvoCVars::MutationScale.GetValueOnGameThread() * (1.f + (MutationBoost.IsValidIndex(Parent.Cell) ? MutationBoost[Parent.Cell] : 0.f));

	// Litter: more offspring share a slightly bigger budget, each starts weaker (r / K trade-off). Birth cost grows slower than body mass: small species do
	// not get offspring for free.
	auto MassOf = [&](const FEvoGenome& Genome) { return FMath::Lerp(T.MinBodyMass, T.MaxBodyMass, GenomeConfig->GetBodySize(Genome)); };
	auto BudgetOf = [&T](float MeanMass, int32 Count) { return T.EnergyPerMass * FMath::Sqrt(MeanMass) * T.BirthEnergyFraction * (1.f + 0.35f * (Count - 1)); };
	const float Efficiency = FMath::Max(T.ReproEfficiency, 0.1f);
	// How many it can afford is judged on what such parents give birth to, before anything is drawn. A litter drawn, found too heavy and drawn again until it is
	// light enough would choose the mutations before they are born.
	const float ExpectedMass = 0.5f * (MassOf(Parent.Genome) + MassOf(Mate ? Mate->Genome : Parent.Genome));
	int32 Litter = Parent.Phenotype.LitterSize;
	while (Litter > 0 && Parent.Energy - BudgetOf(ExpectedMass, Litter) / Efficiency < Parent.Phenotype.MaxEnergy * 0.15f) { --Litter; }
	if (Litter <= 0)
	{
		return;
	}
	TArray<FEvoGenome, TInlineAllocator<4>> Children;
	TArray<FEvoGeneOrigins, TInlineAllocator<4>> ChildOrigins;
	float MeanMass = 0.f;
	for (int32 K = 0; K < Litter; ++K)
	{
		FEvoGeneOrigins& Origins = ChildOrigins.AddDefaulted_GetRef();
		Origins.bKnown = true;
		const FEvoGenome Inherited = Mate ? GenomeConfig->Recombine(Parent.Genome, Mate->Genome, Rng, &Origins) : Parent.Genome;
		Children.Add(GenomeConfig->Mutate(Inherited, Rng, MutationScale, GeneLocks, ModuleLocks, BodyLocks));
		GenomeConfig->MarkMutations(Inherited, Children.Last(), Origins);
		MutationDistances.Add(GenomeDistance(Children.Last(), Inherited));
		MeanMass += MassOf(Children.Last()) / Litter;
	}
	// The young as they are: heavier than expected, they take more of the reserve that was left to their parent.
	const float Budget = BudgetOf(MeanMass, Litter);
	const float ChildEnergy = Budget / Litter;
	const float TotalCost = FMath::Min(Budget / Efficiency, Parent.Energy);
	ConceptionDiagnostics.Conceived += Litter;
#if !UE_BUILD_SHIPPING
	if (OnConception) { OnConception(Parent.Genome, Mate ? &Mate->Genome : nullptr, Children); }
#endif

	// Traits opened by research: did a parent already carry them (handed down), or do they appear now?
	TBitArray<> ParentCarries(false, Research.Traits.Num());
	for (int32 Index = 0; Index < Research.Traits.Num(); ++Index)
	{
		ParentCarries[Index] = CarriesTrait(Parent.Genome, Research.Traits[Index].Trait) || (Mate && CarriesTrait(Mate->Genome, Research.Traits[Index].Trait));
	}
	Parent.Energy -= TotalCost;
	if (Species.IsValidIndex(Parent.SpeciesId))
	{
		FEvoSelectionTally& Tally = Species[Parent.SpeciesId].SelectionTally;
		++Tally.Reproductions;
		Tally.ReproductionCost += TotalCost;
	}
	Parent.ReproCooldown = Parent.Phenotype.ReproCooldown;
	// Offspring are counted once inserted (some may not develop, or find no room): indices survive the array growing.
	const int32 MateIndex = Mate ? static_cast<int32>(Mate - Creatures.GetData()) : INDEX_NONE;
	if (bIslandMating && Species.IsValidIndex(Parent.SpeciesId))
	{
		++Species[Parent.SpeciesId].Ecology.IslandMatings;
	}
	const int32 ParentId = Parent.Id;
	const int32 Colony = Parent.Ecology.Colony;
	const int32 SpeciesId = Parent.SpeciesId;
	const int32 Generation = (Mate ? FMath::Max(Mate->Generation, Parent.Generation) : Parent.Generation) + 1;
	const int32 ParentCell = Parent.Cell;
	uint8 ParentModules[EvoMaxModules];
	FMemory::Memcpy(ParentModules, Parent.Genome.Modules, sizeof(ParentModules));
	// Body forms the parents show: a young showing one too may have got it from them (milestones, observation only).
	const uint8 ParentForms = Parent.Milestones | (Mate ? Mate->Milestones : 0);

	// Parent reference is invalid after AddCreature (array growth).
	int32 Inserted = 0;
	if (Species.IsValidIndex(SpeciesId)) { Species[SpeciesId].SelectionTally.Conceptions += Children.Num(); }
	for (int32 K = 0; K < Children.Num(); ++K)
	{
		if (Creatures.Num() >= Config->MaxCreatures)
		{
			ConceptionDiagnostics.OverCeiling += Children.Num() - K;
			break;
		}
		// Development first, whatever the room: a body that cannot live is not born. The parent has paid already; no
		// carcass, no occupant, the failure counts under its own cause (Docs/PLANS_DU_CORPS.md).
		const FEvoPhenotype ChildPhenotype = ComputePhenotype(Children[K], ArchetypeIndex);
		if (!GenomeConfig->IsViable(ChildPhenotype))
		{
			++ConceptionDiagnostics.NotViable;
			if (Species.IsValidIndex(SpeciesId))
			{
				FEvoSpecies& S = Species[SpeciesId];
				if (S.DeathsByCause.IsValidIndex(EvoDeath::Development())) { ++S.DeathsByCause[EvoDeath::Development()]; }
				if (S.SelectionTally.Deaths.IsValidIndex(EvoDeath::Development())) { ++S.SelectionTally.Deaths[EvoDeath::Development()]; }
			}
			continue;
		}
		int32 Cell = BirthCell;
		if (K > 0 && GetLayerCount(Cell, BirthLayer) >= T.MaxCreaturesPerCell)
		{
			const TConstArrayView<int32> Neighbors = Grid->GetNeighbors(ParentCell);
			const int32 Candidate = Neighbors[Rng.RandRange(0, Neighbors.Num() - 1)];
			if (!IsLayerOpen(Candidate, BirthLayer) || GetLayerCount(Candidate, BirthLayer) >= T.MaxCreaturesPerCell)
			{
				++ConceptionDiagnostics.NoRoom;
				continue;
			}
			Cell = Candidate;
		}
		const int32 ChildIndex = AddCreature(SpeciesId, Children[K], Cell, Generation, FMath::Min(1.f, ChildEnergy / FMath::Max(ChildPhenotype.MaxEnergy, 1.f)), ParentId, MutationDistances[K], BirthLayer, &ChildPhenotype);
		++Inserted;
		Creatures[ChildIndex].OtherParentId = OtherId;
		Creatures[ChildIndex].Origins = ChildOrigins[K];
		RememberBirth(Creatures[ChildIndex]);
		if (Creatures[ChildIndex].Milestones) { ObserveBirthMilestones(Creatures[ChildIndex], ParentForms); }
		Creatures[ChildIndex].Ecology.Colony = Colony;
		if (Colonies.IsValidIndex(Colony)) { ++Colonies[Colony].Births; }
		if (!Research.Traits.IsEmpty()) { TrackBirth(Creatures[ChildIndex], ParentCarries); }
		if (Species.IsValidIndex(SpeciesId))
		{
			++Species[SpeciesId].SelectionTally.Births;
		}

		// First individual of the lineage with a new module level: a key moment of the species.
		if (Species.IsValidIndex(SpeciesId))
		{
			FEvoSpecies& S = Species[SpeciesId];
			for (int32 Module = 0; Module < S.SeenModuleLevels.Num(); ++Module)
			{
				const int32 ModuleLevel = Children[K].GetModule(Module);
				const int32 Bit = 1 << FMath::Clamp(ModuleLevel, 0, 30);
				if ((S.SeenModuleLevels[Module] & Bit) == 0)
				{
					S.SeenModuleLevels[Module] |= Bit;
					AddLineageEvent(S, EEvoLineageEventType::NewTrait, INDEX_NONE, Creatures[ChildIndex].Id, ModuleLevel, GenomeConfig->Modules[Module].Id);
					RecordNewTraitEvent(S, Module, ParentModules[Module], ModuleLevel, Cell);
				}
			}
		}
	}
	ConceptionDiagnostics.Born += Inserted;
	Creatures[ParentIndex].Offspring += Inserted;
	if (Creatures.IsValidIndex(MateIndex)) { Creatures[MateIndex].Offspring += Inserted; }
	if (bIslandMating && Species.IsValidIndex(SpeciesId)) { Species[SpeciesId].Ecology.IslandOffspring += Inserted; }
}
