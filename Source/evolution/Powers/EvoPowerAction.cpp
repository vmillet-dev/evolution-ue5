// Evolution — power actions.

#include "Powers/EvoPowerAction.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Powers/EvoPowerDefinition.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Narrative/EvoJournalSubsystem.h"
#include "Creatures/EvoSpeciesArchetype.h"

#define LOCTEXT_NAMESPACE "EvoPowers"

bool UEvoPowerAction::CanApply_Implementation(const FEvoPowerContext& Context, FText& OutReason) const
{
	return true;
}

void UEvoPowerAction::Apply_Implementation(const FEvoPowerContext& Context) const
{
}

void UEvoPowerAction::GetZone(const FEvoPowerContext& Context, TArray<int32>& OutCells, TArray<float>& OutWeights) const
{
	OutCells.Reset(Context.Cells.Num());
	OutWeights.Reset(Context.Cells.Num());
	for (int32 Index = 0; Index < Context.Cells.Num(); ++Index)
	{
		const float Weight = Context.Weights.IsValidIndex(Index) ? Context.Weights[Index] : 1.f;
		if (Weight < MinWeight)
		{
			continue;
		}
		OutCells.Add(Context.Cells[Index]);
		OutWeights.Add(WeightExponent == 1.f ? Weight : FMath::Pow(FMath::Max(Weight, 0.f), WeightExponent));
	}
}

void UEvoAction_ExperimentZone::Apply_Implementation(const FEvoPowerContext& Context) const
{
	FEvoExperimentZone Zone;
	Zone.CenterCell = Context.CenterCell;
	Zone.RadiusCells = Context.Power ? FMath::Max(Context.Power->RadiusCells, 0.6f) : 2.f;
	Zone.Label = Label.IsEmpty() && Context.Power ? Context.Power->DisplayName : Label;
	Zone.Color = Context.Power ? Context.Power->Color : Color;
	Zone.Competition = Competition;
	Zone.Duration = Duration;
	Zone.TemperatureOffset = TemperatureOffset;
	Zone.HumidityOffset = HumidityOffset;
	Zone.FoodGrowth = FoodGrowth;
	Zone.HuntingFactor = HuntingFactor;
	Zone.bDarkness = bDarkness;
	Context.Simulation->AddExperimentZone(Zone);
}

static int32 FindMainLineage(const FEvoPowerContext& Context)
{
	TMap<int32, int32> Counts;
	TSet<int32> Area(Context.Cells);
	int32 Best = INDEX_NONE, BestCount = 0;
	for (const FEvoCreature& C : Context.Simulation->GetCreatures())
	{
		if (!C.bAlive || !Area.Contains(C.Cell)) { continue; }
		const FEvoSpecies* Species = Context.Simulation->FindSpecies(C.SpeciesId);
		if (!Species) { continue; }
		const int32 Count = ++Counts.FindOrAdd(Species->LineageId);
		if (Count > BestCount) { Best = Species->LineageId; BestCount = Count; }
	}
	return Best;
}

bool UEvoAction_Blessing::CanApply_Implementation(const FEvoPowerContext& Context, FText& OutReason) const
{
	if (Context.Simulation->GetGenomeConfig()->FindGene(Gene) == INDEX_NONE)
	{
		OutReason = LOCTEXT("UnknownGene", "This trait is unavailable.");
		return false;
	}
	if (FindMainLineage(Context) == INDEX_NONE)
	{
		OutReason = LOCTEXT("BlessingNobody", "No creature here to bless.");
		return false;
	}
	return true;
}

void UEvoAction_Blessing::Apply_Implementation(const FEvoPowerContext& Context) const
{
	FEvoBlessing Blessing;
	Blessing.LineageId = FindMainLineage(Context);
	if (Blessing.LineageId == INDEX_NONE) { return; }
	Blessing.Gene = Gene;
	Blessing.Direction = Direction;
	Blessing.Strength = Strength;
	Blessing.Duration = Duration;
	Blessing.Label = Label.IsEmpty() && Context.Power ? Context.Power->DisplayName : Label;
	Context.Simulation->AddBlessing(Blessing);
}

