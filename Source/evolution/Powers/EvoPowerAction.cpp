// Evolution — power actions.

#include "Powers/EvoPowerAction.h"
#include "Core/EvoDataCheck.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Powers/EvoPowerWords.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Powers/EvoPowerDefinition.h"
#include "Simulation/EvoSimulation.h"
#include "Narrative/EvoJournalSubsystem.h"
#include "Simulation/EvoSpeciesArchetype.h"

#define LOCTEXT_NAMESPACE "EvoPowers"

bool UEvoPowerAction::CanApply_Implementation(const FEvoPowerContext& Context, FText& OutReason) const
{
	return true;
}

void UEvoPowerAction::Apply_Implementation(const FEvoPowerContext& Context) const
{
}

void UEvoPowerAction::DescribeStakes_Implementation(const FEvoPowerContext& Context, FEvoStakes& Stakes) const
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
	Zone.FrontStart = FrontStart;
	Zone.bExperiment = bAdjustable;
	Zone.Moraine = Moraine;
	Context.Simulation->AddExperimentZone(Zone);
}

/** Applies new altitudes, counts the drowned as victims of the tool and remembers the cells for undo. */
static void ApplyRelief(const FEvoPowerContext& Context, const TArray<int32>& Cells, const TArray<float>& Heights)
{
	TArray<float> Previous;
	for (const int32 Cell : Cells) { Previous.Add(Context.Simulation->GetAltitudes()[Cell]); }
	const int32 Drowned = Context.Simulation->ApplyAltitudes(Cells, Heights);
	if (Context.Powers)
	{
		Context.Powers->ReportVictims(Drowned);
		if (Context.Power && Context.Power->bUndoable) { Context.Powers->RecordTerraformUndo(Cells, Previous); }
	}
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
	Context.Simulation->GrowTrees(Cells, Weights, Amount * Context.Strength, Density);
}

void UEvoAction_ModifyAltitude::Apply_Implementation(const FEvoPowerContext& Context) const
{
	TArray<int32> Cells;
	TArray<float> Weights;
	GetZone(Context, Cells, Weights);
	TArray<float> Heights;
	Context.Simulation->ComputeSculpt(Cells, Weights, EEvoSculptMode::Offset, Delta * Context.Strength, 0.f, Heights);
	ApplyRelief(Context, Cells, Heights);
}

void UEvoAction_ModifyAltitude::DescribeStakes_Implementation(const FEvoPowerContext& Context, FEvoStakes& Stakes) const
{
	TArray<int32> Cells;
	TArray<float> Weights, Heights;
	GetZone(Context, Cells, Weights);
	Context.Simulation->ComputeSculpt(Cells, Weights, EEvoSculptMode::Offset, Delta * Context.Strength, 0.f, Heights);
	Context.Simulation->DescribeRelief(Cells, Heights, Stakes);
}

void UEvoAction_Sculpt::Apply_Implementation(const FEvoPowerContext& Context) const
{
	TArray<int32> Cells;
	TArray<float> Weights, Heights;
	GetZone(Context, Cells, Weights);
	Context.Simulation->ComputeSculpt(Cells, Weights, Mode, Amount * Context.Strength, Context.ReferenceAltitude, Heights);
	ApplyRelief(Context, Cells, Heights);
}

void UEvoAction_Sculpt::DescribeStakes_Implementation(const FEvoPowerContext& Context, FEvoStakes& Stakes) const
{
	TArray<int32> Cells;
	TArray<float> Weights, Heights;
	GetZone(Context, Cells, Weights);
	Context.Simulation->ComputeSculpt(Cells, Weights, Mode, Amount * Context.Strength, Context.ReferenceAltitude, Heights);
	Context.Simulation->DescribeRelief(Cells, Heights, Stakes);
	if (Mode == EEvoSculptMode::Flatten)
	{
		Stakes.Facts.Add(FText::Format(LOCTEXT("FlattenTarget", "Brought to {0} m"),
			FText::AsNumber(FMath::RoundToInt(Context.ReferenceAltitude * Context.Simulation->GetMetersPerAltitude()))));
	}
}

bool UEvoAction_SeaLevel::CanApply_Implementation(const FEvoPowerContext& Context, FText& OutReason) const
{
	if (Context.Powers && FMath::IsNearlyEqual(Context.Powers->GetSeaTarget(), Context.Simulation->GetSeaLevel(), 1.e-4f))
	{
		OutReason = LOCTEXT("SeaSame", "Choose another level of the sea first.");
		return false;
	}
	return true;
}

