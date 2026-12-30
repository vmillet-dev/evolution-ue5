// Evolution — experiment zones and blessings.

#include "Simulation/EvoSimulation.h"
#include "Ecology/EvoFoodResource.h"
#include "Environment/EvoEnvironmentFactor.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Simulation/EvoHexGrid.h"
#include "Simulation/EvoSimulationConfig.h"

int32 UEvoSimulation::AddExperimentZone(const FEvoExperimentZone& Zone)
{
	FEvoExperimentZone& Added = Zones.Add_GetRef(Zone);
	Added.Id = NextZoneId++;
	Added.Remaining = Added.Duration;
	Added.StartTime = GetSimTime();
	RebuildZoneLayers();
	return Added.Id;
}

void UEvoSimulation::AddBlessing(const FEvoBlessing& Blessing)
{
	Blessings.RemoveAll([&Blessing](const FEvoBlessing& B) { return B.LineageId == Blessing.LineageId && B.Gene == Blessing.Gene; });
	FEvoBlessing& Added = Blessings.Add_GetRef(Blessing);
	Added.Remaining = Added.Duration;
	++BlessingsGranted;
}

const FEvoExperimentZone* UEvoSimulation::FindZoneAt(int32 Cell) const
{
	const int32 Id = ZoneLayers.Owner.IsValidIndex(Cell) ? ZoneLayers.Owner[Cell] : INDEX_NONE;
	return Id == INDEX_NONE ? nullptr : Zones.FindByPredicate([Id](const FEvoExperimentZone& Zone) { return Zone.Id == Id; });
}

float UEvoSimulation::GetBlessingFactor(const FEvoCreature& C) const
{
	float Factor = 1.f;
	if (Blessings.IsEmpty() || !Species.IsValidIndex(C.SpeciesId) || !GenomeConfig)
	{
		return Factor;
	}
	const FEvoSpecies& S = Species[C.SpeciesId];
	for (const FEvoBlessing& B : Blessings)
	{
		const int32 Gene = B.LineageId == S.LineageId ? GenomeConfig->FindGene(B.Gene) : INDEX_NONE;
		if (Gene == INDEX_NONE)
		{
			continue;
		}
		// How far on the favoured side of the species mean, in standard deviations: those reproduce earlier.
		const float Z = (C.Genome.Genes[Gene] - S.GeneMean.Values[Gene]) / FMath::Max(S.GeneStdDev.Values[Gene], 0.05f) * B.Direction;
		Factor *= FMath::Clamp(1.f - B.Strength * 0.2f * FMath::Clamp(Z, -2.f, 2.f), 0.6f, 1.4f);
	}
	return FMath::Clamp(Factor, 0.6f, 1.4f);
}

void UEvoSimulation::RebuildZoneLayers()
{
	++ExperimentVersion;
	const bool bHadHeat = !ZoneLayers.Heat.IsEmpty();
	// Only the scents this planet carries.
	const TConstArrayView<FEvoScentChannel> Channels = Config ? MakeArrayView(Config->Fields.Scent.Channels).Left(WorldFields.ScentSources.Num()) : TConstArrayView<FEvoScentChannel>();
	ZoneLayers.Rebuild(*Grid, Zones, Channels);
	const int32 NumCells = Grid->Num();
	// The ambient noise is derived from the wind, the weather and these emissions: drawn again now (nothing advances).
	if (WorldFields.IsReady() && WorldFields.NoiseAmbient.Num() == NumCells && NextToWater.Num() == NumCells)
	{
		ComputeAmbientNoise();
	}
	// So is the felt temperature: a source of heat is felt at the next decision, and read on the map even while time is stopped.
	if ((bHadHeat || !ZoneLayers.Heat.IsEmpty()) && WorldFields.IsReady() && WorldFields.FeltTemperature.Num() == NumCells)
	{
		ComputeFeltTemperature();
	}
}

void UEvoSimulation::UpdateExperiments(float Dt)
{
	if (Zones.IsEmpty() && Blessings.IsEmpty())
	{
		return;
	}
	bool bChanged = false;
	for (int32 Index = Zones.Num() - 1; Index >= 0; --Index)
	{
		FEvoExperimentZone& Zone = Zones[Index];
		const float Radius = Zone.GetCurrentRadius();
		Zone.Remaining -= Dt;
		if (Zone.FrontStart > 0.f && (Zone.Remaining <= 0.f || Zone.GetCurrentRadius() != Radius))
		{
			// The ice gives back the ground it leaves, richer than it found it.
			TArray<int32> Still;
			TArray<float> Weights;
			if (Zone.Remaining > 0.f) { Grid->GatherCellsInRadius(Zone.CenterCell, Zone.GetCurrentRadius(), Still, Weights); }
			const TSet<int32> Covered(Still);
			for (const int32 Cell : Zone.Cells)
			{
				if (!Covered.Contains(Cell)) { Fertility[Cell] = FMath::Min(1.f, Fertility[Cell] + Zone.Moraine); }
			}
			bChanged = true;
		}
		if (Zone.Remaining <= 0.f)
		{
			FEvoEvent Event;
			Event.Type = EEvoEventType::Custom;
			Event.Category = EEvoEventCategory::Ecological;
			Event.Importance = EEvoEventImportance::Minor;
			Event.Context = MakeEventContext(INDEX_NONE, Zone.CenterCell);
			Event.Text = FText::Format(NSLOCTEXT("EvoExperiments", "ZoneEnded", "The zone \"{0}\" ends after {1} s: its conditions return to normal."), Zone.Label, FText::AsNumber(FMath::RoundToInt(Zone.Duration)));
			AddEvent(Event);
			Zones.RemoveAt(Index);
			bChanged = true;
		}
	}
	for (int32 Index = Blessings.Num() - 1; Index >= 0; --Index)
	{
		Blessings[Index].Remaining -= Dt;
		if (Blessings[Index].Remaining <= 0.f)
		{
			Blessings.RemoveAt(Index);
		}
	}
	if (bChanged)
	{
		RebuildZoneLayers();
	}
}
