// Evolution — what is remembered of each lineage.

#include "Simulation/EvoSimulation.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Simulation/EvoSimulationConfig.h"

void UEvoSimulation::MarkSeenModules(FEvoSpecies& S, const FEvoGenome& Genome) const
{
	S.SeenModuleLevels.SetNumZeroed(GenomeConfig->NumModules());
	for (int32 Module = 0; Module < S.SeenModuleLevels.Num(); ++Module)
	{
		S.SeenModuleLevels[Module] |= 1 << FMath::Clamp(Genome.GetModule(Module), 0, 30);
	}
}

void UEvoSimulation::AddLineageEvent(FEvoSpecies& S, EEvoLineageEventType Type, int32 OtherSpeciesId, int32 CreatureId, int32 Value, FName Trait)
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

void UEvoSimulation::RecordAncestorForm(FEvoSpecies& S)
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

FEvoSpecimen UEvoSimulation::MakeSpecimen(const FEvoCreature& C) const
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

void UEvoSimulation::UpgradeLineageRecords()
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

void UEvoSimulation::UpgradeModuleRecords()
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