void UEvoAction_SeaLevel::Apply_Implementation(const FEvoPowerContext& Context) const
{
	if (!Context.Powers) { return; }
	const float Before = Context.Simulation->GetSeaLevel();
	Context.Powers->ReportVictims(Context.Simulation->SetSeaLevel(Context.Powers->GetSeaTarget()));
	Context.Powers->RecordSeaLevel(Before, Context.Simulation->GetSeaLevel());
}

void UEvoAction_SeaLevel::DescribeStakes_Implementation(const FEvoPowerContext& Context, FEvoStakes& Stakes) const
{
	if (!Context.Powers) { return; }
	const UEvoSimulation* Sim = Context.Simulation;
	TArray<float> Heights;
	Sim->ComputeSeaLevel(Context.Powers->GetSeaTarget(), Heights);
	TArray<int32> All;
	for (int32 Cell = 0; Cell < Heights.Num(); ++Cell) { All.Add(Cell); }
	Sim->DescribeRelief(All, Heights, Stakes);
	// The footprint is the planet: the cells that change side of the shore are the ones to show.
	Stakes.bRelief = false;
	Stakes.Aims.Reset();
	Stakes.Cells = Stakes.Submerged;
	Stakes.Cells.Append(Stakes.Emerged);
	Stakes.Weights.Init(1.f, Stakes.Cells.Num());
	const float Meters = Sim->GetMetersPerAltitude();
	auto Level = [Meters](float Value)
	{
		const float Whole = FMath::RoundToFloat(Value * Meters);
		return FText::Format(LOCTEXT("SeaReading", "{0} m"), Whole == 0.f ? EvoPowerWords::Number(0.f) : EvoPowerWords::Signed(Whole));
	};
	Stakes.Changes.Add(EvoPowerWords::Change(LOCTEXT("SeaName", "Level of the sea"), Level(Sim->GetSeaLevel()), Level(Context.Powers->GetSeaTarget())));
	Stakes.Possible.Add(LOCTEXT("SeaPossible", "Shores, rain and passages may change over the whole planet."));
}

void UEvoAction_ModifyTemperature::Apply_Implementation(const FEvoPowerContext& Context) const
{
	TArray<int32> Cells;
	TArray<float> Weights;
	GetZone(Context, Cells, Weights);
	Context.Simulation->AddTemperatureOffset(Cells, Weights, DeltaCelsius * Context.Strength, bTransient);
}

void UEvoAction_ModifyHumidity::Apply_Implementation(const FEvoPowerContext& Context) const
{
	TArray<int32> Cells;
	TArray<float> Weights;
	GetZone(Context, Cells, Weights);
	Context.Simulation->AddHumidityOffset(Cells, Weights, Delta * Context.Strength);
}

void UEvoAction_AddPlants::Apply_Implementation(const FEvoPowerContext& Context) const
{
	TArray<int32> Cells;
	TArray<float> Weights;
	GetZone(Context, Cells, Weights);
	if (BurnFraction > 0.f)
	{
		// Spread downwind: the zone the preview of the gesture shows.
		TArray<int32> Fire;
		TArray<float> Strengths;
		Context.Simulation->ComputeFireZone(Cells, Weights, Fire, Strengths);
		Context.Simulation->BurnPlants(Fire, Strengths, BurnFraction * Context.Strength);
	}
	if (CapacityFraction > 0.f)
	{
		Context.Simulation->AddBiomass(Cells, Weights, CapacityFraction * Context.Strength, Density);
	}
}

void UEvoAction_ModifyFertility::Apply_Implementation(const FEvoPowerContext& Context) const
{
	TArray<int32> Cells;
	TArray<float> Weights;
	GetZone(Context, Cells, Weights);
	Context.Simulation->AddFertility(Cells, Weights, Delta * Context.Strength);
}