bool UEvoAction_PairedRelease::CanApply_Implementation(const FEvoPowerContext& Context, FText& OutReason) const
{
	if (!Context.Simulation->CanReleasePair(Context.Powers->ReleaseSpecies, Context.Powers->FirstSite, Context.CenterCell, GroupSize))
	{
		OutReason = LOCTEXT("PairInvalid", "Choose two different land cells, a living species and enough free space.");
		return false;
	}
	return true;
}

void UEvoAction_PairedRelease::Apply_Implementation(const FEvoPowerContext& Context) const
{
	Context.Simulation->ReleasePair(Context.Powers->ReleaseSpecies, Context.Powers->FirstSite, Context.CenterCell, GroupSize);
	Context.Powers->FirstSite = INDEX_NONE;
}

bool UEvoAction_GrowTrees::CanApply_Implementation(const FEvoPowerContext& Context, FText& OutReason) const
{
	if (!Context.Simulation->IsCellLayerOpen(Context.CenterCell, 0))
	{
		OutReason = LOCTEXT("ForestLand", "Choose a land cell.");
		return false;
	}
	return true;
}

void UEvoAction_GrowTrees::Apply_Implementation(const FEvoPowerContext& Context) const
{
	TArray<int32> Cells;
	TArray<float> Weights;
	GetZone(Context, Cells, Weights);
	Context.Simulation->GrowTrees(Cells, Weights, Amount);
}

void UEvoAction_ModifyAltitude::Apply_Implementation(const FEvoPowerContext& Context) const
{
	TArray<int32> Cells;
	TArray<float> Weights;
	GetZone(Context, Cells, Weights);
	TArray<float> Previous;
	Context.Simulation->ApplyAltitudeDelta(Cells, Weights, Delta, &Previous);
	if (Context.Powers && Context.Power && Context.Power->bUndoable)
	{
		Context.Powers->RecordTerraformUndo(Cells, Previous);
	}
}

void UEvoAction_ModifyTemperature::Apply_Implementation(const FEvoPowerContext& Context) const
{
	TArray<int32> Cells;
	TArray<float> Weights;
	GetZone(Context, Cells, Weights);
	Context.Simulation->AddTemperatureOffset(Cells, Weights, DeltaCelsius, bTransient);
}

void UEvoAction_ModifyHumidity::Apply_Implementation(const FEvoPowerContext& Context) const
{
	TArray<int32> Cells;
	TArray<float> Weights;
	GetZone(Context, Cells, Weights);
	Context.Simulation->AddHumidityOffset(Cells, Weights, Delta);
}

void UEvoAction_AddPlants::Apply_Implementation(const FEvoPowerContext& Context) const
{
	TArray<int32> Cells;
	TArray<float> Weights;
	GetZone(Context, Cells, Weights);
	if (BurnFraction > 0.f)
	{
		Context.Simulation->BurnPlants(Cells, Weights, BurnFraction);
	}
	if (CapacityFraction > 0.f)
	{
		Context.Simulation->AddBiomass(Cells, Weights, CapacityFraction);
	}
}

void UEvoAction_ModifyFertility::Apply_Implementation(const FEvoPowerContext& Context) const
{
	TArray<int32> Cells;
	TArray<float> Weights;
	GetZone(Context, Cells, Weights);
	Context.Simulation->AddFertility(Cells, Weights, Delta);
}

void UEvoAction_ModifyFactor::Apply_Implementation(const FEvoPowerContext& Context) const
{
	TArray<int32> Cells;
	TArray<float> Weights;
	GetZone(Context, Cells, Weights);
	Context.Simulation->AddFactorOffset(Context.Simulation->FindFactor(FactorId), Cells, Weights, Delta);
}

void UEvoAction_MutationBoost::Apply_Implementation(const FEvoPowerContext& Context) const
{
	TArray<int32> Cells;
	TArray<float> Weights;
	GetZone(Context, Cells, Weights);
	Context.Simulation->AddMutationBoost(Cells, Weights, Boost);
}

void UEvoAction_Epidemic::Apply_Implementation(const FEvoPowerContext& Context) const
{
	TArray<int32> Cells;
	TArray<float> Weights;
	GetZone(Context, Cells, Weights);
	const int32 Victims = Context.Simulation->ApplyEpidemic(Cells, Weights, Severity);
	if (Context.Powers)
	{
		Context.Powers->ReportVictims(Victims);
	}
}

void UEvoAction_Cull::Apply_Implementation(const FEvoPowerContext& Context) const
{
	TArray<int32> Cells;
	TArray<float> Weights;
	GetZone(Context, Cells, Weights);
	const int32 Victims = Context.Simulation->KillCreaturesInArea(Cells, Weights, Fraction, Cause, bOnlyPredators);
	if (Context.Powers)
	{
		Context.Powers->ReportVictims(Victims);
	}
}

void UEvoAction_Feed::Apply_Implementation(const FEvoPowerContext& Context) const
{
	TArray<int32> Cells;
	TArray<float> Weights;
	GetZone(Context, Cells, Weights);
	Context.Simulation->FeedCreaturesInArea(Cells, Weights, EnergyFraction);
}

bool UEvoAction_IntroduceSpecies::CanApply_Implementation(const FEvoPowerContext& Context, FText& OutReason) const
{
	if (Context.Simulation->GetCellInfo(Context.CenterCell).bIsWater)
	{
		OutReason = LOCTEXT("NeedLand", "Creatures need dry land.");
		return false;
	}
	return true;
}

void UEvoAction_IntroduceSpecies::Apply_Implementation(const FEvoPowerContext& Context) const
{
	UEvoSimulationSubsystem* Simulation = Context.Simulation;
	const int32 ArchetypeIndex = FMath::Max(0, Simulation->FindArchetype(Archetype));
	FEvoGenome Founder = bUseArchetypeFounder ? Simulation->MakeFounderGenome(ArchetypeIndex) : FounderGenome;
	if (!bUseArchetypeFounder)
	{
		Founder.Hue = FMath::FRand();
	}
	const int32 SpeciesId = Simulation->CreateSpecies(FText::GetEmpty(), Founder, ArchetypeIndex);
	const float Radius = Context.Power ? FMath::Max(Context.Power->RadiusCells, 1.f) : 1.5f;
	Simulation->SpawnCreatures(SpeciesId, Founder, Context.CenterCell, Count, Radius);
}

void UEvoAction_Impact::Apply_Implementation(const FEvoPowerContext& Context) const
{
	const float Radius = Context.Power ? Context.Power->RadiusCells : 3.f;
	const int32 Victims = Context.Simulation->ApplyImpact(Context.CenterCell, Radius, CraterDepth);
	if (Context.Powers)
	{
		Context.Powers->ReportVictims(Victims);
	}
}

void UEvoAction_JournalEntry::Apply_Implementation(const FEvoPowerContext& Context) const
{
	if (Message.IsEmpty())
	{
		return;
	}
	const int32 Victims = Context.Powers ? Context.Powers->GetCurrentVictims() : 0;
	const FText Text = FText::Format(Message, FText::AsNumber(Victims));
	// Inside a power, the sentence goes with the power's event (victims per species, place, cause).
	if (Context.Simulation && Context.Simulation->HasEventCause())
	{
		Context.Simulation->SetEventCauseText(Text, bMajor);
	}
	else if (UEvoJournalSubsystem* Journal = UEvoJournalSubsystem::Get(Context.Simulation))
	{
		Journal->AddEntry(Text, Category, Context.CenterCell, INDEX_NONE, bMajor);
	}
}

#undef LOCTEXT_NAMESPACE