void UEvoAction_ModifyFactor::Apply_Implementation(const FEvoPowerContext& Context) const
{
	TArray<int32> Cells;
	TArray<float> Weights;
	GetZone(Context, Cells, Weights);
	Context.Simulation->AddFactorOffset(Context.Simulation->FindFactor(FactorId), Cells, Weights, Delta * Context.Strength);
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
	UEvoSimulation* Simulation = Context.Simulation;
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

#if WITH_EDITOR
EDataValidationResult UEvoAction_SetSky::IsDataValid(FDataValidationContext& Context) const
{
	FEvoDataCheck Check(*this, Context);
	Check.Must(DayRange.X > 0.f && DayRange.X < DayRange.Y, TEXT("DayRange"), DayRange.ToString(), TEXT("a shortest day above 0, below the longest"));
	Check.Must(YearRange.X > 0.f && YearRange.X < YearRange.Y, TEXT("YearRange"), YearRange.ToString(), TEXT("a shortest year above 0, below the longest"));
	return Check.GetResult(Super::IsDataValid(Context));
}

EDataValidationResult UEvoAction_FieldEmission::IsDataValid(FDataValidationContext& Context) const
{
	FEvoDataCheck Check(*this, Context);
	Check.Must(Kind != EEvoFieldEmission::Scent || !ScentChannel.IsNone(), TEXT("ScentChannel"), TEXT("None"), TEXT("the channel the scent is laid on"));
	Check.Must(AmountRange.X <= Amount && Amount <= AmountRange.Y && AmountRange.X < AmountRange.Y, TEXT("Amount"), Amount, TEXT("a value within AmountRange, a minimum below a maximum"));
	Check.Must(AmountStep > 0.f, TEXT("AmountStep"), AmountStep, TEXT("more than 0"));
	return Check.GetResult(Super::IsDataValid(Context));
}

EDataValidationResult UEvoAction_SetClimate::IsDataValid(FDataValidationContext& Context) const
{
	FEvoDataCheck Check(*this, Context);
	Check.Must(bTemperature || bHumidity, TEXT("bTemperature"), TEXT("false"), TEXT("the temperature, the humidity or both: it would change nothing"));
	return Check.GetResult(Super::IsDataValid(Context));
}

EDataValidationResult UEvoAction_Plant::IsDataValid(FDataValidationContext& Context) const
{
	FEvoDataCheck Check(*this, Context);
	Check.Must(!Planting.IsNone(), TEXT("Planting"), TEXT("None"), TEXT("what it plants"));
	Check.Must(Amount != 0.f, TEXT("Amount"), Amount, TEXT("a cover added or taken away"));
	return Check.GetResult(Super::IsDataValid(Context));
}

EDataValidationResult UEvoAction_ModifyFactor::IsDataValid(FDataValidationContext& Context) const
{
	FEvoDataCheck Check(*this, Context);
	Check.Must(!FactorId.IsNone(), TEXT("FactorId"), TEXT("None"), TEXT("the factor it pushes"));
	return Check.GetResult(Super::IsDataValid(Context));
}

EDataValidationResult UEvoAction_IntroduceSpecies::IsDataValid(FDataValidationContext& Context) const
{
	FEvoDataCheck Check(*this, Context);
	Check.Must(Count >= 1, TEXT("Count"), Count, TEXT("1 animal or more"));
	return Check.GetResult(Super::IsDataValid(Context));
}

EDataValidationResult UEvoAction_ExperimentZone::IsDataValid(FDataValidationContext& Context) const
{
	FEvoDataCheck Check(*this, Context);
	Check.Must(Duration > 0.f, TEXT("Duration"), Duration, TEXT("more than 0 seconds"));
	for (int32 Index = 0; Index < Questions.Num(); ++Index)
	{
		Check.Filled(Questions[Index].Text, FEvoDataCheck::At(TEXT("Questions"), Index, TEXT("Text")));
	}
	return Check.GetResult(Super::IsDataValid(Context));
}

EDataValidationResult UEvoAction_Blessing::IsDataValid(FDataValidationContext& Context) const
{
	FEvoDataCheck Check(*this, Context);
	Check.Must(!Gene.IsNone(), TEXT("Gene"), TEXT("None"), TEXT("the gene it favours"));
	Check.Must(Direction != 0.f, TEXT("Direction"), Direction, TEXT("1 for its high values, -1 for the low ones"));
	return Check.GetResult(Super::IsDataValid(Context));
}

EDataValidationResult UEvoAction_PairedRelease::IsDataValid(FDataValidationContext& Context) const
{
	FEvoDataCheck Check(*this, Context);
	Check.Must(GroupSize >= 1, TEXT("GroupSize"), GroupSize, TEXT("1 animal or more on each side"));
	return Check.GetResult(Super::IsDataValid(Context));
}
#endif

#undef LOCTEXT_NAMESPACE
